#pragma once
#include "hola/timeline/timeline.h"
#include "hola/timeline/playback.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/img/image.h"
#include <string>
#include <functional>
#include <memory>

namespace hola {

struct ExportSettings {
    std::string output_path;
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate = Rational(24, 1);
    Rational start_time;
    Rational end_time;

    // Video
    std::string video_codec = "h264";
    i32 video_bitrate = 20000000;   // 20 Mbps

    // Audio
    std::string audio_codec = "aac";
    i32 audio_sample_rate = 48000;
    i32 audio_channels = 2;
    i32 audio_bitrate = 320000;     // 320 kbps

    // Quality
    enum class Quality { Draft, Normal, High, Best } quality = Quality::Normal;
};

struct ExportProgress {
    i64 current_frame = 0;
    i64 total_frames = 0;
    f32 percent = 0;
    f64 elapsed_seconds = 0;
    f64 estimated_remaining = 0;
    f64 fps = 0;                    // export speed in fps
};

// Frame render callback: given a frame number, produce the rendered image
using FrameRenderFunc = std::function<Result<std::shared_ptr<img::Image>>(i64 frame_number)>;

class ExportPipeline {
public:
    explicit ExportPipeline(const ExportSettings& settings);

    // Set the frame render function
    void set_frame_renderer(FrameRenderFunc func);

    // Execute export (blocking)
    Result<void> execute(CancelTokenPtr cancel = nullptr);

    // Get progress
    ExportProgress progress() const;

    // Signals
    Signal<ExportProgress> on_progress;
    Signal<> on_complete;
    Signal<std::string> on_error;

private:
    ExportSettings settings_;
    FrameRenderFunc render_func_;
    ExportProgress progress_;

    // Since we don't have FFmpeg encoding, write frames as image sequence
    Result<void> export_image_sequence(CancelTokenPtr cancel);
};

} // namespace hola
