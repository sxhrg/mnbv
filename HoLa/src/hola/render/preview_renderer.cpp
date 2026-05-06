// hola/render/preview_renderer.cpp - Real-time preview renderer
#include "hola/render/preview_renderer.h"
#include <chrono>

namespace hola {

namespace {

f64 frame_delivery_time_ms() {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<f64, std::milli>(
        now.time_since_epoch()).count();
}

bool scene3d_result_has_preview_background_state(
    const scene3d::SceneRenderResult& result) {
    if (result.snapshot.execution_mode != scene3d::SceneRenderExecutionMode::Preview) {
        return false;
    }

    if (result.deferred
        || !result.batch_id.is_nil()
        || result.batch_task_id.has_value()
        || result.batch_record.has_value()) {
        return true;
    }

    const auto& workflow_report = result.snapshot.backend_selection.workflow_report;
    if (!workflow_report.has_value()) {
        return false;
    }
    return !workflow_report->workflow_id.is_nil()
        || !workflow_report->batch_id.is_nil()
        || workflow_report->batch_task_id.has_value()
        || workflow_report->diagnostics_task_id.has_value()
        || workflow_report->recovery_task_id.has_value()
        || workflow_report->batch_task.has_value()
        || workflow_report->diagnostics_task.has_value()
        || workflow_report->recovery_task.has_value();
}

bool scene3d_results_share_preview_background_identity(
    const scene3d::SceneRenderResult& current,
    const scene3d::SceneRenderResult& incoming) {
    if (current.snapshot.execution_mode != scene3d::SceneRenderExecutionMode::Preview
        || incoming.snapshot.execution_mode != scene3d::SceneRenderExecutionMode::Preview) {
        return false;
    }
    if (current.snapshot.backend_runtime != incoming.snapshot.backend_runtime) {
        return false;
    }

    const auto& current_report = current.snapshot.backend_selection.workflow_report;
    const auto& incoming_report = incoming.snapshot.backend_selection.workflow_report;
    if (current_report.has_value()
        && incoming_report.has_value()
        && !current_report->workflow_id.is_nil()
        && current_report->workflow_id == incoming_report->workflow_id) {
        return true;
    }

    if (current.batch_task_id.has_value()
        && incoming.batch_task_id.has_value()
        && current.batch_task_id == incoming.batch_task_id) {
        return true;
    }

    return !current.batch_id.is_nil() && current.batch_id == incoming.batch_id;
}

} // namespace

PreviewRenderer::PreviewRenderer(RenderEngine& engine, i32 thread_count)
    : engine_(engine)
    , pool_(std::make_unique<ThreadPool>(thread_count)) {
    frame_times_.resize(kMaxFrameTimes, 0.0);
    engine_scene3d_connection_ =
        engine_.on_scene3d_rendered.connect(
            [this](const scene3d::SceneRenderResult& result) {
                handle_engine_scene3d_update(result);
            });
    engine_scene3d_status_connection_ =
        engine_.on_scene3d_deferred_status_changed.connect(
            [this](const std::optional<scene3d::SceneRenderDeferredStatusView>& status) {
                handle_engine_scene3d_deferred_status_update(status);
            });
}

PreviewRenderer::~PreviewRenderer() {
    enabled_ = false;
    if (engine_scene3d_connection_ != 0) {
        engine_.on_scene3d_rendered.disconnect(engine_scene3d_connection_);
        engine_scene3d_connection_ = 0;
    }
    if (engine_scene3d_status_connection_ != 0) {
        engine_.on_scene3d_deferred_status_changed.disconnect(
            engine_scene3d_status_connection_);
        engine_scene3d_status_connection_ = 0;
    }
    pool_.reset();
}

bool PreviewRenderer::apply_scene3d_deferred_status_locked(
    std::optional<scene3d::SceneRenderDeferredStatusView> next_status,
    std::optional<scene3d::SceneRenderDeferredStatusView>& emitted_status) {
    if (!scene3d::deferred_scene_render_status_view_changed(
            latest_scene3d_deferred_status_,
            next_status)) {
        return false;
    }
    latest_scene3d_deferred_status_ = std::move(next_status);
    emitted_status = latest_scene3d_deferred_status_;
    return true;
}

void PreviewRenderer::request_frame(const RenderRequest& request) {
    if (!enabled_) return;

    // Drop frame if too many pending
    if (pending_.load() >= kMaxPending) {
        ++dropped_frames_;
        return;
    }

    // Build a scaled-down request for preview
    RenderRequest preview_req = request;
    preview_req.quality = quality_;
    preview_req.width = static_cast<i32>(request.width * resolution_scale_);
    preview_req.height = static_cast<i32>(request.height * resolution_scale_);
    if (preview_req.width < 1) preview_req.width = 1;
    if (preview_req.height < 1) preview_req.height = 1;

    ++pending_;

    pool_->submit([this, preview_req]() {
        if (!enabled_) {
            --pending_;
            return;
        }

        auto result = engine_.render_frame(preview_req);
        --pending_;

        if (!result.ok()) return;

        auto& rr = result.value();
        if (!rr.image) return;

        const f64 now_ms = frame_delivery_time_ms();
        std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
        bool emit_status = false;

        {
            std::lock_guard<std::mutex> lock(mutex_);
            latest_frame_ = rr.image;
            latest_time_ = rr.time;
            latest_scene3d_result_.reset();
            ++scene3d_result_generation_;
            emit_status = apply_scene3d_deferred_status_locked(std::nullopt, emitted_status);
            frame_times_[frame_time_index_ % kMaxFrameTimes] = now_ms;
            ++frame_time_index_;
        }

        on_frame_ready.emit(rr.image);
        if (emit_status) {
            on_scene3d_deferred_status_changed.emit(emitted_status);
        }
    });
}

void PreviewRenderer::request_scene3d_frame(const scene3d::SceneRenderRequest& request) {
    if (!enabled_) return;

    if (pending_.load() >= kMaxPending) {
        ++dropped_frames_;
        return;
    }

    scene3d::SceneRenderRequest preview_req = request;
    preview_req.execution_mode = scene3d::SceneRenderExecutionMode::Preview;
    preview_req.settings.width = static_cast<i32>(request.settings.width * resolution_scale_);
    preview_req.settings.height = static_cast<i32>(request.settings.height * resolution_scale_);
    if (preview_req.settings.width < 1) preview_req.settings.width = 1;
    if (preview_req.settings.height < 1) preview_req.settings.height = 1;

    ++pending_;

    pool_->submit([this, preview_req]() {
        if (!enabled_) {
            --pending_;
            return;
        }

        auto result = engine_.render_scene3d(preview_req);
        --pending_;
        if (!result.ok()) return;

        const auto scene_result = result.value();
        const bool has_image = static_cast<bool>(scene_result.image);
        auto deferred_status = scene3d::describe_scene_render_deferred_status(scene_result);
        std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
        bool emit_status = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (has_image) {
                const f64 now_ms = frame_delivery_time_ms();
                latest_frame_ = scene_result.image;
                frame_times_[frame_time_index_ % kMaxFrameTimes] = now_ms;
                ++frame_time_index_;
            }
            latest_time_ = scene_result.time;
            latest_scene3d_result_ = scene_result;
            ++scene3d_result_generation_;
            emit_status = apply_scene3d_deferred_status_locked(
                std::move(deferred_status),
                emitted_status);
        }

        if (has_image) {
            on_frame_ready.emit(scene_result.image);
        }
        on_scene3d_frame_ready.emit(scene_result);
        if (emit_status) {
            on_scene3d_deferred_status_changed.emit(emitted_status);
        }
    });
}

std::shared_ptr<img::Image> PreviewRenderer::latest_frame() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_frame_;
}

Rational PreviewRenderer::latest_time() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_time_;
}

std::optional<scene3d::SceneRenderResult> PreviewRenderer::latest_scene3d_result() const {
    std::optional<scene3d::SceneRenderResult> current_result;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current_result = latest_scene3d_result_;
    }

    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return scene3d::refresh_scene_render_result(*current_result);
}

std::optional<scene3d::SceneRenderDeferredStatusView>
PreviewRenderer::cached_scene3d_deferred_status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_scene3d_deferred_status_;
}

std::optional<scene3d::SceneRenderDeferredStatusView>
PreviewRenderer::latest_scene3d_deferred_status() const {
    auto current_result = latest_scene3d_result();
    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return scene3d::describe_scene_render_deferred_status(*current_result);
}

std::optional<scene3d::SceneRenderResult> PreviewRenderer::refresh_latest_scene3d_result() {
    std::optional<scene3d::SceneRenderResult> current_result;
    u64 result_generation = 0;
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current_result = latest_scene3d_result_;
        result_generation = scene3d_result_generation_;
    }

    if (!current_result.has_value()) {
        return std::nullopt;
    }

    auto refreshed = engine_.refresh_scene3d_result(*current_result, false);
    auto refreshed_status = scene3d::describe_scene_render_deferred_status(refreshed);
    std::optional<scene3d::SceneRenderResult> refreshed_result;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (scene3d_result_generation_ == result_generation) {
            latest_scene3d_result_ = refreshed;
            if (scene3d::deferred_scene_render_status_changed(*current_result, refreshed)) {
                ++scene3d_result_generation_;
                refreshed_result = latest_scene3d_result_;
            }
            emit_status = apply_scene3d_deferred_status_locked(
                std::move(refreshed_status),
                emitted_status);
        }
        current_result = latest_scene3d_result_;
    }

    if (refreshed_result.has_value()) {
        on_scene3d_frame_ready.emit(*refreshed_result);
    }
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
    return current_result;
}

std::optional<scene3d::SceneRenderDeferredStatusView>
PreviewRenderer::refresh_latest_scene3d_deferred_status() {
    refresh_latest_scene3d_result();
    return cached_scene3d_deferred_status();
}

void PreviewRenderer::set_enabled(bool enabled) {
    enabled_ = enabled;
}

void PreviewRenderer::merge_engine_scene3d_update(
    const scene3d::SceneRenderResult& result,
    bool allow_status_only) {
    if (!scene3d_result_has_preview_background_state(result)) {
        return;
    }

    std::optional<scene3d::SceneRenderResult> emitted_result;
    auto deferred_status = scene3d::describe_scene_render_deferred_status(result);
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!latest_scene3d_result_.has_value()
            || !scene3d_result_has_preview_background_state(*latest_scene3d_result_)
            || !scene3d_results_share_preview_background_identity(
                *latest_scene3d_result_,
                result)
            ) {
            return;
        }

        const bool result_changed = scene3d::deferred_scene_render_status_changed(
            *latest_scene3d_result_,
            result);
        if (!allow_status_only && !result_changed) {
            return;
        }
        latest_scene3d_result_ = result;
        latest_time_ = result.time;
        if (result_changed) {
            ++scene3d_result_generation_;
            emitted_result = latest_scene3d_result_;
        }
        emit_status = apply_scene3d_deferred_status_locked(
            std::move(deferred_status),
            emitted_status);
    }

    if (emitted_result.has_value()) {
        on_scene3d_frame_ready.emit(*emitted_result);
    }
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
}

void PreviewRenderer::handle_engine_scene3d_update(const scene3d::SceneRenderResult& result) {
    merge_engine_scene3d_update(result, false);
}

void PreviewRenderer::handle_engine_scene3d_deferred_status_update(
    const std::optional<scene3d::SceneRenderDeferredStatusView>&) {
    std::optional<scene3d::SceneRenderResult> current_result;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current_result = latest_scene3d_result_;
    }

    if (!current_result.has_value()
        || !scene3d_result_has_preview_background_state(*current_result)) {
        return;
    }

    auto engine_result = engine_.latest_scene3d_result();
    if (!engine_result.has_value()
        || !scene3d_result_has_preview_background_state(*engine_result)
        || !scene3d_results_share_preview_background_identity(
            *current_result,
            *engine_result)) {
        return;
    }

    merge_engine_scene3d_update(*engine_result, true);
}

i32 PreviewRenderer::pending_requests() const {
    return pending_.load();
}

f64 PreviewRenderer::preview_fps() const {
    std::lock_guard<std::mutex> lock(mutex_);

    i32 count = std::min(frame_time_index_, kMaxFrameTimes);
    if (count < 2) return 0.0;

    // Find the oldest and newest timestamps in the circular buffer
    f64 newest = 0, oldest = std::numeric_limits<f64>::max();
    for (i32 i = 0; i < count; ++i) {
        f64 t = frame_times_[i];
        if (t > newest) newest = t;
        if (t > 0 && t < oldest) oldest = t;
    }

    f64 span_ms = newest - oldest;
    if (span_ms <= 0) return 0.0;

    // FPS = (count - 1) intervals / span in seconds
    return (count - 1) * 1000.0 / span_ms;
}

} // namespace hola
