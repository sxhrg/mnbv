// tests/test_simd_deep2.cpp - Deep SIMD tests for image_ops, audio_ops, math_ops, color_ops
#include "test_framework.h"

#include "hola/simd/image_ops.h"
#include "hola/simd/audio_ops.h"
#include "hola/simd/math_ops.h"
#include "hola/simd/color_ops.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::simd;

// ============================================================
// image_ops: premultiply_alpha_u8
// ============================================================

TEST(simd_img_premul_u8_opaque) {
    u8 data[] = { 100, 150, 200, 255 };
    premultiply_alpha_u8(data, 1);
    ASSERT_EQ(data[0], 100);
    ASSERT_EQ(data[1], 150);
    ASSERT_EQ(data[2], 200);
    ASSERT_EQ(data[3], 255);
    return true;
}

TEST(simd_img_premul_u8_transparent) {
    u8 data[] = { 100, 150, 200, 0 };
    premultiply_alpha_u8(data, 1);
    ASSERT_EQ(data[0], 0);
    ASSERT_EQ(data[1], 0);
    ASSERT_EQ(data[2], 0);
    ASSERT_EQ(data[3], 0);
    return true;
}

TEST(simd_img_premul_u8_half) {
    u8 data[] = { 200, 100, 50, 128 };
    premultiply_alpha_u8(data, 1);
    ASSERT_TRUE(data[0] >= 99 && data[0] <= 101);
    ASSERT_TRUE(data[1] >= 49 && data[1] <= 51);
    ASSERT_EQ(data[3], 128);
    return true;
}

TEST(simd_img_premul_unpremul_u8_roundtrip) {
    u8 data[] = { 200, 100, 50, 200, 255, 128, 64, 180 };
    u8 orig[8];
    std::memcpy(orig, data, 8);
    premultiply_alpha_u8(data, 2);
    unpremultiply_alpha_u8(data, 2);
    for (int i = 0; i < 2; ++i) {
        int off = i * 4;
        for (int c = 0; c < 3; ++c)
            ASSERT_TRUE(std::abs(static_cast<int>(data[off+c]) - static_cast<int>(orig[off+c])) <= 2);
        ASSERT_EQ(data[off+3], orig[off+3]);
    }
    return true;
}

// ============================================================
// image_ops: convert_rgba_to_bgra
// ============================================================

TEST(simd_img_rgba_bgra_swizzle) {
    u8 src[] = { 10, 20, 30, 40, 50, 60, 70, 80 };
    u8 dst[8];
    convert_rgba_to_bgra(dst, src, 2);
    ASSERT_EQ(dst[0], 30); ASSERT_EQ(dst[1], 20); ASSERT_EQ(dst[2], 10); ASSERT_EQ(dst[3], 40);
    ASSERT_EQ(dst[4], 70); ASSERT_EQ(dst[5], 60); ASSERT_EQ(dst[6], 50); ASSERT_EQ(dst[7], 80);
    return true;
}

TEST(simd_img_rgba_bgra_large) {
    constexpr i32 N = 1000;
    std::vector<u8> src(N * 4), dst(N * 4);
    for (i32 i = 0; i < N * 4; ++i) src[i] = static_cast<u8>(i % 256);
    convert_rgba_to_bgra(dst.data(), src.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_EQ(dst[i*4+0], src[i*4+2]);
        ASSERT_EQ(dst[i*4+1], src[i*4+1]);
        ASSERT_EQ(dst[i*4+2], src[i*4+0]);
        ASSERT_EQ(dst[i*4+3], src[i*4+3]);
    }
    return true;
}

TEST(simd_img_rgba_bgra_double_swap_identity) {
    u8 data[] = { 11, 22, 33, 44 };
    u8 tmp[4], out[4];
    convert_rgba_to_bgra(tmp, data, 1);
    convert_rgba_to_bgra(out, tmp, 1);
    for (int i = 0; i < 4; ++i) ASSERT_EQ(out[i], data[i]);
    return true;
}

// ============================================================
// image_ops: blend_normal_f32
// ============================================================

TEST(simd_img_blend_normal_opaque) {
    f32 src[] = { 1.0f, 0.0f, 0.0f, 1.0f };
    f32 dst[] = { 0.0f, 1.0f, 0.0f, 1.0f };
    blend_normal_f32(dst, src, 1);
    ASSERT_NEAR(dst[0], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 0.0f, 1e-5f);
    ASSERT_NEAR(dst[2], 0.0f, 1e-5f);
    return true;
}

TEST(simd_img_blend_normal_transparent) {
    f32 src[] = { 1.0f, 0.0f, 0.0f, 0.0f };
    f32 dst[] = { 0.0f, 1.0f, 0.0f, 1.0f };
    blend_normal_f32(dst, src, 1);
    ASSERT_NEAR(dst[0], 0.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 1.0f, 1e-5f);
    return true;
}

TEST(simd_img_blend_normal_half) {
    f32 src[] = { 1.0f, 0.0f, 0.0f, 0.5f };
    f32 dst[] = { 0.0f, 1.0f, 0.0f, 1.0f };
    blend_normal_f32(dst, src, 1);
    ASSERT_NEAR(dst[0], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 0.5f, 1e-5f);
    return true;
}

// ============================================================
// image_ops: apply_lut_1d
// ============================================================

TEST(simd_img_lut_identity) {
    constexpr i32 LUT_SIZE = 256;
    std::vector<f32> lut(LUT_SIZE);
    for (i32 i = 0; i < LUT_SIZE; ++i)
        lut[i] = static_cast<f32>(i) / 255.0f;
    f32 data[] = { 0.0f, 0.5f, 1.0f, 0.8f };
    apply_lut_1d(data, 1, lut.data(), LUT_SIZE);
    ASSERT_NEAR(data[0], 0.0f, 1e-3f);
    ASSERT_NEAR(data[1], 0.5f, 1e-2f);
    ASSERT_NEAR(data[2], 1.0f, 1e-3f);
    ASSERT_NEAR(data[3], 0.8f, 1e-5f);
    return true;
}

TEST(simd_img_lut_invert) {
    constexpr i32 LUT_SIZE = 256;
    std::vector<f32> lut(LUT_SIZE);
    for (i32 i = 0; i < LUT_SIZE; ++i)
        lut[i] = 1.0f - static_cast<f32>(i) / 255.0f;
    f32 data[] = { 0.0f, 1.0f, 0.5f, 1.0f };
    apply_lut_1d(data, 1, lut.data(), LUT_SIZE);
    ASSERT_NEAR(data[0], 1.0f, 1e-2f);
    ASSERT_NEAR(data[1], 0.0f, 1e-2f);
    ASSERT_NEAR(data[3], 1.0f, 1e-5f);
    return true;
}

// ============================================================
// audio_ops: mix_stereo
// ============================================================

TEST(simd_audio_mix_stereo_basic) {
    f32 dst[] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f };
    f32 src[] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    mix_stereo(dst, src, 4, 2.0f, 1.0f);
    ASSERT_NEAR(dst[0], 2.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 2.5f, 1e-5f);
    return true;
}

TEST(simd_audio_mix_stereo_large) {
    constexpr i32 N = 1000;
    std::vector<f32> dst(N * 2, 0.0f);
    std::vector<f32> src(N * 2, 1.0f);
    mix_stereo(dst.data(), src.data(), N, 0.5f, 0.25f);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i*2], 0.5f, 1e-5f);
        ASSERT_NEAR(dst[i*2+1], 0.25f, 1e-5f);
    }
    return true;
}

// ============================================================
// audio_ops: apply_gain_ramp
// ============================================================

TEST(simd_audio_gain_ramp_linear) {
    f32 data[] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    apply_gain_ramp(data, 5, 0.0f, 1.0f);
    ASSERT_NEAR(data[0], 0.0f, 1e-5f);
    ASSERT_NEAR(data[2], 0.5f, 1e-5f);
    ASSERT_NEAR(data[4], 1.0f, 1e-5f);
    return true;
}

TEST(simd_audio_gain_ramp_large) {
    constexpr i32 N = 1024;
    std::vector<f32> data(N, 1.0f);
    apply_gain_ramp(data.data(), N, 0.0f, 1.0f);
    ASSERT_NEAR(data[0], 0.0f, 1e-4f);
    ASSERT_NEAR(data[N-1], 1.0f, 1e-4f);
    ASSERT_NEAR(data[N/2], 0.5f, 1e-2f);
    return true;
}

// ============================================================
// audio_ops: interleave/deinterleave channels
// ============================================================

TEST(simd_audio_interleave_deinterleave_roundtrip) {
    constexpr i32 N = 100;
    std::vector<f32> left(N), right(N), interleaved(N * 2);
    std::vector<f32> left_out(N), right_out(N);
    for (i32 i = 0; i < N; ++i) {
        left[i] = static_cast<f32>(i) * 0.01f;
        right[i] = static_cast<f32>(i) * -0.01f;
    }
    interleave_channels(interleaved.data(), left.data(), right.data(), N);
    deinterleave_channels(left_out.data(), right_out.data(), interleaved.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(left_out[i], left[i], 1e-6f);
        ASSERT_NEAR(right_out[i], right[i], 1e-6f);
    }
    return true;
}

// ============================================================
// audio_ops: peak_sample / rms_level
// ============================================================

TEST(simd_audio_peak_sample) {
    f32 data[] = { 0.1f, -0.8f, 0.3f, -0.2f, 0.5f };
    f32 peak = peak_sample(data, 5);
    ASSERT_NEAR(peak, 0.8f, 1e-5f);
    return true;
}

TEST(simd_audio_rms_dc) {
    constexpr i32 N = 1024;
    std::vector<f32> data(N, 0.5f);
    f32 rms = rms_level(data.data(), N);
    ASSERT_NEAR(rms, 0.5f, 1e-4f);
    return true;
}

// ============================================================
// math_ops: fast_exp
// ============================================================

TEST(simd_math_fast_exp_basic) {
    f32 src[] = { 0.0f, 1.0f, -1.0f, 2.0f };
    f32 dst[4];
    fast_exp(dst, src, 4);
    ASSERT_NEAR(dst[0], 1.0f, 0.05f);
    ASSERT_NEAR(dst[1], std::exp(1.0f), 0.15f);
    ASSERT_NEAR(dst[2], std::exp(-1.0f), 0.05f);
    return true;
}

// ============================================================
// math_ops: fast_log
// ============================================================

TEST(simd_math_fast_log_basic) {
    f32 src[] = { 1.0f, 2.718281828f, 10.0f, 0.5f };
    f32 dst[4];
    fast_log(dst, src, 4);
    ASSERT_NEAR(dst[0], 0.0f, 0.1f);
    ASSERT_NEAR(dst[1], 1.0f, 0.15f);
    return true;
}

// ============================================================
// math_ops: fast_sin_cos
// ============================================================

TEST(simd_math_sin_cos_zero) {
    f32 angles[] = { 0.0f, 0.0f, 0.0f, 0.0f };
    f32 s[4], c[4];
    fast_sin_cos(s, c, angles, 4);
    ASSERT_NEAR(s[0], 0.0f, 1e-4f);
    ASSERT_NEAR(c[0], 1.0f, 1e-4f);
    return true;
}

TEST(simd_math_sin_cos_known) {
    constexpr f32 pi = 3.14159265358979f;
    f32 angles[] = { pi / 2.0f, pi, pi * 1.5f, pi * 2.0f };
    f32 s[4], c[4];
    fast_sin_cos(s, c, angles, 4);
    ASSERT_NEAR(s[0], 1.0f, 0.01f);
    ASSERT_NEAR(c[0], 0.0f, 0.01f);
    ASSERT_NEAR(s[1], 0.0f, 0.01f);
    ASSERT_NEAR(c[1], -1.0f, 0.01f);
    return true;
}

// ============================================================
// math_ops: dot_product
// ============================================================

TEST(simd_math_dot_product_basic) {
    f32 a[] = { 1.0f, 2.0f, 3.0f, 4.0f };
    f32 b[] = { 5.0f, 6.0f, 7.0f, 8.0f };
    f32 result = dot_product(a, b, 4);
    ASSERT_NEAR(result, 70.0f, 1e-4f);
    return true;
}

TEST(simd_math_dot_product_large) {
    constexpr i32 N = 10000;
    std::vector<f32> a(N, 1.0f), b(N, 2.0f);
    f32 result = dot_product(a.data(), b.data(), N);
    ASSERT_NEAR(result, 20000.0f, 1.0f);
    return true;
}

// ============================================================
// math_ops: matrix4x4_mul
// ============================================================

TEST(simd_math_mat4_identity) {
    f32 identity[16] = {
        1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
    };
    f32 m[16] = {
        1,2,3,4, 5,6,7,8, 9,10,11,12, 13,14,15,16
    };
    f32 dst[16];
    matrix4x4_mul(dst, identity, m);
    for (int i = 0; i < 16; ++i)
        ASSERT_NEAR(dst[i], m[i], 1e-4f);
    return true;
}

TEST(simd_math_mat4_mul_identity_reverse) {
    f32 identity[16] = {
        1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
    };
    f32 m[16] = {
        2,0,0,0, 0,3,0,0, 0,0,4,0, 1,2,3,1
    };
    f32 dst[16];
    matrix4x4_mul(dst, m, identity);
    for (int i = 0; i < 16; ++i)
        ASSERT_NEAR(dst[i], m[i], 1e-4f);
    return true;
}

// ============================================================
// math_ops: normalize_vec3_array
// ============================================================

TEST(simd_math_normalize_vec3) {
    f32 data[] = { 3.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.0f };
    normalize_vec3_array(data, 2);
    ASSERT_NEAR(data[0], 0.6f, 1e-3f);
    ASSERT_NEAR(data[1], 0.0f, 1e-3f);
    ASSERT_NEAR(data[2], 0.8f, 1e-3f);
    ASSERT_NEAR(data[3], 0.0f, 1e-6f);
    return true;
}

// ============================================================
// color_ops: rgb_to_hsv / hsv_to_rgb roundtrip
// ============================================================

TEST(simd_color_hsv_roundtrip) {
    f32 data[] = { 0.8f, 0.3f, 0.5f, 1.0f };
    f32 orig[4];
    std::memcpy(orig, data, sizeof(data));
    rgb_to_hsv(data, 1);
    hsv_to_rgb(data, 1);
    ASSERT_NEAR(data[0], orig[0], 1e-4f);
    ASSERT_NEAR(data[1], orig[1], 1e-4f);
    ASSERT_NEAR(data[2], orig[2], 1e-4f);
    ASSERT_NEAR(data[3], orig[3], 1e-6f);
    return true;
}

TEST(simd_color_hsv_roundtrip_multi) {
    constexpr i32 N = 100;
    std::vector<f32> data(N * 4);
    for (i32 i = 0; i < N; ++i) {
        data[i*4+0] = static_cast<f32>(i % 10) / 10.0f;
        data[i*4+1] = static_cast<f32>((i+3) % 10) / 10.0f;
        data[i*4+2] = static_cast<f32>((i+7) % 10) / 10.0f;
        data[i*4+3] = 1.0f;
    }
    std::vector<f32> orig = data;
    rgb_to_hsv(data.data(), N);
    hsv_to_rgb(data.data(), N);
    for (i32 i = 0; i < N * 4; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-4f);
    return true;
}

TEST(simd_color_rgb_to_hsv_red) {
    f32 data[] = { 1.0f, 0.0f, 0.0f, 1.0f };
    rgb_to_hsv(data, 1);
    ASSERT_NEAR(data[0], 0.0f, 1e-5f);
    ASSERT_NEAR(data[1], 1.0f, 1e-5f);
    ASSERT_NEAR(data[2], 1.0f, 1e-5f);
    return true;
}

// ============================================================
// color_ops: apply_color_matrix_3x3
// ============================================================

TEST(simd_color_matrix_identity) {
    f32 identity[] = { 1,0,0, 0,1,0, 0,0,1 };
    f32 data[] = { 0.2f, 0.4f, 0.6f, 1.0f };
    apply_color_matrix_3x3(data, 1, identity);
    ASSERT_NEAR(data[0], 0.2f, 1e-5f);
    ASSERT_NEAR(data[1], 0.4f, 1e-5f);
    ASSERT_NEAR(data[2], 0.6f, 1e-5f);
    ASSERT_NEAR(data[3], 1.0f, 1e-6f);
    return true;
}

TEST(simd_color_matrix_swap_rg) {
    f32 swap_rg[] = { 0,1,0, 1,0,0, 0,0,1 };
    f32 data[] = { 0.2f, 0.8f, 0.5f, 1.0f };
    apply_color_matrix_3x3(data, 1, swap_rg);
    ASSERT_NEAR(data[0], 0.8f, 1e-5f);
    ASSERT_NEAR(data[1], 0.2f, 1e-5f);
    ASSERT_NEAR(data[2], 0.5f, 1e-5f);
    return true;
}

// ============================================================
// color_ops: linear_to_srgb / srgb_to_linear
// ============================================================

TEST(simd_color_srgb_endpoints) {
    f32 data[] = { 0.0f, 1.0f, 0.0f, 1.0f };
    linear_to_srgb(data, 1);
    ASSERT_NEAR(data[0], 0.0f, 1e-3f);
    ASSERT_NEAR(data[1], 1.0f, 1e-3f);
    ASSERT_NEAR(data[3], 1.0f, 1e-6f);
    return true;
}

TEST(simd_color_srgb_roundtrip) {
    f32 data[] = { 0.5f, 0.2f, 0.8f, 0.9f };
    f32 orig[4];
    std::memcpy(orig, data, sizeof(data));
    linear_to_srgb(data, 1);
    srgb_to_linear(data, 1);
    ASSERT_NEAR(data[0], orig[0], 0.05f);
    ASSERT_NEAR(data[1], orig[1], 0.05f);
    ASSERT_NEAR(data[2], orig[2], 0.05f);
    ASSERT_NEAR(data[3], orig[3], 1e-6f);
    return true;
}
