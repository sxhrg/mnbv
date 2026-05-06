// tests/test_geometry2d.cpp
#include "test_framework.h"
#include "hola/core/geometry2d.h"
#include <cmath>

using namespace hola::geo;

// --- Vec2 ---

TEST(vec2_construct_and_arithmetic) {
    Vec2f a{1.0f, 2.0f};
    Vec2f b{3.0f, 4.0f};
    auto sum = a + b;
    ASSERT_NEAR(sum.x, 4.0f, 1e-6f);
    ASSERT_NEAR(sum.y, 6.0f, 1e-6f);
    auto diff = b - a;
    ASSERT_NEAR(diff.x, 2.0f, 1e-6f);
    ASSERT_NEAR(diff.y, 2.0f, 1e-6f);
    auto scaled = a * 3.0f;
    ASSERT_NEAR(scaled.x, 3.0f, 1e-6f);
    ASSERT_NEAR(scaled.y, 6.0f, 1e-6f);
    auto div = b / 2.0f;
    ASSERT_NEAR(div.x, 1.5f, 1e-6f);
    ASSERT_NEAR(div.y, 2.0f, 1e-6f);
    auto neg = -a;
    ASSERT_NEAR(neg.x, -1.0f, 1e-6f);
    ASSERT_NEAR(neg.y, -2.0f, 1e-6f);
    return true;
}

TEST(vec2_dot_cross) {
    Vec2f a{1.0f, 0.0f};
    Vec2f b{0.0f, 1.0f};
    ASSERT_NEAR(a.dot(b), 0.0f, 1e-6f);
    ASSERT_NEAR(a.cross(b), 1.0f, 1e-6f);
    Vec2f c{3.0f, 4.0f};
    ASSERT_NEAR(a.dot(c), 3.0f, 1e-6f);
    return true;
}

TEST(vec2_length_normalize) {
    Vec2f v{3.0f, 4.0f};
    ASSERT_NEAR(v.length(), 5.0f, 1e-6f);
    ASSERT_NEAR(v.length_squared(), 25.0f, 1e-6f);
    auto n = v.normalized();
    ASSERT_NEAR(n.length(), 1.0f, 1e-5f);
    ASSERT_NEAR(n.x, 0.6f, 1e-5f);
    ASSERT_NEAR(n.y, 0.8f, 1e-5f);
    // zero vector normalize
    auto z = Vec2f::zero().normalized();
    ASSERT_NEAR(z.x, 0.0f, 1e-6f);
    ASSERT_NEAR(z.y, 0.0f, 1e-6f);
    return true;
}

TEST(vec2_perpendicular_angle_rotate) {
    Vec2f v{1.0f, 0.0f};
    auto p = v.perpendicular();
    ASSERT_NEAR(p.x, 0.0f, 1e-6f);
    ASSERT_NEAR(p.y, 1.0f, 1e-6f);
    ASSERT_NEAR(v.angle(), 0.0f, 1e-6f);
    Vec2f up{0.0f, 1.0f};
    ASSERT_NEAR(up.angle(), static_cast<float>(hola::math::pi / 2.0), 1e-5f);
    // rotate 90 degrees
    auto rotated = v.rotate(static_cast<float>(hola::math::pi / 2.0));
    ASSERT_NEAR(rotated.x, 0.0f, 1e-5f);
    ASSERT_NEAR(rotated.y, 1.0f, 1e-5f);
    return true;
}

TEST(vec2_lerp_distance) {
    Vec2f a{0.0f, 0.0f};
    Vec2f b{10.0f, 0.0f};
    auto mid = a.lerp(b, 0.5f);
    ASSERT_NEAR(mid.x, 5.0f, 1e-6f);
    ASSERT_NEAR(mid.y, 0.0f, 1e-6f);
    ASSERT_NEAR(a.distance(b), 10.0f, 1e-6f);
    return true;
}

TEST(vec2_static_factories) {
    auto z = Vec2f::zero();
    ASSERT_NEAR(z.x, 0.0f, 1e-6f);
    auto o = Vec2f::one();
    ASSERT_NEAR(o.x, 1.0f, 1e-6f);
    ASSERT_NEAR(o.y, 1.0f, 1e-6f);
    auto ux = Vec2f::unit_x();
    ASSERT_NEAR(ux.x, 1.0f, 1e-6f);
    ASSERT_NEAR(ux.y, 0.0f, 1e-6f);
    return true;
}

// --- Line2 ---

TEST(line2_basic) {
    Line2f line{{0.0f, 0.0f}, {3.0f, 4.0f}};
    ASSERT_NEAR(line.length(), 5.0f, 1e-5f);
    auto mid = line.midpoint();
    ASSERT_NEAR(mid.x, 1.5f, 1e-6f);
    ASSERT_NEAR(mid.y, 2.0f, 1e-6f);
    auto dir = line.direction();
    ASSERT_NEAR(dir.length(), 1.0f, 1e-5f);
    return true;
}

TEST(line2_closest_point_distance) {
    Line2f line{{0.0f, 0.0f}, {10.0f, 0.0f}};
    Vec2f p{5.0f, 3.0f};
    auto cp = line.closest_point(p);
    ASSERT_NEAR(cp.x, 5.0f, 1e-5f);
    ASSERT_NEAR(cp.y, 0.0f, 1e-5f);
    ASSERT_NEAR(line.distance_to(p), 3.0f, 1e-5f);
    // point beyond end
    Vec2f p2{15.0f, 0.0f};
    auto cp2 = line.closest_point(p2);
    ASSERT_NEAR(cp2.x, 10.0f, 1e-5f);
    return true;
}

TEST(line2_intersects) {
    Line2f l1{{0.0f, 0.0f}, {10.0f, 10.0f}};
    Line2f l2{{10.0f, 0.0f}, {0.0f, 10.0f}};
    auto hit = l1.intersects(l2);
    ASSERT_TRUE(hit.has_value());
    ASSERT_NEAR(hit->x, 5.0f, 1e-4f);
    ASSERT_NEAR(hit->y, 5.0f, 1e-4f);
    // parallel lines
    Line2f l3{{0.0f, 0.0f}, {10.0f, 0.0f}};
    Line2f l4{{0.0f, 1.0f}, {10.0f, 1.0f}};
    ASSERT_TRUE(!l3.intersects(l4).has_value());
    // non-intersecting segments
    Line2f l5{{0.0f, 0.0f}, {1.0f, 0.0f}};
    Line2f l6{{2.0f, -1.0f}, {2.0f, 1.0f}};
    ASSERT_TRUE(!l5.intersects(l6).has_value());
    return true;
}

// --- Rect2 ---

TEST(rect2_construct_and_accessors) {
    Rect2f r{10.0f, 20.0f, 100.0f, 50.0f};
    ASSERT_NEAR(r.left(), 10.0f, 1e-6f);
    ASSERT_NEAR(r.top(), 20.0f, 1e-6f);
    ASSERT_NEAR(r.right(), 110.0f, 1e-6f);
    ASSERT_NEAR(r.bottom(), 70.0f, 1e-6f);
    ASSERT_NEAR(r.width(), 100.0f, 1e-6f);
    ASSERT_NEAR(r.height(), 50.0f, 1e-6f);
    auto c = r.center();
    ASSERT_NEAR(c.x, 60.0f, 1e-6f);
    ASSERT_NEAR(c.y, 45.0f, 1e-6f);
    return true;
}

TEST(rect2_from_factories) {
    auto r1 = Rect2f::from_min_max({10.0f, 20.0f}, {110.0f, 70.0f});
    ASSERT_NEAR(r1.width(), 100.0f, 1e-6f);
    ASSERT_NEAR(r1.height(), 50.0f, 1e-6f);
    auto r2 = Rect2f::from_center_size({50.0f, 50.0f}, {20.0f, 10.0f});
    ASSERT_NEAR(r2.left(), 40.0f, 1e-6f);
    ASSERT_NEAR(r2.top(), 45.0f, 1e-6f);
    return true;
}

TEST(rect2_contains_intersects) {
    Rect2f r{0.0f, 0.0f, 100.0f, 100.0f};
    ASSERT_TRUE(r.contains(Vec2f{50.0f, 50.0f}));
    ASSERT_TRUE(!r.contains(Vec2f{150.0f, 50.0f}));
    Rect2f inner{10.0f, 10.0f, 20.0f, 20.0f};
    ASSERT_TRUE(r.contains(inner));
    Rect2f overlap{50.0f, 50.0f, 100.0f, 100.0f};
    ASSERT_TRUE(r.intersects(overlap));
    ASSERT_TRUE(!r.contains(overlap));
    Rect2f outside{200.0f, 200.0f, 10.0f, 10.0f};
    ASSERT_TRUE(!r.intersects(outside));
    return true;
}

TEST(rect2_intersection_united) {
    Rect2f a{0.0f, 0.0f, 100.0f, 100.0f};
    Rect2f b{50.0f, 50.0f, 100.0f, 100.0f};
    auto isect = a.intersection(b);
    ASSERT_TRUE(isect.has_value());
    ASSERT_NEAR(isect->left(), 50.0f, 1e-6f);
    ASSERT_NEAR(isect->top(), 50.0f, 1e-6f);
    ASSERT_NEAR(isect->width(), 50.0f, 1e-6f);
    ASSERT_NEAR(isect->height(), 50.0f, 1e-6f);
    auto u = a.united(b);
    ASSERT_NEAR(u.left(), 0.0f, 1e-6f);
    ASSERT_NEAR(u.top(), 0.0f, 1e-6f);
    ASSERT_NEAR(u.right(), 150.0f, 1e-6f);
    ASSERT_NEAR(u.bottom(), 150.0f, 1e-6f);
    // no intersection
    Rect2f c{200.0f, 200.0f, 10.0f, 10.0f};
    ASSERT_TRUE(!a.intersection(c).has_value());
    return true;
}

TEST(rect2_expanded_offset_empty) {
    Rect2f r{10.0f, 10.0f, 20.0f, 20.0f};
    auto exp = r.expanded(5.0f);
    ASSERT_NEAR(exp.left(), 5.0f, 1e-6f);
    ASSERT_NEAR(exp.width(), 30.0f, 1e-6f);
    auto off = r.offset({100.0f, 0.0f});
    ASSERT_NEAR(off.left(), 110.0f, 1e-6f);
    ASSERT_TRUE(!r.is_empty());
    Rect2f empty{0.0f, 0.0f, 0.0f, 10.0f};
    ASSERT_TRUE(empty.is_empty());
    return true;
}

// --- Circle2 ---

TEST(circle2_contains_intersects) {
    Circle2f c{{0.0f, 0.0f}, 5.0f};
    ASSERT_TRUE(c.contains({3.0f, 0.0f}));
    ASSERT_TRUE(!c.contains({6.0f, 0.0f}));
    Circle2f c2{{8.0f, 0.0f}, 5.0f};
    ASSERT_TRUE(c.intersects(c2));
    Circle2f c3{{20.0f, 0.0f}, 1.0f};
    ASSERT_TRUE(!c.intersects(c3));
    Rect2f r{3.0f, 3.0f, 10.0f, 10.0f};
    ASSERT_TRUE(c.intersects(r));
    Rect2f r2{10.0f, 10.0f, 5.0f, 5.0f};
    ASSERT_TRUE(!c.intersects(r2));
    auto br = c.bounding_rect();
    ASSERT_NEAR(br.left(), -5.0f, 1e-6f);
    ASSERT_NEAR(br.width(), 10.0f, 1e-6f);
    return true;
}

// --- Triangle2 ---

TEST(triangle2_area_contains_centroid) {
    Triangle2f tri{{0.0f, 0.0f}, {10.0f, 0.0f}, {0.0f, 10.0f}};
    ASSERT_NEAR(tri.area(), 50.0f, 1e-4f);
    ASSERT_TRUE(tri.contains({2.0f, 2.0f}));
    ASSERT_TRUE(!tri.contains({8.0f, 8.0f}));
    auto cen = tri.centroid();
    ASSERT_NEAR(cen.x, 10.0f / 3.0f, 1e-4f);
    ASSERT_NEAR(cen.y, 10.0f / 3.0f, 1e-4f);
    return true;
}

TEST(triangle2_barycentric) {
    Triangle2f tri{{0.0f, 0.0f}, {10.0f, 0.0f}, {0.0f, 10.0f}};
    // vertex a
    auto bc_a = tri.barycentric({0.0f, 0.0f});
    ASSERT_NEAR(bc_a.x, 1.0f, 1e-5f);
    ASSERT_NEAR(bc_a.y, 0.0f, 1e-5f);
    ASSERT_NEAR(bc_a.z, 0.0f, 1e-5f);
    // centroid
    auto cen = tri.centroid();
    auto bc_c = tri.barycentric(cen);
    ASSERT_NEAR(bc_c.x, 1.0f / 3.0f, 1e-4f);
    ASSERT_NEAR(bc_c.y, 1.0f / 3.0f, 1e-4f);
    ASSERT_NEAR(bc_c.z, 1.0f / 3.0f, 1e-4f);
    return true;
}

TEST(triangle2_degenerate) {
    // collinear points
    Triangle2f degen{{0.0f, 0.0f}, {5.0f, 0.0f}, {10.0f, 0.0f}};
    ASSERT_NEAR(degen.area(), 0.0f, 1e-6f);
    return true;
}
