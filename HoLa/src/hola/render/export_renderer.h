#pragma once
#include "hola/render/render_engine.h"
#include "hola/img/io.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include <optional>
#include <string>

namespace hola {

struct ExportConfig {
    std::string output_dir;
    std::string filename_pattern = "frame_%06d";  // printf-style
    std::string format = "bmp";     // "bmp", "tga", "ppm"
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate = Rational(24, 1);
    Rational start_time;
    Rational end_time;
    RenderRequest::Quality quality = RenderRequest::Quality::Full;
};

struct ExportStats {
    i64 frames_rendered = 0;
    i64 total_frames = 0;
    f32 progress_percent = 0;
    f64 elapsed_seconds = 0;
    f64 estimated_remaining = 0;
    f64 avg_frame_ms = 0;
    // When deferred_scene3d_result is true, these timings/counts describe a completed queue submission.
    bool deferred_scene3d_result = false;
    StableId latest_batch_id;
    std::string latest_batch_name;
    std::string latest_batch_state;
    std::optional<render::DeviceBackendTaskId> latest_batch_task_id;
    std::string latest_batch_task_state;
    std::string latest_batch_task_error;
    std::optional<scene3d::SceneRenderDeferredStatusView> deferred_status;
    std::optional<render::DeviceBackendTaskId> latest_diagnostics_task_id;
    std::string latest_diagnostics_task_name;
    std::string latest_diagnostics_task_state;
    std::string latest_diagnostics_task_error;
    std::optional<render::DeviceBackendTaskId> latest_recovery_task_id;
    std::string latest_recovery_task_name;
    std::string latest_recovery_task_state;
    std::string latest_recovery_task_error;
    std::optional<render::DeviceBackendTaskId> latest_background_task_id;
    std::string latest_background_task_name;
    std::string latest_background_task_state;
    std::string latest_background_task_error;
    i32 background_task_count = 0;
    i32 resolved_background_task_count = 0;
    i32 active_background_task_count = 0;
    i32 completed_background_task_count = 0;
    i32 failed_background_task_count = 0;
    i32 cancelled_background_task_count = 0;
    bool background_tasks_resolved = true;
    bool has_background_activity = false;
    bool has_failed_background_activity = false;
    bool background_activity_completed = false;
    bool processed_background_tasks = false;
};

class ExportRenderer {
public:
    explicit ExportRenderer(RenderEngine& engine);
    ~ExportRenderer();

    // Execute export (blocking)
    Result<void> execute(const ExportConfig& config, CancelTokenPtr cancel = nullptr);
    Result<void> execute_scene3d(
        scene3d::SceneRenderRequest request,
        const ExportConfig& config,
        CancelTokenPtr cancel = nullptr);

    // Get progress
    ExportStats stats() const;
    std::optional<scene3d::SceneRenderSnapshot> last_scene3d_snapshot() const;
    // Deferred Scene3D results refresh backend batch/task metadata on access when possible.
    std::optional<scene3d::SceneRenderResult> last_scene3d_result() const;
    std::optional<scene3d::SceneRenderDeferredStatusView> cached_scene3d_deferred_status() const;
    std::optional<scene3d::SceneRenderDeferredStatusView> last_scene3d_deferred_status() const;
    std::optional<scene3d::SceneRenderResult> refresh_last_scene3d_result();
    std::optional<scene3d::SceneRenderDeferredStatusView> refresh_last_scene3d_deferred_status();

    // Signals
    Signal<ExportStats> on_progress;
    Signal<std::optional<scene3d::SceneRenderDeferredStatusView>> on_scene3d_deferred_status_changed;
    Signal<> on_complete;

private:
    RenderEngine& engine_;
    mutable std::mutex stats_mutex_;
    mutable ExportStats stats_;
    mutable std::optional<scene3d::SceneRenderSnapshot> last_scene3d_snapshot_;
    mutable std::optional<scene3d::SceneRenderResult> last_scene3d_result_;
    mutable u64 scene3d_result_generation_ = 0;
    ConnectionId engine_scene3d_connection_ = 0;
    ConnectionId engine_scene3d_status_connection_ = 0;

    void merge_engine_scene3d_update(
        const scene3d::SceneRenderResult& result,
        bool allow_status_only);
    void handle_engine_scene3d_update(const scene3d::SceneRenderResult& result);
    void handle_engine_scene3d_deferred_status_update(
        const std::optional<scene3d::SceneRenderDeferredStatusView>& status);
};

} // namespace hola
