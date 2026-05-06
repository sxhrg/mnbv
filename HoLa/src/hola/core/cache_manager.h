// hola/core/cache_manager.h - unified cache management
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola {

class CacheManager {
public:
    struct CacheEntry {
        std::string key;
        std::string file_path;
        i64 size_bytes = 0;
        i64 last_access = 0;
        i64 created = 0;
        std::string category;
    };

    explicit CacheManager(std::string_view cache_dir, i64 max_size_bytes = 10LL * 1024 * 1024 * 1024);

    Result<void> put(std::string_view key, const u8* data, size_t size, std::string_view category = "general");
    Result<std::vector<u8>> get(std::string_view key);
    bool contains(std::string_view key) const;
    void remove(std::string_view key);

    Result<void> evict_to_budget();

    i64 current_size() const;
    i64 max_size() const;
    void set_max_size(i64 bytes);

    i32 entry_count() const;
    i64 hits() const { return hits_; }
    i64 misses() const { return misses_; }

    Result<void> clear();

    Result<void> save_index() const;
    Result<void> load_index();

private:
    std::string cache_dir_;
    i64 max_size_bytes_;
    std::unordered_map<std::string, CacheEntry> entries_;
    mutable std::mutex mutex_;
    i64 hits_ = 0;
    i64 misses_ = 0;

    std::string key_to_filename(std::string_view key) const;
};

} // namespace hola
