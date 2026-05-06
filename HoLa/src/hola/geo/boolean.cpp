// hola/geo/boolean.cpp - Path boolean operations implementation
#include "hola/geo/boolean.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <limits>

namespace hola::geo {

// ---- Helper: extract polygon vertices from a flattened closed path ----

static std::vector<algo::Vec2> extract_polygon(const Path& path) {
    std::vector<algo::Vec2> poly;
    const auto& cmds = path.commands();
    const auto& pts = path.points();
    i32 pt_idx = 0;

    for (auto cmd : cmds) {
        switch (cmd) {
        case PathCmd::MoveTo:
            poly.push_back(pts[pt_idx++]);
            break;
        case PathCmd::LineTo:
            poly.push_back(pts[pt_idx++]);
            break;
        case PathCmd::QuadTo:
            pt_idx += 2;
            break;
        case PathCmd::CubicTo:
            pt_idx += 3;
            break;
        case PathCmd::Close:
            break;
        }
    }

    // Remove duplicate closing vertex if present
    if (poly.size() >= 2 && poly.front() == poly.back()) {
        poly.pop_back();
    }

    return poly;
}

static Path polygon_to_path(const std::vector<algo::Vec2>& poly) {
    Path p;
    if (poly.empty()) return p;
    p.move_to(poly[0].x, poly[0].y);
    for (i32 i = 1; i < static_cast<i32>(poly.size()); ++i) {
        p.line_to(poly[i].x, poly[i].y);
    }
    p.close();
    return p;
}

// ---- Cross product helper ----

static f32 cross2d(algo::Vec2 o, algo::Vec2 a, algo::Vec2 b) {
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

// ---- Point-in-polygon (winding number) on raw vertices ----

bool point_in_polygon(const std::vector<algo::Vec2>& poly, algo::Vec2 point) {
    if (poly.size() < 3) return false;

    i32 winding = 0;
    i32 n = static_cast<i32>(poly.size());

    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 a = poly[i];
        algo::Vec2 b = poly[(i + 1) % n];

        if (a.y <= point.y) {
            if (b.y > point.y) {
                f32 cross = (b.x - a.x) * (point.y - a.y) - (point.x - a.x) * (b.y - a.y);
                if (cross > 0.0f) ++winding;
            }
        } else {
            if (b.y <= point.y) {
                f32 cross = (b.x - a.x) * (point.y - a.y) - (point.x - a.x) * (b.y - a.y);
                if (cross < 0.0f) --winding;
            }
        }
    }

    return winding != 0;
}

bool point_in_path(const Path& flattened_path, algo::Vec2 point) {
    auto poly = extract_polygon(flattened_path);
    return point_in_polygon(poly, point);
}

// ---- Signed area (shoelace formula) ----

f32 signed_area(const Path& flattened_path) {
    auto poly = extract_polygon(flattened_path);
    if (poly.size() < 3) return 0.0f;

    f32 area = 0.0f;
    i32 n = static_cast<i32>(poly.size());
    for (i32 i = 0; i < n; ++i) {
        const auto& a = poly[i];
        const auto& b = poly[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
    }
    return area * 0.5f;
}

// ---- Segment-segment intersection ----

static bool segments_intersect(
    algo::Vec2 p1, algo::Vec2 p2,
    algo::Vec2 p3, algo::Vec2 p4,
    f32& t, f32& u, algo::Vec2& intersection)
{
    f32 dx1 = p2.x - p1.x, dy1 = p2.y - p1.y;
    f32 dx2 = p4.x - p3.x, dy2 = p4.y - p3.y;

    f32 denom = dx1 * dy2 - dy1 * dx2;
    if (std::abs(denom) < 1e-10f) return false; // parallel

    f32 dx3 = p3.x - p1.x, dy3 = p3.y - p1.y;
    t = (dx3 * dy2 - dy3 * dx2) / denom;
    u = (dx3 * dy1 - dy3 * dx1) / denom;

    if (t >= -1e-7f && t <= 1.0f + 1e-7f && u >= -1e-7f && u <= 1.0f + 1e-7f) {
        t = std::max(0.0f, std::min(1.0f, t));
        u = std::max(0.0f, std::min(1.0f, u));
        intersection = {p1.x + t * dx1, p1.y + t * dy1};
        return true;
    }
    return false;
}

// ---- Compute all intersection points between two polygons ----

struct IntersectionPoint {
    algo::Vec2 pos;
    i32 edge_a;   // edge index in polygon A
    f32 t_a;      // parameter along edge A
    i32 edge_b;   // edge index in polygon B
    f32 t_b;      // parameter along edge B
};

static std::vector<IntersectionPoint> find_all_intersections(
    const std::vector<algo::Vec2>& a,
    const std::vector<algo::Vec2>& b)
{
    std::vector<IntersectionPoint> result;
    i32 na = static_cast<i32>(a.size());
    i32 nb = static_cast<i32>(b.size());

    for (i32 i = 0; i < na; ++i) {
        for (i32 j = 0; j < nb; ++j) {
            f32 t, u;
            algo::Vec2 ip;
            if (segments_intersect(a[i], a[(i + 1) % na], b[j], b[(j + 1) % nb], t, u, ip)) {
                // Avoid duplicate intersections at exact endpoints
                bool dup = false;
                for (const auto& existing : result) {
                    if ((existing.pos - ip).length_sq() < 1e-8f) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    result.push_back({ip, i, t, j, u});
                }
            }
        }
    }
    return result;
}

// ---- Build polygon with intersection points inserted ----

struct AnnotatedVertex {
    algo::Vec2 pos;
    bool is_intersection = false;
    i32 intersection_idx = -1; // index into intersections array
};

static std::vector<AnnotatedVertex> build_annotated(
    const std::vector<algo::Vec2>& poly,
    const std::vector<IntersectionPoint>& intersections,
    bool is_a) // true = polygon A, false = polygon B
{
    i32 n = static_cast<i32>(poly.size());
    std::vector<AnnotatedVertex> result;

    for (i32 i = 0; i < n; ++i) {
        result.push_back({poly[i], false, -1});

        // Collect intersections on this edge, sorted by parameter
        struct EdgeInt {
            f32 t;
            i32 idx;
        };
        std::vector<EdgeInt> edge_ints;
        for (i32 k = 0; k < static_cast<i32>(intersections.size()); ++k) {
            const auto& ip = intersections[k];
            i32 edge = is_a ? ip.edge_a : ip.edge_b;
            f32 t = is_a ? ip.t_a : ip.t_b;
            if (edge == i && t > 1e-6f && t < 1.0f - 1e-6f) {
                edge_ints.push_back({t, k});
            }
        }
        std::sort(edge_ints.begin(), edge_ints.end(),
                  [](const EdgeInt& a, const EdgeInt& b) { return a.t < b.t; });

        for (const auto& ei : edge_ints) {
            result.push_back({intersections[ei.idx].pos, true, ei.idx});
        }
    }

    return result;
}

// ---- Improved boolean via Weiler-Atherton style tracing ----

static std::vector<algo::Vec2> trace_boolean(
    const std::vector<algo::Vec2>& poly_a,
    const std::vector<algo::Vec2>& poly_b,
    BoolOp op)
{
    auto intersections = find_all_intersections(poly_a, poly_b);

    // No intersections: check containment
    if (intersections.empty()) {
        bool a_in_b = point_in_polygon(poly_b, poly_a[0]);
        bool b_in_a = point_in_polygon(poly_a, poly_b[0]);

        switch (op) {
        case BoolOp::Intersect:
            if (a_in_b) return poly_a;
            if (b_in_a) return poly_b;
            return {}; // disjoint
        case BoolOp::Union:
            if (a_in_b) return poly_b;
            if (b_in_a) return poly_a;
            return {}; // disjoint, caller handles
        case BoolOp::Subtract:
            if (a_in_b) return {}; // A entirely inside B
            if (b_in_a) return {}; // hole, simplified
            return poly_a; // disjoint
        case BoolOp::Xor:
            return {}; // handled at higher level
        }
        return {};
    }

    // Build annotated vertex lists
    auto ann_a = build_annotated(poly_a, intersections, true);
    auto ann_b = build_annotated(poly_b, intersections, false);

    // Classify intersection points as entering or exiting
    // For Union: we trace outside of both polygons
    // For Intersect: we trace inside of both polygons
    // For Subtract: we trace outside B when on A, inside A when on B

    // Determine entering/exiting for each intersection on polygon A
    std::vector<bool> entering_a(intersections.size());
    for (i32 k = 0; k < static_cast<i32>(intersections.size()); ++k) {
        // Check if the edge of A is entering B at this intersection
        const auto& ip = intersections[k];
        i32 na = static_cast<i32>(poly_a.size());
        algo::Vec2 a_dir = poly_a[(ip.edge_a + 1) % na] - poly_a[ip.edge_a];
        // Normal of B's edge at intersection
        i32 nb = static_cast<i32>(poly_b.size());
        algo::Vec2 b_edge = poly_b[(ip.edge_b + 1) % nb] - poly_b[ip.edge_b];
        algo::Vec2 b_normal = {-b_edge.y, b_edge.x}; // left normal

        // If a_dir dot b_normal > 0, A is entering B
        entering_a[k] = (a_dir.dot(b_normal) > 0.0f);
    }

    // Trace the result polygon
    std::vector<bool> visited(intersections.size(), false);
    std::vector<algo::Vec2> result;

    for (i32 start_k = 0; start_k < static_cast<i32>(intersections.size()); ++start_k) {
        if (visited[start_k]) continue;

        // Determine which intersection to start from based on operation
        bool should_start = false;
        switch (op) {
        case BoolOp::Union:
            should_start = !entering_a[start_k]; // start at exiting (going outside B)
            break;
        case BoolOp::Intersect:
            should_start = entering_a[start_k]; // start at entering (going inside B)
            break;
        case BoolOp::Subtract:
            should_start = !entering_a[start_k]; // start at exiting B
            break;
        default:
            should_start = true;
            break;
        }
        if (!should_start) continue;

        std::vector<algo::Vec2> contour;
        i32 current_k = start_k;
        bool on_a = true; // start tracing on polygon A
        i32 safety = static_cast<i32>(ann_a.size() + ann_b.size()) * 2;

        do {
            if (safety-- <= 0) break;
            visited[current_k] = true;

            const auto& ann = on_a ? ann_a : ann_b;

            // Find current intersection in annotated list
            i32 pos = -1;
            for (i32 i = 0; i < static_cast<i32>(ann.size()); ++i) {
                if (ann[i].is_intersection && ann[i].intersection_idx == current_k) {
                    pos = i;
                    break;
                }
            }
            if (pos < 0) break;

            // Walk along current polygon until next intersection
            i32 ann_size = static_cast<i32>(ann.size());
            i32 next_pos = (pos + 1) % ann_size;
            i32 walk_safety = ann_size + 1;

            while (walk_safety-- > 0) {
                contour.push_back(ann[next_pos].pos);
                if (ann[next_pos].is_intersection) {
                    current_k = ann[next_pos].intersection_idx;
                    on_a = !on_a; // switch polygon
                    break;
                }
                next_pos = (next_pos + 1) % ann_size;
            }

        } while (current_k != start_k);

        if (contour.size() >= 3 && contour.size() > result.size()) {
            result = contour;
        }
    }

    return result;
}

// ---- Sutherland-Hodgman polygon clipping (kept for Intersect) ----

static std::vector<algo::Vec2> clip_polygon_by_edge(
    const std::vector<algo::Vec2>& poly,
    algo::Vec2 edge_a, algo::Vec2 edge_b)
{
    if (poly.empty()) return {};

    std::vector<algo::Vec2> output;
    i32 n = static_cast<i32>(poly.size());

    auto is_inside = [&](algo::Vec2 p) -> bool {
        return (edge_b.x - edge_a.x) * (p.y - edge_a.y) -
               (edge_b.y - edge_a.y) * (p.x - edge_a.x) >= 0.0f;
    };

    auto intersect = [&](algo::Vec2 p0, algo::Vec2 p1) -> algo::Vec2 {
        f32 a1 = p1.y - p0.y;
        f32 b1 = p0.x - p1.x;
        f32 c1 = a1 * p0.x + b1 * p0.y;

        f32 a2 = edge_b.y - edge_a.y;
        f32 b2 = edge_a.x - edge_b.x;
        f32 c2 = a2 * edge_a.x + b2 * edge_a.y;

        f32 det = a1 * b2 - a2 * b1;
        if (std::abs(det) < 1e-10f) return p0;
        return {(c1 * b2 - c2 * b1) / det, (a1 * c2 - a2 * c1) / det};
    };

    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 current = poly[i];
        algo::Vec2 next = poly[(i + 1) % n];

        bool cur_in = is_inside(current);
        bool nxt_in = is_inside(next);

        if (cur_in) {
            output.push_back(current);
            if (!nxt_in) {
                output.push_back(intersect(current, next));
            }
        } else if (nxt_in) {
            output.push_back(intersect(current, next));
        }
    }

    return output;
}

static std::vector<algo::Vec2> sutherland_hodgman(
    const std::vector<algo::Vec2>& subject,
    const std::vector<algo::Vec2>& clip)
{
    if (subject.empty() || clip.empty()) return {};

    std::vector<algo::Vec2> output = subject;
    i32 clip_n = static_cast<i32>(clip.size());

    for (i32 i = 0; i < clip_n; ++i) {
        if (output.empty()) break;
        output = clip_polygon_by_edge(output, clip[i], clip[(i + 1) % clip_n]);
    }

    return output;
}

// ---- Path boolean ----

Result<Path> path_boolean(const Path& a, const Path& b, BoolOp op) {
    auto poly_a = extract_polygon(a);
    auto poly_b = extract_polygon(b);

    if (poly_a.size() < 3 || poly_b.size() < 3) {
        return Status::invalid_argument("Both paths must have at least 3 vertices", "geo");
    }

    switch (op) {
    case BoolOp::Intersect: {
        // Try Weiler-Atherton style first
        auto result = trace_boolean(poly_a, poly_b, BoolOp::Intersect);
        if (result.size() >= 3) {
            return polygon_to_path(result);
        }
        // Fallback to Sutherland-Hodgman
        result = sutherland_hodgman(poly_a, poly_b);
        if (result.size() < 3) {
            return Status::failed_precondition("Intersection produced empty polygon", "geo");
        }
        return polygon_to_path(result);
    }
    case BoolOp::Union: {
        auto result = trace_boolean(poly_a, poly_b, BoolOp::Union);
        if (result.size() >= 3) {
            return polygon_to_path(result);
        }

        // Fallback: check containment
        bool a_in_b = point_in_polygon(poly_b, poly_a[0]);
        bool b_in_a = point_in_polygon(poly_a, poly_b[0]);
        if (a_in_b) return polygon_to_path(poly_b);
        if (b_in_a) return polygon_to_path(poly_a);

        // Disjoint: return both as separate subpaths
        Path combined;
        combined.move_to(poly_a[0].x, poly_a[0].y);
        for (i32 i = 1; i < static_cast<i32>(poly_a.size()); ++i) {
            combined.line_to(poly_a[i].x, poly_a[i].y);
        }
        combined.close();
        combined.move_to(poly_b[0].x, poly_b[0].y);
        for (i32 i = 1; i < static_cast<i32>(poly_b.size()); ++i) {
            combined.line_to(poly_b[i].x, poly_b[i].y);
        }
        combined.close();
        return combined;
    }
    case BoolOp::Subtract: {
        auto result = trace_boolean(poly_a, poly_b, BoolOp::Subtract);
        if (result.size() >= 3) {
            return polygon_to_path(result);
        }

        // Fallback
        bool a_in_b = point_in_polygon(poly_b, poly_a[0]);
        if (a_in_b) {
            return Status::failed_precondition("Subtraction produced empty polygon", "geo");
        }
        bool b_in_a = point_in_polygon(poly_a, poly_b[0]);
        if (!b_in_a) {
            // Disjoint: A unchanged
            return polygon_to_path(poly_a);
        }

        return Status::failed_precondition("Subtraction produced empty polygon", "geo");
    }
    case BoolOp::Xor: {
        auto ab = path_boolean(a, b, BoolOp::Subtract);
        auto ba = path_boolean(b, a, BoolOp::Subtract);

        if (!ab.ok() && !ba.ok()) {
            return Status::failed_precondition("XOR produced empty result", "geo");
        }

        Path result;
        if (ab.ok()) {
            const auto& cmds = ab.value().commands();
            const auto& pts = ab.value().points();
            i32 pi = 0;
            for (auto cmd : cmds) {
                switch (cmd) {
                case PathCmd::MoveTo: result.move_to(pts[pi].x, pts[pi].y); pi++; break;
                case PathCmd::LineTo: result.line_to(pts[pi].x, pts[pi].y); pi++; break;
                case PathCmd::Close: result.close(); break;
                default: break;
                }
            }
        }
        if (ba.ok()) {
            const auto& cmds = ba.value().commands();
            const auto& pts = ba.value().points();
            i32 pi = 0;
            for (auto cmd : cmds) {
                switch (cmd) {
                case PathCmd::MoveTo: result.move_to(pts[pi].x, pts[pi].y); pi++; break;
                case PathCmd::LineTo: result.line_to(pts[pi].x, pts[pi].y); pi++; break;
                case PathCmd::Close: result.close(); break;
                default: break;
                }
            }
        }

        if (result.empty()) {
            return Status::failed_precondition("XOR produced empty result", "geo");
        }
        return result;
    }
    }

    return Status::internal("Unknown boolean operation", "geo");
}

// ---- Offset path ----

Result<Path> offset_path(const Path& flattened_path, f32 distance) {
    auto poly = extract_polygon(flattened_path);
    if (poly.size() < 3) {
        return Status::invalid_argument("Path must have at least 3 vertices", "geo");
    }

    i32 n = static_cast<i32>(poly.size());
    std::vector<algo::Vec2> offset_pts(n);

    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 prev = poly[(i - 1 + n) % n];
        algo::Vec2 curr = poly[i];
        algo::Vec2 next = poly[(i + 1) % n];

        algo::Vec2 e1 = curr - prev;
        algo::Vec2 e2 = next - curr;

        algo::Vec2 n1 = algo::Vec2{-e1.y, e1.x}.normalize();
        algo::Vec2 n2 = algo::Vec2{-e2.y, e2.x}.normalize();

        algo::Vec2 miter = (n1 + n2);
        f32 miter_len_sq = miter.length_sq();

        if (miter_len_sq < 1e-10f) {
            offset_pts[i] = curr + n1 * distance;
        } else {
            miter = miter * (1.0f / std::sqrt(miter_len_sq));
            f32 cos_half = miter.dot(n1);
            if (std::abs(cos_half) < 0.1f) {
                offset_pts[i] = curr + n1 * distance;
            } else {
                offset_pts[i] = curr + miter * (distance / cos_half);
            }
        }
    }

    return polygon_to_path(offset_pts);
}

// ---- Convex hull (Andrew's monotone chain) ----

std::vector<algo::Vec2> convex_hull(const std::vector<algo::Vec2>& points) {
    i32 n = static_cast<i32>(points.size());
    if (n < 3) return points;

    // Sort by x, then by y
    std::vector<algo::Vec2> sorted = points;
    std::sort(sorted.begin(), sorted.end(), [](const algo::Vec2& a, const algo::Vec2& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });

    // Remove duplicates
    sorted.erase(std::unique(sorted.begin(), sorted.end(),
        [](const algo::Vec2& a, const algo::Vec2& b) {
            return std::abs(a.x - b.x) < 1e-10f && std::abs(a.y - b.y) < 1e-10f;
        }), sorted.end());

    n = static_cast<i32>(sorted.size());
    if (n < 3) return sorted;

    std::vector<algo::Vec2> hull(2 * n);
    i32 k = 0;

    // Build lower hull
    for (i32 i = 0; i < n; ++i) {
        while (k >= 2 && cross2d(hull[k - 2], hull[k - 1], sorted[i]) <= 0.0f) {
            --k;
        }
        hull[k++] = sorted[i];
    }

    // Build upper hull
    i32 lower_size = k + 1;
    for (i32 i = n - 2; i >= 0; --i) {
        while (k >= lower_size && cross2d(hull[k - 2], hull[k - 1], sorted[i]) <= 0.0f) {
            --k;
        }
        hull[k++] = sorted[i];
    }

    hull.resize(k - 1); // remove last point (duplicate of first)
    return hull;
}

// ---- Minkowski sum of two convex polygons ----

std::vector<algo::Vec2> minkowski_sum(
    const std::vector<algo::Vec2>& a,
    const std::vector<algo::Vec2>& b)
{
    if (a.empty() || b.empty()) return {};

    i32 na = static_cast<i32>(a.size());
    i32 nb = static_cast<i32>(b.size());

    // Find bottom-most (then left-most) vertex in each polygon
    i32 start_a = 0, start_b = 0;
    for (i32 i = 1; i < na; ++i) {
        if (a[i].y < a[start_a].y || (a[i].y == a[start_a].y && a[i].x < a[start_a].x)) {
            start_a = i;
        }
    }
    for (i32 i = 1; i < nb; ++i) {
        if (b[i].y < b[start_b].y || (b[i].y == b[start_b].y && b[i].x < b[start_b].x)) {
            start_b = i;
        }
    }

    // Merge edge lists sorted by angle
    std::vector<algo::Vec2> result;
    result.reserve(na + nb);

    i32 ia = 0, ib = 0;
    while (ia < na || ib < nb) {
        i32 ca = (start_a + ia) % na;
        i32 cb = (start_b + ib) % nb;

        algo::Vec2 sum = a[ca] + b[cb];
        result.push_back(sum);

        if (ia >= na) {
            ++ib;
            continue;
        }
        if (ib >= nb) {
            ++ia;
            continue;
        }

        // Compare edge angles
        i32 na_next = (start_a + ia + 1) % na;
        i32 nb_next = (start_b + ib + 1) % nb;

        algo::Vec2 edge_a = a[na_next] - a[ca];
        algo::Vec2 edge_b = b[nb_next] - b[cb];

        f32 cross = edge_a.x * edge_b.y - edge_a.y * edge_b.x;

        if (cross > 0.0f) {
            ++ia;
        } else if (cross < 0.0f) {
            ++ib;
        } else {
            // Parallel edges: advance both
            ++ia;
            ++ib;
        }
    }

    return result;
}

} // namespace hola::geo
