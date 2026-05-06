#pragma once
#include "hola/video/frame.h"
#include "hola/core/status.h"
#include <vector>
#include <utility>

namespace hola::video {

enum class RetimeMethod {
    NearestFrame,
    FrameBlend,
    OpticalFlow,
};

struct RetimeParams {
    f64 speed_factor = 1.0;
    RetimeMethod method = RetimeMethod::NearestFrame;
};

// Retime: given source frames and a target time, produce the output frame
Result<std::shared_ptr<Frame>> retime_frame(
    const FrameSequence& source,
    const Rational& target_time,
    const RetimeParams& params);

// Frame blend: blend two frames with a weight (0.0 = all a, 1.0 = all b)
Result<std::shared_ptr<Frame>> blend_frames(
    const Frame& a, const Frame& b, f32 weight);

// Reverse a frame sequence
FrameSequence reverse_sequence(const FrameSequence& source);

// Apply speed ramp (variable speed curve)
// speed_curve maps normalized time [0,1] to speed factor
Result<Rational> compute_retimed_source_time(
    const Rational& output_time,
    const Rational& total_duration,
    const std::vector<std::pair<f64, f64>>& speed_curve);

} // namespace hola::video
