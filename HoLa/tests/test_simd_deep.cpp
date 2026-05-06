// tests/test_simd_deep.cpp - Deep SIMD kernel tests (img + dsp)
#include "test_framework.h"

#include "hola/simd/img_kernels.h"
#include "hola/simd/dsp_kernels.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::simd;

// ============================================================
// img_kernels: convert_rgba8_to_f32 / convert_f32_to_rgba8 round-trip
// ============================================================

TEST(simd_img_convert_rgba8_f32_roundtrip_small) {
    u8 src[] = { 0,128,255,64, 10,20,30,40 };
    f32 tmp[8];
    u8 dst[8];
    convert_rgba8_to_f32(tmp, src, 2);
    convert_f32_to_rgba8(dst, tmp, 2);
    for (int i = 0; i < 8; ++i)
        ASSERT_EQ(dst[i], src[i]);
    return true;
}

TEST(simd_img_convert_rgba8_f32_roundtrip_large) {
    constexpr i32 N = 1024;
    std::vector<u8> src(N * 4);
    for (i32 i = 0; i < N * 4; ++i) src[i] = static_cast<u8>(i % 256);
    std::vector<f32> tmp(N * 4);
    std::vector<u8> dst(N * 4);
    convert_rgba8_to_f32(tmp.data(), src.data(), N);
    convert_f32_to_rgba8(dst.data(), tmp.data(), N);
    for (i32 i = 0; i < N * 4; ++i)
        ASSERT_EQ(dst[i], src[i]);
    return true;
}

TEST(simd_img_convert_rgba8_f32_values) {
    u8 src[] = { 0, 255, 128, 1 };
    f32 dst[4];
    convert_rgba8_to_f32(dst, src, 1);
    ASSERT_NEAR(dst[0], 0.0f, 1e-6f);
    ASSERT_NEAR(dst[1], 1.0f, 1e-6f);
    ASSERT_NEAR(dst[2], 128.0f / 255.0f, 1e-4f);
    ASSERT_NEAR(dst[3], 1.0f / 255.0f, 1e-4f);
    return true;
}

// ============================================================
// img_kernels: convert_bgra8_to_rgba8
// ============================================================

TEST(simd_img_bgra_to_rgba_small) {
    u8 src[] = { 10,20,30,40, 50,60,70,80 };
    u8 dst[8];
    convert_bgra8_to_rgba8(dst, src, 2);
    ASSERT_EQ(dst[0], 30); ASSERT_EQ(dst[1], 20); ASSERT_EQ(dst[2], 10); ASSERT_EQ(dst[3], 40);
    ASSERT_EQ(dst[4], 70); ASSERT_EQ(dst[5], 60); ASSERT_EQ(dst[6], 50); ASSERT_EQ(dst[7], 80);
    return true;
}

TEST(simd_img_bgra_to_rgba_large) {
    constexpr i32 N = 1000;
    std::vector<u8> src(N * 4), dst(N * 4);
    for (i32 i = 0; i < N; ++i) {
        src[i*4+0] = static_cast<u8>(i % 256);
        src[i*4+1] = static_cast<u8>((i+1) % 256);
        src[i*4+2] = static_cast<u8>((i+2) % 256);
        src[i*4+3] = static_cast<u8>((i+3) % 256);
    }
    convert_bgra8_to_rgba8(dst.data(), src.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_EQ(dst[i*4+0], src[i*4+2]);
        ASSERT_EQ(dst[i*4+1], src[i*4+1]);
        ASSERT_EQ(dst[i*4+2], src[i*4+0]);
        ASSERT_EQ(dst[i*4+3], src[i*4+3]);
    }
    return true;
}

// ============================================================
// img_kernels: blend_over_rgba8
// ============================================================

TEST(simd_img_blend_over_opaque) {
    u8 src[] = { 100, 150, 200, 255 };
    u8 dst[] = { 10, 20, 30, 40 };
    blend_over_rgba8(dst, src, 1);
    ASSERT_EQ(dst[0], 100);
    ASSERT_EQ(dst[1], 150);
    ASSERT_EQ(dst[2], 200);
    ASSERT_EQ(dst[3], 255);
    return true;
}

TEST(simd_img_blend_over_transparent) {
    u8 src[] = { 100, 150, 200, 0 };
    u8 dst[] = { 10, 20, 30, 40 };
    blend_over_rgba8(dst, src, 1);
    ASSERT_EQ(dst[0], 10);
    ASSERT_EQ(dst[1], 20);
    ASSERT_EQ(dst[2], 30);
    ASSERT_EQ(dst[3], 40);
    return true;
}

TEST(simd_img_blend_over_half_alpha) {
    u8 src[] = { 200, 0, 0, 128 };
    u8 dst[] = { 0, 200, 0, 255 };
    blend_over_rgba8(dst, src, 1);
    ASSERT_TRUE(dst[0] >= 199 && dst[0] <= 201);
    ASSERT_TRUE(dst[1] >= 99 && dst[1] <= 101);
    return true;
}

TEST(simd_img_blend_over_multi) {
    constexpr i32 N = 100;
    std::vector<u8> src(N * 4, 0), dst(N * 4, 0);
    for (i32 i = 0; i < N; ++i) {
        src[i*4+0] = 255; src[i*4+3] = 255;
        dst[i*4+1] = 128; dst[i*4+3] = 128;
    }
    blend_over_rgba8(dst.data(), src.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_EQ(dst[i*4+0], 255);
        ASSERT_EQ(dst[i*4+3], 255);
    }
    return true;
}

// ============================================================
// img_kernels: box_blur (uniform image unchanged)
// ============================================================

TEST(simd_img_box_blur_h_uniform) {
    constexpr i32 W = 16, H = 4;
    std::vector<f32> src(W * H * 4, 0.5f);
    std::vector<f32> dst(W * H * 4, 0.0f);
    box_blur_h_f32(dst.data(), src.data(), W, H, 3);
    for (i32 i = 0; i < W * H * 4; ++i)
        ASSERT_NEAR(dst[i], 0.5f, 1e-4f);
    return true;
}

TEST(simd_img_box_blur_v_uniform) {
    constexpr i32 W = 8, H = 16;
    std::vector<f32> src(W * H * 4, 0.75f);
    std::vector<f32> dst(W * H * 4, 0.0f);
    box_blur_v_f32(dst.data(), src.data(), W, H, 2);
    for (i32 i = 0; i < W * H * 4; ++i)
        ASSERT_NEAR(dst[i], 0.75f, 1e-4f);
    return true;
}

// ============================================================
// img_kernels: brightness_contrast
// ============================================================

TEST(simd_img_brightness_contrast_identity) {
    std::vector<f32> data = { 0.2f, 0.4f, 0.6f, 1.0f, 0.1f, 0.3f, 0.5f, 0.8f };
    std::vector<f32> orig = data;
    adjust_brightness_contrast_f32(data.data(), 2, 0.0f, 1.0f);
    for (int i = 0; i < 8; ++i) {
        if (i % 4 == 3) continue;
        ASSERT_NEAR(data[i], orig[i], 1e-5f);
    }
    return true;
}

TEST(simd_img_brightness_contrast_bright) {
    std::vector<f32> data = { 0.5f, 0.5f, 0.5f, 1.0f };
    adjust_brightness_contrast_f32(data.data(), 1, 0.1f, 1.0f);
    ASSERT_NEAR(data[0], 0.6f, 1e-5f);
    ASSERT_NEAR(data[1], 0.6f, 1e-5f);
    ASSERT_NEAR(data[2], 0.6f, 1e-5f);
    return true;
}

TEST(simd_img_brightness_contrast_large) {
    constexpr i32 N = 1000;
    std::vector<f32> data(N * 4, 0.5f);
    adjust_brightness_contrast_f32(data.data(), N, 0.0f, 2.0f);
    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(data[i * 4], 0.5f, 1e-5f);
    return true;
}

// ============================================================
// img_kernels: desaturate
// ============================================================

TEST(simd_img_desaturate_gray) {
    std::vector<f32> data = { 0.5f, 0.5f, 0.5f, 1.0f };
    desaturate_f32(data.data(), 1);
    ASSERT_NEAR(data[0], 0.5f, 1e-4f);
    ASSERT_NEAR(data[1], 0.5f, 1e-4f);
    ASSERT_NEAR(data[2], 0.5f, 1e-4f);
    ASSERT_NEAR(data[3], 1.0f, 1e-6f);
    return true;
}

TEST(simd_img_desaturate_color) {
    std::vector<f32> data = { 1.0f, 0.0f, 0.0f, 1.0f };
    desaturate_f32(data.data(), 1);
    f32 expected = 0.2126f;
    ASSERT_NEAR(data[0], expected, 1e-4f);
    ASSERT_NEAR(data[1], expected, 1e-4f);
    ASSERT_NEAR(data[2], expected, 1e-4f);
    return true;
}

// ============================================================
// img_kernels: premultiply / unpremultiply round-trip
// ============================================================

TEST(simd_img_premultiply_unpremultiply_roundtrip) {
    std::vector<f32> data = { 0.8f, 0.6f, 0.4f, 0.5f, 1.0f, 0.5f, 0.25f, 0.75f };
    std::vector<f32> orig = data;
    premultiply_alpha_f32(data.data(), 2);
    ASSERT_NEAR(data[0], 0.4f, 1e-5f);
    ASSERT_NEAR(data[3], 0.5f, 1e-5f);
    unpremultiply_alpha_f32(data.data(), 2);
    for (int i = 0; i < 8; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-4f);
    return true;
}

TEST(simd_img_premultiply_zero_alpha) {
    std::vector<f32> data = { 0.5f, 0.5f, 0.5f, 0.0f };
    premultiply_alpha_f32(data.data(), 1);
    ASSERT_NEAR(data[0], 0.0f, 1e-6f);
    ASSERT_NEAR(data[3], 0.0f, 1e-6f);
    return true;
}

TEST(simd_img_premultiply_large) {
    constexpr i32 N = 500;
    std::vector<f32> data(N * 4);
    for (i32 i = 0; i < N; ++i) {
        data[i*4+0] = 0.8f;
        data[i*4+1] = 0.6f;
        data[i*4+2] = 0.4f;
        data[i*4+3] = 0.5f;
    }
    std::vector<f32> orig = data;
    premultiply_alpha_f32(data.data(), N);
    unpremultiply_alpha_f32(data.data(), N);
    for (i32 i = 0; i < N * 4; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-4f);
    return true;
}

// ============================================================
// img_kernels: scale_nearest_rgba8
// ============================================================

TEST(simd_img_scale_nearest_identity) {
    u8 src[] = { 10,20,30,40, 50,60,70,80, 90,100,110,120, 130,140,150,160 };
    u8 dst[16];
    scale_nearest_rgba8(dst, 2, 2, src, 2, 2);
    for (int i = 0; i < 16; ++i)
        ASSERT_EQ(dst[i], src[i]);
    return true;
}

// ============================================================
// dsp_kernels: mix_audio
// ============================================================

TEST(simd_dsp_mix_audio_basic) {
    f32 dst[] = { 1.0f, 2.0f, 3.0f, 4.0f };
    f32 src[] = { 0.5f, 0.5f, 0.5f, 0.5f };
    mix_audio(dst, src, 4, 2.0f);
    ASSERT_NEAR(dst[0], 2.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 3.0f, 1e-5f);
    ASSERT_NEAR(dst[2], 4.0f, 1e-5f);
    ASSERT_NEAR(dst[3], 5.0f, 1e-5f);
    return true;
}

TEST(simd_dsp_mix_audio_large) {
    constexpr i32 N = 10000;
    std::vector<f32> dst(N, 1.0f);
    std::vector<f32> src(N, 0.5f);
    mix_audio(dst.data(), src.data(), N, 2.0f);
    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(dst[i], 2.0f, 1e-4f);
    return true;
}

TEST(simd_dsp_mix_audio_unaligned) {
    constexpr i32 N = 13;
    std::vector<f32> dst(N, 0.0f);
    std::vector<f32> src(N, 1.0f);
    mix_audio(dst.data(), src.data(), N, 0.5f);
    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(dst[i], 0.5f, 1e-5f);
    return true;
}

// ============================================================
// dsp_kernels: interleave / deinterleave round-trip
// ============================================================

TEST(simd_dsp_interleave_deinterleave_roundtrip) {
    constexpr i32 N = 64;
    std::vector<f32> left(N), right(N), interleaved(N * 2);
    std::vector<f32> left_out(N), right_out(N);
    for (i32 i = 0; i < N; ++i) {
        left[i] = static_cast<f32>(i);
        right[i] = static_cast<f32>(i + 100);
    }
    interleave_stereo(interleaved.data(), left.data(), right.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(interleaved[i*2], left[i], 1e-6f);
        ASSERT_NEAR(interleaved[i*2+1], right[i], 1e-6f);
    }
    deinterleave_stereo(left_out.data(), right_out.data(), interleaved.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(left_out[i], left[i], 1e-6f);
        ASSERT_NEAR(right_out[i], right[i], 1e-6f);
    }
    return true;
}

TEST(simd_dsp_interleave_deinterleave_unaligned) {
    constexpr i32 N = 13;
    std::vector<f32> left(N), right(N), interleaved(N * 2);
    std::vector<f32> left_out(N), right_out(N);
    for (i32 i = 0; i < N; ++i) {
        left[i] = static_cast<f32>(i) * 0.1f;
        right[i] = static_cast<f32>(i) * -0.1f;
    }
    interleave_stereo(interleaved.data(), left.data(), right.data(), N);
    deinterleave_stereo(left_out.data(), right_out.data(), interleaved.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(left_out[i], left[i], 1e-5f);
        ASSERT_NEAR(right_out[i], right[i], 1e-5f);
    }
    return true;
}

// ============================================================
// dsp_kernels: peak_detect
// ============================================================

TEST(simd_dsp_peak_detect_basic) {
    f32 data[] = { 0.1f, -0.5f, 0.3f, -0.9f, 0.2f };
    f32 peak = peak_detect(data, 5);
    ASSERT_NEAR(peak, 0.9f, 1e-5f);
    return true;
}

TEST(simd_dsp_peak_detect_large) {
    constexpr i32 N = 10000;
    std::vector<f32> data(N, 0.1f);
    data[5555] = -0.99f;
    f32 peak = peak_detect(data.data(), N);
    ASSERT_NEAR(peak, 0.99f, 1e-5f);
    return true;
}

TEST(simd_dsp_peak_detect_unaligned) {
    constexpr i32 N = 13;
    std::vector<f32> data(N, 0.0f);
    data[12] = 0.77f;
    f32 peak = peak_detect(data.data(), N);
    ASSERT_NEAR(peak, 0.77f, 1e-5f);
    return true;
}

// ============================================================
// dsp_kernels: rms_calculate
// ============================================================

TEST(simd_dsp_rms_dc_signal) {
    constexpr i32 N = 1024;
    std::vector<f32> data(N, 0.5f);
    f32 rms = rms_calculate(data.data(), N);
    ASSERT_NEAR(rms, 0.5f, 1e-4f);
    return true;
}

TEST(simd_dsp_rms_known) {
    f32 data[] = { 1.0f, -1.0f, 1.0f, -1.0f };
    f32 rms = rms_calculate(data, 4);
    ASSERT_NEAR(rms, 1.0f, 1e-5f);
    return true;
}

TEST(simd_dsp_rms_large) {
    constexpr i32 N = 10000;
    std::vector<f32> data(N, 0.3f);
    f32 rms = rms_calculate(data.data(), N);
    ASSERT_NEAR(rms, 0.3f, 1e-3f);
    return true;
}

// ============================================================
// dsp_kernels: apply_window
// ============================================================

TEST(simd_dsp_apply_window_basic) {
    f32 samples[] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f };
    f32 window[]  = { 0.0f, 0.5f, 1.0f, 0.5f, 0.0f };
    apply_window(samples, window, 5);
    ASSERT_NEAR(samples[0], 0.0f, 1e-6f);
    ASSERT_NEAR(samples[1], 1.0f, 1e-6f);
    ASSERT_NEAR(samples[2], 3.0f, 1e-6f);
    ASSERT_NEAR(samples[3], 2.0f, 1e-6f);
    ASSERT_NEAR(samples[4], 0.0f, 1e-6f);
    return true;
}

TEST(simd_dsp_apply_window_large) {
    constexpr i32 N = 10000;
    std::vector<f32> samples(N, 2.0f);
    std::vector<f32> window(N, 0.5f);
    apply_window(samples.data(), window.data(), N);
    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(samples[i], 1.0f, 1e-5f);
    return true;
}

// ============================================================
// dsp_kernels: resample_linear
// ============================================================

TEST(simd_dsp_resample_half_rate) {
    f32 src[] = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f };
    f32 dst[4];
    resample_linear(dst, 4, src, 8, 2.0);
    ASSERT_NEAR(dst[0], 0.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 2.0f, 1e-5f);
    ASSERT_NEAR(dst[2], 4.0f, 1e-5f);
    ASSERT_NEAR(dst[3], 6.0f, 1e-5f);
    return true;
}

TEST(simd_dsp_resample_identity) {
    constexpr i32 N = 16;
    f32 src[N], dst[N];
    for (i32 i = 0; i < N; ++i) src[i] = static_cast<f32>(i);
    resample_linear(dst, N, src, N, 1.0);
    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(dst[i], src[i], 1e-5f);
    return true;
}

// ============================================================
// dsp_kernels: complex_multiply
// ============================================================

TEST(simd_dsp_complex_multiply_basic) {
    f32 a_re[] = { 3.0f };
    f32 a_im[] = { 4.0f };
    f32 b_re[] = { 1.0f };
    f32 b_im[] = { 2.0f };
    f32 dst_re[1], dst_im[1];
    complex_multiply(dst_re, dst_im, a_re, a_im, b_re, b_im, 1);
    ASSERT_NEAR(dst_re[0], -5.0f, 1e-5f);
    ASSERT_NEAR(dst_im[0], 10.0f, 1e-5f);
    return true;
}

TEST(simd_dsp_complex_multiply_large) {
    constexpr i32 N = 1024;
    std::vector<f32> a_re(N, 1.0f), a_im(N, 0.0f);
    std::vector<f32> b_re(N, 0.0f), b_im(N, 1.0f);
    std::vector<f32> dst_re(N), dst_im(N);
    complex_multiply(dst_re.data(), dst_im.data(),
                     a_re.data(), a_im.data(),
                     b_re.data(), b_im.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst_re[i], 0.0f, 1e-5f);
        ASSERT_NEAR(dst_im[i], 1.0f, 1e-5f);
    }
    return true;
}

// ============================================================
// dsp_kernels: biquad_process_block
// ============================================================

TEST(simd_dsp_biquad_passthrough) {
    constexpr i32 N = 64;
    std::vector<f32> input(N), output(N);
    for (i32 i = 0; i < N; ++i) input[i] = static_cast<f32>(i) * 0.01f;
    f64 z1 = 0.0, z2 = 0.0;
    biquad_process_block(output.data(), input.data(), N,
                         1.0, 0.0, 0.0, 0.0, 0.0, z1, z2);
    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(output[i], input[i], 1e-5f);
    return true;
}
