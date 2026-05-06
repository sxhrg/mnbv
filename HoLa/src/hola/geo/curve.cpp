// hola/geo/curve.cpp - Bezier curve utilities implementation
#include "hola/geo/curve.h"
#include <cmath>
#include <algorithm>

namespace hola::geo {

algo::Vec2 eval_quadratic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, f32 t) {
    f32 u = 1.0f - t;
    return p0 * (u * u) + p1 * (2.0f * u * t) + p2 * (t * t);
}

algo::Vec2 eval_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, f32 t) {
    f32 u = 1.0f - t;
    f32 uu = u * u;
    f32 tt = t * t;
    return p0 * (uu * u) + p1 * (3.0f * uu * t) + p2 * (3.0f * u * tt) + p3 * (tt * t);
}

algo::Vec2 cubic_tangent(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, f32 t) {
    f32 u = 1.0f - t;
    // derivative: 3(1-t)^2(p1-p0) + 6(1-t)t(p2-p1) + 3t^2(p3-p2)
    return (p1 - p0) * (3.0f * u * u) + (p2 - p1) * (6.0f * u * t) + (p3 - p2) * (3.0f * t * t);
}

void split_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, f32 t,
                 algo::Vec2 out_left[4], algo::Vec2 out_right[4]) {
    // de Casteljau
    algo::Vec2 p01 = p0.lerp(p1, t);
    algo::Vec2 p12 = p1.lerp(p2, t);
    algo::Vec2 p23 = p2.lerp(p3, t);
    algo::Vec2 p012 = p01.lerp(p12, t);
    algo::Vec2 p123 = p12.lerp(p23, t);
    algo::Vec2 p0123 = p012.lerp(p123, t);

    out_left[0] = p0;
    out_left[1] = p01;
    out_left[2] = p012;
    out_left[3] = p0123;

    out_right[0] = p0123;
    out_right[1] = p123;
    out_right[2] = p23;
    out_right[3] = p3;
}

f32 cubic_arc_length(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3, i32 subdivisions) {
    f32 length = 0.0f;
    algo::Vec2 prev = p0;
    for (i32 i = 1; i <= subdivisions; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(subdivisions);
        algo::Vec2 cur = eval_cubic(p0, p1, p2, p3, t);
        length += prev.distance(cur);
        prev = cur;
    }
    return length;
}

static void flatten_cubic_recursive(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3,
                                    std::vector<algo::Vec2>& out, f32 tolerance, i32 depth) {
    if (depth > 16) {
        out.push_back(p3);
        return;
    }

    // Flatness test: max distance of control points from the line p0->p3
    algo::Vec2 d = p3 - p0;
    f32 d_len_sq = d.length_sq();

    f32 d1, d2;
    if (d_len_sq < 1e-12f) {
        d1 = (p1 - p0).length_sq();
        d2 = (p2 - p0).length_sq();
    } else {
        // Distance of p1 from line p0-p3
        f32 cross1 = (p1.x - p0.x) * d.y - (p1.y - p0.y) * d.x;
        f32 cross2 = (p2.x - p0.x) * d.y - (p2.y - p0.y) * d.x;
        d1 = (cross1 * cross1) / d_len_sq;
        d2 = (cross2 * cross2) / d_len_sq;
    }

    f32 tol_sq = tolerance * tolerance;
    if (d1 <= tol_sq && d2 <= tol_sq) {
        out.push_back(p3);
        return;
    }

    // Subdivide at midpoint
    algo::Vec2 left[4], right[4];
    split_cubic(p0, p1, p2, p3, 0.5f, left, right);
    flatten_cubic_recursive(left[0], left[1], left[2], left[3], out, tolerance, depth + 1);
    flatten_cubic_recursive(right[0], right[1], right[2], right[3], out, tolerance, depth + 1);
}

void flatten_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3,
                   std::vector<algo::Vec2>& out, f32 tolerance) {
    out.push_back(p0);
    flatten_cubic_recursive(p0, p1, p2, p3, out, tolerance, 0);
}

static void flatten_quadratic_recursive(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2,
                                        std::vector<algo::Vec2>& out, f32 tolerance, i32 depth) {
    if (depth > 16) {
        out.push_back(p2);
        return;
    }

    // Flatness: distance of control point from midpoint of p0-p2
    algo::Vec2 mid = (p0 + p2) * 0.5f;
    f32 dist_sq = (p1 - mid).length_sq();
    f32 tol_sq = tolerance * tolerance;

    if (dist_sq <= tol_sq) {
        out.push_back(p2);
        return;
    }

    // de Casteljau split at 0.5
    algo::Vec2 p01 = p0.lerp(p1, 0.5f);
    algo::Vec2 p12 = p1.lerp(p2, 0.5f);
    algo::Vec2 p012 = p01.lerp(p12, 0.5f);

    flatten_quadratic_recursive(p0, p01, p012, out, tolerance, depth + 1);
    flatten_quadratic_recursive(p012, p12, p2, out, tolerance, depth + 1);
}

void flatten_quadratic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2,
                       std::vector<algo::Vec2>& out, f32 tolerance) {
    out.push_back(p0);
    flatten_quadratic_recursive(p0, p1, p2, out, tolerance, 0);
}

f32 nearest_point_on_cubic(algo::Vec2 p0, algo::Vec2 p1, algo::Vec2 p2, algo::Vec2 p3,
                           algo::Vec2 point, i32 iterations) {
    // Coarse search
    f32 best_t = 0.0f;
    f32 best_dist_sq = (p0 - point).length_sq();

    i32 coarse_steps = std::max(iterations, 4);
    for (i32 i = 0; i <= coarse_steps; ++i) {
        f32 t = static_cast<f32>(i) / static_cast<f32>(coarse_steps);
        algo::Vec2 p = eval_cubic(p0, p1, p2, p3, t);
        f32 dist_sq = (p - point).length_sq();
        if (dist_sq < best_dist_sq) {
            best_dist_sq = dist_sq;
            best_t = t;
        }
    }

    // Refine with binary-style narrowing
    f32 step = 1.0f / static_cast<f32>(coarse_steps);
    for (i32 iter = 0; iter < iterations; ++iter) {
        step *= 0.5f;
        f32 t_lo = std::max(0.0f, best_t - step);
        f32 t_hi = std::min(1.0f, best_t + step);

        algo::Vec2 p_lo = eval_cubic(p0, p1, p2, p3, t_lo);
        algo::Vec2 p_hi = eval_cubic(p0, p1, p2, p3, t_hi);
        f32 d_lo = (p_lo - point).length_sq();
        f32 d_hi = (p_hi - point).length_sq();

        if (d_lo < best_dist_sq) {
            best_dist_sq = d_lo;
            best_t = t_lo;
        }
        if (d_hi < best_dist_sq) {
            best_dist_sq = d_hi;
            best_t = t_hi;
        }
    }

    return best_t;
}

} // namespace hola::geo
