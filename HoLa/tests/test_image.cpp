// tests/test_image.cpp - Image core processing library tests
#include "test_framework.h"
#include "hola/img/pixel.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"
#include "hola/img/resize.h"
#include "hola/img/blend.h"

using namespace hola;
using namespace hola::img;

// ---- pixel tests ----

TEST(img_pixel_format_info_rgba8) {
    const auto& info = get_format_info(PixelFormat::RGBA8);
    ASSERT_EQ(info.channels, 4);
    ASSERT_EQ(info.bits_per_channel, 8);
    ASSERT_EQ(info.bytes_per_pixel, 4);
    ASSERT_TRUE(!info.is_float);
    ASSERT_TRUE(info.has_alpha);
    ASSERT_TRUE(!info.is_planar);
    return true;
}

TEST(img_pixel_format_info_rgba32f) {
    const auto& info = get_format_info(PixelFormat::RGBA32F);
    ASSERT_EQ(info.channels, 4);
    ASSERT_EQ(info.bits_per_channel, 32);
    ASSERT_EQ(info.bytes_per_pixel, 16);
    ASSERT_TRUE(info.is_float);
    ASSERT_TRUE(info.has_alpha);
    return true;
}

TEST(img_pixel_format_info_rgb8) {
    const auto& info = get_format_info(PixelFormat::RGB8);
    ASSERT_EQ(info.channels, 3);
    ASSERT_EQ(info.bytes_per_pixel, 3);
    ASSERT_TRUE(!info.has_alpha);
    return true;
}

TEST(img_calc_stride) {
    ASSERT_EQ(calc_stride(10, PixelFormat::RGBA8), 40);
    ASSERT_EQ(calc_stride(10, PixelFormat::RGBA8, 16), 48);
    ASSERT_EQ(calc_stride(10, PixelFormat::RGB8), 30);
    ASSERT_EQ(calc_stride(10, PixelFormat::RGB8, 4), 32);
    return true;
}

TEST(img_calc_buffer_size) {
    ASSERT_EQ(calc_buffer_size(10, 10, PixelFormat::RGBA8), 400);
    ASSERT_EQ(calc_buffer_size(10, 10, PixelFormat::RGBA8, 16), 480);
    return true;
}

// ---- image tests ----

TEST(img_image_create) {
    auto result = Image::create(64, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    ASSERT_EQ(img->width(), 64);
    ASSERT_EQ(img->height(), 32);
    ASSERT_TRUE(img->format() == PixelFormat::RGBA8);
    ASSERT_EQ(img->stride(), 64 * 4);
    ASSERT_TRUE(img->data() != nullptr);
    return true;
}

TEST(img_image_row_access) {
    auto result = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto img = result.value();

    u8* r0 = img->row(0);
    r0[0] = 255; r0[1] = 0; r0[2] = 0; r0[3] = 255;

    u8* r2 = img->row(2);
    r2[4] = 0; r2[5] = 255; r2[6] = 0; r2[7] = 128;

    const u8* cr0 = img->row(0);
    ASSERT_EQ(cr0[0], (u8)255);
    ASSERT_EQ(cr0[1], (u8)0);
    ASSERT_EQ(cr0[3], (u8)255);

    const u8* cr2 = img->row(2);
    ASSERT_EQ(cr2[5], (u8)255);
    ASSERT_EQ(cr2[7], (u8)128);
    return true;
}

TEST(img_image_fill) {
    auto result = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    img->fill(1.0f, 0.0f, 0.5f, 1.0f);

    const u8* p = img->row(0);
    ASSERT_EQ(p[0], (u8)255);
    ASSERT_EQ(p[1], (u8)0);
    ASSERT_EQ(p[2], (u8)128);
    ASSERT_EQ(p[3], (u8)255);

    const u8* p2 = img->row(3) + 3 * 4;
    ASSERT_EQ(p2[0], (u8)255);
    ASSERT_EQ(p2[1], (u8)0);
    ASSERT_EQ(p2[3], (u8)255);
    return true;
}

TEST(img_image_clone) {
    auto result = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    img->fill(0.5f, 0.5f, 0.5f, 1.0f);

    auto cloned = img->clone();
    ASSERT_TRUE(cloned != nullptr);
    ASSERT_EQ(cloned->width(), img->width());
    ASSERT_EQ(cloned->height(), img->height());
    ASSERT_TRUE(cloned->format() == img->format());
    ASSERT_TRUE(cloned->data() != img->data());
    ASSERT_EQ(cloned->row(0)[0], img->row(0)[0]);
    ASSERT_EQ(cloned->row(0)[1], img->row(0)[1]);
    return true;
}

// ---- convert tests ----

TEST(img_pack_unpack_pixel) {
    u8 buf[16] = {};
    pack_pixel(0.5f, 0.25f, 0.75f, 1.0f, PixelFormat::RGBA8, buf);
    f32 r, g, b, a;
    unpack_pixel(buf, PixelFormat::RGBA8, r, g, b, a);
    ASSERT_NEAR(r, 0.5f, 0.01f);
    ASSERT_NEAR(g, 0.25f, 0.01f);
    ASSERT_NEAR(b, 0.75f, 0.01f);
    ASSERT_NEAR(a, 1.0f, 0.01f);

    pack_pixel(0.123f, 0.456f, 0.789f, 0.5f, PixelFormat::RGBA32F, buf);
    unpack_pixel(buf, PixelFormat::RGBA32F, r, g, b, a);
    ASSERT_NEAR(r, 0.123f, 1e-6f);
    ASSERT_NEAR(g, 0.456f, 1e-6f);
    ASSERT_NEAR(b, 0.789f, 1e-6f);
    ASSERT_NEAR(a, 0.5f, 1e-6f);
    return true;
}

TEST(img_convert_rgba8_to_rgba32f_roundtrip) {
    auto result = Image::create(2, 2, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto src = result.value();
    src->fill(1.0f, 0.0f, 0.0f, 1.0f);

    auto conv = convert(*src, PixelFormat::RGBA32F);
    ASSERT_TRUE(conv.ok());
    auto dst = conv.value();
    ASSERT_TRUE(dst->format() == PixelFormat::RGBA32F);

    const f32* p = reinterpret_cast<const f32*>(dst->row(0));
    ASSERT_NEAR(p[0], 1.0f, 0.01f);
    ASSERT_NEAR(p[1], 0.0f, 0.01f);
    ASSERT_NEAR(p[2], 0.0f, 0.01f);
    ASSERT_NEAR(p[3], 1.0f, 0.01f);

    auto back = convert(*dst, PixelFormat::RGBA8);
    ASSERT_TRUE(back.ok());
    const u8* bp = back.value()->row(0);
    ASSERT_EQ(bp[0], (u8)255);
    ASSERT_EQ(bp[1], (u8)0);
    ASSERT_EQ(bp[2], (u8)0);
    ASSERT_EQ(bp[3], (u8)255);
    return true;
}

// ---- resize tests ----

TEST(img_resize_nearest_2x_upscale) {
    auto result = Image::create(2, 2, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto src = result.value();
    u8* r0 = src->row(0);
    r0[0] = 255; r0[1] = 0;   r0[2] = 0;   r0[3] = 255;
    r0[4] = 0;   r0[5] = 255; r0[6] = 0;   r0[7] = 255;
    u8* r1 = src->row(1);
    r1[0] = 0;   r1[1] = 0;   r1[2] = 255; r1[3] = 255;
    r1[4] = 255; r1[5] = 255; r1[6] = 0;   r1[7] = 255;

    ResizeParams params;
    params.dst_width = 4;
    params.dst_height = 4;
    params.filter = FilterMode::Nearest;

    auto res = resize(*src, params);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 4);
    ASSERT_EQ(dst->height(), 4);

    // Top-left 2x2 block should be red
    const u8* p00 = dst->row(0);
    ASSERT_EQ(p00[0], (u8)255); ASSERT_EQ(p00[1], (u8)0); ASSERT_EQ(p00[2], (u8)0);
    const u8* p10 = dst->row(0) + 4;
    ASSERT_EQ(p10[0], (u8)255); ASSERT_EQ(p10[1], (u8)0); ASSERT_EQ(p10[2], (u8)0);
    const u8* p01 = dst->row(1);
    ASSERT_EQ(p01[0], (u8)255); ASSERT_EQ(p01[1], (u8)0); ASSERT_EQ(p01[2], (u8)0);

    // Top-right 2x2 block should be green
    const u8* p20 = dst->row(0) + 2 * 4;
    ASSERT_EQ(p20[0], (u8)0); ASSERT_EQ(p20[1], (u8)255); ASSERT_EQ(p20[2], (u8)0);
    return true;
}

TEST(img_resize_bilinear_downscale) {
    auto result = Image::create(4, 4, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto src = result.value();
    src->fill(1.0f, 1.0f, 1.0f, 1.0f);

    ResizeParams params;
    params.dst_width = 2;
    params.dst_height = 2;
    params.filter = FilterMode::Bilinear;

    auto res = resize(*src, params);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 2);
    ASSERT_EQ(dst->height(), 2);

    const u8* p = dst->row(0);
    ASSERT_EQ(p[0], (u8)255);
    ASSERT_EQ(p[1], (u8)255);
    ASSERT_EQ(p[2], (u8)255);
    ASSERT_EQ(p[3], (u8)255);
    return true;
}

// ---- blend tests ----

TEST(img_blend_normal) {
    auto r1 = Image::create(2, 2, PixelFormat::RGBA8);
    auto r2 = Image::create(2, 2, PixelFormat::RGBA8);
    ASSERT_TRUE(r1.ok()); ASSERT_TRUE(r2.ok());
    auto dst_img = r1.value();
    auto src_img = r2.value();

    dst_img->fill(1.0f, 0.0f, 0.0f, 1.0f);
    src_img->fill(0.0f, 0.0f, 1.0f, 0.5f);

    auto res = blend(*dst_img, *src_img, BlendMode::Normal, 1.0f);
    ASSERT_TRUE(res.ok());
    auto out = res.value();

    f32 r, g, b, a;
    unpack_pixel(out->row(0), out->format(), r, g, b, a);
    ASSERT_NEAR(r, 0.5f, 0.03f);
    ASSERT_NEAR(g, 0.0f, 0.03f);
    ASSERT_NEAR(b, 0.5f, 0.03f);
    return true;
}

TEST(img_blend_multiply) {
    auto r1 = Image::create(2, 2, PixelFormat::RGBA8);
    auto r2 = Image::create(2, 2, PixelFormat::RGBA8);
    ASSERT_TRUE(r1.ok()); ASSERT_TRUE(r2.ok());
    auto dst_img = r1.value();
    auto src_img = r2.value();

    dst_img->fill(0.8f, 0.6f, 0.4f, 1.0f);
    src_img->fill(0.5f, 0.5f, 0.5f, 1.0f);

    auto res = blend(*dst_img, *src_img, BlendMode::Multiply, 1.0f);
    ASSERT_TRUE(res.ok());
    auto out = res.value();

    f32 r, g, b, a;
    unpack_pixel(out->row(0), out->format(), r, g, b, a);
    ASSERT_NEAR(r, 0.4f, 0.03f);
    ASSERT_NEAR(g, 0.3f, 0.03f);
    ASSERT_NEAR(b, 0.2f, 0.03f);
    return true;
}

TEST(img_blend_add) {
    auto r1 = Image::create(2, 2, PixelFormat::RGBA8);
    auto r2 = Image::create(2, 2, PixelFormat::RGBA8);
    ASSERT_TRUE(r1.ok()); ASSERT_TRUE(r2.ok());
    auto dst_img = r1.value();
    auto src_img = r2.value();

    dst_img->fill(0.6f, 0.3f, 0.1f, 1.0f);
    src_img->fill(0.3f, 0.3f, 0.3f, 1.0f);

    auto res = blend(*dst_img, *src_img, BlendMode::Add, 1.0f);
    ASSERT_TRUE(res.ok());
    auto out = res.value();

    f32 r, g, b, a;
    unpack_pixel(out->row(0), out->format(), r, g, b, a);
    ASSERT_NEAR(r, 0.9f, 0.03f);
    ASSERT_NEAR(g, 0.6f, 0.03f);
    ASSERT_NEAR(b, 0.4f, 0.03f);
    return true;
}
