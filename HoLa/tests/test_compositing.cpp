// test_compositing.cpp - Unit tests for compositing module (shape_layer + renderer_3d)

#include "test_framework.h"
#include "hola/compositing/shape_layer.h"
#include "hola/compositing/renderer_3d.h"

using namespace hola;

// ============================================================================
// Vec2 tests
// ============================================================================

TEST(Vec2_BasicOps) {
    Vec2 v(3.0f, 4.0f);
    ASSERT_NEAR(v.length(), 5.0f, 1e-5f);

    Vec2 n = v.normalize();
    ASSERT_NEAR(n.length(), 1.0f, 1e-5f);
    ASSERT_NEAR(n.x, 0.6f, 1e-5f);
    ASSERT_NEAR(n.y, 0.8f, 1e-5f);

    Vec2 a(1.0f, 0.0f);
    Vec2 b(0.0f, 1.0f);
    ASSERT_NEAR(a.dot(b), 0.0f, 1e-5f);
    ASSERT_NEAR(a.dot(a), 1.0f, 1e-5f);

    return true;
}

TEST(Vec2_Lerp) {
    Vec2 a(0.0f, 0.0f);
    Vec2 b(10.0f, 10.0f);
    Vec2 mid = Vec2::lerp(a, b, 0.5f);
    ASSERT_NEAR(mid.x, 5.0f, 1e-5f);
    ASSERT_NEAR(mid.y, 5.0f, 1e-5f);

    Vec2 start = Vec2::lerp(a, b, 0.0f);
    ASSERT_NEAR(start.x, 0.0f, 1e-5f);
    ASSERT_NEAR(start.y, 0.0f, 1e-5f);

    Vec2 end = Vec2::lerp(a, b, 1.0f);
    ASSERT_NEAR(end.x, 10.0f, 1e-5f);
    ASSERT_NEAR(end.y, 10.0f, 1e-5f);

    return true;
}

// ============================================================================
// BezierPath tests
// ============================================================================

TEST(BezierPath_PointCount) {
    BezierPath path;
    ASSERT_EQ(path.point_count(), 0);

    path.add_point(PathPoint(Vec2(0, 0), Vec2(0, 0), Vec2(0, 0)));
    ASSERT_EQ(path.point_count(), 1);

    path.add_point(PathPoint(Vec2(100, 0), Vec2(0, 0), Vec2(0, 0)));
    path.add_point(PathPoint(Vec2(100, 100), Vec2(0, 0), Vec2(0, 0)));
    ASSERT_EQ(path.point_count(), 3);

    return true;
}

// ============================================================================
// Shape tests
// ============================================================================

TEST(RectangleShape_ToPath) {
    RectangleShape rect;
    rect.width = 200.0f;
    rect.height = 100.0f;
    BezierPath path = rect.to_path();
    ASSERT_TRUE(path.point_count() > 0);
    return true;
}

TEST(EllipseShape_ToPath) {
    EllipseShape ellipse;
    ellipse.radius_x = 80.0f;
    ellipse.radius_y = 40.0f;
    BezierPath path = ellipse.to_path();
    ASSERT_TRUE(path.point_count() > 0);
    return true;
}

// ============================================================================
// Vec3 tests
// ============================================================================

TEST(Vec3_Length) {
    Vec3 x(1.0f, 0.0f, 0.0f);
    ASSERT_NEAR(x.length(), 1.0f, 1e-5f);

    Vec3 v(1.0f, 2.0f, 2.0f);
    ASSERT_NEAR(v.length(), 3.0f, 1e-5f);
    return true;
}

TEST(Vec3_Cross) {
    Vec3 x(1.0f, 0.0f, 0.0f);
    Vec3 y(0.0f, 1.0f, 0.0f);
    Vec3 z = Vec3::cross(x, y);
    ASSERT_NEAR(z.x, 0.0f, 1e-5f);
    ASSERT_NEAR(z.y, 0.0f, 1e-5f);
    ASSERT_NEAR(z.z, 1.0f, 1e-5f);
    return true;
}

// ============================================================================
// Mat4 tests
// ============================================================================

TEST(Mat4_Identity) {
    Mat4 id = Mat4::identity();
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            f32 expected = (r == c) ? 1.0f : 0.0f;
            ASSERT_NEAR(id(r, c), expected, 1e-5f);
        }
    }
    return true;
}

TEST(Mat4_Translation) {
    Mat4 t = Mat4::translation(Vec3(10.0f, 20.0f, 30.0f));
    Vec3 origin(0.0f, 0.0f, 0.0f);
    Vec3 result = t.transform_point(origin);
    ASSERT_NEAR(result.x, 10.0f, 1e-5f);
    ASSERT_NEAR(result.y, 20.0f, 1e-5f);
    ASSERT_NEAR(result.z, 30.0f, 1e-5f);
    return true;
}

TEST(Mat4_Scale) {
    Mat4 s = Mat4::scale(Vec3(2.0f, 3.0f, 4.0f));
    Vec3 p(1.0f, 1.0f, 1.0f);
    Vec3 result = s.transform_point(p);
    ASSERT_NEAR(result.x, 2.0f, 1e-5f);
    ASSERT_NEAR(result.y, 3.0f, 1e-5f);
    ASSERT_NEAR(result.z, 4.0f, 1e-5f);
    return true;
}

TEST(Mat4_Multiply_Identity) {
    Mat4 id = Mat4::identity();
    Mat4 result = id * id;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            f32 expected = (r == c) ? 1.0f : 0.0f;
            ASSERT_NEAR(result(r, c), expected, 1e-5f);
        }
    }
    return true;
}

// ============================================================================
// Camera3D tests
// ============================================================================

TEST(Camera3D_DefaultMatrices) {
    Camera3D cam;
    Mat4 view = cam.view_matrix();
    Mat4 proj = cam.projection_matrix(16.0f / 9.0f);

    // View and projection matrices should not be all zeros.
    // Check that at least one non-zero element exists in each.
    bool view_nonzero = false;
    bool proj_nonzero = false;
    for (int i = 0; i < 16; ++i) {
        if (std::abs(view.m[i]) > 1e-8f) view_nonzero = true;
        if (std::abs(proj.m[i]) > 1e-8f) proj_nonzero = true;
    }
    ASSERT_TRUE(view_nonzero);
    ASSERT_TRUE(proj_nonzero);
    return true;
}
