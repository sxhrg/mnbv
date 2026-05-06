// hola/geo/curve_fit.h - Curve fitting from point clouds
#pragma once

#include "hola/algo/vec.h"
#include "hola/geo/path.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::geo {

using hola::f32;
using hola::i32;

// Fit a cubic Bezier curve to a set of points
struct FitResult {
    std::vector<algo::Vec2> control_points; // groups of 4 (p0, c1, c2, p1)
    f32 max_error = 0;
    i32 segment_count = 0;
};

// Fit cubic Bezier segments to a polyline
// tolerance: maximum allowed deviation from original points
Result<FitResult> fit_cubic_bezier(
    const std::vector<algo::Vec2>& points,
    f32 tolerance = 1.0f);

// Convert fit result to a Path
Path fit_result_to_path(const FitResult& result);

// Smooth a polyline (Chaikin's corner cutting)
std::vector<algo::Vec2> smooth_chaikin(
    const std::vector<algo::Vec2>& points,
    i32 iterations = 2);

// Simplify a polyline (Ramer-Douglas-Peucker)
std::vector<algo::Vec2> simplify_rdp(
    const std::vector<algo::Vec2>& points,
    f32 epsilon);

// Compute curvature at each point of a polyline
std::vector<f32> compute_curvature(const std::vector<algo::Vec2>& points);

// Resample a polyline to have uniform spacing
std::vector<algo::Vec2> resample_uniform(
    const std::vector<algo::Vec2>& points,
    f32 spacing);

} // namespace hola::geo
