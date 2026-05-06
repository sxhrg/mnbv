// tests/test_img_deep.cpp - Deep image module tests (filter, adjust, io)
#include "test_framework.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"
#include "hola/img/filter.h"
#include "hola/img/adjust.h"
#include "hola/img/io.h"
#include <cmath>
#include <cstdio>
#include <string>

using namespace hola;
using namespace hola::img;

// ============================================================
// Filter tests
// ============================================================

TEST(img_deep_gaussian_blur_uniform) {
    // Gaussian blur on a uniform image should produce the same uniform image
    auto r = Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.3f, 0.7f, 1.0f);

    auto res = gaussian_blur(*src, 2.0f);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 16);
    ASSERT_EQ(dst->height(), 16);

    // Center pixel should be unchanged
    f32 cr, cg, cb, ca;
    unpack_pixel(dst->row(8) + 8 * 4, dst->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.5f, 0.02f);
    ASSERT_NEAR(cg, 0.3f, 0.02f);
    ASSERT_NEAR(cb, 0.7f, 0.02f);
    return true;
}

TEST(img_deep_gaussian_blur_size) {
    auto r = Image::create(32, 24, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(1.0f, 0.0f, 0.0f, 1.0f);

    auto res = gaussian_blur(*src, 1.5f);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 32);
    ASSERT_EQ(dst->height(), 24);
    return true;
}

TEST(img_deep_box_blur_uniform) {
    auto r = Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.4f, 0.6f, 0.2f, 1.0f);

    auto res = box_blur(*src, 2);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 16);
    ASSERT_EQ(dst->height(), 16);

    f32 cr, cg, cb, ca;
    unpack_pixel(dst->row(8) + 8 * 4, dst->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.4f, 0.02f);
    ASSERT_NEAR(cg, 0.6f, 0.02f);
    ASSERT_NEAR(cb, 0.2f, 0.02f);
    return true;
}

TEST(img_deep_sharpen) {
    auto r = Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    auto res = sharpen(*src, 1.0f);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 16);
    ASSERT_EQ(dst->height(), 16);

    // Uniform image should remain unchanged after sharpen
    f32 cr, cg, cb, ca;
    unpack_pixel(dst->row(8) + 8 * 4, dst->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.5f, 0.02f);
    ASSERT_NEAR(cg, 0.5f, 0.02f);
    ASSERT_NEAR(cb, 0.5f, 0.02f);
    return true;
}

TEST(img_deep_median_filter) {
    auto r = Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    // Add a single noisy pixel
    u8* p = src->row(4) + 4 * 4;
    p[0] = 255; p[1] = 255; p[2] = 255; p[3] = 255;

    auto res = median_filter(*src, 1);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 8);
    ASSERT_EQ(dst->height(), 8);

    // The noisy pixel should be replaced by the median (0.5)
    f32 cr, cg, cb, ca;
    unpack_pixel(dst->row(4) + 4 * 4, dst->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.5f, 0.02f);
    ASSERT_NEAR(cg, 0.5f, 0.02f);
    ASSERT_NEAR(cb, 0.5f, 0.02f);
    return true;
}

TEST(img_deep_motion_blur) {
    auto r = Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.6f, 0.4f, 0.2f, 1.0f);

    auto res = motion_blur(*src, 0.0f, 5);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 16);
    ASSERT_EQ(dst->height(), 16);

    // Uniform image: motion blur should preserve values
    f32 cr, cg, cb, ca;
    unpack_pixel(dst->row(8) + 8 * 4, dst->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.6f, 0.03f);
    ASSERT_NEAR(cg, 0.4f, 0.03f);
    ASSERT_NEAR(cb, 0.2f, 0.03f);
    return true;
}

TEST(img_deep_convolve_identity) {
    auto r = Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.3f, 0.6f, 0.9f, 1.0f);

    // Identity kernel
    Kernel k;
    k.width = 3; k.height = 3;
    k.data = {0,0,0, 0,1,0, 0,0,0};
    k.divisor = 1.0f;
    k.bias = 0.0f;

    auto res = convolve(*src, k);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 cr, cg, cb, ca;
    unpack_pixel(dst->row(4) + 4 * 4, dst->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.3f, 0.02f);
    ASSERT_NEAR(cg, 0.6f, 0.02f);
    ASSERT_NEAR(cb, 0.9f, 0.02f);
    return true;
}

// ============================================================
// Adjust tests
// ============================================================

TEST(img_deep_brightness_contrast) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    // Increase brightness by 0.2
    auto res = adjust_brightness_contrast(*src, 0.2f, 0.0f);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.7f, 0.03f);

    // Decrease brightness by 0.2
    auto res2 = adjust_brightness_contrast(*src, -0.2f, 0.0f);
    ASSERT_TRUE(res2.ok());
    unpack_pixel(res2.value()->row(0), res2.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.3f, 0.03f);
    return true;
}

TEST(img_deep_levels) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    // Identity levels
    auto res = adjust_levels(*src, 0.0f, 1.0f, 1.0f);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.5f, 0.02f);

    // Gamma 2.0 should darken midtones
    auto res2 = adjust_levels(*src, 0.0f, 1.0f, 2.0f);
    ASSERT_TRUE(res2.ok());
    unpack_pixel(res2.value()->row(0), res2.value()->format(), cr, cg, cb, ca);
    // pow(0.5, 1/2) = 0.707
    ASSERT_NEAR(cr, 0.707f, 0.03f);
    return true;
}

TEST(img_deep_hsl_hue_shift_180) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(1.0f, 0.0f, 0.0f, 1.0f); // pure red

    // Shift hue by 180 degrees: red -> cyan
    auto res = adjust_hsl(*src, 180.0f, 1.0f, 0.0f);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    // Cyan is (0, 1, 1)
    ASSERT_NEAR(cr, 0.0f, 0.05f);
    ASSERT_NEAR(cg, 1.0f, 0.05f);
    ASSERT_NEAR(cb, 1.0f, 0.05f);
    return true;
}

TEST(img_deep_exposure) {
    auto r = Image::create(4, 4, PixelFormat::RGBA32F);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.25f, 0.25f, 0.25f, 1.0f);

    // +1 EV should double
    auto res = adjust_exposure(*src, 1.0f);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.5f, 0.01f);

    // -1 EV should halve
    auto res2 = adjust_exposure(*src, -1.0f);
    ASSERT_TRUE(res2.ok());
    unpack_pixel(res2.value()->row(0), res2.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.125f, 0.01f);
    return true;
}

TEST(img_deep_invert) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.2f, 0.4f, 0.8f, 1.0f);

    auto res = invert(*src);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.8f, 0.02f);
    ASSERT_NEAR(cg, 0.6f, 0.02f);
    ASSERT_NEAR(cb, 0.2f, 0.02f);
    ASSERT_NEAR(ca, 1.0f, 0.02f); // alpha preserved
    return true;
}

TEST(img_deep_desaturate) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(1.0f, 0.0f, 0.0f, 1.0f); // pure red

    auto res = desaturate(*src);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    // All channels should be equal (luminance of red)
    ASSERT_NEAR(cr, cg, 0.02f);
    ASSERT_NEAR(cg, cb, 0.02f);
    // BT.709 luminance of (1,0,0) = 0.2126
    ASSERT_NEAR(cr, 0.2126f, 0.03f);
    return true;
}

TEST(img_deep_histogram_uniform) {
    auto r = Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    Histogram hist = compute_histogram(*src);
    ASSERT_EQ(hist.total_pixels, 256);

    // All pixels should be in the same bin (~128)
    i32 bin = static_cast<i32>(0.5f * 255.0f + 0.5f);
    ASSERT_EQ(hist.r[static_cast<size_t>(bin)], 256);
    ASSERT_EQ(hist.g[static_cast<size_t>(bin)], 256);
    ASSERT_EQ(hist.b[static_cast<size_t>(bin)], 256);
    return true;
}

TEST(img_deep_posterize) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f);

    // Posterize to 2 levels: values should snap to 0 or 1
    auto res = posterize(*src, 2);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    // 0.5 rounds to 1.0 with 2 levels (round(0.5*1)/1 = 1.0)
    ASSERT_TRUE(cr == 0.0f || std::fabs(cr - 1.0f) < 0.02f);
    return true;
}

TEST(img_deep_threshold) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.6f, 0.6f, 0.6f, 1.0f);

    // Threshold at 0.5: luminance 0.6 > 0.5 -> white
    auto res = threshold(*src, 0.5f);
    ASSERT_TRUE(res.ok());
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 1.0f, 0.02f);
    ASSERT_NEAR(cg, 1.0f, 0.02f);
    ASSERT_NEAR(cb, 1.0f, 0.02f);

    // Threshold at 0.8: luminance 0.6 < 0.8 -> black
    auto res2 = threshold(*src, 0.8f);
    ASSERT_TRUE(res2.ok());
    unpack_pixel(res2.value()->row(0), res2.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.0f, 0.02f);
    ASSERT_NEAR(cg, 0.0f, 0.02f);
    ASSERT_NEAR(cb, 0.0f, 0.02f);
    return true;
}

TEST(img_deep_vibrance) {
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.5f, 0.5f, 0.5f, 1.0f); // gray - no saturation

    auto res = adjust_vibrance(*src, 1.0f);
    ASSERT_TRUE(res.ok());
    // Gray pixels should remain gray (no saturation to boost)
    f32 cr, cg, cb, ca;
    unpack_pixel(res.value()->row(0), res.value()->format(), cr, cg, cb, ca);
    ASSERT_NEAR(cr, 0.5f, 0.02f);
    ASSERT_NEAR(cg, 0.5f, 0.02f);
    ASSERT_NEAR(cb, 0.5f, 0.02f);
    return true;
}

// ============================================================
// I/O round-trip tests
// ============================================================

TEST(img_deep_bmp_roundtrip) {
    auto r = Image::create(8, 6, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    // Fill with a recognizable pattern
    for (i32 y = 0; y < 6; ++y) {
        u8* row = src->row(y);
        for (i32 x = 0; x < 8; ++x) {
            row[x * 4 + 0] = static_cast<u8>(x * 30);
            row[x * 4 + 1] = static_cast<u8>(y * 40);
            row[x * 4 + 2] = static_cast<u8>((x + y) * 20);
            row[x * 4 + 3] = 255;
        }
    }

    const char* path = "_test_roundtrip.bmp";
    auto save_res = save_bmp(*src, path);
    ASSERT_TRUE(save_res.ok());

    auto load_res = load_bmp(path);
    ASSERT_TRUE(load_res.ok());
    auto dst = load_res.value();
    ASSERT_EQ(dst->width(), 8);
    ASSERT_EQ(dst->height(), 6);

    // Compare pixels (BMP is 24-bit so alpha is lost, but we wrote 255)
    for (i32 y = 0; y < 6; ++y) {
        const u8* sp = src->row(y);
        const u8* dp = dst->row(y);
        for (i32 x = 0; x < 8; ++x) {
            ASSERT_EQ(dp[x * 4 + 0], sp[x * 4 + 0]);
            ASSERT_EQ(dp[x * 4 + 1], sp[x * 4 + 1]);
            ASSERT_EQ(dp[x * 4 + 2], sp[x * 4 + 2]);
        }
    }

    std::remove(path);
    return true;
}

TEST(img_deep_tga_roundtrip) {
    auto r = Image::create(8, 6, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    for (i32 y = 0; y < 6; ++y) {
        u8* row = src->row(y);
        for (i32 x = 0; x < 8; ++x) {
            row[x * 4 + 0] = static_cast<u8>(x * 30);
            row[x * 4 + 1] = static_cast<u8>(y * 40);
            row[x * 4 + 2] = static_cast<u8>((x + y) * 20);
            row[x * 4 + 3] = static_cast<u8>(200);
        }
    }

    const char* path = "_test_roundtrip.tga";
    auto save_res = save_tga(*src, path);
    ASSERT_TRUE(save_res.ok());

    auto load_res = load_tga(path);
    ASSERT_TRUE(load_res.ok());
    auto dst = load_res.value();
    ASSERT_EQ(dst->width(), 8);
    ASSERT_EQ(dst->height(), 6);

    // TGA 32-bit preserves alpha
    for (i32 y = 0; y < 6; ++y) {
        const u8* sp = src->row(y);
        const u8* dp = dst->row(y);
        for (i32 x = 0; x < 8; ++x) {
            ASSERT_EQ(dp[x * 4 + 0], sp[x * 4 + 0]);
            ASSERT_EQ(dp[x * 4 + 1], sp[x * 4 + 1]);
            ASSERT_EQ(dp[x * 4 + 2], sp[x * 4 + 2]);
            ASSERT_EQ(dp[x * 4 + 3], sp[x * 4 + 3]);
        }
    }

    std::remove(path);
    return true;
}

TEST(img_deep_ppm_roundtrip) {
    auto r = Image::create(8, 6, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    for (i32 y = 0; y < 6; ++y) {
        u8* row = src->row(y);
        for (i32 x = 0; x < 8; ++x) {
            row[x * 4 + 0] = static_cast<u8>(x * 30);
            row[x * 4 + 1] = static_cast<u8>(y * 40);
            row[x * 4 + 2] = static_cast<u8>((x + y) * 20);
            row[x * 4 + 3] = 255;
        }
    }

    const char* path = "_test_roundtrip.ppm";
    auto save_res = save_ppm(*src, path);
    ASSERT_TRUE(save_res.ok());

    auto load_res = load_ppm(path);
    ASSERT_TRUE(load_res.ok());
    auto dst = load_res.value();
    ASSERT_EQ(dst->width(), 8);
    ASSERT_EQ(dst->height(), 6);

    // PPM is RGB only, alpha defaults to 255
    for (i32 y = 0; y < 6; ++y) {
        const u8* sp = src->row(y);
        const u8* dp = dst->row(y);
        for (i32 x = 0; x < 8; ++x) {
            ASSERT_EQ(dp[x * 4 + 0], sp[x * 4 + 0]);
            ASSERT_EQ(dp[x * 4 + 1], sp[x * 4 + 1]);
            ASSERT_EQ(dp[x * 4 + 2], sp[x * 4 + 2]);
        }
    }

    std::remove(path);
    return true;
}

TEST(img_deep_load_save_dispatch) {
    // Test that load_image/save_image dispatch correctly by extension
    auto r = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(r.ok());
    auto src = r.value();
    src->fill(0.3f, 0.6f, 0.9f, 1.0f);

    // BMP via dispatch
    auto s1 = save_image(*src, "_test_dispatch.bmp");
    ASSERT_TRUE(s1.ok());
    auto l1 = load_image("_test_dispatch.bmp");
    ASSERT_TRUE(l1.ok());
    ASSERT_EQ(l1.value()->width(), 4);
    std::remove("_test_dispatch.bmp");

    // TGA via dispatch
    auto s2 = save_image(*src, "_test_dispatch.tga");
    ASSERT_TRUE(s2.ok());
    auto l2 = load_image("_test_dispatch.tga");
    ASSERT_TRUE(l2.ok());
    ASSERT_EQ(l2.value()->width(), 4);
    std::remove("_test_dispatch.tga");

    // PPM via dispatch
    auto s3 = save_image(*src, "_test_dispatch.ppm");
    ASSERT_TRUE(s3.ok());
    auto l3 = load_image("_test_dispatch.ppm");
    ASSERT_TRUE(l3.ok());
    ASSERT_EQ(l3.value()->width(), 4);
    std::remove("_test_dispatch.ppm");

    // Unsupported extension
    auto s4 = save_image(*src, "_test_dispatch.xyz");
    ASSERT_TRUE(!s4.ok());
    auto l4 = load_image("_test_dispatch.xyz");
    ASSERT_TRUE(!l4.ok());

    return true;
}
