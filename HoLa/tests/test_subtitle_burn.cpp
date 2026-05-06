// tests/test_subtitle_burn.cpp - 字幕烧录与混排测试
#include "test_framework.h"
#include "hola/core/subtitle_burn.h"
#include <cstring>

using namespace hola;
using namespace hola::video;

// ---- SubtitleTrack tests ----

TEST(SubtitleTrack_AddAndSize) {
    SubtitleTrack track;
    ASSERT_EQ(track.size(), 0);

    SubtitleEntry e1;
    e1.text = "Hello";
    e1.start_us = 0;
    e1.end_us = 1000000;
    track.add(e1);
    ASSERT_EQ(track.size(), 1);

    SubtitleEntry e2;
    e2.text = "World";
    e2.start_us = 500000;
    e2.end_us = 2000000;
    track.add(e2);
    ASSERT_EQ(track.size(), 2);
    return true;
}

TEST(SubtitleTrack_EntriesAt) {
    SubtitleTrack track;

    SubtitleEntry e1;
    e1.text = "First";
    e1.start_us = 0;
    e1.end_us = 1000000; // 0 ~ 1s
    track.add(e1);

    SubtitleEntry e2;
    e2.text = "Second";
    e2.start_us = 500000;
    e2.end_us = 1500000; // 0.5s ~ 1.5s
    track.add(e2);

    SubtitleEntry e3;
    e3.text = "Third";
    e3.start_us = 2000000;
    e3.end_us = 3000000; // 2s ~ 3s
    track.add(e3);

    // t=0: 只有e1
    auto r0 = track.entries_at(0);
    ASSERT_EQ(static_cast<i32>(r0.size()), 1);
    ASSERT_TRUE(r0[0]->text == "First");

    // t=750000 (0.75s): e1和e2都活跃
    auto r1 = track.entries_at(750000);
    ASSERT_EQ(static_cast<i32>(r1.size()), 2);

    // t=1200000 (1.2s): 只有e2
    auto r2 = track.entries_at(1200000);
    ASSERT_EQ(static_cast<i32>(r2.size()), 1);
    ASSERT_TRUE(r2[0]->text == "Second");

    // t=1800000 (1.8s): 无活跃字幕
    auto r3 = track.entries_at(1800000);
    ASSERT_EQ(static_cast<i32>(r3.size()), 0);

    // t=2500000 (2.5s): 只有e3
    auto r4 = track.entries_at(2500000);
    ASSERT_EQ(static_cast<i32>(r4.size()), 1);
    ASSERT_TRUE(r4[0]->text == "Third");
    return true;
}

TEST(SubtitleTrack_EntriesAt_Boundary) {
    SubtitleTrack track;

    SubtitleEntry e;
    e.text = "Edge";
    e.start_us = 100;
    e.end_us = 200;
    track.add(e);

    // start_us是包含的
    auto r1 = track.entries_at(100);
    ASSERT_EQ(static_cast<i32>(r1.size()), 1);

    // end_us是不包含的
    auto r2 = track.entries_at(200);
    ASSERT_EQ(static_cast<i32>(r2.size()), 0);

    // 之前
    auto r3 = track.entries_at(99);
    ASSERT_EQ(static_cast<i32>(r3.size()), 0);
    return true;
}

TEST(SubtitleTrack_Clear) {
    SubtitleTrack track;
    SubtitleEntry e;
    e.text = "Test";
    e.start_us = 0;
    e.end_us = 1000;
    track.add(e);
    track.add(e);
    ASSERT_EQ(track.size(), 2);

    track.clear();
    ASSERT_EQ(track.size(), 0);
    ASSERT_EQ(static_cast<i32>(track.entries_at(0).size()), 0);
    return true;
}

// ---- burn_subtitle_simple tests ----

TEST(SubtitleBurn_Simple_ModifiesPixels) {
    auto result = VideoFrame::create(128, 64, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();
    frame.fill(0); // 全黑

    SubtitleEntry sub;
    sub.text = "AB";
    sub.start_us = 0;
    sub.end_us = 1000000;
    sub.x = 10;
    sub.y = 10;
    sub.font_size = 14.0f;
    sub.color_rgba = 0xFFFFFFFF; // 白色不透明

    auto s = burn_subtitle_simple(frame, sub);
    ASSERT_TRUE(s.ok());

    // 验证字幕区域有像素被修改（不再全黑）
    bool found_nonzero = false;
    for (i32 y = 10; y < 30 && !found_nonzero; ++y) {
        for (i32 x = 10; x < 80 && !found_nonzero; ++x) {
            const u8* p = frame.pixel_ptr(x, y);
            if (p && (p[0] != 0 || p[1] != 0 || p[2] != 0)) {
                found_nonzero = true;
            }
        }
    }
    ASSERT_TRUE(found_nonzero);
    return true;
}

TEST(SubtitleBurn_Simple_EmptyText) {
    auto result = VideoFrame::create(64, 64, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();
    frame.fill(0);

    SubtitleEntry sub;
    sub.text = "";
    sub.x = 0;
    sub.y = 0;

    auto s = burn_subtitle_simple(frame, sub);
    ASSERT_TRUE(s.ok());

    // 空文本不应修改任何像素
    bool all_zero = true;
    for (i32 y = 0; y < 64 && all_zero; ++y) {
        for (i32 x = 0; x < 64 && all_zero; ++x) {
            const u8* p = frame.pixel_ptr(x, y);
            if (p[0] != 0 || p[1] != 0 || p[2] != 0) all_zero = false;
        }
    }
    ASSERT_TRUE(all_zero);
    return true;
}

TEST(SubtitleBurn_Simple_OutOfBounds) {
    auto result = VideoFrame::create(32, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();
    frame.fill(0);

    SubtitleEntry sub;
    sub.text = "X";
    sub.x = 30; // 接近边界
    sub.y = 30;
    sub.font_size = 7.0f;
    sub.color_rgba = 0xFF0000FF;

    // 不应崩溃，部分超出边界的像素被裁剪
    auto s = burn_subtitle_simple(frame, sub);
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(SubtitleBurn_Simple_InvalidFrame) {
    VideoFrame frame; // 默认构造，无效
    SubtitleEntry sub;
    sub.text = "Test";

    auto s = burn_subtitle_simple(frame, sub);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(SubtitleBurn_Simple_ColorApplied) {
    auto result = VideoFrame::create(128, 64, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();
    frame.fill(0);

    SubtitleEntry sub;
    sub.text = "A";
    sub.x = 4;
    sub.y = 4;
    sub.font_size = 7.0f; // scale=1
    sub.color_rgba = 0xFF000000; // 红色，alpha=0 -> 不应修改

    auto s = burn_subtitle_simple(frame, sub);
    ASSERT_TRUE(s.ok());

    // alpha=0，不应有可见修改
    bool all_zero = true;
    for (i32 y = 4; y < 12 && all_zero; ++y) {
        for (i32 x = 4; x < 12 && all_zero; ++x) {
            const u8* p = frame.pixel_ptr(x, y);
            if (p && (p[0] != 0 || p[1] != 0 || p[2] != 0)) all_zero = false;
        }
    }
    ASSERT_TRUE(all_zero);
    return true;
}
