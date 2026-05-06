// hola/core/frame_interp2.h - lightweight frame interpolation helpers
#pragma once

#include "hola/core/status.h"
#include "hola/core/video_frame.h"

namespace hola::video {

enum class InterpMethod2 {
    Blend,
    MotionLinear,
};

// Simple alpha blend interpolation.
Status frame_blend(const VideoFrame& a, const VideoFrame& b, f32 t, VideoFrame& out);

// Motion vector.
struct MotionVector {
    f32 dx = 0.0f;
    f32 dy = 0.0f;
};

// Block-matching motion estimation using SAD.
MotionVector estimate_motion_block(
    const VideoFrame& prev, const VideoFrame& curr, i32 bx, i32 by, i32 block_size, i32 search_range);

// Motion-compensated interpolation.
Status frame_interp_motion(
    const VideoFrame& prev, const VideoFrame& next, f32 t, VideoFrame& out, i32 block_size = 16);

} // namespace hola::video
