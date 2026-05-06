// hola/media/media_cache.h - media cache, thumbnails, and waveforms
#pragma once

#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/types.h"

#include <chrono>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::media {

struct CacheKey {
    std::size_t source_path_hash = 0;
    i64 frame_number = 0;
    i32 width = 0;
    i32 height = 0;
    i32 format = 0;

    std::size_t hash() const;
    bool operator==(const CacheKey& other) const;
};

struct CacheKeyHasher {
    std::size_t operator()(const CacheKey& key) const { return key.hash(); }
};

struct CacheEntry {
    CacheKey key;
    std::shared_ptr<u8[]> data;
    std::size_t size_bytes = 0;
    std::chrono::steady_clock::time_point last_access_time;
    u32 access_count = 0;
    bool pinned = false;
};

class MemoryCache {
public:
    explicit MemoryCache(std::size_t capacity_bytes);

    bool put(const CacheKey& key, std::shared_ptr<u8[]> data, std::size_t size);
    std::shared_ptr<u8[]> get(const CacheKey& key, std::size_t* out_size = nullptr);

    void evict_lru();
    void trim_to_fit(std::size_t target_usage_bytes);
    void clear_unused(std::chrono::steady_clock::duration max_idle);
    void clear();

    std::size_t capacity_bytes() const { return capacity_bytes_; }
    std::size_t current_usage() const { return current_usage_; }
    f64 hit_rate() const;

private:
    using LruList = std::list<CacheEntry>;
    using LruIter = LruList::iterator;
    using LookupMap = std::unordered_map<CacheKey, LruIter, CacheKeyHasher>;

    bool evict_one_unlocked();

    std::size_t capacity_bytes_ = 0;
    std::size_t current_usage_ = 0;
    LruList lru_list_;
    LookupMap lookup_;
    u64 hits_ = 0;
    u64 misses_ = 0;
    mutable std::mutex mutex_;
};

class DiskCache {
public:
    DiskCache(const std::string& cache_directory, std::size_t max_size_bytes);

    bool put(const CacheKey& key, const u8* data, std::size_t size);
    std::shared_ptr<u8[]> get(const CacheKey& key, std::size_t& out_size);

    std::string file_path_for(const CacheKey& key) const;
    void cleanup_old_entries(i32 max_age_days);
    void trim_to_budget();
    void clear();
    std::size_t get_total_size() const;

private:
    std::string cache_directory_;
    std::size_t max_size_bytes_ = 0;
    mutable std::mutex mutex_;
};

struct CacheStats {
    u32 memory_hits = 0;
    u32 disk_hits = 0;
    u32 misses = 0;
    std::size_t memory_used = 0;
    std::size_t disk_used = 0;
};

class TwoLevelCache {
public:
    TwoLevelCache(std::size_t memory_bytes,
                  const std::string& disk_dir,
                  std::size_t disk_bytes);

    std::shared_ptr<u8[]> get(const CacheKey& key, std::size_t& out_size);
    void put(const CacheKey& key, std::shared_ptr<u8[]> data, std::size_t size);
    void clear();
    void clear_unused(std::chrono::steady_clock::duration memory_max_idle,
                      i32 disk_max_age_days);

    CacheStats stats() const;

private:
    MemoryCache memory_cache_;
    DiskCache disk_cache_;

    mutable std::mutex stats_mutex_;
    u32 memory_hits_ = 0;
    u32 disk_hits_ = 0;
    u32 misses_ = 0;
};

enum class ThumbnailSize : i32 {
    Small = 96,
    Medium = 192,
    Large = 384,
};

class ThumbnailGenerator {
public:
    std::shared_ptr<u8[]> generate(const std::string& source_path,
                                   f64 frame_time,
                                   ThumbnailSize size,
                                   i32& out_width,
                                   i32& out_height);

    std::shared_ptr<u8[]> generate_strip(const std::string& source_path,
                                         i32 count,
                                         ThumbnailSize size,
                                         i32& out_strip_width,
                                         i32& out_strip_height);

    static void downscale_nearest(const u8* src, i32 src_w, i32 src_h,
                                  u8* dst, i32 dst_w, i32 dst_h,
                                  i32 channels);

    static void downscale_box(const u8* src, i32 src_w, i32 src_h,
                              u8* dst, i32 dst_w, i32 dst_h,
                              i32 channels);
};

struct WaveformData {
    std::vector<f32> min_values;
    std::vector<f32> max_values;
    i32 sample_rate = 0;
    i32 block_size = 0;
    i32 channels = 0;
};

struct WaveformPeaks {
    std::vector<f32> min_peaks;
    std::vector<f32> max_peaks;
};

class WaveformCache {
public:
    WaveformData generate(const f32* audio_samples,
                          i64 sample_count,
                          i32 channels,
                          i32 block_size = 256);

    WaveformPeaks get_range(const WaveformData& data,
                            i64 start_sample,
                            i64 end_sample,
                            i32 target_width) const;
};

enum class PrefetchStrategy : i32 {
    Forward = 0,
    Bidirectional = 1,
    Adaptive = 2,
};

struct PrefetchRequest {
    CacheKey key;
    f64 time = 0.0;
    f64 priority = 0.0;

    bool operator>(const PrefetchRequest& other) const { return priority > other.priority; }
};

class Prefetcher {
public:
    explicit Prefetcher(TwoLevelCache& cache);

    void set_playhead(f64 time);
    void set_direction(bool forward);
    void set_strategy(PrefetchStrategy strategy);
    void set_prefetch_range(i32 frames_ahead, i32 frames_behind);

    std::shared_ptr<u8[]> request_frame(const CacheKey& key, std::size_t& out_size);

    void tick();
    void clear_queue();

    Signal<CacheKey> on_frame_ready;

private:
    using PriorityQueue = std::priority_queue<PrefetchRequest,
                                              std::vector<PrefetchRequest>,
                                              std::greater<PrefetchRequest>>;

    TwoLevelCache& cache_;
    f64 playhead_time_ = 0.0;
    bool forward_ = true;
    PrefetchStrategy strategy_ = PrefetchStrategy::Forward;
    i32 frames_ahead_ = 30;
    i32 frames_behind_ = 10;
    PriorityQueue queue_;
    mutable std::mutex mutex_;
};

class MediaCacheManager {
public:
    MediaCacheManager();

    void set_memory_limit(std::size_t bytes);
    void set_disk_limit(std::size_t bytes);
    void set_disk_path(const std::string& path);

    TwoLevelCache& frame_cache();
    TwoLevelCache& thumbnail_cache();
    WaveformCache& waveform_cache();

    void clear_all();
    void clear_unused();

    CacheStats get_stats() const;

private:
    void rebuild_caches();

    std::size_t memory_limit_ = 512ULL * 1024 * 1024;
    std::size_t disk_limit_ = 10ULL * 1024 * 1024 * 1024;
    std::string disk_path_ = "hola_cache";
    std::unique_ptr<TwoLevelCache> frame_cache_;
    std::unique_ptr<TwoLevelCache> thumbnail_cache_;
    WaveformCache waveform_cache_;
};

} // namespace hola::media
