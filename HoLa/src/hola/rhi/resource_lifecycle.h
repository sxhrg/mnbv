#pragma once
#include "hola/core/types.h"
#include "hola/core/signal.h"
#include "hola/img/image.h"
#include <memory>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <string>

namespace hola::rhi {

// Tracks resource usage across frames for automatic cleanup
class ResourceLifecycle {
public:
    explicit ResourceLifecycle(i32 max_idle_frames = 30);

    // Register a resource as "in use" this frame
    void touch(std::string_view key);

    // Register a new resource
    void register_resource(std::string key, std::shared_ptr<img::Image> resource);

    // Get a resource (also touches it)
    std::shared_ptr<img::Image> get(std::string_view key);

    // Advance to next frame - evict resources idle for too long
    i32 advance_frame();

    // Get current frame number
    i64 current_frame() const;

    // Stats
    i32 active_count() const;
    i32 idle_count() const;
    i64 total_memory() const;

    // Force evict all idle resources
    i32 evict_idle();

    // Clear everything
    void clear();

    // Signals
    Signal<std::string> on_resource_evicted;

private:
    struct Entry {
        std::shared_ptr<img::Image> resource;
        std::string key;
        i64 last_used_frame = 0;
    };

    std::unordered_map<std::string, Entry> resources_;
    i32 max_idle_frames_;
    i64 frame_counter_ = 0;
    mutable std::mutex mutex_;
};

// Frame-scoped resource tracker (RAII)
class FrameScope {
public:
    explicit FrameScope(ResourceLifecycle& lifecycle);
    ~FrameScope();

    FrameScope(const FrameScope&) = delete;
    FrameScope& operator=(const FrameScope&) = delete;

private:
    ResourceLifecycle& lifecycle_;
};

} // namespace hola::rhi
