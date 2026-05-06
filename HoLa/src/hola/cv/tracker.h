#pragma once
#include "hola/cv/features.h"
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/algo/matrix.h"
#include "hola/core/status.h"
#include <vector>
#include <memory>

namespace hola::cv {

// Tracked point status
enum class TrackStatus : u8 {
    Tracked,    // successfully tracked
    Lost,       // tracking lost
    OutOfBounds // point moved outside image
};

struct TrackedPoint {
    algo::Vec2 position;
    TrackStatus status = TrackStatus::Tracked;
    f32 error = 0;          // tracking error (SSD)
};

struct LKParams {
    i32 window_size = 21;       // search window size
    i32 max_iterations = 30;    // max iterations per level
    f32 epsilon = 0.01f;        // convergence threshold
    i32 pyramid_levels = 3;     // number of pyramid levels
};

// Lucas-Kanade optical flow tracking
// Given points in prev_image, find their new positions in next_image
Result<std::vector<TrackedPoint>> track_points_lk(
    const img::Image& prev_image,
    const img::Image& next_image,
    const std::vector<algo::Vec2>& points,
    const LKParams& params = {});

// Build image pyramid (for multi-scale tracking)
std::vector<std::shared_ptr<img::Image>> build_pyramid(
    const img::Image& image, i32 levels);

// Compute homography from point correspondences (RANSAC)
struct HomographyResult {
    algo::Mat3 matrix;
    std::vector<bool> inliers;
    f32 reprojection_error = 0;
};

Result<HomographyResult> find_homography(
    const std::vector<algo::Vec2>& src_points,
    const std::vector<algo::Vec2>& dst_points,
    f32 ransac_threshold = 3.0f,
    i32 max_iterations = 1000);

} // namespace hola::cv
