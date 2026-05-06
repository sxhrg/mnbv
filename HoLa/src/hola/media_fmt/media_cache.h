#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media_fmt/metadata.h"

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace hola::media_fmt {

class MediaInfoCache {
public:
    MediaInfoCache() = default;

    Result<MediaMetadata> cache_probe(const std::string& path);
    const MediaMetadata* get_cached(const std::string& path);

    void invalidate(const std::string& path);
    void invalidate_all();

    Result<void> save_cache(const std::string& path) const;
    Result<i32> load_cache(const std::string& path);

    void set_expire_days(i32 days);
    i32 expire_old_entries();

    void clear_stats();

    i32 hit_count() const;
    i32 miss_count() const;
    i32 entry_count() const;

private:
    struct Entry {
        std::shared_ptr<MediaMetadata> metadata;
        i64 cached_at_utc_seconds = 0;
    };

    static std::string make_key(std::string_view path);
    bool is_expired_unlocked(const Entry& entry, i64 now_utc_seconds) const;

    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> entries_;
    i32 expire_days_ = 30;
    i32 hit_count_ = 0;
    i32 miss_count_ = 0;
};

} // namespace hola::media_fmt
