// hola/geo/boolean.h - Path boolean operations
#pragma once

#include "hola/algo/vec.h"
#include "hola/geo/path.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::geo {

enum class BoolOp { Union, Intersect, Subtract, Xor };

// Perform boolean operation on two FLATTENED paths (polygon boolean)
// Both paths should be closed and flattened (no curves)
Result<Path> path_boolean(const Path& a, const Path& b, BoolOp op);

// Point-in-polygon test (winding number rule)
bool point_in_path(const Path& flattened_path, algo::Vec2 point);

// Point-in-polygon test on raw vertex list
bool point_in_polygon(const std::vector<algo::Vec2>& poly, algo::Vec2 point);

// Compute signed area of a flattened closed path
f32 signed_area(const Path& flattened_path);

// Offset/inflate a flattened path by distance
Result<Path> offset_path(const Path& flattened_path, f32 distance);

// Compute convex hull of a point set (Andrew's monotone chain)
std::vector<algo::Vec2> convex_hull(const std::vector<algo::Vec2>& points);

// Minkowski sum of two convex polygons (both must be CCW)
std::vector<algo::Vec2> minkowski_sum(
    const std::vector<algo::Vec2>& a,
    const std::vector<algo::Vec2>& b);

} // namespace hola::geo
