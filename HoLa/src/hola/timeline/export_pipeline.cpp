// hola/timeline/export_pipeline.cpp - Export/render pipeline implementation
#include "hola/timeline/export_pipeline.h"
#include "hola/img/io.h"
#include <chrono>
#include <cstdio>
#include <filesystem>

namespace hola {

ExportPipeline::ExportPipeline(const ExportSettings& settings)
    : settings_(settings)
{
}

void ExportPipeline::set_frame_renderer(FrameRenderFunc func) {
    render_func_ = std::move(func);
}

ExportProgress ExportPipeline::progress() const {
    return progress_;
}

Result<void> ExportPipeline::execute(CancelTokenPtr cancel) {
    if (!render_func_)
        return Status::failed_precondition("No frame renderer set", "export");

    if (settings_.end_time <= settings_.start_time)
        return Status::invalid_argument("End time must be after start time", "export");

    return export_image_sequence(cancel);
}

Result<void> ExportPipeline::export_image_sequence(CancelTokenPtr cancel) {
    // Calculate total frames
    // fps = frame_rate.num / frame_rate.den
    // duration_seconds = (end - start)
    // total_frames = duration_seconds * fps
    Rational duration = settings_.end_time - settings_.start_time;
    Rational fps = settings_.frame_rate;
    Rational total_r = duration * fps;
    i64 total_frames = total_r.num() / total_r.den();

    if (total_frames <= 0)
        return Status::invalid_argument("No frames to export", "export");

    progress_.total_frames = total_frames;
    progress_.current_frame = 0;
    progress_.percent = 0;

    // Ensure output directory exists
    std::filesystem::path out_dir(settings_.output_path);
    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);
    if (ec)
        return Status::io_error("Failed to create output directory: " + ec.message(), "export");

    auto start_time = std::chrono::steady_clock::now();

    for (i64 frame = 0; frame < total_frames; ++frame) {
        // Check cancellation
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Export cancelled", "export");
        }

        // Render the frame
        auto result = render_func_(frame);
        if (!result.ok()) {
            std::string msg = "Failed to render frame " + std::to_string(frame) + ": " + result.error().message();
            on_error.emit(msg);
            return result.error();
        }

        auto image = std::move(result).value();

        // Build output filename: frame_NNNNNN.bmp
        char filename[64];
        std::snprintf(filename, sizeof(filename), "frame_%06lld.bmp", static_cast<long long>(frame));
        std::filesystem::path frame_path = out_dir / filename;

        // Save the frame
        auto save_result = img::save_bmp(*image, frame_path.string());
        if (!save_result.ok()) {
            std::string msg = "Failed to save frame " + std::to_string(frame) + ": " + save_result.error().message();
            on_error.emit(msg);
            return save_result.error();
        }

        // Update progress
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<f64> elapsed = now - start_time;

        progress_.current_frame = frame + 1;
        progress_.elapsed_seconds = elapsed.count();
        progress_.percent = static_cast<f32>(progress_.current_frame) / static_cast<f32>(total_frames) * 100.0f;

        if (progress_.elapsed_seconds > 0) {
            progress_.fps = static_cast<f64>(progress_.current_frame) / progress_.elapsed_seconds;
        }

        i64 remaining_frames = total_frames - progress_.current_frame;
        if (progress_.fps > 0) {
            progress_.estimated_remaining = static_cast<f64>(remaining_frames) / progress_.fps;
        }

        on_progress.emit(progress_);

        // Report progress to cancel token if available
        if (cancel) {
            cancel->report_progress(static_cast<float>(progress_.current_frame) / static_cast<float>(total_frames));
        }
    }

    on_complete.emit();
    return Result<void>{};
}

} // namespace hola
