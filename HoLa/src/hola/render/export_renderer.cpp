// hola/render/export_renderer.cpp - Offline export renderer
#include "hola/render/export_renderer.h"
#include <chrono>
#include <cstdio>
#include <filesystem>

namespace hola {

namespace {

constexpr char kDomain[] = "export_renderer";

bool scene3d_result_has_export_background_state(
    const scene3d::SceneRenderResult& result) {
    if (result.snapshot.execution_mode != scene3d::SceneRenderExecutionMode::Export) {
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

bool scene3d_results_share_export_background_identity(
    const scene3d::SceneRenderResult& current,
    const scene3d::SceneRenderResult& incoming) {
    if (current.snapshot.execution_mode != scene3d::SceneRenderExecutionMode::Export
        || incoming.snapshot.execution_mode != scene3d::SceneRenderExecutionMode::Export) {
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

Result<i64> initialize_export(const ExportConfig& config, ExportStats& stats) {
    if (config.output_dir.empty()) {
        return Status::invalid_argument("Output directory is empty", kDomain);
    }
    if (config.end_time <= config.start_time) {
        return Status::invalid_argument("End time must be after start time", kDomain);
    }
    if (config.frame_rate.is_zero() || config.frame_rate.is_null()) {
        return Status::invalid_argument("Invalid frame rate", kDomain);
    }

    std::error_code ec;
    std::filesystem::create_directories(config.output_dir, ec);
    if (ec) {
        return Status::io_error(
            "Failed to create output directory: " + ec.message(),
            kDomain);
    }

    const Rational total_duration = config.end_time - config.start_time;
    const i64 total_frames = static_cast<i64>(
        (total_duration * config.frame_rate).to_double() + 0.5);
    if (total_frames <= 0) {
        return Status::invalid_argument("No frames to render", kDomain);
    }

    stats = ExportStats{};
    stats.total_frames = total_frames;
    return total_frames;
}

void sync_deferred_scene3d_metadata(
    ExportStats& stats,
    const scene3d::SceneRenderResult& result) {
    stats.deferred_scene3d_result = result.deferred;
    stats.latest_batch_id = result.batch_id;
    stats.latest_batch_name = result.batch_record.has_value()
        ? result.batch_record->name
        : std::string{};
    stats.latest_batch_state = result.batch_record.has_value()
        ? std::string(render::device_backend_batch_state_name(result.batch_record->state))
        : (result.deferred ? std::string("queued") : std::string{});
    stats.latest_batch_task_id = result.batch_task_id;
    stats.latest_batch_task_state = result.batch_task.has_value()
        ? std::string(render::device_backend_task_state_name(result.batch_task->state))
        : std::string{};
    stats.latest_batch_task_error = result.batch_task.has_value()
        ? result.batch_task->last_error
        : std::string{};

    auto deferred_status = scene3d::describe_scene_render_deferred_status(result);
    stats.deferred_status = deferred_status;
    stats.latest_diagnostics_task_id.reset();
    stats.latest_diagnostics_task_name.clear();
    stats.latest_diagnostics_task_state.clear();
    stats.latest_diagnostics_task_error.clear();
    stats.latest_recovery_task_id.reset();
    stats.latest_recovery_task_name.clear();
    stats.latest_recovery_task_state.clear();
    stats.latest_recovery_task_error.clear();
    stats.latest_background_task_id.reset();
    stats.latest_background_task_name.clear();
    stats.latest_background_task_state.clear();
    stats.latest_background_task_error.clear();
    stats.background_task_count = 0;
    stats.resolved_background_task_count = 0;
    stats.active_background_task_count = 0;
    stats.completed_background_task_count = 0;
    stats.failed_background_task_count = 0;
    stats.cancelled_background_task_count = 0;
    stats.background_tasks_resolved = true;
    stats.has_background_activity = false;
    stats.has_failed_background_activity = false;
    stats.background_activity_completed = false;
    stats.processed_background_tasks = false;
    if (!deferred_status.has_value()) {
        return;
    }

    stats.latest_diagnostics_task_id = deferred_status->diagnostics_task_id;
    stats.latest_diagnostics_task_name = deferred_status->diagnostics_task_name;
    stats.latest_diagnostics_task_state = deferred_status->diagnostics_task_state;
    stats.latest_diagnostics_task_error = deferred_status->diagnostics_task_error;
    stats.latest_recovery_task_id = deferred_status->recovery_task_id;
    stats.latest_recovery_task_name = deferred_status->recovery_task_name;
    stats.latest_recovery_task_state = deferred_status->recovery_task_state;
    stats.latest_recovery_task_error = deferred_status->recovery_task_error;
    stats.latest_background_task_id = deferred_status->latest_background_task_id;
    stats.latest_background_task_name = deferred_status->latest_background_task_name;
    stats.latest_background_task_state = deferred_status->latest_background_task_state;
    stats.latest_background_task_error = deferred_status->latest_background_task_error;
    stats.background_task_count = deferred_status->background_task_count;
    stats.resolved_background_task_count = deferred_status->resolved_background_task_count;
    stats.active_background_task_count = deferred_status->active_background_task_count;
    stats.completed_background_task_count = deferred_status->completed_background_task_count;
    stats.failed_background_task_count = deferred_status->failed_background_task_count;
    stats.cancelled_background_task_count = deferred_status->cancelled_background_task_count;
    stats.background_tasks_resolved = deferred_status->background_tasks_resolved;
    stats.has_background_activity = deferred_status->has_background_activity;
    stats.has_failed_background_activity = deferred_status->has_failed_background_activity;
    stats.background_activity_completed = deferred_status->background_activity_completed;
    stats.processed_background_tasks = deferred_status->processed_background_tasks;
}

void sync_scene3d_snapshot_backend_selection(
    scene3d::SceneRenderSnapshot& snapshot,
    const scene3d::SceneRenderResult& result) {
    snapshot.backend_selection.batch_id = result.batch_id;
    snapshot.backend_selection.batch_task_id = result.batch_task_id;
    snapshot.backend_selection.batch_task = result.batch_task;
    snapshot.backend_selection.batch_record = result.batch_record;
}

bool retain_refreshed_scene3d_state(
    ExportStats& stats,
    std::optional<scene3d::SceneRenderSnapshot>& snapshot,
    std::optional<scene3d::SceneRenderResult>& result,
    u64& result_generation,
    u64 expected_generation,
    const scene3d::SceneRenderResult& previous,
    const scene3d::SceneRenderResult& refreshed) {
    if (result_generation != expected_generation) {
        return false;
    }

    const bool status_changed =
        scene3d::deferred_scene_render_status_changed(previous, refreshed);
    result = refreshed;
    sync_deferred_scene3d_metadata(stats, refreshed);
    if (snapshot.has_value()) {
        sync_scene3d_snapshot_backend_selection(*snapshot, refreshed);
    }
    if (status_changed) {
        ++result_generation;
    }
    return status_changed;
}

void update_export_stats(
    ExportStats& stats,
    i64 total_frames,
    i64 rendered,
    f64 total_frame_ms,
    const std::chrono::steady_clock::time_point& export_start) {
    const auto now = std::chrono::steady_clock::now();
    const f64 elapsed_s = std::chrono::duration<f64>(now - export_start).count();
    const f64 avg_ms = total_frame_ms / static_cast<f64>(std::max<i64>(1, rendered));
    const f64 remaining_s = (total_frames - rendered) * avg_ms / 1000.0;

    stats.frames_rendered = rendered;
    stats.progress_percent = static_cast<f32>(rendered * 100.0 / total_frames);
    stats.elapsed_seconds = elapsed_s;
    stats.estimated_remaining = remaining_s;
    stats.avg_frame_ms = avg_ms;
}

void update_deferred_scene3d_stats(
    ExportStats& stats,
    const scene3d::SceneRenderResult& result,
    i64 total_frames,
    const std::chrono::steady_clock::time_point& export_start) {
    const auto now = std::chrono::steady_clock::now();
    const f64 elapsed_s = std::chrono::duration<f64>(now - export_start).count();
    const i64 completed_frames = std::max<i64>(1, total_frames);
    stats.frames_rendered = completed_frames;
    stats.elapsed_seconds = elapsed_s;
    stats.estimated_remaining = 0.0;
    stats.progress_percent = 100.0f;
    stats.avg_frame_ms = elapsed_s * 1000.0 / static_cast<f64>(completed_frames);
    sync_deferred_scene3d_metadata(stats, result);
}

void reset_scene3d_export_state(
    std::optional<scene3d::SceneRenderSnapshot>& snapshot,
    std::optional<scene3d::SceneRenderResult>& result) {
    snapshot.reset();
    result.reset();
}

std::string export_frame_path(
    const ExportConfig& config,
    i64 frame_idx) {
    char frame_name[512];
    std::snprintf(
        frame_name,
        sizeof(frame_name),
        config.filename_pattern.c_str(),
        static_cast<int>(frame_idx));
    return config.output_dir + "/" + std::string(frame_name) + "." + config.format;
}

} // namespace

ExportRenderer::ExportRenderer(RenderEngine& engine)
    : engine_(engine) {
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

ExportRenderer::~ExportRenderer() {
    if (engine_scene3d_connection_ != 0) {
        engine_.on_scene3d_rendered.disconnect(engine_scene3d_connection_);
        engine_scene3d_connection_ = 0;
    }
    if (engine_scene3d_status_connection_ != 0) {
        engine_.on_scene3d_deferred_status_changed.disconnect(
            engine_scene3d_status_connection_);
        engine_scene3d_status_connection_ = 0;
    }
}

Result<void> ExportRenderer::execute(const ExportConfig& config, CancelTokenPtr cancel) {
    Rational frame_duration(config.frame_rate.den(), config.frame_rate.num());
    i64 total_frames = 0;
    std::optional<scene3d::SceneRenderDeferredStatusView> previous_status;
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        previous_status = stats_.deferred_status;
        auto initialized = initialize_export(config, stats_);
        if (!initialized.ok()) {
            return initialized.error();
        }
        total_frames = initialized.value();
        reset_scene3d_export_state(last_scene3d_snapshot_, last_scene3d_result_);
        ++scene3d_result_generation_;
        emit_status = scene3d::deferred_scene_render_status_view_changed(
            previous_status,
            stats_.deferred_status);
        emitted_status = stats_.deferred_status;
    }

    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }

    auto export_start = std::chrono::steady_clock::now();
    f64 total_frame_ms = 0;

    Rational current_time = config.start_time;

    for (i64 frame_idx = 0; frame_idx < total_frames; ++frame_idx) {
        // Check cancellation
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Export cancelled", kDomain);
        }

        // Build render request
        RenderRequest request;
        request.time = current_time;
        request.width = config.width;
        request.height = config.height;
        request.quality = config.quality;

        // Render the frame
        auto render_result = engine_.render_frame(request);
        if (!render_result.ok()) {
            return render_result.error();
        }

        auto& rr = render_result.value();
        if (!rr.image) {
            return Status::internal("Render produced null image", kDomain);
        }

        total_frame_ms += rr.render_time_ms;

        // Save image
        auto save_result = img::save_image(*rr.image, export_frame_path(config, frame_idx));
        if (!save_result.ok()) {
            return save_result.error();
        }

        // Update stats
        i64 rendered = frame_idx + 1;
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            update_export_stats(stats_, total_frames, rendered, total_frame_ms, export_start);
        }

        // Report progress
        if (cancel) {
            cancel->report_progress(static_cast<float>(rendered) / total_frames);
        }
        on_progress.emit(stats());

        // Advance time
        current_time = current_time + frame_duration;
    }

    on_complete.emit();
    return {};
}

Result<void> ExportRenderer::execute_scene3d(
    scene3d::SceneRenderRequest request,
    const ExportConfig& config,
    CancelTokenPtr cancel) {
    request.execution_mode = scene3d::SceneRenderExecutionMode::Export;
    request.settings.width = config.width;
    request.settings.height = config.height;
    request.time = config.start_time;

    Rational frame_duration(config.frame_rate.den(), config.frame_rate.num());
    i64 total_frames = 0;
    scene3d::SceneRenderSnapshot snapshot;
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        auto previous_status = stats_.deferred_status;
        auto initialized = initialize_export(config, stats_);
        if (!initialized.ok()) {
            return initialized.error();
        }
        total_frames = initialized.value();
        reset_scene3d_export_state(last_scene3d_snapshot_, last_scene3d_result_);
        ++scene3d_result_generation_;
        emit_status = scene3d::deferred_scene_render_status_view_changed(
            previous_status,
            stats_.deferred_status);
        emitted_status = stats_.deferred_status;
    }

    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }

    auto prepared = scene3d::prepare_scene_render_snapshot(request);
    if (!prepared.ok()) {
        return prepared.error();
    }
    snapshot = prepared.value();

    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        last_scene3d_snapshot_ = snapshot;
    }

    auto export_start = std::chrono::steady_clock::now();
    f64 total_frame_ms = 0.0;
    Rational current_time = config.start_time;

    for (i64 frame_idx = 0; frame_idx < total_frames; ++frame_idx) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Export cancelled", kDomain);
        }

        snapshot.time = current_time;
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            last_scene3d_snapshot_ = snapshot;
        }

        auto render_result = engine_.render_scene3d(snapshot);
        if (!render_result.ok()) {
            return render_result.error();
        }
        const auto& scene_result = render_result.value();
        std::optional<scene3d::SceneRenderDeferredStatusView> frame_status;
        bool emit_frame_status = false;

        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            const auto previous_status = stats_.deferred_status;
            last_scene3d_result_ = scene_result;
            ++scene3d_result_generation_;
            sync_deferred_scene3d_metadata(stats_, scene_result);
            if (last_scene3d_snapshot_.has_value()) {
                sync_scene3d_snapshot_backend_selection(*last_scene3d_snapshot_, scene_result);
            }
            sync_scene3d_snapshot_backend_selection(snapshot, scene_result);
            frame_status = stats_.deferred_status;
            emit_frame_status = scene3d::deferred_scene_render_status_view_changed(
                previous_status,
                frame_status);
        }

        if (emit_frame_status) {
            on_scene3d_deferred_status_changed.emit(frame_status);
        }

        if (scene_result.deferred) {
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                update_deferred_scene3d_stats(
                    stats_,
                    scene_result,
                    total_frames,
                    export_start);
            }
            if (cancel) {
                cancel->report_progress(1.0f);
            }
            on_progress.emit(stats());
            on_complete.emit();
            return {};
        }
        if (!scene_result.image) {
            return Status::internal("Scene3D render produced null image", kDomain);
        }

        total_frame_ms += scene_result.render_time_ms;

        auto save_result = img::save_image(
            *scene_result.image,
            export_frame_path(config, frame_idx));
        if (!save_result.ok()) {
            return save_result.error();
        }

        const i64 rendered = frame_idx + 1;
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            update_export_stats(stats_, total_frames, rendered, total_frame_ms, export_start);
        }

        if (cancel) {
            cancel->report_progress(static_cast<float>(rendered) / total_frames);
        }
        on_progress.emit(stats());

        current_time = current_time + frame_duration;
    }

    on_complete.emit();
    return {};
}

ExportStats ExportRenderer::stats() const {
    ExportStats stats_snapshot;
    std::optional<scene3d::SceneRenderResult> current_result;
    u64 result_generation = 0;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_snapshot = stats_;
        current_result = last_scene3d_result_;
        result_generation = scene3d_result_generation_;
    }

    if (current_result.has_value()
        && scene3d_result_has_export_background_state(*current_result)) {
        auto refreshed = scene3d::refresh_scene_render_result(*current_result);
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            retain_refreshed_scene3d_state(
                stats_,
                last_scene3d_snapshot_,
                last_scene3d_result_,
                scene3d_result_generation_,
                result_generation,
                *current_result,
                refreshed);
            stats_snapshot = stats_;
        }
    }
    return stats_snapshot;
}

std::optional<scene3d::SceneRenderDeferredStatusView>
ExportRenderer::cached_scene3d_deferred_status() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_.deferred_status;
}

std::optional<scene3d::SceneRenderSnapshot> ExportRenderer::last_scene3d_snapshot() const {
    std::optional<scene3d::SceneRenderSnapshot> snapshot;
    std::optional<scene3d::SceneRenderResult> current_result;
    u64 result_generation = 0;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        snapshot = last_scene3d_snapshot_;
        current_result = last_scene3d_result_;
        result_generation = scene3d_result_generation_;
    }

    if (!snapshot.has_value()) {
        return std::nullopt;
    }
    if (current_result.has_value()
        && scene3d_result_has_export_background_state(*current_result)) {
        auto refreshed = scene3d::refresh_scene_render_result(*current_result);
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            retain_refreshed_scene3d_state(
                stats_,
                last_scene3d_snapshot_,
                last_scene3d_result_,
                scene3d_result_generation_,
                result_generation,
                *current_result,
                refreshed);
            snapshot = last_scene3d_snapshot_;
        }
    }
    return snapshot;
}

std::optional<scene3d::SceneRenderResult> ExportRenderer::last_scene3d_result() const {
    std::optional<scene3d::SceneRenderResult> current_result;
    u64 result_generation = 0;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        current_result = last_scene3d_result_;
        result_generation = scene3d_result_generation_;
    }

    if (!current_result.has_value()) {
        return std::nullopt;
    }
    if (!scene3d_result_has_export_background_state(*current_result)) {
        return current_result;
    }

    auto refreshed = scene3d::refresh_scene_render_result(*current_result);
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        retain_refreshed_scene3d_state(
            stats_,
            last_scene3d_snapshot_,
            last_scene3d_result_,
            scene3d_result_generation_,
            result_generation,
            *current_result,
            refreshed);
        current_result = last_scene3d_result_;
    }
    return current_result;
}

std::optional<scene3d::SceneRenderDeferredStatusView> ExportRenderer::last_scene3d_deferred_status() const {
    auto current_result = last_scene3d_result();
    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return cached_scene3d_deferred_status();
}

std::optional<scene3d::SceneRenderResult> ExportRenderer::refresh_last_scene3d_result() {
    std::optional<scene3d::SceneRenderResult> current_result;
    u64 result_generation = 0;
    std::optional<ExportStats> emitted_stats;
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        current_result = last_scene3d_result_;
        result_generation = scene3d_result_generation_;
    }

    if (!current_result.has_value()) {
        return std::nullopt;
    }

    auto refreshed = engine_.refresh_scene3d_result(*current_result, false);
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        const auto previous_status = stats_.deferred_status;
        const bool status_changed = retain_refreshed_scene3d_state(
            stats_,
            last_scene3d_snapshot_,
            last_scene3d_result_,
            scene3d_result_generation_,
            result_generation,
            *current_result,
            refreshed);
        if (status_changed) {
            emitted_stats = stats_;
        }
        emit_status = scene3d::deferred_scene_render_status_view_changed(
            previous_status,
            stats_.deferred_status);
        emitted_status = stats_.deferred_status;
        if (!emitted_stats.has_value() && emit_status) {
            emitted_stats = stats_;
        }
        current_result = last_scene3d_result_;
    }

    if (emitted_stats.has_value()) {
        on_progress.emit(*emitted_stats);
    }
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
    return current_result;
}

std::optional<scene3d::SceneRenderDeferredStatusView>
ExportRenderer::refresh_last_scene3d_deferred_status() {
    auto current_result = refresh_last_scene3d_result();
    if (!current_result.has_value()) {
        return std::nullopt;
    }
    return cached_scene3d_deferred_status();
}

void ExportRenderer::merge_engine_scene3d_update(
    const scene3d::SceneRenderResult& result,
    bool allow_status_only) {
    if (!scene3d_result_has_export_background_state(result)) {
        return;
    }

    std::optional<ExportStats> emitted_stats;
    std::optional<scene3d::SceneRenderDeferredStatusView> emitted_status;
    bool emit_status = false;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        if (!last_scene3d_result_.has_value()
            || !scene3d_result_has_export_background_state(*last_scene3d_result_)
            || !scene3d_results_share_export_background_identity(
                *last_scene3d_result_,
                result)) {
            return;
        }

        const auto previous_status = stats_.deferred_status;
        const bool result_changed = scene3d::deferred_scene_render_status_changed(
            *last_scene3d_result_,
            result);
        if (!allow_status_only && !result_changed) {
            return;
        }

        last_scene3d_result_ = result;
        sync_deferred_scene3d_metadata(stats_, result);
        if (last_scene3d_snapshot_.has_value()) {
            sync_scene3d_snapshot_backend_selection(*last_scene3d_snapshot_, result);
        }
        emit_status = scene3d::deferred_scene_render_status_view_changed(
            previous_status,
            stats_.deferred_status);
        emitted_status = stats_.deferred_status;
        if (result_changed) {
            ++scene3d_result_generation_;
            emitted_stats = stats_;
        } else if (emit_status) {
            emitted_stats = stats_;
        }
    }

    if (emitted_stats.has_value()) {
        on_progress.emit(*emitted_stats);
    }
    if (emit_status) {
        on_scene3d_deferred_status_changed.emit(emitted_status);
    }
}

void ExportRenderer::handle_engine_scene3d_update(const scene3d::SceneRenderResult& result) {
    merge_engine_scene3d_update(result, false);
}

void ExportRenderer::handle_engine_scene3d_deferred_status_update(
    const std::optional<scene3d::SceneRenderDeferredStatusView>&) {
    std::optional<scene3d::SceneRenderResult> current_result;
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        current_result = last_scene3d_result_;
    }

    if (!current_result.has_value()
        || !scene3d_result_has_export_background_state(*current_result)) {
        return;
    }

    auto engine_result = engine_.latest_scene3d_result();
    if (!engine_result.has_value()
        || !scene3d_result_has_export_background_state(*engine_result)
        || !scene3d_results_share_export_background_identity(
            *current_result,
            *engine_result)) {
        return;
    }

    merge_engine_scene3d_update(*engine_result, true);
}

} // namespace hola
