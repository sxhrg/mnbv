#pragma once
#include "hola/render/render_engine.h"
#include "hola/core/thread_pool.h"
#include "hola/core/signal.h"
#include <optional>
#include <memory>
#include <atomic>
#include <mutex>
#include <queue>

namespace hola {

// Manages real-time preview rendering with frame dropping
class PreviewRenderer {
public:
    explicit PreviewRenderer(RenderEngine& engine, i32 thread_count = 2);
    ~PreviewRenderer();

    // Request a preview frame (may be dropped if behind)
    void request_frame(const RenderRequest& request);
    void request_scene3d_frame(const scene3d::SceneRenderRequest& request);

    // Get the latest rendered frame (may be null if nothing ready)
    std::shared_ptr<img::Image> latest_frame() const;
    Rational latest_time() const;
    // Deferred Scene3D results refresh backend batch/task metadata on access when possible.
    std::optional<scene3d::SceneRenderResult> latest_scene3d_result() const;
    std::optional<scene3d::SceneRenderDeferredStatusView> cached_scene3d_deferred_status() const;
    std::optional<scene3d::SceneRenderDeferredStatusView> latest_scene3d_deferred_status() const;
    std::optional<scene3d::SceneRenderResult> refresh_latest_scene3d_result();
    std::optional<scene3d::SceneRenderDeferredStatusView> refresh_latest_scene3d_deferred_status();

    // Control
    void set_enabled(bool enabled);
    bool is_enabled() const { return enabled_; }

    // Quality settings
    void set_preview_quality(RenderRequest::Quality q) { quality_ = q; }
    void set_preview_resolution_scale(f32 scale) { resolution_scale_ = scale; }

    // Stats
    i32 pending_requests() const;
    i32 dropped_frames() const { return dropped_frames_; }
    f64 preview_fps() const;

    // Signals
    Signal<std::shared_ptr<img::Image>> on_frame_ready;
    Signal<scene3d::SceneRenderResult> on_scene3d_frame_ready;
    Signal<std::optional<scene3d::SceneRenderDeferredStatusView>> on_scene3d_deferred_status_changed;

private:
    RenderEngine& engine_;
    std::unique_ptr<ThreadPool> pool_;

    mutable std::mutex mutex_;
    std::shared_ptr<img::Image> latest_frame_;
    Rational latest_time_;
    std::optional<scene3d::SceneRenderResult> latest_scene3d_result_;
    std::optional<scene3d::SceneRenderDeferredStatusView> latest_scene3d_deferred_status_;
    u64 scene3d_result_generation_ = 0;

    std::atomic<bool> enabled_{true};
    RenderRequest::Quality quality_ = RenderRequest::Quality::Draft;
    f32 resolution_scale_ = 0.5f;   // render at half res for speed

    std::atomic<i32> pending_{0};
    std::atomic<i32> dropped_frames_{0};

    // FPS tracking
    static constexpr i32 kMaxFrameTimes = 60;
    std::vector<f64> frame_times_;
    i32 frame_time_index_ = 0;

    static constexpr i32 kMaxPending = 3;
    ConnectionId engine_scene3d_connection_ = 0;

    bool apply_scene3d_deferred_status_locked(
        std::optional<scene3d::SceneRenderDeferredStatusView> next_status,
        std::optional<scene3d::SceneRenderDeferredStatusView>& emitted_status);
    void merge_engine_scene3d_update(
        const scene3d::SceneRenderResult& result,
        bool allow_status_only);
    void handle_engine_scene3d_update(const scene3d::SceneRenderResult& result);
    void handle_engine_scene3d_deferred_status_update(
        const std::optional<scene3d::SceneRenderDeferredStatusView>& status);
    ConnectionId engine_scene3d_status_connection_ = 0;
};

} // namespace hola
