#include "hola/video/frame_cache.h"
#include <algorithm>

namespace hola::video {

FrameCache::FrameCache(i32 max_frames, i64 max_memory_bytes)
    : max_frames_(max_frames), max_memory_(max_memory_bytes) {}

void FrameCache::put(const Rational& time, std::shared_ptr<Frame> frame) {
    if (!frame) return;

    std::lock_guard<std::mutex> lock(mutex_);

    // Check if already cached at this time, replace if so
    for (auto& entry : entries_) {
        if (entry.time == time) {
            entry.frame = std::move(frame);
            entry.memory_bytes = estimate_frame_memory(*entry.frame);
            entry.access_count = 0;
            entry.last_access = ++access_counter_;
            evict_if_needed();
            return;
        }
    }

    CacheEntry entry;
    entry.time = time;
    entry.frame = std::move(frame);
    entry.memory_bytes = estimate_frame_memory(*entry.frame);
    entry.last_access = ++access_counter_;
    entries_.push_back(std::move(entry));

    evict_if_needed();
}

std::shared_ptr<Frame> FrameCache::get(const Rational& time) const {
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto& entry : const_cast<std::vector<CacheEntry>&>(entries_)) {
        if (entry.time == time) {
            ++hits_;
            ++entry.access_count;
            entry.last_access = ++const_cast<FrameCache*>(this)->access_counter_;
            return entry.frame;
        }
    }

    ++misses_;
    return nullptr;
}

bool FrameCache::has(const Rational& time) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& entry : entries_) {
        if (entry.time == time) return true;
    }
    return false;
}

void FrameCache::invalidate(const Rational& time) {
    Rational evicted_time;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->time == time) {
                evicted_time = it->time;
                entries_.erase(it);
                found = true;
                break;
            }
        }
    }
    if (found) {
        on_frame_evicted.emit(evicted_time);
    }
}

void FrameCache::invalidate_range(const Rational& start, const Rational& end) {
    std::vector<Rational> evicted;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.begin();
        while (it != entries_.end()) {
            if (it->time >= start && it->time <= end) {
                evicted.push_back(it->time);
                it = entries_.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (const auto& t : evicted) {
        on_frame_evicted.emit(t);
    }
}

void FrameCache::clear() {
    std::vector<Rational> evicted;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : entries_) {
            evicted.push_back(entry.time);
        }
        entries_.clear();
    }
    for (const auto& t : evicted) {
        on_frame_evicted.emit(t);
    }
}

void FrameCache::prefetch_hint(const Rational& /*start*/, const Rational& /*end*/) {
    // Hint only; actual prefetching would be driven by an external scheduler.
    // This is a no-op placeholder that callers can use to signal intent.
}

i32 FrameCache::cached_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(entries_.size());
}

i64 FrameCache::memory_used() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i64 total = 0;
    for (const auto& entry : entries_) {
        total += entry.memory_bytes;
    }
    return total;
}

f32 FrameCache::hit_rate() const {
    i64 total = hits_ + misses_;
    if (total == 0) return 0.0f;
    return static_cast<f32>(hits_) / static_cast<f32>(total);
}

void FrameCache::evict_if_needed() {
    // Evict LRU entries until we are within limits
    while (static_cast<i32>(entries_.size()) > max_frames_ || memory_used_unlocked() > max_memory_) {
        if (entries_.empty()) break;

        // Find LRU entry (smallest last_access)
        auto lru = entries_.begin();
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->last_access < lru->last_access) {
                lru = it;
            }
        }

        Rational evicted_time = lru->time;
        entries_.erase(lru);

        // Emit outside lock would be ideal, but we're called under lock.
        // Store for deferred emit if needed. For simplicity, emit here
        // knowing the signal implementation copies slots before calling.
        on_frame_evicted.emit(evicted_time);
    }
}

i64 FrameCache::estimate_frame_memory(const Frame& frame) const {
    auto img = frame.image();
    if (!img) return 0;
    return static_cast<i64>(img->stride()) * img->height();
}

// Private helper: memory_used without locking (called under lock)
i64 FrameCache::memory_used_unlocked() const {
    i64 total = 0;
    for (const auto& entry : entries_) {
        total += entry.memory_bytes;
    }
    return total;
}

} // namespace hola::video
