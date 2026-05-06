// hola/geo/triangulate.cpp - Polygon triangulation implementation
#include "hola/geo/triangulate.h"
#include <cmath>
#include <algorithm>
#include <limits>
#include <list>
#include <numeric>

namespace hola::geo {

// ---- Helpers ----

static f32 cross2d(algo::Vec2 a, algo::Vec2 b, algo::Vec2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

static bool point_in_tri(algo::Vec2 p, algo::Vec2 a, algo::Vec2 b, algo::Vec2 c) {
    f32 d1 = cross2d(p, a, b);
    f32 d2 = cross2d(p, b, c);
    f32 d3 = cross2d(p, c, a);
    bool has_neg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
    bool has_pos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
    return !(has_neg && has_pos);
}

// ---- polygon_area_signed ----

f32 polygon_area_signed(const std::vector<algo::Vec2>& polygon) {
    f32 area = 0.0f;
    i32 n = static_cast<i32>(polygon.size());
    for (i32 i = 0; i < n; ++i) {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
    }
    return area * 0.5f;
}

// ---- ensure_ccw ----

void ensure_ccw(std::vector<algo::Vec2>& polygon) {
    if (polygon_area_signed(polygon) < 0.0f) {
        std::reverse(polygon.begin(), polygon.end());
    }
}

// ---- is_convex ----

bool is_convex(const std::vector<algo::Vec2>& polygon) {
    i32 n = static_cast<i32>(polygon.size());
    if (n < 3) return false;

    bool has_pos = false;
    bool has_neg = false;

    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 a = polygon[i];
        algo::Vec2 b = polygon[(i + 1) % n];
        algo::Vec2 c = polygon[(i + 2) % n];
        f32 cross = cross2d(a, b, c);
        if (cross > 0.0f) has_pos = true;
        if (cross < 0.0f) has_neg = true;
        if (has_pos && has_neg) return false;
    }
    return true;
}

// ---- Ear clipping triangulation ----

Result<std::vector<u32>> triangulate_polygon(const std::vector<algo::Vec2>& polygon) {
    std::vector<algo::Vec2> poly = polygon;
    i32 n = static_cast<i32>(poly.size());
    if (n < 3) {
        return Status::invalid_argument("Polygon must have at least 3 vertices", "geo");
    }

    // Ensure CCW winding
    if (polygon_area_signed(poly) < 0.0f) {
        std::reverse(poly.begin(), poly.end());
    }

    // Build index mapping from working list back to original indices
    // After potential reversal, we need to track original indices
    std::vector<u32> orig_idx(n);
    if (polygon_area_signed(polygon) < 0.0f) {
        // Was reversed
        for (i32 i = 0; i < n; ++i) {
            orig_idx[i] = static_cast<u32>(n - 1 - i);
        }
    } else {
        std::iota(orig_idx.begin(), orig_idx.end(), 0u);
    }

    // Linked list via indices
    std::vector<i32> prev_idx(n), next_idx(n);
    for (i32 i = 0; i < n; ++i) {
        prev_idx[i] = (i - 1 + n) % n;
        next_idx[i] = (i + 1) % n;
    }

    // Classify vertices as reflex or convex
    std::vector<bool> is_reflex(n);
    for (i32 i = 0; i < n; ++i) {
        f32 c = cross2d(poly[prev_idx[i]], poly[i], poly[next_idx[i]]);
        is_reflex[i] = (c <= 0.0f);
    }

    // Check if vertex is an ear
    auto check_ear = [&](i32 i) -> bool {
        if (is_reflex[i]) return false;

        algo::Vec2 a = poly[prev_idx[i]];
        algo::Vec2 b = poly[i];
        algo::Vec2 c = poly[next_idx[i]];

        // Check that no reflex vertex lies inside this triangle
        i32 v = next_idx[next_idx[i]];
        while (v != prev_idx[i]) {
            if (is_reflex[v] && point_in_tri(poly[v], a, b, c)) {
                return false;
            }
            v = next_idx[v];
        }
        return true;
    };

    std::vector<bool> is_ear(n);
    for (i32 i = 0; i < n; ++i) {
        is_ear[i] = check_ear(i);
    }

    std::vector<u32> indices;
    indices.reserve(static_cast<size_t>((n - 2) * 3));
    i32 remaining = n;
    i32 start = 0;
    i32 max_iter = n * n; // safety

    while (remaining > 3 && max_iter-- > 0) {
        bool found = false;
        i32 v = start;
        do {
            if (is_ear[v]) {
                i32 p = prev_idx[v];
                i32 nx = next_idx[v];

                indices.push_back(orig_idx[p]);
                indices.push_back(orig_idx[v]);
                indices.push_back(orig_idx[nx]);

                // Remove v from linked list
                next_idx[p] = nx;
                prev_idx[nx] = p;
                --remaining;

                // Update reflex/ear status for neighbors
                is_reflex[p] = (cross2d(poly[prev_idx[p]], poly[p], poly[next_idx[p]]) <= 0.0f);
                is_reflex[nx] = (cross2d(poly[prev_idx[nx]], poly[nx], poly[next_idx[nx]]) <= 0.0f);
                is_ear[p] = check_ear(p);
                is_ear[nx] = check_ear(nx);

                start = nx;
                found = true;
                break;
            }
            v = next_idx[v];
        } while (v != start);

        if (!found) break;
    }

    // Last triangle
    if (remaining == 3) {
        i32 v = start;
        i32 p = prev_idx[v];
        i32 nx = next_idx[v];
        indices.push_back(orig_idx[p]);
        indices.push_back(orig_idx[v]);
        indices.push_back(orig_idx[nx]);
    }

    if (indices.size() < 3) {
        return Status::failed_precondition("Triangulation failed - degenerate polygon", "geo");
    }

    return indices;
}

// ---- Triangulate with holes ----

Result<std::vector<u32>> triangulate_with_holes(
    const std::vector<algo::Vec2>& outer,
    const std::vector<std::vector<algo::Vec2>>& holes)
{
    if (outer.size() < 3) {
        return Status::invalid_argument("Outer polygon must have at least 3 vertices", "geo");
    }

    // Start with a copy of the outer boundary (ensure CCW)
    std::vector<algo::Vec2> merged = outer;
    if (polygon_area_signed(merged) < 0.0f) {
        std::reverse(merged.begin(), merged.end());
    }

    // Process each hole: bridge it into the merged polygon
    for (const auto& hole : holes) {
        if (hole.size() < 3) continue;

        // Ensure hole is CW
        std::vector<algo::Vec2> h = hole;
        if (polygon_area_signed(h) > 0.0f) {
            std::reverse(h.begin(), h.end());
        }

        // Find the rightmost vertex of the hole
        i32 hole_idx = 0;
        for (i32 i = 1; i < static_cast<i32>(h.size()); ++i) {
            if (h[i].x > h[hole_idx].x ||
                (h[i].x == h[hole_idx].x && h[i].y > h[hole_idx].y)) {
                hole_idx = i;
            }
        }
        algo::Vec2 hole_pt = h[hole_idx];

        // Find the closest visible vertex on the merged polygon
        // Cast a ray to the right from hole_pt, find nearest edge intersection
        f32 best_dist = std::numeric_limits<f32>::max();
        i32 best_merge_idx = 0;
        i32 mn = static_cast<i32>(merged.size());

        for (i32 i = 0; i < mn; ++i) {
            algo::Vec2 a = merged[i];
            algo::Vec2 b = merged[(i + 1) % mn];

            // Check if horizontal ray from hole_pt intersects edge a->b
            if ((a.y <= hole_pt.y && b.y > hole_pt.y) ||
                (b.y <= hole_pt.y && a.y > hole_pt.y)) {
                f32 t = (hole_pt.y - a.y) / (b.y - a.y);
                f32 ix = a.x + t * (b.x - a.x);
                if (ix >= hole_pt.x) {
                    f32 dist = ix - hole_pt.x;
                    if (dist < best_dist) {
                        best_dist = dist;
                        // Pick the endpoint of this edge closest to intersection
                        // that is visible from hole_pt
                        if (a.x > b.x) {
                            best_merge_idx = i;
                        } else {
                            best_merge_idx = (i + 1) % mn;
                        }
                    }
                }
            }
        }

        // Also check direct visibility to each vertex
        for (i32 i = 0; i < mn; ++i) {
            f32 dx = merged[i].x - hole_pt.x;
            f32 dy = merged[i].y - hole_pt.y;
            f32 dist = std::sqrt(dx * dx + dy * dy);
            if (dist < best_dist && merged[i].x >= hole_pt.x) {
                best_dist = dist;
                best_merge_idx = i;
            }
        }

        // Build the bridge: insert hole vertices into merged polygon
        // at best_merge_idx, creating a bridge from merged[best_merge_idx] to h[hole_idx]
        std::vector<algo::Vec2> new_merged;
        new_merged.reserve(merged.size() + h.size() + 2);

        for (i32 i = 0; i <= best_merge_idx; ++i) {
            new_merged.push_back(merged[i]);
        }

        // Insert hole vertices starting from hole_idx, going around
        i32 hn = static_cast<i32>(h.size());
        for (i32 i = 0; i <= hn; ++i) {
            new_merged.push_back(h[(hole_idx + i) % hn]);
        }

        // Bridge back: duplicate the merge point
        new_merged.push_back(merged[best_merge_idx]);

        // Continue with remaining outer vertices
        for (i32 i = best_merge_idx + 1; i < mn; ++i) {
            new_merged.push_back(merged[i]);
        }

        merged = std::move(new_merged);
    }

    return triangulate_polygon(merged);
}

// ---- Delaunay triangulation (Bowyer-Watson) ----

Result<std::vector<Triangle>> delaunay_triangulate(const std::vector<algo::Vec2>& points) {
    i32 n = static_cast<i32>(points.size());
    if (n < 3) {
        return Status::invalid_argument("Need at least 3 points for Delaunay triangulation", "geo");
    }

    // Compute bounding box
    f32 min_x = std::numeric_limits<f32>::max();
    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_x = std::numeric_limits<f32>::lowest();
    f32 max_y = std::numeric_limits<f32>::lowest();
    for (const auto& p : points) {
        min_x = std::min(min_x, p.x);
        min_y = std::min(min_y, p.y);
        max_x = std::max(max_x, p.x);
        max_y = std::max(max_y, p.y);
    }

    f32 dx = max_x - min_x;
    f32 dy = max_y - min_y;
    f32 delta_max = std::max(dx, dy);
    f32 mid_x = (min_x + max_x) * 0.5f;
    f32 mid_y = (min_y + max_y) * 0.5f;

    // Super-triangle vertices (indices n, n+1, n+2)
    std::vector<algo::Vec2> all_pts = points;
    all_pts.push_back({mid_x - 20.0f * delta_max, mid_y - delta_max});
    all_pts.push_back({mid_x, mid_y + 20.0f * delta_max});
    all_pts.push_back({mid_x + 20.0f * delta_max, mid_y - delta_max});

    u32 st0 = static_cast<u32>(n);
    u32 st1 = static_cast<u32>(n + 1);
    u32 st2 = static_cast<u32>(n + 2);

    struct DTri {
        u32 v[3];
        bool bad = false;
    };

    std::vector<DTri> triangles;
    triangles.push_back({{st0, st1, st2}, false});

    // Circumcircle test
    auto in_circumcircle = [&](const DTri& tri, algo::Vec2 p) -> bool {
        algo::Vec2 a = all_pts[tri.v[0]];
        algo::Vec2 b = all_pts[tri.v[1]];
        algo::Vec2 c = all_pts[tri.v[2]];

        f32 ax = a.x - p.x, ay = a.y - p.y;
        f32 bx = b.x - p.x, by = b.y - p.y;
        f32 cx = c.x - p.x, cy = c.y - p.y;

        f32 det = ax * (by * (cx * cx + cy * cy) - cy * (bx * bx + by * by))
                - bx * (ay * (cx * cx + cy * cy) - cy * (ax * ax + ay * ay))
                + cx * (ay * (bx * bx + by * by) - by * (ax * ax + ay * ay));

        // For CCW triangle, point is inside circumcircle if det > 0
        // Check winding of triangle
        f32 winding = cross2d(a, b, c);
        return (winding > 0.0f) ? (det > 0.0f) : (det < 0.0f);
    };

    struct Edge {
        u32 a, b;
        bool operator==(const Edge& o) const {
            return (a == o.a && b == o.b) || (a == o.b && b == o.a);
        }
    };

    // Insert points one at a time
    for (i32 i = 0; i < n; ++i) {
        algo::Vec2 p = points[i];

        // Find all triangles whose circumcircle contains p
        for (auto& tri : triangles) {
            tri.bad = in_circumcircle(tri, p);
        }

        // Find boundary edges of the polygonal hole
        std::vector<Edge> polygon_edges;
        for (const auto& tri : triangles) {
            if (!tri.bad) continue;
            Edge edges[3] = {
                {tri.v[0], tri.v[1]},
                {tri.v[1], tri.v[2]},
                {tri.v[2], tri.v[0]}
            };
            for (const auto& e : edges) {
                bool shared = false;
                for (const auto& other : triangles) {
                    if (&other == &tri || !other.bad) continue;
                    Edge oe[3] = {
                        {other.v[0], other.v[1]},
                        {other.v[1], other.v[2]},
                        {other.v[2], other.v[0]}
                    };
                    for (const auto& oe_edge : oe) {
                        if (e == oe_edge) { shared = true; break; }
                    }
                    if (shared) break;
                }
                if (!shared) {
                    polygon_edges.push_back(e);
                }
            }
        }

        // Remove bad triangles
        triangles.erase(
            std::remove_if(triangles.begin(), triangles.end(),
                           [](const DTri& t) { return t.bad; }),
            triangles.end());

        // Create new triangles from polygon edges to the new point
        u32 pi = static_cast<u32>(i);
        for (const auto& e : polygon_edges) {
            triangles.push_back({{e.a, e.b, pi}, false});
        }
    }

    // Remove triangles that share vertices with the super-triangle
    std::vector<Triangle> result;
    for (const auto& tri : triangles) {
        bool uses_super = false;
        for (u32 v : tri.v) {
            if (v == st0 || v == st1 || v == st2) {
                uses_super = true;
                break;
            }
        }
        if (!uses_super) {
            result.push_back({tri.v[0], tri.v[1], tri.v[2]});
        }
    }

    if (result.empty()) {
        return Status::failed_precondition("Delaunay triangulation produced no triangles", "geo");
    }

    return result;
}

} // namespace hola::geo
