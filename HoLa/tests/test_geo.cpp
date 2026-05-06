// tests/test_geo.cpp - Geometry library tests
#include "test_framework.h"
#include "hola/geo/path.h"
#include "hola/geo/curve.h"
#include "hola/geo/boolean.h"
#include "hola/geo/mesh.h"
#include "hola/algo/matrix.h"

using namespace hola;
using namespace hola::geo;
using namespace hola::algo;

static constexpr f32 EPS = 1e-3f;

static bool near_vec(Vec2 a, Vec2 b, f32 eps = EPS) {
    return std::abs(a.x - b.x) < eps && std::abs(a.y - b.y) < eps;
}

// ============================================================
// Path tests
// ============================================================

TEST(geo_path_empty) {
    Path p;
    ASSERT_TRUE(p.empty());
    ASSERT_EQ(p.command_count(), 0);
    ASSERT_EQ(p.point_count(), 0);
    return true;
}

TEST(geo_path_rect) {
    Path p = Path::rect(10.0f, 20.0f, 100.0f, 50.0f);
    ASSERT_TRUE(!p.empty());
    // MoveTo + 3 LineTo + Close = 5 commands
    ASSERT_EQ(p.command_count(), 5);
    // MoveTo(1) + 3*LineTo(1) = 4 points
    ASSERT_EQ(p.point_count(), 4);

    auto bb = p.bounding_box();
    ASSERT_NEAR(bb.min_x, 10.0f, EPS);
    ASSERT_NEAR(bb.min_y, 20.0f, EPS);
    ASSERT_NEAR(bb.max_x, 110.0f, EPS);
    ASSERT_NEAR(bb.max_y, 70.0f, EPS);
    return true;
}

TEST(geo_path_circle) {
    Path p = Path::circle(0.0f, 0.0f, 50.0f);
    ASSERT_TRUE(!p.empty());
    // MoveTo + 4*CubicTo + Close = 6 commands
    ASSERT_EQ(p.command_count(), 6);

    auto bb = p.bounding_box();
    ASSERT_NEAR(bb.min_x, -50.0f, 1.0f);
    ASSERT_NEAR(bb.min_y, -50.0f, 1.0f);
    ASSERT_NEAR(bb.max_x, 50.0f, 1.0f);
    ASSERT_NEAR(bb.max_y, 50.0f, 1.0f);
    return true;
}

TEST(geo_path_length) {
    // Rectangle 100x50 perimeter = 300
    Path p = Path::rect(0.0f, 0.0f, 100.0f, 50.0f);
    f32 len = p.length();
    ASSERT_NEAR(len, 300.0f, 1.0f);
    return true;
}

TEST(geo_path_flatten) {
    Path p = Path::circle(0.0f, 0.0f, 50.0f);
    Path flat = p.flatten(0.5f);

    for (auto cmd : flat.commands()) {
        ASSERT_TRUE(cmd != PathCmd::QuadTo);
        ASSERT_TRUE(cmd != PathCmd::CubicTo);
    }
    ASSERT_TRUE(flat.command_count() > 10);
    return true;
}

TEST(geo_path_transform) {
    Path p = Path::rect(0.0f, 0.0f, 10.0f, 10.0f);
    auto mat = Mat3::translation(5.0f, 5.0f);
    p.transform(mat);

    auto bb = p.bounding_box();
    ASSERT_NEAR(bb.min_x, 5.0f, EPS);
    ASSERT_NEAR(bb.min_y, 5.0f, EPS);
    ASSERT_NEAR(bb.max_x, 15.0f, EPS);
    ASSERT_NEAR(bb.max_y, 15.0f, EPS);
    return true;
}

TEST(geo_path_reverse) {
    Path p = Path::rect(0.0f, 0.0f, 10.0f, 10.0f);
    f32 len_before = p.length();
    p.reverse();
    f32 len_after = p.length();
    ASSERT_NEAR(len_before, len_after, 1.0f);
    ASSERT_EQ(p.point_count(), 4);
    return true;
}

// ============================================================
// Curve tests
// ============================================================

TEST(geo_eval_cubic) {
    Vec2 p0{0.0f, 0.0f};
    Vec2 p1{0.0f, 100.0f};
    Vec2 p2{100.0f, 100.0f};
    Vec2 p3{100.0f, 0.0f};

    Vec2 at0 = eval_cubic(p0, p1, p2, p3, 0.0f);
    ASSERT_TRUE(near_vec(at0, p0));

    Vec2 at1 = eval_cubic(p0, p1, p2, p3, 1.0f);
    ASSERT_TRUE(near_vec(at1, p3));

    Vec2 at_half = eval_cubic(p0, p1, p2, p3, 0.5f);
    ASSERT_NEAR(at_half.x, 50.0f, 1.0f);
    ASSERT_NEAR(at_half.y, 75.0f, 1.0f);
    return true;
}

TEST(geo_split_cubic) {
    Vec2 p0{0.0f, 0.0f};
    Vec2 p1{0.0f, 100.0f};
    Vec2 p2{100.0f, 100.0f};
    Vec2 p3{100.0f, 0.0f};

    Vec2 left[4], right[4];
    split_cubic(p0, p1, p2, p3, 0.5f, left, right);

    ASSERT_TRUE(near_vec(left[0], p0));
    ASSERT_TRUE(near_vec(right[3], p3));
    ASSERT_TRUE(near_vec(left[3], right[0]));

    Vec2 mid = eval_cubic(p0, p1, p2, p3, 0.5f);
    ASSERT_TRUE(near_vec(left[3], mid));
    return true;
}

TEST(geo_flatten_cubic) {
    Vec2 p0{0.0f, 0.0f};
    Vec2 p1{0.0f, 100.0f};
    Vec2 p2{100.0f, 100.0f};
    Vec2 p3{100.0f, 0.0f};

    std::vector<Vec2> flat;
    flatten_cubic(p0, p1, p2, p3, flat, 0.5f);

    ASSERT_TRUE(near_vec(flat.front(), p0));
    ASSERT_TRUE(near_vec(flat.back(), p3));
    ASSERT_TRUE(flat.size() > 4);
    return true;
}

TEST(geo_arc_length) {
    // Straight line as cubic: length should be ~100
    Vec2 p0{0.0f, 0.0f};
    Vec2 p1{33.3f, 0.0f};
    Vec2 p2{66.6f, 0.0f};
    Vec2 p3{100.0f, 0.0f};

    f32 len = cubic_arc_length(p0, p1, p2, p3, 64);
    ASSERT_NEAR(len, 100.0f, 0.5f);
    return true;
}

// ============================================================
// Boolean tests
// ============================================================

TEST(geo_point_in_path) {
    Path r = Path::rect(0.0f, 0.0f, 100.0f, 100.0f).flatten();

    ASSERT_TRUE(point_in_path(r, {50.0f, 50.0f}));
    ASSERT_TRUE(!point_in_path(r, {150.0f, 50.0f}));
    ASSERT_TRUE(!point_in_path(r, {-10.0f, 50.0f}));
    return true;
}

TEST(geo_signed_area) {
    Path r = Path::rect(0.0f, 0.0f, 10.0f, 10.0f).flatten();
    f32 area = signed_area(r);
    ASSERT_NEAR(std::abs(area), 100.0f, 0.5f);
    return true;
}

TEST(geo_path_boolean_intersect) {
    Path a = Path::rect(0.0f, 0.0f, 100.0f, 100.0f).flatten();
    Path b = Path::rect(50.0f, 50.0f, 100.0f, 100.0f).flatten();

    auto result = path_boolean(a, b, BoolOp::Intersect);
    ASSERT_TRUE(result.ok());

    auto bb = result.value().bounding_box();
    ASSERT_NEAR(bb.min_x, 50.0f, 1.0f);
    ASSERT_NEAR(bb.min_y, 50.0f, 1.0f);
    ASSERT_NEAR(bb.max_x, 100.0f, 1.0f);
    ASSERT_NEAR(bb.max_y, 100.0f, 1.0f);
    return true;
}

// ============================================================
// Mesh tests
// ============================================================

TEST(geo_mesh_quad) {
    Mesh2D mesh = Mesh2D::quad(0.0f, 0.0f, 100.0f, 50.0f);
    ASSERT_EQ(mesh.vertex_count(), 4);
    ASSERT_EQ(mesh.triangle_count(), 2);
    ASSERT_EQ(static_cast<i32>(mesh.indices().size()), 6);

    auto bb = mesh.bounding_box();
    ASSERT_NEAR(bb.min_x, 0.0f, EPS);
    ASSERT_NEAR(bb.min_y, 0.0f, EPS);
    ASSERT_NEAR(bb.max_x, 100.0f, EPS);
    ASSERT_NEAR(bb.max_y, 50.0f, EPS);
    return true;
}

TEST(geo_mesh_from_path) {
    Path r = Path::rect(0.0f, 0.0f, 10.0f, 10.0f).flatten();
    auto result = Mesh2D::from_path(r);
    ASSERT_TRUE(result.ok());

    auto& mesh = result.value();
    ASSERT_EQ(mesh.vertex_count(), 4);
    ASSERT_EQ(mesh.triangle_count(), 2);
    return true;
}

TEST(geo_mesh_transform) {
    Mesh2D mesh = Mesh2D::quad(0.0f, 0.0f, 10.0f, 10.0f);
    auto mat = Mat3::translation(5.0f, 5.0f);
    mesh.transform(mat);

    auto bb = mesh.bounding_box();
    ASSERT_NEAR(bb.min_x, 5.0f, EPS);
    ASSERT_NEAR(bb.min_y, 5.0f, EPS);
    ASSERT_NEAR(bb.max_x, 15.0f, EPS);
    ASSERT_NEAR(bb.max_y, 15.0f, EPS);
    return true;
}
