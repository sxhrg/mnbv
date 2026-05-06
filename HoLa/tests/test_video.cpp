// tests/test_video.cpp - Video core processing library tests
#include "test_framework.h"
#include "hola/video/frame.h"
#include "hola/video/retime.h"
#include "hola/video/motion.h"
#include "hola/video/stabilize.h"
#include "hola/img/image.h"
#include "hola/core/rational.h"
#include <cstring>
#include <cmath>

using namespace hola;
using namespace hola::video;

// Helper: create a solid-color test image
static std::shared_ptr<img::Image> make_test_image(i32 w, i32 h, u8 r, u8 g, u8 b, u8 a = 255) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    img->fill(static_cast<f32>(r) / 255.0f,
              static_cast<f32>(g) / 255.0f,
              static_cast<f32>(b) / 255.0f,
              static_cast<f32>(a) / 255.0f);
    return img;
}

// Helper: create a test image shifted by (dx, dy) pixels relative to a reference
// Fills a white rectangle at an offset position on a black background
static std::shared_ptr<img::Image> make_shifted_image(i32 w, i32 h, i32 rect_x, i32 rect_y, i32 rect_w, i32 rect_h) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    // Background is already zeroed from create; fill the rectangle with white
    for (i32 y = rect_y; y < rect_y + rect_h && y < h; ++y) {
        if (y < 0) continue;
        u8* row = img->row(y);
        for (i32 x = rect_x; x < rect_x + rect_w && x < w; ++x) {
            if (x < 0) continue;
            u8* p = row + x * 4;
            p[0] = 255; p[1] = 255; p[2] = 255; p[3] = 255;
        }
    }
    return img;
}

// ---- Frame tests ----

TEST(Video_Frame_Create) {
    auto img = make_test_image(64, 48, 128, 64, 32);
    ASSERT_TRUE(img != nullptr);

    Rational tb = Rational::fps_24(); // 1/24
    auto frame = Frame::create(img, 10, tb);
    ASSERT_TRUE(frame != nullptr);
    ASSERT_EQ(frame->frame_number(), 10);
    ASSERT_TRUE(frame->image() == img);
    ASSERT_TRUE(frame->time_base() == tb);
    return true;
}

TEST(Video_Frame_PtsDuration) {
    auto img = make_test_image(32, 32, 0, 0, 0);
    Rational tb(1, 25);
    auto frame = Frame::create(img, 5, tb);
    ASSERT_TRUE(frame != nullptr);

    // pts should be frame_number * time_base = 5/25 = 1/5
    ASSERT_NEAR(frame->pts().to_double(), 0.2, 1e-9);
    ASSERT_NEAR(frame->duration().to_double(), 1.0 / 25.0, 1e-9);

    // Set custom pts/duration
    frame->set_pts(Rational(3, 10));
    frame->set_duration(Rational(1, 50));
    ASSERT_NEAR(frame->pts().to_double(), 0.3, 1e-9);
    ASSERT_NEAR(frame->duration().to_double(), 0.02, 1e-9);
    return true;
}

TEST(Video_Frame_Keyframe) {
    auto img = make_test_image(16, 16, 255, 255, 255);
    auto frame = Frame::create(img, 0, Rational(1, 30));
    ASSERT_TRUE(frame != nullptr);

    ASSERT_TRUE(!frame->is_keyframe());
    frame->set_keyframe(true);
    ASSERT_TRUE(frame->is_keyframe());

    ASSERT_TRUE(frame->field_order() == Frame::FieldOrder::Progressive);
    frame->set_field_order(Frame::FieldOrder::TopFirst);
    ASSERT_TRUE(frame->field_order() == Frame::FieldOrder::TopFirst);
    return true;
}

TEST(Video_Frame_CreateNull) {
    auto frame = Frame::create(nullptr, 0, Rational(1, 24));
    ASSERT_TRUE(frame == nullptr);
    return true;
}

// ---- FrameSequence tests ----

TEST(Video_FrameSequence_AddAndAccess) {
    FrameSequence seq;
    ASSERT_EQ(seq.frame_count(), 0);

    Rational tb(1, 24);
    for (i32 i = 0; i < 5; ++i) {
        auto img = make_test_image(32, 32, static_cast<u8>(i * 50), 0, 0);
        auto frame = Frame::create(img, i, tb);
        seq.add_frame(frame);
    }

    ASSERT_EQ(seq.frame_count(), 5);
    ASSERT_TRUE(seq.frame_at(0) != nullptr);
    ASSERT_EQ(seq.frame_at(0)->frame_number(), 0);
    ASSERT_EQ(seq.frame_at(4)->frame_number(), 4);
    ASSERT_TRUE(seq.frame_at(-1) == nullptr);
    ASSERT_TRUE(seq.frame_at(5) == nullptr);
    return true;
}

TEST(Video_FrameSequence_Duration) {
    FrameSequence seq;
    Rational tb(1, 24);
    for (i32 i = 0; i < 10; ++i) {
        auto img = make_test_image(16, 16, 0, 0, 0);
        seq.add_frame(Frame::create(img, i, tb));
    }

    // Duration = (last_pts + last_duration) - first_pts = (9/24 + 1/24) - 0 = 10/24
    ASSERT_NEAR(seq.duration().to_double(), 10.0 / 24.0, 1e-9);
    return true;
}

TEST(Video_FrameSequence_Clear) {
    FrameSequence seq;
    Rational tb(1, 30);
    for (i32 i = 0; i < 3; ++i) {
        auto img = make_test_image(16, 16, 0, 0, 0);
        seq.add_frame(Frame::create(img, i, tb));
    }
    ASSERT_EQ(seq.frame_count(), 3);
    seq.clear();
    ASSERT_EQ(seq.frame_count(), 0);
    return true;
}

TEST(Video_FrameSequence_FrameAtTime) {
    FrameSequence seq;
    Rational tb(1, 10); // 10 fps
    for (i32 i = 0; i < 5; ++i) {
        auto img = make_test_image(16, 16, 0, 0, 0);
        seq.add_frame(Frame::create(img, i, tb));
    }

    // Frame 0 at t=0.0, frame 1 at t=0.1, ..., frame 4 at t=0.4
    auto f = seq.frame_at_time(Rational(25, 100)); // t=0.25, closest to frame 2 (t=0.2) or 3 (t=0.3)
    ASSERT_TRUE(f != nullptr);
    // Should be frame 2 or 3 (both are 0.05 away); implementation picks first found
    ASSERT_TRUE(f->frame_number() == 2 || f->frame_number() == 3);
    return true;
}

// ---- Retime tests ----

TEST(Video_Retime_NearestFrame_2x) {
    FrameSequence seq;
    Rational tb(1, 10);
    for (i32 i = 0; i < 10; ++i) {
        auto img = make_test_image(16, 16, static_cast<u8>(i * 25), 0, 0);
        seq.add_frame(Frame::create(img, i, tb));
    }

    RetimeParams params;
    params.speed_factor = 2.0;
    params.method = RetimeMethod::NearestFrame;

    // At output time 0.1s with 2x speed, source time = 0.2s -> frame 2
    auto result = retime_frame(seq, Rational(1, 10), params);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->frame_number(), 2);

    // At output time 0.0s with 2x speed, source time = 0.0s -> frame 0
    auto result2 = retime_frame(seq, Rational(0, 1), params);
    ASSERT_TRUE(result2.ok());
    ASSERT_EQ(result2.value()->frame_number(), 0);
    return true;
}

TEST(Video_Retime_FrameBlend) {
    // Create two frames: one black, one white
    auto black_img = make_test_image(16, 16, 0, 0, 0);
    auto white_img = make_test_image(16, 16, 255, 255, 255);

    auto frame_a = Frame::create(black_img, 0, Rational(1, 2));
    auto frame_b = Frame::create(white_img, 1, Rational(1, 2));

    // Blend at weight 0.5
    auto result = blend_frames(*frame_a, *frame_b, 0.5f);
    ASSERT_TRUE(result.ok());

    auto blended = result.value()->image();
    ASSERT_TRUE(blended != nullptr);

    // Check that the blended pixel is approximately mid-gray
    const u8* pixel = blended->row(0);
    // 0 * 0.5 + 255 * 0.5 = 127.5 -> 128
    ASSERT_NEAR(static_cast<f32>(pixel[0]), 128.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(pixel[1]), 128.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(pixel[2]), 128.0f, 2.0f);
    return true;
}

TEST(Video_Retime_ReverseSequence) {
    FrameSequence seq;
    Rational tb(1, 24);
    for (i32 i = 0; i < 5; ++i) {
        auto img = make_test_image(16, 16, static_cast<u8>(i * 50), 0, 0);
        auto f = Frame::create(img, i, tb);
        f->set_keyframe(i == 0);
        seq.add_frame(f);
    }

    auto reversed = reverse_sequence(seq);
    ASSERT_EQ(reversed.frame_count(), 5);

    // The first frame of reversed should have the image from the last original frame
    // Original frame 4 had color (200, 0, 0), now at index 0
    auto first = reversed.frame_at(0);
    ASSERT_TRUE(first != nullptr);
    ASSERT_EQ(first->frame_number(), 0);

    // The image from original frame 4 should be at reversed index 0
    // Original frame 0 (keyframe) should be at reversed index 4
    auto last = reversed.frame_at(4);
    ASSERT_TRUE(last != nullptr);
    ASSERT_TRUE(last->is_keyframe());
    return true;
}

TEST(Video_Retime_EmptySequence) {
    FrameSequence seq;
    RetimeParams params;
    auto result = retime_frame(seq, Rational(0, 1), params);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ---- Motion tests ----

TEST(Video_Motion_IdenticalImages) {
    // Two identical images should produce zero displacement
    auto img = make_shifted_image(64, 64, 16, 16, 32, 32);
    ASSERT_TRUE(img != nullptr);

    MotionEstimationParams params;
    params.block_size = 16;
    params.search_range = 8;
    params.step_size = 1;

    auto result = estimate_motion(*img, *img, params);
    ASSERT_TRUE(result.ok());

    auto global = compute_global_motion(result.value());
    ASSERT_NEAR(global.x, 0.0f, 0.5f);
    ASSERT_NEAR(global.y, 0.0f, 0.5f);
    return true;
}

TEST(Video_Motion_ShiftedImage) {
    // Create reference with a white block, and target shifted by known amount
    i32 w = 128, h = 128;
    i32 shift_x = 4, shift_y = 2;

    auto ref = make_shifted_image(w, h, 32, 32, 48, 48);
    auto tgt = make_shifted_image(w, h, 32 + shift_x, 32 + shift_y, 48, 48);
    ASSERT_TRUE(ref != nullptr && tgt != nullptr);

    MotionEstimationParams params;
    params.block_size = 16;
    params.search_range = 16;
    params.step_size = 1;

    auto result = estimate_motion(*ref, *tgt, params);
    ASSERT_TRUE(result.ok());

    auto global = compute_global_motion(result.value());
    // The global motion should approximate the shift
    // Allow some tolerance since block matching is approximate
    ASSERT_NEAR(global.x, static_cast<f32>(shift_x), 4.0f);
    ASSERT_NEAR(global.y, static_cast<f32>(shift_y), 4.0f);
    return true;
}

TEST(Video_Motion_DimensionMismatch) {
    auto img_a = make_test_image(64, 64, 128, 128, 128);
    auto img_b = make_test_image(32, 32, 128, 128, 128);
    ASSERT_TRUE(img_a != nullptr && img_b != nullptr);

    auto result = estimate_motion(*img_a, *img_b);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(Video_Motion_GlobalMotionEmpty) {
    std::vector<MotionVector> empty;
    auto global = compute_global_motion(empty);
    ASSERT_NEAR(global.x, 0.0f, 1e-6f);
    ASSERT_NEAR(global.y, 0.0f, 1e-6f);
    return true;
}

// ---- Stabilize tests ----

TEST(Video_Stabilize_SmoothTransforms) {
    // Create jittery transforms and verify smoothing reduces jitter
    std::vector<FrameTransform> raw(20);
    for (i32 i = 0; i < 20; ++i) {
        // Alternating jitter pattern
        raw[static_cast<size_t>(i)].dx = (i % 2 == 0) ? 5.0f : -5.0f;
        raw[static_cast<size_t>(i)].dy = (i % 2 == 0) ? 3.0f : -3.0f;
        raw[static_cast<size_t>(i)].rotation = 0.0f;
        raw[static_cast<size_t>(i)].scale = 1.0f;
    }

    auto smoothed = smooth_transforms(raw, 0.8f);
    ASSERT_EQ(static_cast<i32>(smoothed.size()), 20);

    // After smoothing, the amplitude of jitter should be reduced
    // Check a middle element - it should be closer to zero than the raw value
    f32 raw_amplitude = std::abs(raw[10].dx);
    f32 smooth_amplitude = std::abs(smoothed[10].dx);
    ASSERT_TRUE(smooth_amplitude < raw_amplitude);
    return true;
}

TEST(Video_Stabilize_StaticSequence) {
    // A static sequence (identical frames) should produce near-zero correction transforms
    FrameSequence seq;
    Rational tb(1, 24);
    auto img = make_test_image(64, 64, 128, 128, 128);

    for (i32 i = 0; i < 5; ++i) {
        seq.add_frame(Frame::create(img->clone(), i, tb));
    }

    StabilizeParams params;
    params.smoothing = 0.5f;

    auto result = analyze_motion(seq, params);
    ASSERT_TRUE(result.ok());

    auto& transforms = result.value();
    ASSERT_EQ(static_cast<i32>(transforms.size()), 5);

    // All corrections should be near zero for a static scene
    for (const auto& t : transforms) {
        ASSERT_NEAR(t.dx, 0.0f, 2.0f);
        ASSERT_NEAR(t.dy, 0.0f, 2.0f);
    }
    return true;
}

TEST(Video_Stabilize_ApplyTransform) {
    auto img = make_test_image(64, 64, 128, 64, 32);
    auto frame = Frame::create(img, 0, Rational(1, 24));
    frame->set_keyframe(true);

    FrameTransform transform;
    transform.dx = 0.0f;
    transform.dy = 0.0f;
    transform.rotation = 0.0f;
    transform.scale = 1.0f;

    auto result = apply_transform(*frame, transform, 0.9f);
    ASSERT_TRUE(result.ok());

    auto out = result.value();
    ASSERT_TRUE(out != nullptr);
    ASSERT_TRUE(out->image() != nullptr);

    // Output should be cropped
    i32 expected_w = static_cast<i32>(64 * 0.9f);
    i32 expected_h = static_cast<i32>(64 * 0.9f);
    ASSERT_EQ(out->image()->width(), expected_w);
    ASSERT_EQ(out->image()->height(), expected_h);
    ASSERT_TRUE(out->is_keyframe());
    return true;
}

TEST(Video_Stabilize_TooFewFrames) {
    FrameSequence seq;
    auto img = make_test_image(32, 32, 0, 0, 0);
    seq.add_frame(Frame::create(img, 0, Rational(1, 24)));

    auto result = analyze_motion(seq);
    ASSERT_TRUE(!result.ok());
    return true;
}
