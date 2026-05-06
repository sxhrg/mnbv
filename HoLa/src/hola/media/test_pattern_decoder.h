#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include "hola/img/image.h"
#include <memory>
#include <string>

namespace hola {

// A mock decoder that generates test patterns instead of decoding real video.
// Used when FFmpeg is not available or for testing.
class TestPatternDecoder {
public:
    struct Config {
        i32 width = 1920;
        i32 height = 1080;
        Rational frame_rate = Rational(24, 1);
        i64 total_frames = 240;  // 10 seconds at 24fps
        std::string name = "Test Pattern";
    };

    TestPatternDecoder();
    explicit TestPatternDecoder(Config config);

    // Decode a frame at a specific frame number
    Result<std::shared_ptr<img::Image>> decode_frame(i64 frame_number);

    // Get media info
    i32 width() const { return config_.width; }
    i32 height() const { return config_.height; }
    Rational frame_rate() const { return config_.frame_rate; }
    i64 total_frames() const { return config_.total_frames; }
    f64 duration_seconds() const;
    const std::string& name() const { return config_.name; }

private:
    Config config_;

    // Generate different patterns based on frame number
    std::shared_ptr<img::Image> generate_color_bars(i64 frame);
    std::shared_ptr<img::Image> generate_countdown(i64 frame);
    std::shared_ptr<img::Image> generate_moving_gradient(i64 frame);
};

} // namespace hola
