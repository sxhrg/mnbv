#pragma once
#include "hola/video/frame.h"
#include "hola/video/motion.h"
#include "hola/algo/matrix.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::video {

struct StabilizeParams {
    f32 smoothing = 0.8f;       // 0 = no smoothing, 1 = maximum
    f32 crop_ratio = 0.9f;      // how much to crop (0.9 = 10% border)
    bool fix_rotation = false;
};

struct FrameTransform {
    f32 dx = 0.0f;
    f32 dy = 0.0f;
    f32 rotation = 0.0f;        // radians
    f32 scale = 1.0f;
};

// Analyze motion across a sequence, return per-frame transforms
Result<std::vector<FrameTransform>> analyze_motion(
    const FrameSequence& sequence,
    const StabilizeParams& params = {});

// Smooth the transform path
std::vector<FrameTransform> smooth_transforms(
    const std::vector<FrameTransform>& raw,
    f32 smoothing);

// Apply a transform to a single frame (translate + optional rotate/scale)
Result<std::shared_ptr<Frame>> apply_transform(
    const Frame& frame,
    const FrameTransform& transform,
    f32 crop_ratio = 0.9f);

} // namespace hola::video
