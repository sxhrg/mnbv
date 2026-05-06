// tests/test_frame_interp.cpp - 插帧与运动补偿测试
#include "test_framework.h"
#include "hola/core/frame_interp2.h"
#include <cstring>

using namespace hola;
using namespace hola::video;

// 辅助：创建纯色帧
static VideoFrame make_solid(i32 w, i32 h, u8 val) {
    auto r = VideoFrame::create(w, h, PixelFormat::RGBA8);
    auto& f = r.value();
    f.fill(val);
    return f;
}

// ---- frame_blend tests ----

TEST(FrameInterp_Blend_T0) {
    auto a = make_solid(16, 16, 0);
    auto b = make_solid(16, 16, 200);
    auto out = make_solid(16, 16, 0);

    auto s = frame_blend(a, b, 0.0f, out);
    ASSERT_TRUE(s.ok());
    // t=0 应完全等于a
    ASSERT_EQ(out.pixel_ptr(0, 0)[0], 0);
    ASSERT_EQ(out.pixel_ptr(8, 8)[0], 0);
    return true;
}

TEST(FrameInterp_Blend_T1) {
    auto a = make_solid(16, 16, 0);
    auto b = make_solid(16, 16, 200);
    auto out = make_solid(16, 16, 0);

    auto s = frame_blend(a, b, 1.0f, out);
    ASSERT_TRUE(s.ok());
    // t=1 应完全等于b
    ASSERT_EQ(out.pixel_ptr(0, 0)[0], 200);
    ASSERT_EQ(out.pixel_ptr(8, 8)[0], 200);
    return true;
}

TEST(FrameInterp_Blend_T05) {
    auto a = make_solid(16, 16, 0);
    auto b = make_solid(16, 16, 200);
    auto out = make_solid(16, 16, 0);

    auto s = frame_blend(a, b, 0.5f, out);
    ASSERT_TRUE(s.ok());
    // t=0.5: 0*0.5 + 200*0.5 = 100
    u8 v = out.pixel_ptr(4, 4)[0];
    ASSERT_NEAR(static_cast<f32>(v), 100.0f, 2.0f);
    return true;
}

TEST(FrameInterp_Blend_Mismatch) {
    auto a = make_solid(16, 16, 0);
    auto b = make_solid(32, 32, 0);
    auto out = make_solid(16, 16, 0);

    auto s = frame_blend(a, b, 0.5f, out);
    ASSERT_TRUE(!s.ok());
    return true;
}

// ---- estimate_motion_block tests ----

TEST(FrameInterp_MotionBlock_NoMotion) {
    // 两帧相同，运动向量应为(0,0)
    auto f = make_solid(64, 64, 128);
    auto mv = estimate_motion_block(f, f, 16, 16, 16, 8);
    ASSERT_NEAR(mv.dx, 0.0f, 0.01f);
    ASSERT_NEAR(mv.dy, 0.0f, 0.01f);
    return true;
}

TEST(FrameInterp_MotionBlock_Shifted) {
    // 在prev帧(16,16)处画一个亮块，在curr帧(20,18)处画同样亮块
    auto prev_r = VideoFrame::create(64, 64, PixelFormat::RGBA8);
    auto curr_r = VideoFrame::create(64, 64, PixelFormat::RGBA8);
    ASSERT_TRUE(prev_r.ok() && curr_r.ok());
    auto& prev = prev_r.value();
    auto& curr = curr_r.value();
    prev.fill(0);
    curr.fill(0);

    // 在prev帧画亮块 at (16,16) size 16x16
    for (i32 y = 16; y < 32; ++y)
        for (i32 x = 16; x < 32; ++x) {
            u8* p = prev.pixel_ptr(x, y);
            if (p) { p[0] = 255; p[1] = 255; p[2] = 255; p[3] = 255; }
        }

    // 在curr帧画亮块 at (20,18) size 16x16 (shift dx=4, dy=2)
    for (i32 y = 18; y < 34; ++y)
        for (i32 x = 20; x < 36; ++x) {
            u8* p = curr.pixel_ptr(x, y);
            if (p) { p[0] = 255; p[1] = 255; p[2] = 255; p[3] = 255; }
        }

    auto mv = estimate_motion_block(prev, curr, 16, 16, 16, 8);
    ASSERT_NEAR(mv.dx, 4.0f, 1.0f);
    ASSERT_NEAR(mv.dy, 2.0f, 1.0f);
    return true;
}

// ---- frame_interp_motion tests ----

TEST(FrameInterp_Motion_Identical) {
    // 两帧相同，插值结果应与原帧相同
    auto a = make_solid(32, 32, 100);
    auto out = make_solid(32, 32, 0);

    auto s = frame_interp_motion(a, a, 0.5f, out, 16);
    ASSERT_TRUE(s.ok());
    // 结果应接近100
    ASSERT_NEAR(static_cast<f32>(out.pixel_ptr(8, 8)[0]), 100.0f, 2.0f);
    return true;
}

TEST(FrameInterp_Motion_BlackWhite) {
    auto a = make_solid(32, 32, 0);
    auto b = make_solid(32, 32, 255);
    auto out = make_solid(32, 32, 0);

    auto s = frame_interp_motion(a, b, 0.5f, out, 16);
    ASSERT_TRUE(s.ok());
    // 无运动时退化为blend，结果应接近128
    u8 v = out.pixel_ptr(8, 8)[0];
    ASSERT_NEAR(static_cast<f32>(v), 128.0f, 2.0f);
    return true;
}

TEST(FrameInterp_Motion_InvalidBlock) {
    auto a = make_solid(16, 16, 0);
    auto b = make_solid(16, 16, 0);
    auto out = make_solid(16, 16, 0);

    auto s = frame_interp_motion(a, b, 0.5f, out, 0);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(FrameInterp_Motion_Mismatch) {
    auto a = make_solid(16, 16, 0);
    auto b = make_solid(32, 32, 0);
    auto out = make_solid(16, 16, 0);

    auto s = frame_interp_motion(a, b, 0.5f, out, 8);
    ASSERT_TRUE(!s.ok());
    return true;
}
