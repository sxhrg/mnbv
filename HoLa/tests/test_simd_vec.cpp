// tests/test_simd_vec.cpp - SimdVec4f/SimdVec8f及数组操作测试
#include "test_framework.h"

#include "hola/simd/simd_vec.h"

#include <vector>

using namespace hola;
using namespace hola::simd;

// ============================================================
// SimdVec4f 构造
// ============================================================

TEST(simd_vec4f_default_zero) {
    SimdVec4f v;
    for (i32 i = 0; i < 4; ++i) ASSERT_NEAR(v[i], 0.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_broadcast) {
    SimdVec4f v(3.14f);
    for (i32 i = 0; i < 4; ++i) ASSERT_NEAR(v[i], 3.14f, 1e-6f);
    return true;
}

TEST(simd_vec4f_components) {
    SimdVec4f v(1.0f, 2.0f, 3.0f, 4.0f);
    ASSERT_NEAR(v[0], 1.0f, 1e-6f);
    ASSERT_NEAR(v[1], 2.0f, 1e-6f);
    ASSERT_NEAR(v[2], 3.0f, 1e-6f);
    ASSERT_NEAR(v[3], 4.0f, 1e-6f);
    return true;
}

// ============================================================
// SimdVec4f 算术（向量 op 向量）
// ============================================================

TEST(simd_vec4f_add_vec) {
    SimdVec4f a(1.0f, 2.0f, 3.0f, 4.0f);
    SimdVec4f b(10.0f, 20.0f, 30.0f, 40.0f);
    auto r = a + b;
    ASSERT_NEAR(r[0], 11.0f, 1e-6f);
    ASSERT_NEAR(r[1], 22.0f, 1e-6f);
    ASSERT_NEAR(r[2], 33.0f, 1e-6f);
    ASSERT_NEAR(r[3], 44.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_sub_vec) {
    SimdVec4f a(10.0f, 20.0f, 30.0f, 40.0f);
    SimdVec4f b(1.0f, 2.0f, 3.0f, 4.0f);
    auto r = a - b;
    ASSERT_NEAR(r[0], 9.0f, 1e-6f);
    ASSERT_NEAR(r[1], 18.0f, 1e-6f);
    ASSERT_NEAR(r[2], 27.0f, 1e-6f);
    ASSERT_NEAR(r[3], 36.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_mul_vec) {
    SimdVec4f a(2.0f, 3.0f, 4.0f, 5.0f);
    SimdVec4f b(10.0f, 10.0f, 10.0f, 10.0f);
    auto r = a * b;
    ASSERT_NEAR(r[0], 20.0f, 1e-6f);
    ASSERT_NEAR(r[1], 30.0f, 1e-6f);
    ASSERT_NEAR(r[2], 40.0f, 1e-6f);
    ASSERT_NEAR(r[3], 50.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_div_vec) {
    SimdVec4f a(10.0f, 20.0f, 30.0f, 40.0f);
    SimdVec4f b(2.0f, 4.0f, 5.0f, 8.0f);
    auto r = a / b;
    ASSERT_NEAR(r[0], 5.0f, 1e-6f);
    ASSERT_NEAR(r[1], 5.0f, 1e-6f);
    ASSERT_NEAR(r[2], 6.0f, 1e-6f);
    ASSERT_NEAR(r[3], 5.0f, 1e-6f);
    return true;
}

// ============================================================
// SimdVec4f 算术（向量 op 标量）
// ============================================================

TEST(simd_vec4f_add_scalar) {
    SimdVec4f a(1.0f, 2.0f, 3.0f, 4.0f);
    auto r = a + 10.0f;
    ASSERT_NEAR(r[0], 11.0f, 1e-6f);
    ASSERT_NEAR(r[3], 14.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_mul_scalar) {
    SimdVec4f a(1.0f, 2.0f, 3.0f, 4.0f);
    auto r = a * 3.0f;
    ASSERT_NEAR(r[0], 3.0f, 1e-6f);
    ASSERT_NEAR(r[3], 12.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_div_scalar) {
    SimdVec4f a(10.0f, 20.0f, 30.0f, 40.0f);
    auto r = a / 10.0f;
    ASSERT_NEAR(r[0], 1.0f, 1e-6f);
    ASSERT_NEAR(r[3], 4.0f, 1e-6f);
    return true;
}

// ============================================================
// SimdVec4f dot / sum
// ============================================================

TEST(simd_vec4f_dot) {
    SimdVec4f a(1.0f, 2.0f, 3.0f, 4.0f);
    SimdVec4f b(2.0f, 3.0f, 4.0f, 5.0f);
    // 2+6+12+20 = 40
    ASSERT_NEAR(a.dot(b), 40.0f, 1e-5f);
    return true;
}

TEST(simd_vec4f_sum) {
    SimdVec4f a(1.0f, 2.0f, 3.0f, 4.0f);
    ASSERT_NEAR(a.sum(), 10.0f, 1e-5f);
    return true;
}

// ============================================================
// SimdVec4f min / max / sqrt / abs
// ============================================================

TEST(simd_vec4f_min) {
    SimdVec4f a(1.0f, 5.0f, 3.0f, 8.0f);
    SimdVec4f b(2.0f, 4.0f, 6.0f, 7.0f);
    auto r = a.min(b);
    ASSERT_NEAR(r[0], 1.0f, 1e-6f);
    ASSERT_NEAR(r[1], 4.0f, 1e-6f);
    ASSERT_NEAR(r[2], 3.0f, 1e-6f);
    ASSERT_NEAR(r[3], 7.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_max) {
    SimdVec4f a(1.0f, 5.0f, 3.0f, 8.0f);
    SimdVec4f b(2.0f, 4.0f, 6.0f, 7.0f);
    auto r = a.max(b);
    ASSERT_NEAR(r[0], 2.0f, 1e-6f);
    ASSERT_NEAR(r[1], 5.0f, 1e-6f);
    ASSERT_NEAR(r[2], 6.0f, 1e-6f);
    ASSERT_NEAR(r[3], 8.0f, 1e-6f);
    return true;
}

TEST(simd_vec4f_sqrt) {
    SimdVec4f a(1.0f, 4.0f, 9.0f, 16.0f);
    auto r = a.sqrt();
    ASSERT_NEAR(r[0], 1.0f, 1e-5f);
    ASSERT_NEAR(r[1], 2.0f, 1e-5f);
    ASSERT_NEAR(r[2], 3.0f, 1e-5f);
    ASSERT_NEAR(r[3], 4.0f, 1e-5f);
    return true;
}

TEST(simd_vec4f_abs) {
    SimdVec4f a(-1.0f, 2.0f, -3.0f, 0.0f);
    auto r = a.abs();
    ASSERT_NEAR(r[0], 1.0f, 1e-6f);
    ASSERT_NEAR(r[1], 2.0f, 1e-6f);
    ASSERT_NEAR(r[2], 3.0f, 1e-6f);
    ASSERT_NEAR(r[3], 0.0f, 1e-6f);
    return true;
}

// ============================================================
// SimdVec4f load / store
// ============================================================

TEST(simd_vec4f_load_store) {
    f32 src[] = {10.0f, 20.0f, 30.0f, 40.0f};
    auto v = SimdVec4f::load(src);
    ASSERT_NEAR(v[0], 10.0f, 1e-6f);
    ASSERT_NEAR(v[3], 40.0f, 1e-6f);

    f32 dst[4] = {};
    v.store(dst);
    for (i32 i = 0; i < 4; ++i) ASSERT_NEAR(dst[i], src[i], 1e-6f);
    return true;
}

// ============================================================
// SimdVec8f 基本测试
// ============================================================

TEST(simd_vec8f_default_zero) {
    SimdVec8f v;
    for (i32 i = 0; i < 8; ++i) ASSERT_NEAR(v[i], 0.0f, 1e-6f);
    return true;
}

TEST(simd_vec8f_broadcast) {
    SimdVec8f v(2.5f);
    for (i32 i = 0; i < 8; ++i) ASSERT_NEAR(v[i], 2.5f, 1e-6f);
    return true;
}

TEST(simd_vec8f_add_vec) {
    SimdVec8f a(1.0f);
    SimdVec8f b(2.0f);
    auto r = a + b;
    for (i32 i = 0; i < 8; ++i) ASSERT_NEAR(r[i], 3.0f, 1e-6f);
    return true;
}

TEST(simd_vec8f_mul_vec) {
    SimdVec8f a(3.0f);
    SimdVec8f b(4.0f);
    auto r = a * b;
    for (i32 i = 0; i < 8; ++i) ASSERT_NEAR(r[i], 12.0f, 1e-6f);
    return true;
}

TEST(simd_vec8f_dot) {
    SimdVec8f a(1.0f);
    SimdVec8f b(2.0f);
    // 1*2 * 8 = 16
    ASSERT_NEAR(a.dot(b), 16.0f, 1e-5f);
    return true;
}

TEST(simd_vec8f_sum) {
    SimdVec8f a(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f);
    ASSERT_NEAR(a.sum(), 36.0f, 1e-5f);
    return true;
}

TEST(simd_vec8f_min_max) {
    SimdVec8f a(1.0f, 5.0f, 3.0f, 8.0f, 2.0f, 6.0f, 4.0f, 7.0f);
    SimdVec8f b(2.0f, 4.0f, 6.0f, 7.0f, 3.0f, 5.0f, 5.0f, 6.0f);
    auto lo = a.min(b);
    auto hi = a.max(b);
    ASSERT_NEAR(lo[0], 1.0f, 1e-6f);
    ASSERT_NEAR(lo[1], 4.0f, 1e-6f);
    ASSERT_NEAR(hi[0], 2.0f, 1e-6f);
    ASSERT_NEAR(hi[1], 5.0f, 1e-6f);
    return true;
}

TEST(simd_vec8f_sqrt) {
    SimdVec8f a(4.0f);
    auto r = a.sqrt();
    for (i32 i = 0; i < 8; ++i) ASSERT_NEAR(r[i], 2.0f, 1e-5f);
    return true;
}

TEST(simd_vec8f_abs) {
    SimdVec8f a(-1.0f, 2.0f, -3.0f, 0.0f, -5.0f, 6.0f, -7.0f, 8.0f);
    auto r = a.abs();
    ASSERT_NEAR(r[0], 1.0f, 1e-6f);
    ASSERT_NEAR(r[2], 3.0f, 1e-6f);
    ASSERT_NEAR(r[4], 5.0f, 1e-6f);
    ASSERT_NEAR(r[6], 7.0f, 1e-6f);
    return true;
}

TEST(simd_vec8f_load_store) {
    f32 src[] = {1,2,3,4,5,6,7,8};
    auto v = SimdVec8f::load(src);
    f32 dst[8] = {};
    v.store(dst);
    for (i32 i = 0; i < 8; ++i) ASSERT_NEAR(dst[i], src[i], 1e-6f);
    return true;
}

TEST(simd_vec8f_scalar_ops) {
    SimdVec8f a(10.0f);
    auto r1 = a + 5.0f;
    auto r2 = a * 2.0f;
    auto r3 = a / 5.0f;
    auto r4 = a - 3.0f;
    for (i32 i = 0; i < 8; ++i) {
        ASSERT_NEAR(r1[i], 15.0f, 1e-6f);
        ASSERT_NEAR(r2[i], 20.0f, 1e-6f);
        ASSERT_NEAR(r3[i], 2.0f, 1e-6f);
        ASSERT_NEAR(r4[i], 7.0f, 1e-6f);
    }
    return true;
}

// ============================================================
// 数组操作
// ============================================================

TEST(simd_array_add_basic) {
    f32 a[] = {1, 2, 3, 4, 5};
    f32 b[] = {10, 20, 30, 40, 50};
    f32 out[5] = {};
    simd_add_array(a, b, out, 5);
    ASSERT_NEAR(out[0], 11.0f, 1e-6f);
    ASSERT_NEAR(out[4], 55.0f, 1e-6f);
    return true;
}

TEST(simd_array_mul_basic) {
    f32 a[] = {1, 2, 3, 4};
    f32 b[] = {2, 3, 4, 5};
    f32 out[4] = {};
    simd_mul_array(a, b, out, 4);
    ASSERT_NEAR(out[0], 2.0f, 1e-6f);
    ASSERT_NEAR(out[1], 6.0f, 1e-6f);
    ASSERT_NEAR(out[2], 12.0f, 1e-6f);
    ASSERT_NEAR(out[3], 20.0f, 1e-6f);
    return true;
}

TEST(simd_array_dot_basic) {
    f32 a[] = {1, 2, 3, 4};
    f32 b[] = {2, 3, 4, 5};
    f32 r = simd_dot_array(a, b, 4);
    ASSERT_NEAR(r, 40.0f, 1e-5f);
    return true;
}

TEST(simd_array_add_large) {
    constexpr i32 N = 10000;
    std::vector<f32> a(N), b(N), out(N);
    for (i32 i = 0; i < N; ++i) {
        a[i] = static_cast<f32>(i);
        b[i] = static_cast<f32>(N - i);
    }
    simd_add_array(a.data(), b.data(), out.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(out[i], static_cast<f32>(N), 1e-4f);
    }
    return true;
}

TEST(simd_array_dot_large) {
    constexpr i32 N = 10000;
    std::vector<f32> a(N, 1.0f), b(N, 1.0f);
    f32 r = simd_dot_array(a.data(), b.data(), N);
    ASSERT_NEAR(r, static_cast<f32>(N), 1.0f);
    return true;
}

TEST(simd_array_zero_count) {
    f32 a[] = {1.0f};
    f32 b[] = {2.0f};
    f32 out[] = {99.0f};
    simd_add_array(a, b, out, 0);
    ASSERT_NEAR(out[0], 99.0f, 1e-6f); // unchanged
    ASSERT_NEAR(simd_dot_array(a, b, 0), 0.0f, 1e-6f);
    return true;
}
