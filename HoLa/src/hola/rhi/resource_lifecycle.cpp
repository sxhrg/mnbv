#include "hola/rhi/resource_lifecycle.h"
#include <algorithm>

namespace hola::rhi {

ResourceLifecycle::ResourceLifecycle(i32 max_idle_frames)
    : max_idle_frames_(max_idle_frames) {}

void ResourceLifecycle::touch(std::string_view key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = resources_.find(std::string(key));
    if (it != resources_.end()) {
        it->second.last_used_frame = frame_counter_;
    }
}

void ResourceLifecycle::register_resource(std::string key, std::shared_ptr<img::Image> resource) {
    std::lock_guard<std::mutex> lock(mutex_);
    Entry entry;
    entry.resource = std::move(resource);
    entry.key = key;
    entry.last_used_frame = frame_counter_;
    resources_[std::move(key)] = std::move(entry);
}

std::shared_ptr<img::Image> ResourceLifecycle::get(std::string_view key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = resources_.find(std::string(key));
    if (it == resources_.end()) return nullptr;
    it->second.last_used_frame = frame_counter_;
    return it->second.resource;
}

i32 ResourceLifecycle::advance_frame() {
    std::vector<std::string> to_evict;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++frame_counter_;

        for (const auto& [k, entry] : resources_) {
            if ((frame_counter_ - entry.last_used_frame) > max_idle_frames_) {
                to_evict.push_back(k);
            }
        }

        for (const auto& k : to_evict) {
            resources_.erase(k);
        }
    }

    // Emit signals outside the lock to avoid deadlock
    for (const auto& k : to_evict) {
        on_resource_evicted.emit(k);
    }

    return static_cast<i32>(to_evict.size());
}

i32 ResourceLifecycle::active_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i32 count = 0;
    for (const auto& [k, entry] : resources_) {
        if ((frame_counter_ - entry.last_used_frame) <= max_idle_frames_) {
            ++count;
        }
    }
    return count;
}

i32 ResourceLifecycle::idle_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i32 count = 0;
    for (const auto& [k, entry] : resources_) {
        if ((frame_counter_ - entry.last_used_frame) > max_idle_frames_) {
            ++count;
        }
    }
    return count;
}

i64 ResourceLifecycle::total_memory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i64 total = 0;
    for (const auto& [k, entry] : resources_) {
        if (entry.resource) {
            total += static_cast<i64>(entry.resource->stride()) * entry.resource->height();
        }
    }
    return total;
}

i32 ResourceLifecycle::evict_idle() {
    std::vector<std::string> to_evict;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        for (const auto& [k, entry] : resources_) {
            if ((frame_counter_ - entry.last_used_frame) > max_idle_frames_) {
                to_evict.push_back(k);
            }
        }

        for (const auto& k : to_evict) {
            resources_.erase(k);
        }
    }

    // Emit signals outside the lock
    for (const auto& k : to_evict) {
        on_resource_evicted.emit(k);
    }

    return static_cast<i32>(to_evict.size());
}

void ResourceLifecycle::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    resources_.clear();
    frame_counter_ = 0;
}

i64 ResourceLifecycle::current_frame() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return frame_counter_;
}

// ---- FrameScope ----

FrameScope::FrameScope(ResourceLifecycle& lifecycle)
    : lifecycle_(lifecycle) {}

FrameScope::~FrameScope() {
    lifecycle_.advance_frame();
}

} // namespace hola::rhi
