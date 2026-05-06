// tests/test_math.cpp - comprehensive tests for math utilities, vec, matrix, half_float
#include "test_framework.h"

#include "hola/algo/math_utils.h"
#include "hola/algo/vec.h"
#include "hola/algo/matrix.h"
#include "hola/algo/half_float.h"

#include <cmath>
#include <limits>

using namespace hola::algo;

// ============================================================
// math_utils tests
// ============================================================

TEST(math_clamp_within_range) {
    ASSERT_NEAR(clamp(0.5f, 0.0f, 1.0f), 0.5f, 1e-6f);
    return true;
}

TEST(math_clamp_below_min) {
    ASSERT_NEAR(clamp(-1.0f, 0.0f, 1.0f), 0.0f, 1e-6f);
    return true;
}

TEST(math_clamp_above_max) {
    ASSERT_NEAR(clamp(2.0f, 0.0f, 1.0f), 1.0f, 1e-6f);
    return true;
}

TEST(math_clamp_at_boundaries) {
    ASSERT_NEAR(clamp(0.0f, 0.0f, 1.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(clamp(1.0f, 0.0f, 1.0f), 1.0f, 1e-6f);
    return true;
}

TEST(math_remap_linear) {
    ASSERT_NEAR(remap(0.5f, 0.0f, 1.0f, 0.0f, 10.0f), 5.0f, 1e-6f);
    ASSERT_NEAR(remap(0.0f, 0.0f, 1.0f, 10.0f, 20.0f), 10.0f, 1e-6f);
    ASSERT_NEAR(remap(1.0f, 0.0f, 1.0f, 10.0f, 20.0f), 20.0f, 1e-6f);
    return true;
}

TEST(math_remap_degenerate_range) {
    // When in_lo == in_hi, should return out_lo
    ASSERT_NEAR(remap(5.0f, 5.0f, 5.0f, 0.0f, 10.0f), 0.0f, 1e-6f);
    return true;
}

TEST(math_wrap_basic) {
    ASSERT_NEAR(wrap(0.5f, 0.0f, 1.0f), 0.5f, 1e-6f);
    return true;
}

TEST(math_wrap_above_range) {
    ASSERT_NEAR(wrap(1.5f, 0.0f, 1.0f), 0.5f, 1e-5f);
    return true;
}

TEST(math_wrap_below_range) {
    ASSERT_NEAR(wrap(-0.25f, 0.0f, 1.0f), 0.75f, 1e-5f);
    return true;
}

TEST(math_wrap_multiple_periods) {
    ASSERT_NEAR(wrap(370.0f, 0.0f, 360.0f), 10.0f, 1e-4f);
    ASSERT_NEAR(wrap(-10.0f, 0.0f, 360.0f), 350.0f, 1e-4f);
    return true;
}

TEST(math_safe_div_normal) {
    ASSERT_NEAR(safe_div(10.0f, 2.0f), 5.0f, 1e-6f);
    return true;
}

TEST(math_safe_div_by_zero) {
    ASSERT_NEAR(safe_div(10.0f, 0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(safe_div(10.0f, 0.0f, -1.0f), -1.0f, 1e-6f);
    return true;
}

TEST(math_safe_div_integer) {
    ASSERT_EQ(safe_div(10, 3), 3);
    ASSERT_EQ(safe_div(10, 0), 0);
    ASSERT_EQ(safe_div(10, 0, -1), -1);
    return true;
}

TEST(math_deg_rad_conversion) {
    ASSERT_NEAR(deg_to_rad(180.0), pi, 1e-12);
    ASSERT_NEAR(rad_to_deg(pi), 180.0, 1e-10);
    ASSERT_NEAR(deg_to_rad(90.0), half_pi, 1e-12);
    ASSERT_NEAR(deg_to_rad(360.0), two_pi, 1e-12);
    return true;
}

TEST(math_deg_rad_f32_conversion) {
    ASSERT_NEAR(deg_to_rad_f(180.0f), pi_f, 1e-5f);
    ASSERT_NEAR(rad_to_deg_f(pi_f), 180.0f, 1e-3f);
    return true;
}

TEST(math_sign_function) {
    ASSERT_NEAR(sign(5.0f), 1.0f, 1e-6f);
    ASSERT_NEAR(sign(-3.0f), -1.0f, 1e-6f);
    ASSERT_NEAR(sign(0.0f), 0.0f, 1e-6f);
    return true;
}

TEST(math_step_function) {
    ASSERT_NEAR(step(0.5f, 0.3f), 0.0f, 1e-6f);
    ASSERT_NEAR(step(0.5f, 0.7f), 1.0f, 1e-6f);
    ASSERT_NEAR(step(0.5f, 0.5f), 1.0f, 1e-6f);
    return true;
}

TEST(math_fract_function) {
    ASSERT_NEAR(fract(3.75f), 0.75f, 1e-5f);
    ASSERT_NEAR(fract(1.0f), 0.0f, 1e-5f);
    ASSERT_NEAR(fract(-0.25f), 0.75f, 1e-5f);
    return true;
}

TEST(math_saturate_clamps_01) {
    ASSERT_NEAR(saturate(0.5f), 0.5f, 1e-6f);
    ASSERT_NEAR(saturate(-1.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(saturate(2.0f), 1.0f, 1e-6f);
    return true;
}

TEST(math_lerp_unclamped_basic) {
    ASSERT_NEAR(lerp_unclamped(0.0f, 10.0f, 0.5f), 5.0f, 1e-6f);
    ASSERT_NEAR(lerp_unclamped(0.0f, 10.0f, 0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(lerp_unclamped(0.0f, 10.0f, 1.0f), 10.0f, 1e-6f);
    // Extrapolation
    ASSERT_NEAR(lerp_unclamped(0.0f, 10.0f, 1.5f), 15.0f, 1e-6f);
    return true;
}

// ============================================================
// vec tests
// ============================================================

TEST(vec2_arithmetic) {
    Vec2 a{1.0f, 2.0f};
    Vec2 b{3.0f, 4.0f};
    Vec2 sum = a + b;
    ASSERT_NEAR(sum.x, 4.0f, 1e-6f);
    ASSERT_NEAR(sum.y, 6.0f, 1e-6f);

    Vec2 diff = b - a;
    ASSERT_NEAR(diff.x, 2.0f, 1e-6f);
    ASSERT_NEAR(diff.y, 2.0f, 1e-6f);

    Vec2 scaled = a * 3.0f;
    ASSERT_NEAR(scaled.x, 3.0f, 1e-6f);
    ASSERT_NEAR(scaled.y, 6.0f, 1e-6f);

    Vec2 lscaled = 2.0f * a;
    ASSERT_NEAR(lscaled.x, 2.0f, 1e-6f);
    ASSERT_NEAR(lscaled.y, 4.0f, 1e-6f);
    return true;
}

TEST(vec2_dot_product) {
    Vec2 a{1.0f, 0.0f};
    Vec2 b{0.0f, 1.0f};
    ASSERT_NEAR(a.dot(b), 0.0f, 1e-6f);

    Vec2 c{3.0f, 4.0f};
    Vec2 d{4.0f, 3.0f};
    ASSERT_NEAR(c.dot(d), 24.0f, 1e-6f);
    return true;
}

TEST(vec2_length_and_normalize) {
    Vec2 v{3.0f, 4.0f};
    ASSERT_NEAR(v.length(), 5.0f, 1e-6f);
    ASSERT_NEAR(v.length_sq(), 25.0f, 1e-6f);

    Vec2 n = v.normalize();
    ASSERT_NEAR(n.length(), 1.0f, 1e-5f);
    ASSERT_NEAR(n.x, 0.6f, 1e-5f);
    ASSERT_NEAR(n.y, 0.8f, 1e-5f);

    // Zero vector normalize
    Vec2 z{0.0f, 0.0f};
    Vec2 zn = z.normalize();
    ASSERT_NEAR(zn.x, 0.0f, 1e-6f);
    ASSERT_NEAR(zn.y, 0.0f, 1e-6f);
    return true;
}

TEST(vec2_distance_and_lerp) {
    Vec2 a{0.0f, 0.0f};
    Vec2 b{3.0f, 4.0f};
    ASSERT_NEAR(a.distance(b), 5.0f, 1e-6f);

    Vec2 mid = a.lerp(b, 0.5f);
    ASSERT_NEAR(mid.x, 1.5f, 1e-6f);
    ASSERT_NEAR(mid.y, 2.0f, 1e-6f);
    return true;
}

TEST(vec3_arithmetic) {
    Vec3 a{1.0f, 2.0f, 3.0f};
    Vec3 b{4.0f, 5.0f, 6.0f};
    Vec3 sum = a + b;
    ASSERT_NEAR(sum.x, 5.0f, 1e-6f);
    ASSERT_NEAR(sum.y, 7.0f, 1e-6f);
    ASSERT_NEAR(sum.z, 9.0f, 1e-6f);

    Vec3 neg = -a;
    ASSERT_NEAR(neg.x, -1.0f, 1e-6f);
    ASSERT_NEAR(neg.y, -2.0f, 1e-6f);
    ASSERT_NEAR(neg.z, -3.0f, 1e-6f);
    return true;
}

TEST(vec3_dot_product) {
    Vec3 a{1.0f, 0.0f, 0.0f};
    Vec3 b{0.0f, 1.0f, 0.0f};
    ASSERT_NEAR(a.dot(b), 0.0f, 1e-6f);

    Vec3 c{1.0f, 2.0f, 3.0f};
    Vec3 d{4.0f, 5.0f, 6.0f};
    ASSERT_NEAR(c.dot(d), 32.0f, 1e-6f);
    return true;
}

TEST(vec3_cross_product) {
    Vec3 x{1.0f, 0.0f, 0.0f};
    Vec3 y{0.0f, 1.0f, 0.0f};
    Vec3 z = x.cross(y);
    ASSERT_NEAR(z.x, 0.0f, 1e-6f);
    ASSERT_NEAR(z.y, 0.0f, 1e-6f);
    ASSERT_NEAR(z.z, 1.0f, 1e-6f);

    // Anti-commutativity
    Vec3 z2 = y.cross(x);
    ASSERT_NEAR(z2.z, -1.0f, 1e-6f);
    return true;
}

TEST(vec3_normalize_and_length) {
    Vec3 v{1.0f, 2.0f, 2.0f};
    ASSERT_NEAR(v.length(), 3.0f, 1e-6f);

    Vec3 n = v.normalize();
    ASSERT_NEAR(n.length(), 1.0f, 1e-5f);
    return true;
}

TEST(vec3_distance_and_lerp) {
    Vec3 a{0.0f, 0.0f, 0.0f};
    Vec3 b{1.0f, 0.0f, 0.0f};
    ASSERT_NEAR(a.distance(b), 1.0f, 1e-6f);

    Vec3 mid = a.lerp(b, 0.25f);
    ASSERT_NEAR(mid.x, 0.25f, 1e-6f);
    ASSERT_NEAR(mid.y, 0.0f, 1e-6f);
    ASSERT_NEAR(mid.z, 0.0f, 1e-6f);
    return true;
}

TEST(vec4_basic_ops) {
    Vec4 a{1.0f, 2.0f, 3.0f, 4.0f};
    Vec4 b{5.0f, 6.0f, 7.0f, 8.0f};
    Vec4 sum = a + b;
    ASSERT_NEAR(sum.x, 6.0f, 1e-6f);
    ASSERT_NEAR(sum.w, 12.0f, 1e-6f);

    ASSERT_NEAR(a.dot(b), 70.0f, 1e-6f);

    Vec3 xyz = a.xyz();
    ASSERT_NEAR(xyz.x, 1.0f, 1e-6f);
    ASSERT_NEAR(xyz.z, 3.0f, 1e-6f);
    return true;
}

// ============================================================
// matrix tests
// ============================================================

TEST(mat3_identity) {
    Mat3 id = Mat3::identity();
    ASSERT_NEAR(id.at(0,0), 1.0f, 1e-6f);
    ASSERT_NEAR(id.at(1,1), 1.0f, 1e-6f);
    ASSERT_NEAR(id.at(2,2), 1.0f, 1e-6f);
    ASSERT_NEAR(id.at(0,1), 0.0f, 1e-6f);
    ASSERT_NEAR(id.at(1,0), 0.0f, 1e-6f);
    return true;
}

TEST(mat3_multiply_identity) {
    Mat3 id = Mat3::identity();
    Mat3 t = Mat3::translation(5.0f, 3.0f);
    Mat3 result = id * t;
    for (int i = 0; i < 9; ++i) {
        ASSERT_NEAR(result.m[i], t.m[i], 1e-5f);
    }
    return true;
}

TEST(mat3_inverse_times_original_is_identity) {
    Mat3 t = Mat3::translation(3.0f, 7.0f);
    Mat3 r = Mat3::rotation(0.5f);
    Mat3 s = Mat3::scale(2.0f, 0.5f);
    Mat3 combined = t * r * s;
    Mat3 inv = combined.inverse();
    Mat3 product = combined * inv;

    // Should be approximately identity
    ASSERT_NEAR(product.at(0,0), 1.0f, 1e-4f);
    ASSERT_NEAR(product.at(1,1), 1.0f, 1e-4f);
    ASSERT_NEAR(product.at(2,2), 1.0f, 1e-4f);
    ASSERT_NEAR(product.at(0,1), 0.0f, 1e-4f);
    ASSERT_NEAR(product.at(1,0), 0.0f, 1e-4f);
    ASSERT_NEAR(product.at(0,2), 0.0f, 1e-4f);
    ASSERT_NEAR(product.at(2,0), 0.0f, 1e-4f);
    return true;
}

TEST(mat3_transform_point) {
    Mat3 t = Mat3::translation(10.0f, 20.0f);
    Vec2 p = t.transform_point({1.0f, 2.0f});
    ASSERT_NEAR(p.x, 11.0f, 1e-5f);
    ASSERT_NEAR(p.y, 22.0f, 1e-5f);
    return true;
}

TEST(mat3_transform_vector_ignores_translation) {
    Mat3 t = Mat3::translation(10.0f, 20.0f);
    Vec2 v = t.transform_vector({1.0f, 2.0f});
    ASSERT_NEAR(v.x, 1.0f, 1e-5f);
    ASSERT_NEAR(v.y, 2.0f, 1e-5f);
    return true;
}

TEST(mat3_determinant) {
    Mat3 id = Mat3::identity();
    ASSERT_NEAR(id.determinant(), 1.0f, 1e-6f);

    Mat3 s = Mat3::scale(2.0f, 3.0f);
    ASSERT_NEAR(s.determinant(), 6.0f, 1e-5f);
    return true;
}

TEST(mat3_transpose) {
    Mat3 m = Mat3::identity();
    m.at(0,1) = 5.0f;
    Mat3 t = m.transpose();
    ASSERT_NEAR(t.at(1,0), 5.0f, 1e-6f);
    ASSERT_NEAR(t.at(0,1), 0.0f, 1e-6f);
    return true;
}

TEST(mat4_identity) {
    Mat4 id = Mat4::identity();
    ASSERT_NEAR(id.at(0,0), 1.0f, 1e-6f);
    ASSERT_NEAR(id.at(3,3), 1.0f, 1e-6f);
    ASSERT_NEAR(id.at(0,3), 0.0f, 1e-6f);
    return true;
}

TEST(mat4_multiply_identity) {
    Mat4 id = Mat4::identity();
    Mat4 t = Mat4::translation(1.0f, 2.0f, 3.0f);
    Mat4 result = id * t;
    for (int i = 0; i < 16; ++i) {
        ASSERT_NEAR(result.m[i], t.m[i], 1e-5f);
    }
    return true;
}

TEST(mat4_inverse_times_original_is_identity) {
    Mat4 t = Mat4::translation(3.0f, 7.0f, -2.0f);
    Mat4 rx = Mat4::rotation_x(0.3f);
    Mat4 ry = Mat4::rotation_y(0.7f);
    Mat4 s = Mat4::scale(2.0f, 0.5f, 1.5f);
    Mat4 combined = t * rx * ry * s;
    Mat4 inv = combined.inverse();
    Mat4 product = combined * inv;

    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            f32 expected = (row == col) ? 1.0f : 0.0f;
            ASSERT_NEAR(product.at(row, col), expected, 1e-3f);
        }
    }
    return true;
}

TEST(mat4_transform_point_translation) {
    Mat4 t = Mat4::translation(10.0f, 20.0f, 30.0f);
    Vec3 p = t.transform_point({1.0f, 2.0f, 3.0f});
    ASSERT_NEAR(p.x, 11.0f, 1e-5f);
    ASSERT_NEAR(p.y, 22.0f, 1e-5f);
    ASSERT_NEAR(p.z, 33.0f, 1e-5f);
    return true;
}

TEST(mat4_transform_vector_ignores_translation) {
    Mat4 t = Mat4::translation(10.0f, 20.0f, 30.0f);
    Vec3 v = t.transform_vector({1.0f, 2.0f, 3.0f});
    ASSERT_NEAR(v.x, 1.0f, 1e-5f);
    ASSERT_NEAR(v.y, 2.0f, 1e-5f);
    ASSERT_NEAR(v.z, 3.0f, 1e-5f);
    return true;
}

TEST(mat4_perspective_basic) {
    Mat4 p = Mat4::perspective(deg_to_rad_f(90.0f), 1.0f, 0.1f, 100.0f);
    // For 90 degree FOV with aspect 1, at(0,0) and at(1,1) should be 1/tan(45) = 1
    ASSERT_NEAR(p.at(0,0), 1.0f, 1e-5f);
    ASSERT_NEAR(p.at(1,1), 1.0f, 1e-5f);
    ASSERT_NEAR(p.at(3,2), -1.0f, 1e-6f);
    return true;
}

TEST(mat4_ortho_basic) {
    Mat4 o = Mat4::ortho(-1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f);
    ASSERT_NEAR(o.at(0,0), 1.0f, 1e-5f);
    ASSERT_NEAR(o.at(1,1), 1.0f, 1e-5f);
    ASSERT_NEAR(o.at(2,2), -1.0f, 1e-5f);
    return true;
}

TEST(mat4_rotation_z_90_degrees) {
    Mat4 r = Mat4::rotation_z(deg_to_rad_f(90.0f));
    Vec3 p = r.transform_point({1.0f, 0.0f, 0.0f});
    ASSERT_NEAR(p.x, 0.0f, 1e-5f);
    ASSERT_NEAR(p.y, 1.0f, 1e-5f);
    ASSERT_NEAR(p.z, 0.0f, 1e-5f);
    return true;
}

TEST(mat4_from_mat3) {
    Mat3 r3 = Mat3::rotation(0.5f);
    Mat4 r4 = Mat4::from_mat3(r3);
    ASSERT_NEAR(r4.at(0,0), r3.at(0,0), 1e-6f);
    ASSERT_NEAR(r4.at(0,1), r3.at(0,1), 1e-6f);
    ASSERT_NEAR(r4.at(1,0), r3.at(1,0), 1e-6f);
    ASSERT_NEAR(r4.at(1,1), r3.at(1,1), 1e-6f);
    ASSERT_NEAR(r4.at(3,3), 1.0f, 1e-6f);
    ASSERT_NEAR(r4.at(3,0), 0.0f, 1e-6f);
    return true;
}

TEST(mat4_determinant) {
    Mat4 id = Mat4::identity();
    ASSERT_NEAR(id.determinant(), 1.0f, 1e-6f);

    Mat4 s = Mat4::scale(2.0f, 3.0f, 4.0f);
    ASSERT_NEAR(s.determinant(), 24.0f, 1e-4f);
    return true;
}

TEST(mat4_transpose) {
    Mat4 m = Mat4::identity();
    m.at(0,3) = 7.0f;
    Mat4 t = m.transpose();
    ASSERT_NEAR(t.at(3,0), 7.0f, 1e-6f);
    ASSERT_NEAR(t.at(0,3), 0.0f, 1e-6f);
    return true;
}

// ============================================================
// half_float tests
// ============================================================

TEST(half_float_roundtrip_zero) {
    f16 h(0.0f);
    f32 back = static_cast<f32>(h);
    ASSERT_NEAR(back, 0.0f, 1e-6f);
    ASSERT_TRUE(h.is_zero());
    return true;
}

TEST(half_float_roundtrip_one) {
    f16 h(1.0f);
    f32 back = static_cast<f32>(h);
    ASSERT_NEAR(back, 1.0f, 1e-3f);
    return true;
}

TEST(half_float_roundtrip_various) {
    f32 test_values[] = {0.5f, -0.5f, 2.0f, -2.0f, 100.0f, 0.001f};
    for (f32 v : test_values) {
        f16 h(v);
        f32 back = static_cast<f32>(h);
        f32 tolerance = std::abs(v) * 0.01f; // 1% relative error
        if (tolerance < 1e-3f) tolerance = 1e-3f;
        ASSERT_NEAR(back, v, tolerance);
    }
    return true;
}

TEST(half_float_infinity) {
    f16 inf = f16::infinity();
    ASSERT_TRUE(inf.is_inf());
    ASSERT_TRUE(!inf.is_nan());
    ASSERT_TRUE(!inf.is_zero());

    f32 inf_f = static_cast<f32>(inf);
    ASSERT_TRUE(std::isinf(inf_f));
    return true;
}

TEST(half_float_nan) {
    f16 nan_val = f16::nan();
    ASSERT_TRUE(nan_val.is_nan());
    ASSERT_TRUE(!nan_val.is_inf());
    ASSERT_TRUE(!nan_val.is_zero());

    f32 nan_f = static_cast<f32>(nan_val);
    ASSERT_TRUE(std::isnan(nan_f));
    return true;
}

TEST(half_float_special_constants) {
    ASSERT_TRUE(f16::zero().is_zero());
    ASSERT_NEAR(static_cast<f32>(f16::one()), 1.0f, 1e-3f);
    ASSERT_TRUE(f16::infinity().is_inf());
    ASSERT_TRUE(f16::nan().is_nan());

    // max should be finite and large
    f32 max_val = static_cast<f32>(f16::max());
    ASSERT_TRUE(max_val > 60000.0f);
    ASSERT_TRUE(std::isfinite(max_val));

    // min_positive should be small and positive
    f32 min_pos = static_cast<f32>(f16::min_positive());
    ASSERT_TRUE(min_pos > 0.0f);
    ASSERT_TRUE(min_pos < 0.001f);
    return true;
}

TEST(half_float_denormals) {
    // Very small value that becomes denormalized in half
    f16 tiny(1.0e-7f);
    ASSERT_TRUE(tiny.is_denormal() || tiny.is_zero());
    return true;
}

TEST(half_float_comparison) {
    f16 a(1.0f);
    f16 b(2.0f);
    f16 c(1.0f);

    ASSERT_TRUE(a < b);
    ASSERT_TRUE(b > a);
    ASSERT_TRUE(a <= c);
    ASSERT_TRUE(a >= c);
    ASSERT_TRUE(a == c);
    ASSERT_TRUE(a != b);
    return true;
}

TEST(half_float_negative_zero) {
    f16 pos_zero(0.0f);
    f16 neg_zero(-0.0f);
    // Both should be "zero" in terms of is_zero
    ASSERT_TRUE(pos_zero.is_zero());
    ASSERT_TRUE(neg_zero.is_zero());
    return true;
}

TEST(half_float_overflow_to_inf) {
    // 100000.0f exceeds half range (~65504), should become infinity
    f16 big(100000.0f);
    ASSERT_TRUE(big.is_inf());
    return true;
}
