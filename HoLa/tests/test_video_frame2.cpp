// tests/test_video_frame2.cpp - VideoFrame与FramePool测试
#include "test_framework.h"
#include "hola/core/video_frame.h"
#include <cstring>

using namespace hola;
using namespace hola::video;

TEST(VideoFrame2_Create_Valid) {
    auto result = VideoFrame::create(64, 48, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();
    ASSERT_EQ(frame.width(), 64);
    ASSERT_EQ(frame.height(), 48);
    ASSERT_TRUE(frame.format() == PixelFormat::RGBA8);
    ASSERT_EQ(frame.stride(), 64 * 4);
    ASSERT_TRUE(frame.is_valid());
    ASSERT_EQ(frame.total_bytes(), 64 * 48 * 4);
    return true;
}

TEST(VideoFrame2_Create_Invalid) {
    auto r1 = VideoFrame::create(0, 48, PixelFormat::RGBA8);
    ASSERT_TRUE(!r1.ok());
    auto r2 = VideoFrame::create(64, -1, PixelFormat::RGBA8);
    ASSERT_TRUE(!r2.ok());
    auto r3 = VideoFrame::create(64, 48, PixelFormat::None);
    ASSERT_TRUE(!r3.ok());
    return true;
}

TEST(VideoFrame2_Fill) {
    auto result = VideoFrame::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();

    frame.fill(128);
    const u8* p = frame.pixel_ptr(0, 0);
    ASSERT_TRUE(p != nullptr);
    ASSERT_EQ(p[0], 128);
    ASSERT_EQ(p[1], 128);
    ASSERT_EQ(p[2], 128);
    ASSERT_EQ(p[3], 128);

    // 检查最后一个像素
    const u8* last = frame.pixel_ptr(15, 15);
    ASSERT_TRUE(last != nullptr);
    ASSERT_EQ(last[0], 128);
    return true;
}

TEST(VideoFrame2_PixelPtr_OutOfBounds) {
    auto result = VideoFrame::create(8, 8, PixelFormat::RGB8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();

    ASSERT_TRUE(frame.pixel_ptr(-1, 0) == nullptr);
    ASSERT_TRUE(frame.pixel_ptr(0, -1) == nullptr);
    ASSERT_TRUE(frame.pixel_ptr(8, 0) == nullptr);
    ASSERT_TRUE(frame.pixel_ptr(0, 8) == nullptr);
    ASSERT_TRUE(frame.pixel_ptr(7, 7) != nullptr);
    return true;
}

TEST(VideoFrame2_CopyFrom) {
    auto r1 = VideoFrame::create(32, 32, PixelFormat::RGBA8);
    auto r2 = VideoFrame::create(32, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(r1.ok() && r2.ok());

    auto& src = r1.value();
    auto& dst = r2.value();

    src.fill(200);
    src.set_pts(1000);
    src.set_duration(33333);

    auto status = dst.copy_from(src);
    ASSERT_TRUE(status.ok());

    ASSERT_EQ(dst.pixel_ptr(0, 0)[0], 200);
    ASSERT_EQ(dst.pts(), 1000);
    ASSERT_EQ(dst.duration(), 33333);
    return true;
}

TEST(VideoFrame2_CopyFrom_Mismatch) {
    auto r1 = VideoFrame::create(32, 32, PixelFormat::RGBA8);
    auto r2 = VideoFrame::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(r1.ok() && r2.ok());

    auto status = r2.value().copy_from(r1.value());
    ASSERT_TRUE(!status.ok());
    return true;
}

TEST(VideoFrame2_PtsDuration) {
    auto result = VideoFrame::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();

    frame.set_pts(500000);
    frame.set_duration(33333);
    ASSERT_EQ(frame.pts(), 500000);
    ASSERT_EQ(frame.duration(), 33333);
    return true;
}

TEST(VideoFrame2_RGB8_Format) {
    auto result = VideoFrame::create(10, 10, PixelFormat::RGB8);
    ASSERT_TRUE(result.ok());
    auto& frame = result.value();
    ASSERT_EQ(frame.stride(), 10 * 3);
    ASSERT_EQ(frame.total_bytes(), 10 * 10 * 3);

    frame.fill(0);
    u8* p = frame.pixel_ptr(5, 5);
    ASSERT_TRUE(p != nullptr);
    p[0] = 255; p[1] = 128; p[2] = 64;

    const u8* cp = frame.pixel_ptr(5, 5);
    ASSERT_EQ(cp[0], 255);
    ASSERT_EQ(cp[1], 128);
    ASSERT_EQ(cp[2], 64);
    return true;
}

// ---- FramePool tests ----

TEST(FramePool_AcquireRelease) {
    FramePool pool;
    ASSERT_EQ(pool.pool_size(), 0);

    auto f1 = pool.acquire(32, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(f1 != nullptr);
    ASSERT_TRUE(f1->is_valid());
    ASSERT_EQ(f1->width(), 32);
    ASSERT_EQ(pool.pool_size(), 0);

    pool.release(f1);
    ASSERT_EQ(pool.pool_size(), 1);

    // acquire同规格应复用
    auto f2 = pool.acquire(32, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(f2 != nullptr);
    ASSERT_EQ(pool.pool_size(), 0);
    return true;
}

TEST(FramePool_DifferentSize) {
    FramePool pool;

    auto f1 = pool.acquire(32, 32, PixelFormat::RGBA8);
    pool.release(f1);
    ASSERT_EQ(pool.pool_size(), 1);

    // 不同尺寸不复用，新建
    auto f2 = pool.acquire(64, 64, PixelFormat::RGBA8);
    ASSERT_TRUE(f2 != nullptr);
    ASSERT_EQ(f2->width(), 64);
    ASSERT_EQ(pool.pool_size(), 1); // 32x32仍在池中
    return true;
}

TEST(FramePool_Clear) {
    FramePool pool;
    pool.release(pool.acquire(16, 16, PixelFormat::RGBA8));
    pool.release(pool.acquire(16, 16, PixelFormat::RGBA8));
    ASSERT_EQ(pool.pool_size(), 2);

    pool.clear();
    ASSERT_EQ(pool.pool_size(), 0);
    return true;
}

TEST(FramePool_ReleaseNull) {
    FramePool pool;
    pool.release(nullptr);
    ASSERT_EQ(pool.pool_size(), 0);
    return true;
}
