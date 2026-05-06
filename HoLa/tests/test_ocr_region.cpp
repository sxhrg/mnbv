// tests/test_ocr_region.cpp - OCR文本区域检测测试
#include "test_framework.h"
#include "hola/cv/ocr_region.h"
#include <cstring>

using namespace hola;
using namespace hola::cv;
using namespace hola::geo;

// ---- connected_components 测试 ----

TEST(ocr_region_cc_single_blob) {
    // 8x8 二值图，中间4x4白色块
    constexpr i32 w = 8, h = 8;
    u8 binary[w * h] = {};
    for (i32 y = 2; y < 6; ++y)
        for (i32 x = 2; x < 6; ++x)
            binary[y * w + x] = 1;

    std::vector<Rect2f> rects;
    connected_components(binary, w, h, rects);

    ASSERT_EQ(static_cast<i32>(rects.size()), 1);
    ASSERT_NEAR(rects[0].left(), 2.0f, 0.01f);
    ASSERT_NEAR(rects[0].top(), 2.0f, 0.01f);
    ASSERT_NEAR(rects[0].width(), 4.0f, 0.01f);
    ASSERT_NEAR(rects[0].height(), 4.0f, 0.01f);
    return true;
}

TEST(ocr_region_cc_two_blobs) {
    // 16x16 二值图，两个分离的块
    constexpr i32 w = 16, h = 16;
    u8 binary[w * h] = {};

    // 块1: (1,1)-(3,3)
    for (i32 y = 1; y <= 3; ++y)
        for (i32 x = 1; x <= 3; ++x)
            binary[y * w + x] = 1;

    // 块2: (10,10)-(13,13)
    for (i32 y = 10; y <= 13; ++y)
        for (i32 x = 10; x <= 13; ++x)
            binary[y * w + x] = 1;

    std::vector<Rect2f> rects;
    connected_components(binary, w, h, rects);

    ASSERT_EQ(static_cast<i32>(rects.size()), 2);

    // 按left排序验证
    if (rects[0].left() > rects[1].left()) std::swap(rects[0], rects[1]);

    ASSERT_NEAR(rects[0].left(), 1.0f, 0.01f);
    ASSERT_NEAR(rects[0].top(), 1.0f, 0.01f);
    ASSERT_NEAR(rects[0].width(), 3.0f, 0.01f);
    ASSERT_NEAR(rects[0].height(), 3.0f, 0.01f);

    ASSERT_NEAR(rects[1].left(), 10.0f, 0.01f);
    ASSERT_NEAR(rects[1].top(), 10.0f, 0.01f);
    ASSERT_NEAR(rects[1].width(), 4.0f, 0.01f);
    ASSERT_NEAR(rects[1].height(), 4.0f, 0.01f);
    return true;
}

TEST(ocr_region_cc_empty_image) {
    constexpr i32 w = 8, h = 8;
    u8 binary[w * h] = {};

    std::vector<Rect2f> rects;
    connected_components(binary, w, h, rects);
    ASSERT_EQ(static_cast<i32>(rects.size()), 0);
    return true;
}

TEST(ocr_region_cc_null_input) {
    std::vector<Rect2f> rects;
    connected_components(nullptr, 8, 8, rects);
    ASSERT_EQ(static_cast<i32>(rects.size()), 0);
    return true;
}

TEST(ocr_region_cc_l_shape) {
    // L形连通域应被识别为单个组件
    constexpr i32 w = 10, h = 10;
    u8 binary[w * h] = {};
    // 竖线 x=1, y=1..5
    for (i32 y = 1; y <= 5; ++y) binary[y * w + 1] = 1;
    // 横线 y=5, x=1..5
    for (i32 x = 1; x <= 5; ++x) binary[5 * w + x] = 1;

    std::vector<Rect2f> rects;
    connected_components(binary, w, h, rects);

    ASSERT_EQ(static_cast<i32>(rects.size()), 1);
    ASSERT_NEAR(rects[0].left(), 1.0f, 0.01f);
    ASSERT_NEAR(rects[0].top(), 1.0f, 0.01f);
    ASSERT_NEAR(rects[0].width(), 5.0f, 0.01f);  // x: 1..5
    ASSERT_NEAR(rects[0].height(), 5.0f, 0.01f);  // y: 1..5
    return true;
}

// ---- detect_text_regions_simple 测试 ----

TEST(ocr_region_detect_simple_single_block) {
    // 32x32灰度图，中间放一个亮块模拟文字区域
    constexpr i32 w = 32, h = 32;
    std::vector<f32> gray(w * h, 0.0f);

    // 亮块: (8,8) 大小 10x6
    for (i32 y = 8; y < 14; ++y)
        for (i32 x = 8; x < 18; ++x)
            gray[y * w + x] = 0.9f;

    auto regions = detect_text_regions_simple(gray.data(), w, h, 0.5f);

    ASSERT_TRUE(regions.size() >= 1);
    // 应包含一个覆盖亮块的区域
    bool found = false;
    for (auto& r : regions) {
        if (r.bounds.left() <= 8.0f && r.bounds.top() <= 8.0f &&
            r.bounds.right() >= 17.0f && r.bounds.bottom() >= 13.0f) {
            found = true;
            ASSERT_TRUE(r.confidence > 0.0f);
        }
    }
    ASSERT_TRUE(found);
    return true;
}

TEST(ocr_region_detect_simple_no_text) {
    // 全黑图像，阈值0.5，不应检测到区域
    constexpr i32 w = 16, h = 16;
    std::vector<f32> gray(w * h, 0.0f);

    auto regions = detect_text_regions_simple(gray.data(), w, h, 0.5f);
    ASSERT_EQ(static_cast<i32>(regions.size()), 0);
    return true;
}

TEST(ocr_region_detect_simple_filters_small) {
    // 放一个2x2的小亮点，应被过滤掉（< min_dim 3）
    constexpr i32 w = 16, h = 16;
    std::vector<f32> gray(w * h, 0.0f);
    gray[3 * w + 3] = 1.0f;
    gray[3 * w + 4] = 1.0f;
    gray[4 * w + 3] = 1.0f;
    gray[4 * w + 4] = 1.0f;

    auto regions = detect_text_regions_simple(gray.data(), w, h, 0.5f);
    // 2x2块宽高=2 < min_dim=3，应被过滤
    ASSERT_EQ(static_cast<i32>(regions.size()), 0);
    return true;
}

TEST(ocr_region_detect_simple_null_input) {
    auto regions = detect_text_regions_simple(nullptr, 16, 16, 0.5f);
    ASSERT_EQ(static_cast<i32>(regions.size()), 0);
    return true;
}

TEST(ocr_region_detect_simple_multiple_blocks) {
    // 两个分离的亮块
    constexpr i32 w = 32, h = 32;
    std::vector<f32> gray(w * h, 0.0f);

    // 块1: (2,2) 大小 5x4
    for (i32 y = 2; y < 6; ++y)
        for (i32 x = 2; x < 7; ++x)
            gray[y * w + x] = 0.8f;

    // 块2: (20,20) 大小 6x5
    for (i32 y = 20; y < 25; ++y)
        for (i32 x = 20; x < 26; ++x)
            gray[y * w + x] = 0.9f;

    auto regions = detect_text_regions_simple(gray.data(), w, h, 0.5f);
    ASSERT_EQ(static_cast<i32>(regions.size()), 2);
    return true;
}
