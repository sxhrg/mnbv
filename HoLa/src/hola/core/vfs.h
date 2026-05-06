// hola/core/vfs.h - virtual file system abstractions
#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <memory>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola {

class VfsPath {
public:
    VfsPath() = default;
    explicit VfsPath(std::string path);
    VfsPath(const char* path) : VfsPath(std::string(path)) {}

    static VfsPath from_native(std::string_view native_path);

    std::string to_native() const;
    std::string_view scheme() const;
    std::string_view path_without_scheme() const;

    const std::string& str() const { return path_; }
    bool empty() const { return path_.empty(); }

    VfsPath join(const VfsPath& child) const;
    VfsPath parent() const;
    std::string_view filename() const;
    std::string_view stem() const;
    std::string_view extension() const;

    bool is_absolute() const;
    bool is_relative() const { return !is_absolute(); }

    VfsPath operator/(const VfsPath& rhs) const { return join(rhs); }
    VfsPath operator/(const char* rhs) const { return join(VfsPath(rhs ? rhs : "")); }
    VfsPath operator/(std::string_view rhs) const { return join(VfsPath(std::string(rhs))); }

    bool operator==(const VfsPath& other) const { return path_ == other.path_; }
    bool operator!=(const VfsPath& other) const { return path_ != other.path_; }
    bool operator<(const VfsPath& other) const { return path_ < other.path_; }

private:
    std::string path_;
};

class IFileSystem {
public:
    virtual ~IFileSystem() = default;

    virtual bool exists(const VfsPath& path) = 0;
    virtual bool is_file(const VfsPath& path) = 0;
    virtual bool is_directory(const VfsPath& path) = 0;

    virtual Result<std::vector<u8>> read_all(const VfsPath& path) = 0;
    virtual Status write_all(const VfsPath& path, std::span<const u8> data) = 0;

    virtual Result<std::vector<VfsPath>> list_directory(const VfsPath& path) = 0;
    virtual Status create_directories(const VfsPath& path) = 0;
    virtual Status remove(const VfsPath& path) = 0;

    virtual Result<i64> file_size(const VfsPath& path) = 0;
    virtual Result<i64> last_modified(const VfsPath& path) = 0;
};

class NativeFileSystem : public IFileSystem {
public:
    bool exists(const VfsPath& path) override;
    bool is_file(const VfsPath& path) override;
    bool is_directory(const VfsPath& path) override;

    Result<std::vector<u8>> read_all(const VfsPath& path) override;
    Status write_all(const VfsPath& path, std::span<const u8> data) override;

    Result<std::vector<VfsPath>> list_directory(const VfsPath& path) override;
    Status create_directories(const VfsPath& path) override;
    Status remove(const VfsPath& path) override;

    Result<i64> file_size(const VfsPath& path) override;
    Result<i64> last_modified(const VfsPath& path) override;
};

class MemoryFileSystem : public IFileSystem {
public:
    bool exists(const VfsPath& path) override;
    bool is_file(const VfsPath& path) override;
    bool is_directory(const VfsPath& path) override;

    Result<std::vector<u8>> read_all(const VfsPath& path) override;
    Status write_all(const VfsPath& path, std::span<const u8> data) override;

    Result<std::vector<VfsPath>> list_directory(const VfsPath& path) override;
    Status create_directories(const VfsPath& path) override;
    Status remove(const VfsPath& path) override;

    Result<i64> file_size(const VfsPath& path) override;
    Result<i64> last_modified(const VfsPath& path) override;

private:
    struct Entry {
        bool is_dir = false;
        std::vector<u8> data;
        i64 mtime = 0;
    };

    static std::string normalize_key(std::string_view path);
    void ensure_parent_dirs(const std::string& key);

    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, Entry> entries_;
};

class VfsRegistry {
public:
    static VfsRegistry& instance();

    Status mount(std::string scheme, std::shared_ptr<IFileSystem> filesystem);
    Status unmount(std::string_view scheme);
    bool is_mounted(std::string_view scheme) const;
    size_t mount_count() const;
    std::pair<IFileSystem*, VfsPath> resolve(const VfsPath& path) const;

private:
    VfsRegistry();
    VfsRegistry(const VfsRegistry&) = delete;
    VfsRegistry& operator=(const VfsRegistry&) = delete;

    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<IFileSystem>> mounts_;
};

} // namespace hola
