// hola/geo/curve_fit.cpp - Curve fitting implementation
#include "hola/geo/curve_fit.h"
#include "hola/geo/curve.h"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hola::geo {

// ---- Helpers ----

static f32 point_line_dist(algo::Vec2 p, algo::Vec2 a, algo::Vec2 b) {
    algo::Vec2 ab = b - a;
    f32 len_sq = ab.length_sq();
    if (len_sq < 1e-12f) return p.distance(a);
    f32 t = (p - a).dot(ab) / len_sq;
    t = std::max(0.0f, std::min(1.0f, t));
    algo::Vec2 proj = a + ab * t;
    return p.distance(proj);
}

// Compute chord-length parameterization
static std::vector<f32> chord_length_parameterize(
    const std::vector<algo::Vec2>& pts, i32 first, i32 last)
{
    i32 n = last - first + 1;
    std::vector<f32> u(n, 0.0f);
    for (i32 i = 1; i < n; ++i) {
        u[i] = u[i - 1] + pts[first + i].distance(pts[first + i - 1]);
    }
    f32 total = u[n - 1];
    if (total > 1e-10f) {
        for (i32 i = 1; i < n; ++i) {
            u[i] /= total;
        }
    }
    return u;
}

// Compute left tangent at point index
static algo::Vec2 compute_left_tangent(const std::vector<algo::Vec2>& pts, i32 idx) {
    algo::Vec2 t = pts[idx + 1] - pts[idx];
    return t.normalize();
}

// Compute right tangent at point index
static algo::Vec2 compute_right_tangent(const std::vector<algo::Vec2>& pts, i32 idx) {
    algo::Vec2 t = pts[idx - 1] - pts[idx];
    return t.normalize();
}

// Compute center tangent at point index
static algo::Vec2 compute_center_tangent(const std::vector<algo::Vec2>& pts, i32 idx) {
    algo::Vec2 v1 = pts[idx - 1] - pts[idx];
    algo::Vec2 v2 = pts[idx] - pts[idx + 1];
    algo::Vec2 t = {(v1.x + v2.x) * 0.5f, (v1.y + v2.y) * 0.5f};
    return t.normalize();
}

// B0..B3: Bernstein basis functions
static f32 B0(f32 t) { f32 u = 1.0f - t; return u * u * u; }
static f32 B1(f32 t) { f32 u = 1.0f - t; return 3.0f * u * u * t; }
static f32 B2(f32 t) { f32 u = 1.0f - t; return 3.0f * u * t * t; }
static f32 B3(f32 t) { return t * t * t; }

// Fit a single cubic Bezier to points[first..last] with given tangents
static void fit_single_cubic(
    const std::vector<algo::Vec2>& pts,
    i32 first, i32 last,
    const std::vector<f32>& u,
    algo::Vec2 tan_l, algo::Vec2 tan_r,
    algo::Vec2 out_bezier[4])
{
    i32 n = last - first + 1;
    algo::Vec2 p0 = pts[first];
    algo::Vec2 p3 = pts[last];

    // Compute A matrix rows (for least squares)
    // A[i][0] = tan_l * B1(u[i])
    // A[i][1] = tan_r * B2(u[i])
    f32 c00 = 0, c01 = 0, c11 = 0;
    f32 x0 = 0, x1 = 0;

    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 a0 = tan_l * B1(u[i]);
        algo::Vec2 a1 = tan_r * B2(u[i]);

        c00 += a0.dot(a0);
        c01 += a0.dot(a1);
        c11 += a1.dot(a1);

        // diff = data point - Bernstein-weighted endpoints
        // P(t) = B0*P0 + B1*C1 + B2*C2 + B3*P3
        // where C1 = P0 + alpha_l*tan_l, C2 = P3 + alpha_r*tan_r
        // so diff = point - B0*P0 - B3*P3 (the part not involving alpha)
        // but C1 contributes B1*P0 and C2 contributes B2*P3 as base
        algo::Vec2 diff = pts[first + i]
            - p0 * (B0(u[i]) + B1(u[i]))
            - p3 * (B2(u[i]) + B3(u[i]));

        x0 += a0.dot(diff);
        x1 += a1.dot(diff);
    }

    // Solve 2x2 system
    f32 det = c00 * c11 - c01 * c01;
    f32 alpha_l, alpha_r;

    if (std::abs(det) < 1e-12f) {
        // Fallback: use 1/3 of chord length
        f32 dist = p0.distance(p3);
        alpha_l = dist / 3.0f;
        alpha_r = dist / 3.0f;
    } else {
        alpha_l = (c11 * x0 - c01 * x1) / det;
        alpha_r = (c00 * x1 - c01 * x0) / det;
    }

    // If alpha is negative or zero, use heuristic
    f32 seg_len = p0.distance(p3);
    f32 epsilon = 1e-6f * seg_len;

    if (alpha_l < epsilon || alpha_r < epsilon) {
        alpha_l = seg_len / 3.0f;
        alpha_r = seg_len / 3.0f;
    }

    out_bezier[0] = p0;
    out_bezier[1] = p0 + tan_l * alpha_l;
    out_bezier[2] = p3 + tan_r * alpha_r;
    out_bezier[3] = p3;
}

// Compute max error and split point
static f32 compute_max_error(
    const std::vector<algo::Vec2>& pts,
    i32 first, i32 last,
    const algo::Vec2 bezier[4],
    const std::vector<f32>& u,
    i32& split_point)
{
    f32 max_dist = 0.0f;
    split_point = (first + last) / 2;

    i32 n = last - first + 1;
    for (i32 i = 1; i < n - 1; ++i) {
        algo::Vec2 p = eval_cubic(bezier[0], bezier[1], bezier[2], bezier[3], u[i]);
        f32 dist = (pts[first + i] - p).length_sq();
        if (dist > max_dist) {
            max_dist = dist;
            split_point = first + i;
        }
    }
    return std::sqrt(max_dist);
}

// Recursive fitting (Philip Schneider's algorithm)
static void fit_cubic_recursive(
    const std::vector<algo::Vec2>& pts,
    i32 first, i32 last,
    algo::Vec2 tan_l, algo::Vec2 tan_r,
    f32 tolerance,
    FitResult& result)
{
    i32 n = last - first + 1;

    // Degenerate: 2 points -> straight line as cubic
    if (n == 2) {
        f32 dist = pts[first].distance(pts[last]) / 3.0f;
        result.control_points.push_back(pts[first]);
        result.control_points.push_back(pts[first] + tan_l * dist);
        result.control_points.push_back(pts[last] + tan_r * dist);
        result.control_points.push_back(pts[last]);
        result.segment_count++;
        return;
    }

    // Parameterize
    auto u = chord_length_parameterize(pts, first, last);

    // Fit
    algo::Vec2 bezier[4];
    fit_single_cubic(pts, first, last, u, tan_l, tan_r, bezier);

    // Check error
    i32 split_point = 0;
    f32 err = compute_max_error(pts, first, last, bezier, u, split_point);

    if (err < tolerance) {
        result.control_points.push_back(bezier[0]);
        result.control_points.push_back(bezier[1]);
        result.control_points.push_back(bezier[2]);
        result.control_points.push_back(bezier[3]);
        result.segment_count++;
        result.max_error = std::max(result.max_error, err);
        return;
    }

    // Try reparameterization (Newton-Raphson) once
    // For simplicity, just split at the point of max error
    if (split_point == first) split_point = first + 1;
    if (split_point == last) split_point = last - 1;

    algo::Vec2 tan_center = compute_center_tangent(pts, split_point);

    fit_cubic_recursive(pts, first, split_point, tan_l, tan_center, tolerance, result);
    fit_cubic_recursive(pts, split_point, last, -tan_center, tan_r, tolerance, result);
}

// ---- Public API ----

Result<FitResult> fit_cubic_bezier(
    const std::vector<algo::Vec2>& points,
    f32 tolerance)
{
    if (points.size() < 2) {
        return Status::invalid_argument("Need at least 2 points for curve fitting", "geo");
    }

    FitResult result;
    i32 last = static_cast<i32>(points.size()) - 1;

    algo::Vec2 tan_l = compute_left_tangent(points, 0);
    algo::Vec2 tan_r = compute_right_tangent(points, last);

    fit_cubic_recursive(points, 0, last, tan_l, tan_r, tolerance, result);

    return result;
}

Path fit_result_to_path(const FitResult& result) {
    Path p;
    if (result.control_points.empty()) return p;

    p.move_to(result.control_points[0].x, result.control_points[0].y);

    for (i32 i = 0; i < static_cast<i32>(result.control_points.size()); i += 4) {
        if (i + 3 >= static_cast<i32>(result.control_points.size())) break;
        // If not the first segment, the start point should match previous end
        if (i > 0) {
            // Segments share endpoints; skip move_to for continuity
        }
        const auto& c1 = result.control_points[i + 1];
        const auto& c2 = result.control_points[i + 2];
        const auto& p1 = result.control_points[i + 3];
        p.cubic_to(c1.x, c1.y, c2.x, c2.y, p1.x, p1.y);
    }

    return p;
}

// ---- Chaikin's corner cutting ----

std::vector<algo::Vec2> smooth_chaikin(
    const std::vector<algo::Vec2>& points,
    i32 iterations)
{
    if (points.size() < 2 || iterations <= 0) return points;

    std::vector<algo::Vec2> current = points;

    for (i32 iter = 0; iter < iterations; ++iter) {
        std::vector<algo::Vec2> next;
        next.reserve(current.size() * 2);

        // Keep first point
        next.push_back(current.front());

        for (i32 i = 0; i < static_cast<i32>(current.size()) - 1; ++i) {
            algo::Vec2 a = current[i];
            algo::Vec2 b = current[i + 1];
            // Q = 3/4 * a + 1/4 * b
            next.push_back(a * 0.75f + b * 0.25f);
            // R = 1/4 * a + 3/4 * b
            next.push_back(a * 0.25f + b * 0.75f);
        }

        // Keep last point
        next.push_back(current.back());

        current = std::move(next);
    }

    return current;
}

// ---- Ramer-Douglas-Peucker simplification ----

static void rdp_recursive(
    const std::vector<algo::Vec2>& pts,
    i32 first, i32 last,
    f32 epsilon,
    std::vector<bool>& keep)
{
    if (last <= first + 1) return;

    f32 max_dist = 0.0f;
    i32 max_idx = first;

    algo::Vec2 a = pts[first];
    algo::Vec2 b = pts[last];

    for (i32 i = first + 1; i < last; ++i) {
        f32 d = point_line_dist(pts[i], a, b);
        if (d > max_dist) {
            max_dist = d;
            max_idx = i;
        }
    }

    if (max_dist > epsilon) {
        keep[max_idx] = true;
        rdp_recursive(pts, first, max_idx, epsilon, keep);
        rdp_recursive(pts, max_idx, last, epsilon, keep);
    }
}

std::vector<algo::Vec2> simplify_rdp(
    const std::vector<algo::Vec2>& points,
    f32 epsilon)
{
    i32 n = static_cast<i32>(points.size());
    if (n < 3) return points;

    std::vector<bool> keep(n, false);
    keep[0] = true;
    keep[n - 1] = true;

    rdp_recursive(points, 0, n - 1, epsilon, keep);

    std::vector<algo::Vec2> result;
    for (i32 i = 0; i < n; ++i) {
        if (keep[i]) result.push_back(points[i]);
    }
    return result;
}

// ---- Curvature computation (Menger curvature) ----

std::vector<f32> compute_curvature(const std::vector<algo::Vec2>& points) {
    i32 n = static_cast<i32>(points.size());
    std::vector<f32> curvature(n, 0.0f);

    for (i32 i = 1; i < n - 1; ++i) {
        algo::Vec2 a = points[i - 1];
        algo::Vec2 b = points[i];
        algo::Vec2 c = points[i + 1];

        // Menger curvature = 2 * |cross(b-a, c-a)| / (|b-a| * |c-a| * |c-b|)
        algo::Vec2 ab = b - a;
        algo::Vec2 ac = c - a;
        f32 cross_val = ab.x * ac.y - ab.y * ac.x;

        f32 lab = ab.length();
        f32 lac = ac.length();
        f32 lbc = (c - b).length();

        f32 denom = lab * lac * lbc;
        if (denom > 1e-10f) {
            curvature[i] = 2.0f * std::abs(cross_val) / denom;
        }
    }

    return curvature;
}

// ---- Uniform resampling ----

std::vector<algo::Vec2> resample_uniform(
    const std::vector<algo::Vec2>& points,
    f32 spacing)
{
    if (points.size() < 2 || spacing <= 0.0f) return points;

    // Compute cumulative arc lengths
    i32 n = static_cast<i32>(points.size());
    std::vector<f32> arc(n, 0.0f);
    for (i32 i = 1; i < n; ++i) {
        arc[i] = arc[i - 1] + points[i].distance(points[i - 1]);
    }
    f32 total = arc[n - 1];
    if (total < 1e-10f) return {points[0]};

    std::vector<algo::Vec2> result;
    result.push_back(points[0]);

    f32 target = spacing;
    i32 seg = 0;

    while (target < total) {
        // Advance segment index
        while (seg < n - 2 && arc[seg + 1] < target) {
            ++seg;
        }

        // Interpolate within segment [seg, seg+1]
        f32 seg_start = arc[seg];
        f32 seg_end = arc[seg + 1];
        f32 seg_len = seg_end - seg_start;

        f32 t = 0.0f;
        if (seg_len > 1e-10f) {
            t = (target - seg_start) / seg_len;
        }

        result.push_back(points[seg].lerp(points[seg + 1], t));
        target += spacing;
    }

    // Always include last point
    result.push_back(points[n - 1]);

    return result;
}

} // namespace hola::geo
