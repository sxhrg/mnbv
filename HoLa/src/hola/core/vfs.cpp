// hola/core/vfs.cpp - virtual file system implementations
#include "hola/core/vfs.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <system_error>
#include <utility>

namespace hola {

namespace fs = std::filesystem;

namespace {

std::string normalize_virtual_path(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');

    const auto scheme_pos = path.find("://");
    std::string scheme_prefix;
    std::string body = path;
    if (scheme_pos != std::string::npos) {
        scheme_prefix = path.substr(0, scheme_pos + 3);
        body = path.substr(scheme_pos + 3);
    }

    try {
        fs::path normalized = fs::path(body).lexically_normal();
        body = normalized.generic_string();
    } catch (...) {
        // Keep the slash-normalized body if lexical normalization fails.
    }

    if (body == ".") {
        body.clear();
    }

    while (body.size() > 1 && body.back() == '/') {
        body.pop_back();
    }

    if (!scheme_prefix.empty()) {
        return scheme_prefix + body;
    }
    return body;
}

bool is_valid_scheme_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '+' || c == '-' || c == '_' ||
           c == '.';
}

std::string normalize_scheme_lossy(std::string_view scheme) {
    std::string normalized;
    normalized.reserve(scheme.size());
    for (char c : scheme) {
        normalized.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return normalized;
}

Result<std::string> normalize_scheme_strict(std::string_view scheme) {
    if (scheme.empty()) {
        return Status::invalid_argument("vfs scheme must not be empty", "vfs");
    }

    std::string normalized;
    normalized.reserve(scheme.size());
    for (char c : scheme) {
        if (!is_valid_scheme_char(c)) {
            return Status::invalid_argument("vfs scheme contains invalid characters", "vfs");
        }
        normalized.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return normalized;
}

} // namespace

VfsPath::VfsPath(std::string path) {
    path_ = normalize_virtual_path(std::move(path));
}

VfsPath VfsPath::from_native(std::string_view native_path) {
    return VfsPath(std::string(native_path));
}

std::string VfsPath::to_native() const {
    std::string result(path_without_scheme());
#ifdef _WIN32
    std::replace(result.begin(), result.end(), '/', '\\');
#endif
    return result;
}

std::string_view VfsPath::scheme() const {
    const auto pos = path_.find("://");
    if (pos == std::string::npos) {
        return {};
    }
    return std::string_view(path_.data(), pos);
}

std::string_view VfsPath::path_without_scheme() const {
    const auto pos = path_.find("://");
    if (pos == std::string::npos) {
        return path_;
    }
    return std::string_view(path_.data() + pos + 3, path_.size() - pos - 3);
}

VfsPath VfsPath::join(const VfsPath& child) const {
    if (child.empty()) {
        return *this;
    }
    if (empty()) {
        return child;
    }
    if (!child.scheme().empty() || child.is_absolute()) {
        return child;
    }

    std::string result = path_;
    if (result.back() != '/') {
        result.push_back('/');
    }
    result.append(child.path_);
    return VfsPath(std::move(result));
}

VfsPath VfsPath::parent() const {
    const auto path = path_without_scheme();
    if (path.empty()) {
        return {};
    }

    const auto pos = path.rfind('/');
    if (pos == std::string_view::npos) {
        const auto current_scheme = scheme();
        return current_scheme.empty() ? VfsPath{} : VfsPath(std::string(current_scheme) + "://");
    }

    const auto current_scheme = scheme();
    if (!current_scheme.empty()) {
        if (pos == 0) {
            return VfsPath(std::string(current_scheme) + ":///");
        }
        return VfsPath(
            std::string(current_scheme) + "://" + std::string(path.substr(0, pos)));
    }

    if (pos == 0) {
        return VfsPath("/");
    }
    return VfsPath(std::string(path.substr(0, pos)));
}

std::string_view VfsPath::filename() const {
    const auto path = path_without_scheme();
    if (path.empty()) {
        return {};
    }

    const auto pos = path.rfind('/');
    return pos == std::string_view::npos ? path : path.substr(pos + 1);
}

std::string_view VfsPath::stem() const {
    const auto name = filename();
    if (name.empty()) {
        return {};
    }

    const auto dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0) {
        return name;
    }
    return name.substr(0, dot);
}

std::string_view VfsPath::extension() const {
    const auto name = filename();
    if (name.empty()) {
        return {};
    }

    const auto dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0) {
        return {};
    }
    return name.substr(dot);
}

bool VfsPath::is_absolute() const {
    const auto path = path_without_scheme();
    if (path.empty()) {
        return false;
    }
    if (!scheme().empty()) {
        return true;
    }
#ifdef _WIN32
    if (path.size() >= 2 && std::isalpha(static_cast<unsigned char>(path[0])) &&
        path[1] == ':') {
        return true;
    }
    if (path.size() >= 2 && path[0] == '/' && path[1] == '/') {
        return true;
    }
#endif
    return path[0] == '/';
}

namespace {

fs::path to_fs_path(const VfsPath& path) {
    return fs::path(path.to_native());
}

} // namespace

bool NativeFileSystem::exists(const VfsPath& path) {
    try {
        return fs::exists(to_fs_path(path));
    } catch (...) {
        return false;
    }
}

bool NativeFileSystem::is_file(const VfsPath& path) {
    try {
        return fs::is_regular_file(to_fs_path(path));
    } catch (...) {
        return false;
    }
}

bool NativeFileSystem::is_directory(const VfsPath& path) {
    try {
        return fs::is_directory(to_fs_path(path));
    } catch (...) {
        return false;
    }
}

Result<std::vector<u8>> NativeFileSystem::read_all(const VfsPath& path) {
    const auto native = path.to_native();
    std::ifstream stream(native, std::ios::in | std::ios::binary | std::ios::ate);
    if (!stream.is_open()) {
        return Status::not_found("Cannot open file: " + native, "vfs");
    }

    const auto size = stream.tellg();
    if (size < 0) {
        return Status::io_error("Cannot determine file size: " + native, "vfs");
    }

    stream.seekg(0, std::ios::beg);
    std::vector<u8> data(static_cast<size_t>(size));
    if (size > 0) {
        stream.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size));
        if (stream.bad()) {
            return Status::io_error("Error reading file: " + native, "vfs");
        }
    }
    return data;
}

Status NativeFileSystem::write_all(const VfsPath& path, std::span<const u8> data) {
    const auto native = path.to_native();
    std::ofstream stream(native, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!stream.is_open()) {
        return Status::io_error("Cannot open file for writing: " + native, "vfs");
    }

    if (!data.empty()) {
        stream.write(
            reinterpret_cast<const char*>(data.data()),
            static_cast<std::streamsize>(data.size()));
        if (stream.bad()) {
            return Status::io_error("Error writing file: " + native, "vfs");
        }
    }
    return {};
}

Result<std::vector<VfsPath>> NativeFileSystem::list_directory(const VfsPath& path) {
    const auto fs_path = to_fs_path(path);
    std::error_code error;
    if (!fs::is_directory(fs_path, error)) {
        return Status::not_found("Not a directory: " + path.str(), "vfs");
    }

    std::vector<VfsPath> result;
    for (auto it = fs::directory_iterator(fs_path, error);
         !error && it != fs::directory_iterator();
         it.increment(error)) {
        result.push_back(VfsPath::from_native(it->path().generic_string()));
    }

    if (error) {
        return Status::io_error("Error listing directory: " + path.str(), "vfs");
    }
    return result;
}

Status NativeFileSystem::create_directories(const VfsPath& path) {
    std::error_code error;
    fs::create_directories(to_fs_path(path), error);
    if (error) {
        return Status::io_error(
            "Failed to create directories: " + path.str() + " (" + error.message() + ")",
            "vfs");
    }
    return {};
}

Status NativeFileSystem::remove(const VfsPath& path) {
    std::error_code error;
    fs::remove_all(to_fs_path(path), error);
    if (error) {
        return Status::io_error(
            "Failed to remove: " + path.str() + " (" + error.message() + ")",
            "vfs");
    }
    return {};
}

Result<i64> NativeFileSystem::file_size(const VfsPath& path) {
    std::error_code error;
    const auto size = fs::file_size(to_fs_path(path), error);
    if (error) {
        return Status::not_found("Cannot get file size: " + path.str(), "vfs");
    }
    return static_cast<i64>(size);
}

Result<i64> NativeFileSystem::last_modified(const VfsPath& path) {
    std::error_code error;
    const auto time = fs::last_write_time(to_fs_path(path), error);
    if (error) {
        return Status::not_found("Cannot get last modified: " + path.str(), "vfs");
    }

    // Translate the filesystem clock into system_clock using the current offset
    // between the two clocks. This works across libstdc++, MSVC STL and MinGW.
    const auto system_time = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        time - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    const auto seconds = static_cast<i64>(
        std::chrono::duration_cast<std::chrono::seconds>(system_time.time_since_epoch()).count());
    if (seconds > 0) {
        return seconds;
    }

    return static_cast<i64>(std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
}

std::string MemoryFileSystem::normalize_key(std::string_view path) {
    std::string key(path);
    while (key.size() > 1 && key.back() == '/') {
        key.pop_back();
    }
    if (key.empty()) {
        key = "/";
    }
    return key;
}

void MemoryFileSystem::ensure_parent_dirs(const std::string& key) {
    std::string current = key;
    while (true) {
        const auto pos = current.rfind('/');
        if (pos == std::string::npos || pos == 0) {
            if (entries_.find("/") == entries_.end()) {
                entries_["/"] = Entry{true, {}, 0};
            }
            break;
        }

        current = current.substr(0, pos);
        const auto normalized = normalize_key(current);
        if (entries_.find(normalized) == entries_.end()) {
            entries_[normalized] = Entry{true, {}, 0};
        }
        if (normalized == "/") {
            break;
        }
    }
}

bool MemoryFileSystem::exists(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    return entries_.find(key) != entries_.end();
}

bool MemoryFileSystem::is_file(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    const auto it = entries_.find(key);
    return it != entries_.end() && !it->second.is_dir;
}

bool MemoryFileSystem::is_directory(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    const auto it = entries_.find(key);
    return it != entries_.end() && it->second.is_dir;
}

Result<std::vector<u8>> MemoryFileSystem::read_all(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return Status::not_found("File not found: " + path.str(), "memfs");
    }
    if (it->second.is_dir) {
        return Status::invalid_argument("Cannot read directory: " + path.str(), "memfs");
    }
    return it->second.data;
}

Status MemoryFileSystem::write_all(const VfsPath& path, std::span<const u8> data) {
    const auto key = normalize_key(path.path_without_scheme());
    std::unique_lock lock(mutex_);
    ensure_parent_dirs(key);

    auto& entry = entries_[key];
    if (entry.is_dir) {
        return Status::invalid_argument("Cannot write to directory: " + path.str(), "memfs");
    }

    entry.is_dir = false;
    entry.data.assign(data.begin(), data.end());
    entry.mtime = static_cast<i64>(std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
    return {};
}

Result<std::vector<VfsPath>> MemoryFileSystem::list_directory(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return Status::not_found("Directory not found: " + path.str(), "memfs");
    }
    if (!it->second.is_dir) {
        return Status::invalid_argument("Not a directory: " + path.str(), "memfs");
    }

    std::string prefix = key;
    if (prefix.back() != '/') {
        prefix.push_back('/');
    }

    std::vector<VfsPath> result;
    for (const auto& [entry_key, entry] : entries_) {
        (void)entry;
        if (entry_key.size() <= prefix.size()) {
            continue;
        }
        if (entry_key.compare(0, prefix.size(), prefix) != 0) {
            continue;
        }

        const auto remainder = std::string_view(entry_key).substr(prefix.size());
        if (remainder.find('/') != std::string_view::npos) {
            continue;
        }
        result.push_back(VfsPath(entry_key));
    }
    return result;
}

Status MemoryFileSystem::create_directories(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::unique_lock lock(mutex_);

    const auto it = entries_.find(key);
    if (it != entries_.end() && !it->second.is_dir) {
        return Status::failed_precondition("Path exists as file: " + path.str(), "memfs");
    }

    ensure_parent_dirs(key);
    entries_[key] = Entry{true, {}, 0};
    return {};
}

Status MemoryFileSystem::remove(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::unique_lock lock(mutex_);

    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return Status::not_found("Path not found: " + path.str(), "memfs");
    }

    if (it->second.is_dir) {
        std::string prefix = key;
        if (prefix.back() != '/') {
            prefix.push_back('/');
        }

        std::vector<std::string> to_remove;
        for (const auto& [entry_key, entry] : entries_) {
            (void)entry;
            if (entry_key.compare(0, prefix.size(), prefix) == 0) {
                to_remove.push_back(entry_key);
            }
        }
        for (const auto& entry_key : to_remove) {
            entries_.erase(entry_key);
        }
    }

    entries_.erase(key);
    return {};
}

Result<i64> MemoryFileSystem::file_size(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return Status::not_found("File not found: " + path.str(), "memfs");
    }
    if (it->second.is_dir) {
        return Status::invalid_argument("Cannot get size of directory: " + path.str(), "memfs");
    }
    return static_cast<i64>(it->second.data.size());
}

Result<i64> MemoryFileSystem::last_modified(const VfsPath& path) {
    const auto key = normalize_key(path.path_without_scheme());
    std::shared_lock lock(mutex_);
    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return Status::not_found("File not found: " + path.str(), "memfs");
    }
    return it->second.mtime;
}

VfsRegistry& VfsRegistry::instance() {
    static VfsRegistry registry;
    return registry;
}

VfsRegistry::VfsRegistry() {
    mounts_["file"] = std::make_shared<NativeFileSystem>();
}

Status VfsRegistry::mount(std::string scheme, std::shared_ptr<IFileSystem> filesystem) {
    if (!filesystem) {
        return Status::invalid_argument("filesystem mount target must not be null", "vfs");
    }

    auto normalized = normalize_scheme_strict(scheme);
    if (!normalized.ok()) {
        return normalized.error();
    }
    if (normalized.value() == "file") {
        return Status::failed_precondition("default 'file' mount cannot be replaced", "vfs");
    }

    std::unique_lock lock(mutex_);
    if (mounts_.find(normalized.value()) != mounts_.end()) {
        return Status::already_exists("vfs scheme already mounted: " + normalized.value(), "vfs");
    }
    mounts_.emplace(std::move(normalized.value()), std::move(filesystem));
    return {};
}

Status VfsRegistry::unmount(std::string_view scheme) {
    auto normalized = normalize_scheme_strict(scheme);
    if (!normalized.ok()) {
        return normalized.error();
    }
    if (normalized.value() == "file") {
        return Status::failed_precondition("default 'file' mount cannot be removed", "vfs");
    }

    std::unique_lock lock(mutex_);
    const auto it = mounts_.find(normalized.value());
    if (it == mounts_.end()) {
        return Status::not_found("vfs scheme not mounted: " + normalized.value(), "vfs");
    }
    mounts_.erase(it);
    return {};
}

bool VfsRegistry::is_mounted(std::string_view scheme) const {
    if (scheme.empty()) {
        return false;
    }
    const auto normalized = normalize_scheme_lossy(scheme);
    std::shared_lock lock(mutex_);
    return mounts_.find(normalized) != mounts_.end();
}

size_t VfsRegistry::mount_count() const {
    std::shared_lock lock(mutex_);
    return mounts_.size();
}

std::pair<IFileSystem*, VfsPath> VfsRegistry::resolve(const VfsPath& path) const {
    const auto current_scheme = path.scheme();
    std::shared_lock lock(mutex_);

    if (!current_scheme.empty()) {
        const auto it = mounts_.find(normalize_scheme_lossy(current_scheme));
        if (it != mounts_.end()) {
            return {it->second.get(), VfsPath(std::string(path.path_without_scheme()))};
        }
        return {nullptr, path};
    }

    const auto it = mounts_.find("file");
    return it != mounts_.end() ? std::pair{it->second.get(), path} : std::pair{nullptr, path};
}

} // namespace hola
