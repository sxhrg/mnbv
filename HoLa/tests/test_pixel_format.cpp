// tests/test_pixel_format.cpp - 像素格式工具集测试
#include "test_framework.h"
#include "hola/img/pixel_format.h"

using namespace hola;
using namespace hola::img;

// ---- pixel_format_info 查询 ----

TEST(pf_info_rgba8) {
    const auto& info = pixel_format_info(PixelFormat::RGBA8);
    ASSERT_EQ(info.channels, 4);
    ASSERT_EQ(info.bits_per_channel, 8);
    ASSERT_EQ(info.bits_per_pixel, 32);
    ASSERT_TRUE(!info.is_float);
    ASSERT_TRUE(info.has_alpha);
    ASSERT_TRUE(!info.is_planar);
    ASSERT_TRUE(!info.is_yuv);
    ASSERT_TRUE(info.name == "RGBA8");
    return true;
}

TEST(pf_info_bgra8) {
    const auto& info = pixel_format_info(PixelFormat::BGRA8);
    ASSERT_EQ(info.channels, 4);
    ASSERT_EQ(info.bits_per_channel, 8);
    ASSERT_TRUE(info.has_alpha);
    ASSERT_TRUE(!info.is_yuv);
    return true;
}

TEST(pf_info_rgb8) {
    const auto& info = pixel_format_info(PixelFormat::RGB8);
    ASSERT_EQ(info.channels, 3);
    ASSERT_EQ(info.bits_per_pixel, 24);
    ASSERT_TRUE(!info.has_alpha);
    ASSERT_TRUE(!info.is_float);
    return true;
}

TEST(pf_info_yuv420p) {
    const auto& info = pixel_format_info(PixelFormat::YUV420P);
    ASSERT_EQ(info.channels, 3);
    ASSERT_EQ(info.bits_per_channel, 8);
    ASSERT_EQ(info.bits_per_pixel, 12);
    ASSERT_TRUE(info.is_planar);
    ASSERT_TRUE(info.is_yuv);
    return true;
}

TEST(pf_info_yuv444p10) {
    const auto& info = pixel_format_info(PixelFormat::YUV444P10);
    ASSERT_EQ(info.channels, 3);
    ASSERT_EQ(info.bits_per_channel, 10);
    ASSERT_EQ(info.bits_per_pixel, 48);
    ASSERT_TRUE(info.is_yuv);
    return true;
}

TEST(pf_info_rgba32f) {
    const auto& info = pixel_format_info(PixelFormat::RGBA32F);
    ASSERT_EQ(info.channels, 4);
    ASSERT_EQ(info.bits_per_channel, 32);
    ASSERT_EQ(info.bits_per_pixel, 128);
    ASSERT_TRUE(info.is_float);
    ASSERT_TRUE(info.has_alpha);
    return true;
}

TEST(pf_info_r32f) {
    const auto& info = pixel_format_info(PixelFormat::R32F);
    ASSERT_EQ(info.channels, 1);
    ASSERT_EQ(info.bits_per_pixel, 32);
    ASSERT_TRUE(info.is_float);
    ASSERT_TRUE(!info.has_alpha);
    return true;
}

TEST(pf_info_alpha8) {
    const auto& info = pixel_format_info(PixelFormat::Alpha8);
    ASSERT_EQ(info.channels, 1);
    ASSERT_EQ(info.bits_per_pixel, 8);
    ASSERT_TRUE(!info.is_float);
    ASSERT_TRUE(info.has_alpha);
    return true;
}

TEST(pf_info_alpha16f) {
    const auto& info = pixel_format_info(PixelFormat::Alpha16F);
    ASSERT_EQ(info.channels, 1);
    ASSERT_EQ(info.bits_per_pixel, 16);
    ASSERT_TRUE(info.is_float);
    ASSERT_TRUE(info.has_alpha);
    return true;
}

TEST(pf_info_none) {
    const auto& info = pixel_format_info(PixelFormat::None);
    ASSERT_EQ(info.channels, 0);
    ASSERT_EQ(info.bits_per_pixel, 0);
    ASSERT_TRUE(info.name == "None");
    return true;
}

// ---- name 往返 ----

TEST(pf_name_roundtrip) {
    ASSERT_TRUE(pixel_format_from_name("RGBA8") == PixelFormat::RGBA8);
    ASSERT_TRUE(pixel_format_from_name("BGRA8") == PixelFormat::BGRA8);
    ASSERT_TRUE(pixel_format_from_name("RGB8") == PixelFormat::RGB8);
    ASSERT_TRUE(pixel_format_from_name("YUV420P") == PixelFormat::YUV420P);
    ASSERT_TRUE(pixel_format_from_name("RGBA32F") == PixelFormat::RGBA32F);
    ASSERT_TRUE(pixel_format_from_name("R32F") == PixelFormat::R32F);
    ASSERT_TRUE(pixel_format_from_name("Alpha8") == PixelFormat::Alpha8);
    ASSERT_TRUE(pixel_format_from_name("Alpha16F") == PixelFormat::Alpha16F);
    ASSERT_TRUE(pixel_format_from_name("NV12") == PixelFormat::NV12);
    ASSERT_TRUE(pixel_format_from_name("nonexistent") == PixelFormat::None);
    return true;
}

TEST(pf_name_all_formats) {
    // 验证所有格式的 info->name 能往返回原格式
    PixelFormat fmts[] = {
        PixelFormat::RGBA8, PixelFormat::BGRA8, PixelFormat::RGB8,
        PixelFormat::YUV420P, PixelFormat::YUV422P, PixelFormat::YUV444P,
        PixelFormat::NV12, PixelFormat::YUV420P10, PixelFormat::YUV422P10,
        PixelFormat::YUV444P10, PixelFormat::RGBA16F, PixelFormat::RGB16F,
        PixelFormat::RGBA32F, PixelFormat::RGB32F, PixelFormat::R32F,
        PixelFormat::Alpha8, PixelFormat::Alpha16F,
    };
    for (auto fmt : fmts) {
        const auto& info = pixel_format_info(fmt);
        PixelFormat back = pixel_format_from_name(info.name);
        ASSERT_TRUE(back == fmt);
    }
    return true;
}

// ---- bytes_per_pixel ----

TEST(pf_bytes_per_pixel) {
    ASSERT_EQ(bytes_per_pixel(PixelFormat::RGBA8), 4);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::RGB8), 3);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::RGBA32F), 16);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::RGB32F), 12);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::R32F), 4);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::Alpha8), 1);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::RGBA16F), 8);
    ASSERT_EQ(bytes_per_pixel(PixelFormat::None), 0);
    return true;
}

// ---- can_convert ----

TEST(pf_can_convert_same) {
    ASSERT_TRUE(can_convert(PixelFormat::RGBA8, PixelFormat::RGBA8));
    ASSERT_TRUE(can_convert(PixelFormat::YUV420P, PixelFormat::YUV420P));
    return true;
}

TEST(pf_can_convert_rgb_family) {
    ASSERT_TRUE(can_convert(PixelFormat::RGBA8, PixelFormat::RGB8));
    ASSERT_TRUE(can_convert(PixelFormat::RGB8, PixelFormat::RGBA32F));
    ASSERT_TRUE(can_convert(PixelFormat::RGBA8, PixelFormat::RGBA32F));
    ASSERT_TRUE(can_convert(PixelFormat::BGRA8, PixelFormat::RGBA8));
    return true;
}

TEST(pf_can_convert_yuv_family) {
    ASSERT_TRUE(can_convert(PixelFormat::YUV420P, PixelFormat::YUV444P));
    ASSERT_TRUE(can_convert(PixelFormat::YUV420P10, PixelFormat::YUV422P));
    return true;
}

TEST(pf_can_convert_cross) {
    ASSERT_TRUE(can_convert(PixelFormat::RGBA8, PixelFormat::YUV420P));
    ASSERT_TRUE(can_convert(PixelFormat::YUV420P, PixelFormat::RGBA8));
    return true;
}

TEST(pf_can_convert_none) {
    ASSERT_TRUE(!can_convert(PixelFormat::None, PixelFormat::RGBA8));
    ASSERT_TRUE(!can_convert(PixelFormat::RGBA8, PixelFormat::None));
    ASSERT_TRUE(!can_convert(PixelFormat::None, PixelFormat::None));
    return true;
}

// ---- ImageDesc ----

TEST(pf_image_desc_basic) {
    ImageDesc desc;
    desc.width = 1920;
    desc.height = 1080;
    desc.format = PixelFormat::RGBA8;

    ASSERT_TRUE(desc.is_valid());
    ASSERT_EQ(desc.computed_stride(), 1920 * 4);
    ASSERT_EQ(desc.total_bytes(), static_cast<i64>(1920) * 4 * 1080);
    return true;
}

TEST(pf_image_desc_custom_stride) {
    ImageDesc desc;
    desc.width = 100;
    desc.height = 50;
    desc.format = PixelFormat::RGBA8;
    desc.stride = 512; // 自定义stride

    ASSERT_TRUE(desc.is_valid());
    ASSERT_EQ(desc.computed_stride(), 512);
    ASSERT_EQ(desc.total_bytes(), static_cast<i64>(512) * 50);
    return true;
}

TEST(pf_image_desc_float) {
    ImageDesc desc;
    desc.width = 64;
    desc.height = 64;
    desc.format = PixelFormat::RGBA32F;

    ASSERT_EQ(desc.computed_stride(), 64 * 16);
    ASSERT_EQ(desc.total_bytes(), static_cast<i64>(64) * 16 * 64);
    return true;
}

TEST(pf_image_desc_invalid) {
    ImageDesc d1; // 全默认
    ASSERT_TRUE(!d1.is_valid());

    ImageDesc d2;
    d2.width = 10;
    d2.height = 0;
    d2.format = PixelFormat::RGBA8;
    ASSERT_TRUE(!d2.is_valid());

    ImageDesc d3;
    d3.width = 10;
    d3.height = 10;
    d3.format = PixelFormat::None;
    ASSERT_TRUE(!d3.is_valid());
    return true;
}
