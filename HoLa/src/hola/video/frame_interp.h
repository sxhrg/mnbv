#pragma once
#include "hola/video/frame.h"
#include "hola/video/optical_flow.h"
#include "hola/core/status.h"

namespace hola::video {

enum class InterpMethod {
    Blend,          // simple alpha blend (no motion compensation)
    FlowBased,      // motion-compensated using optical flow
};

struct FrameInterpParams {
    InterpMethod method = InterpMethod::FlowBased;
    f32 t = 0.5f;  // interpolation factor (0 = frame A, 1 = frame B)
    OpticalFlowParams flow_params = {};
};

// Interpolate a frame between two existing frames
Result<std::shared_ptr<Frame>> interpolate_frame(
    const Frame& frame_a,
    const Frame& frame_b,
    const FrameInterpParams& params);

// Generate N intermediate frames between A and B
Result<std::vector<std::shared_ptr<Frame>>> interpolate_sequence(
    const Frame& frame_a,
    const Frame& frame_b,
    i32 num_frames,
    InterpMethod method = InterpMethod::FlowBased);

} // namespace hola::video
