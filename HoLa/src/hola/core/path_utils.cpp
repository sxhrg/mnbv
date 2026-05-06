// hola/core/path_utils.cpp - filesystem path utilities
#include "hola/core/path_utils.h"

#include <filesystem>
#include <algorithm>

namespace hola::path {

namespace fs = std::filesystem;

std::string normalize(std::string_view p) {
    std::string result(p);
    // Replace all backslashes with forward slashes
    std::replace(result.begin(), result.end(), '\\', '/');
    // Collapse consecutive slashes (preserve leading // for UNC-like paths)
    std::string collapsed;
    collapsed.reserve(result.size());
    bool prev_slash = false;
    for (size_t i = 0; i < result.size(); ++i) {
        if (result[i] == '/') {
            if (!prev_slash || i <= 1) {
                collapsed.push_back('/');
            }
            prev_slash = true;
        } else {
            collapsed.push_back(result[i]);
            prev_slash = false;
        }
    }
    // Use std::filesystem to resolve "." and ".."
    try {
        fs::path fp(collapsed);
        fp = fp.lexically_normal();
        std::string norm = fp.generic_string();
        // Remove trailing slash unless it's the root
        if (norm.size() > 1 && norm.back() == '/') {
            norm.pop_back();
        }
        return norm;
    } catch (...) {
        return collapsed;
    }
}

std::string to_native(std::string_view p) {
#ifdef _WIN32
    std::string result(p);
    std::replace(result.begin(), result.end(), '/', '\\');
    return result;
#else
    return std::string(p);
#endif
}

std::string join(std::string_view base, std::string_view child) {
    if (child.empty()) return std::string(base);
    if (base.empty()) return std::string(child);

    // If child is absolute, return child
    if (is_absolute(child)) return std::string(child);

    std::string result(base);
    if (result.back() != '/' && result.back() != '\\') {
        result.push_back('/');
    }
    result.append(child);
    return result;
}

static size_t find_last_sep(std::string_view p) {
    size_t pos = p.size();
    while (pos > 0) {
        --pos;
        if (p[pos] == '/' || p[pos] == '\\') return pos;
    }
    return std::string_view::npos;
}

std::string_view filename(std::string_view p) {
    size_t pos = find_last_sep(p);
    if (pos == std::string_view::npos) return p;
    return p.substr(pos + 1);
}

std::string_view stem(std::string_view p) {
    auto fname = filename(p);
    size_t dot = fname.rfind('.');
    if (dot == std::string_view::npos || dot == 0) return fname;
    return fname.substr(0, dot);
}

std::string_view extension(std::string_view p) {
    auto fname = filename(p);
    size_t dot = fname.rfind('.');
    if (dot == std::string_view::npos || dot == 0) return {};
    return fname.substr(dot);
}

std::string_view parent(std::string_view p) {
    size_t pos = find_last_sep(p);
    if (pos == std::string_view::npos) return {};
    if (pos == 0) return p.substr(0, 1);
    return p.substr(0, pos);
}

bool is_absolute(std::string_view p) {
    if (p.empty()) return false;
#ifdef _WIN32
    // Drive letter: C:/ or C:\
    if (p.size() >= 2 && std::isalpha(static_cast<unsigned char>(p[0])) && p[1] == ':') return true;
    // UNC path: \\ or //
    if (p.size() >= 2 && (p[0] == '\\' || p[0] == '/') && (p[1] == '\\' || p[1] == '/')) return true;
    // Single leading slash also treated as absolute on Windows
    if (p[0] == '/' || p[0] == '\\') return true;
#else
    if (p[0] == '/') return true;
#endif
    return false;
}

bool exists(std::string_view p) {
    try {
        return fs::exists(fs::path(std::string(p)));
    } catch (...) {
        return false;
    }
}

bool is_directory(std::string_view p) {
    try {
        return fs::is_directory(fs::path(std::string(p)));
    } catch (...) {
        return false;
    }
}

bool is_file(std::string_view p) {
    try {
        return fs::is_regular_file(fs::path(std::string(p)));
    } catch (...) {
        return false;
    }
}

i64 file_size(std::string_view p) {
    try {
        auto sz = fs::file_size(fs::path(std::string(p)));
        return static_cast<i64>(sz);
    } catch (...) {
        return -1;
    }
}

Result<void> create_directories(std::string_view p) {
    try {
        fs::create_directories(fs::path(std::string(p)));
        return {};
    } catch (const fs::filesystem_error& e) {
        return Status::io_error(e.what(), "path");
    } catch (const std::exception& e) {
        return Status::internal(e.what(), "path");
    }
}

} // namespace hola::path
