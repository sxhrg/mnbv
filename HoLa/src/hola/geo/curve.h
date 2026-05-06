// hola/geo/curve.h - Bezier curve utilities
#pragma once

#include "hola/algo/vec.h"
#include "hola/core/types.h"
#include <vector>

namespace hola::geo {

using hola::f32;
using hola::i32;

// Evaluate quadratic bezier at t
algo::Vec2 eval_quadratic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, f32 t);

// Evaluate cubic bezier at t
algo::Vec2 eval_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, f32 t);

// Tangent (derivative) of cubic bezier at t
algo::Vec2 cubic_tangent(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, f32 t);

// Split cubic bezier at t (de Casteljau), returns left[4] and right[4] sharing split point
void split_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, f32 t,
                 algo::Vec2 out_left[4], algo::Vec2 out_right[4]);

// Approximate arc length of cubic bezier
f32 cubic_arc_length(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, i32 subdivisions = 32);

// Flatten cubic bezier to line segments (adaptive subdivision)
void flatten_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3,
                   std::vector<algo::Vec2>& out, f32 tolerance = 0.25f);

// Flatten quadratic bezier
void flatten_quadratic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2,
                       std::vector<algo::Vec2>& out, f32 tolerance = 0.25f);

// Nearest point on cubic bezier to a given point (returns t parameter)
f32 nearest_point_on_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3,
                           algo::Vec2 point, i32 iterations = 16);

} // namespace hola::geo
