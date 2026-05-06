#pragma once
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::video {

// Motion vector for a block
struct MotionVector {
    algo::Vec2 displacement;
    f32 confidence = 0.0f;
    i32 block_x = 0;
    i32 block_y = 0;
};

struct MotionEstimationParams {
    i32 block_size = 16;
    i32 search_range = 32;
    i32 step_size = 1;
};

// Estimate motion between two frames using block matching (SAD)
Result<std::vector<MotionVector>> estimate_motion(
    const img::Image& reference,
    const img::Image& target,
    const MotionEstimationParams& params = {});

// Compute global motion (average of all motion vectors, weighted by confidence)
algo::Vec2 compute_global_motion(const std::vector<MotionVector>& vectors);

// Sub-pixel refinement of motion vectors using parabolic fitting
void refine_subpixel(std::vector<MotionVector>& vectors,
                     const img::Image& reference,
                     const img::Image& target);

// Hierarchical (multi-scale) motion estimation
Result<std::vector<MotionVector>> estimate_motion_hierarchical(
    const img::Image& reference,
    const img::Image& target,
    i32 levels = 3,
    const MotionEstimationParams& params = {});

} // namespace hola::video
