#pragma once
#include "hola/video/frame.h"
#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include <memory>
#include <unordered_map>
#include <vector>
#include <mutex>

namespace hola::video {

class FrameCache {
public:
    explicit FrameCache(i32 max_frames = 60, i64 max_memory_bytes = 512 * 1024 * 1024);

    // Store a frame
    void put(const Rational& time, std::shared_ptr<Frame> frame);

    // Retrieve a frame (nullptr if not cached)
    std::shared_ptr<Frame> get(const Rational& time) const;

    // Check if a frame is cached
    bool has(const Rational& time) const;

    // Invalidate a specific frame
    void invalidate(const Rational& time);

    // Invalidate a time range
    void invalidate_range(const Rational& start, const Rational& end);

    // Invalidate all frames
    void clear();

    // Pre-cache: hint that frames in a range will be needed soon
    void prefetch_hint(const Rational& start, const Rational& end);

    // Stats
    i32 cached_count() const;
    i64 memory_used() const;
    i64 max_memory() const { return max_memory_; }
    f32 hit_rate() const;
    i64 hits() const { return hits_; }
    i64 misses() const { return misses_; }

    // Eviction
    void set_max_frames(i32 max) { max_frames_ = max; }
    void set_max_memory(i64 bytes) { max_memory_ = bytes; }

    Signal<Rational> on_frame_evicted;

private:
    struct CacheEntry {
        Rational time;
        std::shared_ptr<Frame> frame;
        i64 access_count = 0;
        i64 last_access = 0;
        i64 memory_bytes = 0;
    };

    mutable std::mutex mutex_;
    std::vector<CacheEntry> entries_;
    i32 max_frames_;
    i64 max_memory_;
    mutable i64 hits_ = 0;
    mutable i64 misses_ = 0;
    i64 access_counter_ = 0;

    void evict_if_needed();
    i64 estimate_frame_memory(const Frame& frame) const;
    i64 memory_used_unlocked() const;
};

} // namespace hola::video
