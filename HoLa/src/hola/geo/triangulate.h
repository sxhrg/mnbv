// hola/geo/triangulate.h - Polygon triangulation utilities
#pragma once

#include "hola/algo/vec.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::geo {

using hola::f32;
using hola::i32;
using hola::u32;

// Ear clipping triangulation for simple polygons
// Input: polygon vertices in order (CCW = solid, CW = hole)
// Output: triangle indices (triplets)
Result<std::vector<u32>> triangulate_polygon(const std::vector<algo::Vec2>& polygon);

// Triangulate polygon with holes
// outer: CCW outer boundary
// holes: CW hole boundaries
Result<std::vector<u32>> triangulate_with_holes(
    const std::vector<algo::Vec2>& outer,
    const std::vector<std::vector<algo::Vec2>>& holes);

// Delaunay triangulation of a point set
struct Triangle {
    u32 a, b, c;
};
Result<std::vector<Triangle>> delaunay_triangulate(const std::vector<algo::Vec2>& points);

// Check if polygon is convex
bool is_convex(const std::vector<algo::Vec2>& polygon);

// Check polygon winding order (positive = CCW, negative = CW)
f32 polygon_area_signed(const std::vector<algo::Vec2>& polygon);

// Ensure CCW winding
void ensure_ccw(std::vector<algo::Vec2>& polygon);

} // namespace hola::geo
