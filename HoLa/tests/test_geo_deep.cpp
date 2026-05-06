// tests/test_geo_deep.cpp - Deep geometry module tests
#include "test_framework.h"
#include "hola/geo/triangulate.h"
#include "hola/geo/curve_fit.h"
#include "hola/geo/boolean.h"
#include "hola/geo/path.h"
#include "hola/geo/curve.h"
#include <cmath>
#include <algorithm>
#include <numeric>

using namespace hola;
using namespace hola::geo;
using namespace hola::algo;

static constexpr f32 EPS = 1e-3f;

// ============================================================
// Triangulate tests
// ============================================================

TEST(geo_deep_triangulate_triangle) {
    // A simple triangle should produce exactly 1 triangle (3 indices)
    std::vector<Vec2> tri = {{0, 0}, {10, 0}, {5, 10}};
    auto result = triangulate_polygon(tri);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(static_cast<i32>(result.value().size()), 3);
    return true;
}

TEST(geo_deep_triangulate_square) {
    // A square should produce 2 triangles (6 indices)
    std::vector<Vec2> sq = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    auto result = triangulate_polygon(sq);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(static_cast<i32>(result.value().size()), 6);

    // Verify all indices are in range [0, 3]
    for (u32 idx : result.value()) {
        ASSERT_TRUE(idx < 4);
    }
    return true;
}

TEST(geo_deep_triangulate_concave_l) {
    // L-shaped concave polygon (6 vertices -> 4 triangles -> 12 indices)
    std::vector<Vec2> l_shape = {
        {0, 0}, {10, 0}, {10, 5}, {5, 5}, {5, 10}, {0, 10}
    };
    auto result = triangulate_polygon(l_shape);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(static_cast<i32>(result.value().size()), 12); // 4 triangles
    return true;
}

TEST(geo_deep_triangulate_with_hole) {
    // Square with a square hole
    std::vector<Vec2> outer = {{0, 0}, {20, 0}, {20, 20}, {0, 20}};
    std::vector<Vec2> hole = {{5, 5}, {5, 15}, {15, 15}, {15, 5}}; // CW

    std::vector<std::vector<Vec2>> holes = {hole};
    auto result = triangulate_with_holes(outer, holes);
    ASSERT_TRUE(result.ok());
    // Should produce valid triangulation (at least some triangles)
    ASSERT_TRUE(result.value().size() >= 6);
    // Number of indices must be multiple of 3
    ASSERT_EQ(static_cast<i32>(result.value().size()) % 3, 0);
    return true;
}

TEST(geo_deep_is_convex) {
    // Square is convex
    std::vector<Vec2> sq = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    ASSERT_TRUE(is_convex(sq));

    // L-shape is not convex
    std::vector<Vec2> l_shape = {
        {0, 0}, {10, 0}, {10, 5}, {5, 5}, {5, 10}, {0, 10}
    };
    ASSERT_TRUE(!is_convex(l_shape));

    // Triangle is convex
    std::vector<Vec2> tri = {{0, 0}, {10, 0}, {5, 10}};
    ASSERT_TRUE(is_convex(tri));

    return true;
}

TEST(geo_deep_ensure_ccw) {
    // CW square
    std::vector<Vec2> cw = {{0, 0}, {0, 10}, {10, 10}, {10, 0}};
    f32 area_before = polygon_area_signed(cw);
    ASSERT_TRUE(area_before < 0.0f); // CW = negative

    ensure_ccw(cw);
    f32 area_after = polygon_area_signed(cw);
    ASSERT_TRUE(area_after > 0.0f); // now CCW = positive

    return true;
}

TEST(geo_deep_polygon_area_signed) {
    // CCW square 10x10 -> area = +100
    std::vector<Vec2> ccw = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    f32 area = polygon_area_signed(ccw);
    ASSERT_NEAR(area, 100.0f, EPS);

    // CW square -> area = -100
    std::vector<Vec2> cw = {{0, 0}, {0, 10}, {10, 10}, {10, 0}};
    f32 area_cw = polygon_area_signed(cw);
    ASSERT_NEAR(area_cw, -100.0f, EPS);

    return true;
}

// ============================================================
// Delaunay tests
// ============================================================

TEST(geo_deep_delaunay_square) {
    // 4 points forming a square
    std::vector<Vec2> pts = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    auto result = delaunay_triangulate(pts);
    ASSERT_TRUE(result.ok());
    // Should produce 2 triangles
    ASSERT_EQ(static_cast<i32>(result.value().size()), 2);

    // All indices in range
    for (const auto& tri : result.value()) {
        ASSERT_TRUE(tri.a < 4);
        ASSERT_TRUE(tri.b < 4);
        ASSERT_TRUE(tri.c < 4);
    }
    return true;
}

TEST(geo_deep_delaunay_circumcircle) {
    // 5 points: verify Delaunay property (no point inside any circumcircle)
    std::vector<Vec2> pts = {
        {0, 0}, {10, 0}, {10, 10}, {0, 10}, {5, 5}
    };
    auto result = delaunay_triangulate(pts);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().size() >= 2);

    // Verify circumcircle property for each triangle
    for (const auto& tri : result.value()) {
        Vec2 a = pts[tri.a];
        Vec2 b = pts[tri.b];
        Vec2 c = pts[tri.c];

        // Compute circumcenter
        f32 ax = a.x, ay = a.y;
        f32 bx = b.x, by = b.y;
        f32 cx = c.x, cy = c.y;

        f32 D = 2.0f * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
        if (std::abs(D) < 1e-10f) continue; // degenerate

        f32 ux = ((ax * ax + ay * ay) * (by - cy) +
                  (bx * bx + by * by) * (cy - ay) +
                  (cx * cx + cy * cy) * (ay - by)) / D;
        f32 uy = ((ax * ax + ay * ay) * (cx - bx) +
                  (bx * bx + by * by) * (ax - cx) +
                  (cx * cx + cy * cy) * (bx - ax)) / D;

        f32 radius_sq = (ax - ux) * (ax - ux) + (ay - uy) * (ay - uy);

        // No other point should be strictly inside the circumcircle
        for (i32 i = 0; i < static_cast<i32>(pts.size()); ++i) {
            if (i == static_cast<i32>(tri.a) ||
                i == static_cast<i32>(tri.b) ||
                i == static_cast<i32>(tri.c)) continue;

            f32 dist_sq = (pts[i].x - ux) * (pts[i].x - ux) +
                          (pts[i].y - uy) * (pts[i].y - uy);
            // Allow small tolerance
            ASSERT_TRUE(dist_sq >= radius_sq - 0.1f);
        }
    }
    return true;
}

// ============================================================
// Curve fitting tests
// ============================================================

TEST(geo_deep_fit_cubic_circle) {
    // Generate points on a circle arc
    std::vector<Vec2> pts;
    i32 n = 32;
    for (i32 i = 0; i < n; ++i) {
        f32 angle = static_cast<f32>(i) / static_cast<f32>(n - 1) * 3.14159f;
        pts.push_back({std::cos(angle) * 50.0f, std::sin(angle) * 50.0f});
    }

    auto result = fit_cubic_bezier(pts, 2.0f);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().segment_count >= 1);
    ASSERT_TRUE(result.value().max_error < 2.0f);

    // Convert to path and verify it's valid
    Path p = fit_result_to_path(result.value());
    ASSERT_TRUE(!p.empty());
    return true;
}

TEST(geo_deep_simplify_rdp) {
    // Create a polyline with many points on a straight line + one deviation
    std::vector<Vec2> pts;
    for (i32 i = 0; i <= 20; ++i) {
        f32 x = static_cast<f32>(i) * 5.0f;
        f32 y = (i == 10) ? 3.0f : 0.0f; // one point deviates
        pts.push_back({x, y});
    }

    // With large epsilon, should collapse to just endpoints
    auto simplified = simplify_rdp(pts, 5.0f);
    ASSERT_TRUE(static_cast<i32>(simplified.size()) < static_cast<i32>(pts.size()));
    ASSERT_TRUE(static_cast<i32>(simplified.size()) >= 2);

    // With small epsilon, should keep the deviation point
    auto detailed = simplify_rdp(pts, 1.0f);
    ASSERT_TRUE(static_cast<i32>(detailed.size()) >= 3);

    return true;
}

TEST(geo_deep_smooth_chaikin) {
    // Triangle: 3 points
    std::vector<Vec2> pts = {{0, 0}, {50, 100}, {100, 0}};

    auto smoothed = smooth_chaikin(pts, 2);
    // Chaikin should increase point count
    ASSERT_TRUE(static_cast<i32>(smoothed.size()) > static_cast<i32>(pts.size()));

    // First and last points should be preserved
    ASSERT_NEAR(smoothed.front().x, pts.front().x, EPS);
    ASSERT_NEAR(smoothed.front().y, pts.front().y, EPS);
    ASSERT_NEAR(smoothed.back().x, pts.back().x, EPS);
    ASSERT_NEAR(smoothed.back().y, pts.back().y, EPS);

    return true;
}

TEST(geo_deep_resample_uniform) {
    // Create a polyline
    std::vector<Vec2> pts = {{0, 0}, {10, 0}, {20, 0}, {30, 0}};

    auto resampled = resample_uniform(pts, 5.0f);
    ASSERT_TRUE(static_cast<i32>(resampled.size()) >= 2);

    // Check spacing is approximately uniform
    for (i32 i = 1; i < static_cast<i32>(resampled.size()) - 1; ++i) {
        f32 dist = resampled[i].distance(resampled[i - 1]);
        ASSERT_NEAR(dist, 5.0f, 0.5f);
    }

    return true;
}

TEST(geo_deep_compute_curvature) {
    // Straight line: curvature should be ~0
    std::vector<Vec2> line = {{0, 0}, {10, 0}, {20, 0}, {30, 0}};
    auto curv = compute_curvature(line);
    ASSERT_EQ(static_cast<i32>(curv.size()), 4);
    ASSERT_NEAR(curv[1], 0.0f, EPS);
    ASSERT_NEAR(curv[2], 0.0f, EPS);

    // Sharp corner: curvature should be high
    std::vector<Vec2> corner = {{0, 0}, {10, 0}, {10, 10}};
    auto curv2 = compute_curvature(corner);
    ASSERT_TRUE(curv2[1] > 0.01f);

    return true;
}

// ============================================================
// Boolean deep tests
// ============================================================

TEST(geo_deep_convex_hull) {
    // Points forming a square with interior points
    std::vector<Vec2> pts = {
        {0, 0}, {10, 0}, {10, 10}, {0, 10},
        {5, 5}, {3, 3}, {7, 7}, {2, 8}
    };

    auto hull = convex_hull(pts);
    // Hull should have exactly 4 vertices (the square corners)
    ASSERT_EQ(static_cast<i32>(hull.size()), 4);

    // All hull points should be from the original square corners
    for (const auto& h : hull) {
        bool is_corner = false;
        for (i32 i = 0; i < 4; ++i) {
            if (std::abs(h.x - pts[i].x) < EPS && std::abs(h.y - pts[i].y) < EPS) {
                is_corner = true;
                break;
            }
        }
        ASSERT_TRUE(is_corner);
    }

    return true;
}

TEST(geo_deep_convex_hull_triangle) {
    // Collinear + one off-line point
    std::vector<Vec2> pts = {
        {0, 0}, {5, 0}, {10, 0}, {5, 10}
    };
    auto hull = convex_hull(pts);
    ASSERT_EQ(static_cast<i32>(hull.size()), 3);
    return true;
}

TEST(geo_deep_point_in_concave) {
    // L-shaped concave polygon
    Path l_path;
    l_path.move_to(0, 0);
    l_path.line_to(10, 0);
    l_path.line_to(10, 5);
    l_path.line_to(5, 5);
    l_path.line_to(5, 10);
    l_path.line_to(0, 10);
    l_path.close();

    // Point inside the L
    ASSERT_TRUE(point_in_path(l_path, {2, 2}));
    ASSERT_TRUE(point_in_path(l_path, {2, 8}));
    ASSERT_TRUE(point_in_path(l_path, {8, 2}));

    // Point in the concave notch (outside)
    ASSERT_TRUE(!point_in_path(l_path, {8, 8}));

    // Point clearly outside
    ASSERT_TRUE(!point_in_path(l_path, {20, 20}));

    return true;
}

TEST(geo_deep_boolean_intersect_rects) {
    // Two overlapping rectangles
    Path a = Path::rect(0, 0, 10, 10).flatten();
    Path b = Path::rect(5, 5, 10, 10).flatten();

    auto result = path_boolean(a, b, BoolOp::Intersect);
    ASSERT_TRUE(result.ok());

    auto bb = result.value().bounding_box();
    ASSERT_NEAR(bb.min_x, 5.0f, 1.0f);
    ASSERT_NEAR(bb.min_y, 5.0f, 1.0f);
    ASSERT_NEAR(bb.max_x, 10.0f, 1.0f);
    ASSERT_NEAR(bb.max_y, 10.0f, 1.0f);

    return true;
}

TEST(geo_deep_boolean_union_rects) {
    // Two overlapping rectangles
    Path a = Path::rect(0, 0, 10, 10).flatten();
    Path b = Path::rect(5, 5, 10, 10).flatten();

    auto result = path_boolean(a, b, BoolOp::Union);
    ASSERT_TRUE(result.ok());

    auto bb = result.value().bounding_box();
    ASSERT_NEAR(bb.min_x, 0.0f, 1.0f);
    ASSERT_NEAR(bb.min_y, 0.0f, 1.0f);
    ASSERT_NEAR(bb.max_x, 15.0f, 1.0f);
    ASSERT_NEAR(bb.max_y, 15.0f, 1.0f);

    return true;
}

TEST(geo_deep_boolean_contained) {
    // B entirely inside A
    Path a = Path::rect(0, 0, 20, 20).flatten();
    Path b = Path::rect(5, 5, 5, 5).flatten();

    auto intersect = path_boolean(a, b, BoolOp::Intersect);
    ASSERT_TRUE(intersect.ok());
    // Intersection should be B
    auto bb = intersect.value().bounding_box();
    ASSERT_NEAR(bb.min_x, 5.0f, 1.0f);
    ASSERT_NEAR(bb.min_y, 5.0f, 1.0f);
    ASSERT_NEAR(bb.max_x, 10.0f, 1.0f);
    ASSERT_NEAR(bb.max_y, 10.0f, 1.0f);

    return true;
}

TEST(geo_deep_point_in_polygon_raw) {
    // Test the raw vertex list version
    std::vector<Vec2> sq = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    ASSERT_TRUE(point_in_polygon(sq, {5, 5}));
    ASSERT_TRUE(!point_in_polygon(sq, {15, 5}));
    ASSERT_TRUE(!point_in_polygon(sq, {-1, -1}));
    return true;
}
