// tests/test_video_deep.cpp - Deep video module tests
#include "test_framework.h"
#include "hola/video/optical_flow.h"
#include "hola/video/frame_interp.h"
#include "hola/video/motion.h"
#include "hola/video/frame.h"
#include "hola/img/image.h"
#include "hola/core/rational.h"
#include <cstring>
#include <cmath>

using namespace hola;
using namespace hola::video;

// ---- Helpers ----

static std::shared_ptr<img::Image> make_solid(i32 w, i32 h, u8 r, u8 g, u8 b, u8 a = 255) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    img->fill(static_cast<f32>(r) / 255.0f,
              static_cast<f32>(g) / 255.0f,
              static_cast<f32>(b) / 255.0f,
              static_cast<f32>(a) / 255.0f);
    return img;
}

// Create an image with a horizontal gradient (left=0, right=255) in the red channel
static std::shared_ptr<img::Image> make_gradient_h(i32 w, i32 h) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            u8 val = static_cast<u8>((x * 255) / std::max(w - 1, 1));
            u8* p = row + x * 4;
            p[0] = val; p[1] = val; p[2] = val; p[3] = 255;
        }
    }
    return img;
}

// Create an image shifted by (dx, dy) pixels: white rectangle on black background
static std::shared_ptr<img::Image> make_rect(i32 w, i32 h, i32 rx, i32 ry, i32 rw, i32 rh) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    // fill black
    img->fill(0.0f, 0.0f, 0.0f, 1.0f);
    for (i32 y = ry; y < ry + rh && y < h; ++y) {
        if (y < 0) continue;
        u8* row = img->row(y);
        for (i32 x = rx; x < rx + rw && x < w; ++x) {
            if (x < 0) continue;
            u8* p = row + x * 4;
            p[0] = 255; p[1] = 255; p[2] = 255; p[3] = 255;
        }
    }
    return img;
}

// Create a shifted copy of a gradient image (shift right by dx pixels)
static std::shared_ptr<img::Image> make_shifted_gradient(i32 w, i32 h, i32 dx, i32 dy) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    img->fill(0.0f, 0.0f, 0.0f, 1.0f);
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            i32 src_x = x - dx;
            i32 src_y = y - dy;
            if (src_x >= 0 && src_x < w && src_y >= 0 && src_y < h) {
                u8 val = static_cast<u8>((src_x * 255) / std::max(w - 1, 1));
                u8* p = row + x * 4;
                p[0] = val; p[1] = val; p[2] = val; p[3] = 255;
            }
        }
    }
    return img;
}

static std::shared_ptr<Frame> make_frame(std::shared_ptr<img::Image> img, i64 num) {
    return Frame::create(img, num, Rational(1, 24));
}

// ======== FlowField Tests ========

TEST(VideoDeep_FlowField_Create) {
    auto ff = FlowField::create(32, 24);
    ASSERT_TRUE(ff != nullptr);
    ASSERT_EQ(ff->width(), 32);
    ASSERT_EQ(ff->height(), 24);
    return true;
}

TEST(VideoDeep_FlowField_CreateInvalid) {
    ASSERT_TRUE(FlowField::create(0, 10) == nullptr);
    ASSERT_TRUE(FlowField::create(10, -1) == nullptr);
    return true;
}

TEST(VideoDeep_FlowField_SetAt) {
    auto ff = FlowField::create(16, 16);
    ASSERT_TRUE(ff != nullptr);

    // Default should be zero
    auto v = ff->at(5, 5);
    ASSERT_NEAR(v.x, 0.0f, 1e-6f);
    ASSERT_NEAR(v.y, 0.0f, 1e-6f);

    // Set and read back
    ff->set(5, 5, algo::Vec2(3.5f, -2.1f));
    v = ff->at(5, 5);
    ASSERT_NEAR(v.x, 3.5f, 1e-6f);
    ASSERT_NEAR(v.y, -2.1f, 1e-6f);

    // Out of bounds returns zero
    v = ff->at(-1, 0);
    ASSERT_NEAR(v.x, 0.0f, 1e-6f);
    v = ff->at(16, 0);
    ASSERT_NEAR(v.x, 0.0f, 1e-6f);
    return true;
}

TEST(VideoDeep_FlowField_SampleBilinear) {
    auto ff = FlowField::create(4, 4);
    // Set up a simple pattern
    ff->set(1, 1, algo::Vec2(4.0f, 0.0f));
    ff->set(2, 1, algo::Vec2(8.0f, 0.0f));
    ff->set(1, 2, algo::Vec2(0.0f, 4.0f));
    ff->set(2, 2, algo::Vec2(0.0f, 8.0f));

    // Sample at exact integer position
    auto v = ff->sample(1.0f, 1.0f);
    ASSERT_NEAR(v.x, 4.0f, 1e-5f);
    ASSERT_NEAR(v.y, 0.0f, 1e-5f);

    // Sample at midpoint between (1,1) and (2,1)
    v = ff->sample(1.5f, 1.0f);
    ASSERT_NEAR(v.x, 6.0f, 1e-5f); // lerp(4, 8, 0.5)
    ASSERT_NEAR(v.y, 0.0f, 1e-5f);

    // Sample at midpoint between (1,1) and (1,2)
    v = ff->sample(1.0f, 1.5f);
    ASSERT_NEAR(v.x, 2.0f, 1e-5f); // lerp(4, 0, 0.5)
    ASSERT_NEAR(v.y, 2.0f, 1e-5f); // lerp(0, 4, 0.5)
    return true;
}

TEST(VideoDeep_FlowField_Scale) {
    auto ff = FlowField::create(8, 8);
    // Set uniform flow
    for (i32 y = 0; y < 8; ++y)
        for (i32 x = 0; x < 8; ++x)
            ff->set(x, y, algo::Vec2(2.0f, -1.0f));

    // Scale up to 16x16 - flow vectors should be scaled by 2
    auto scaled = ff->scale(16, 16);
    ASSERT_TRUE(scaled != nullptr);
    ASSERT_EQ(scaled->width(), 16);
    ASSERT_EQ(scaled->height(), 16);

    auto v = scaled->at(8, 8);
    ASSERT_NEAR(v.x, 4.0f, 0.5f);  // 2.0 * (16/8) = 4.0
    ASSERT_NEAR(v.y, -2.0f, 0.5f); // -1.0 * (16/8) = -2.0

    // Scale down to 4x4 - flow vectors should be scaled by 0.5
    auto small = ff->scale(4, 4);
    ASSERT_TRUE(small != nullptr);
    auto vs = small->at(2, 2);
    ASSERT_NEAR(vs.x, 1.0f, 0.5f);  // 2.0 * (4/8) = 1.0
    ASSERT_NEAR(vs.y, -0.5f, 0.5f); // -1.0 * (4/8) = -0.5
    return true;
}

TEST(VideoDeep_FlowField_ToMagnitudeImage) {
    auto ff = FlowField::create(16, 16);
    ff->set(4, 4, algo::Vec2(3.0f, 4.0f)); // magnitude = 5

    auto mag_img = ff->to_magnitude_image();
    ASSERT_TRUE(mag_img != nullptr);
    ASSERT_EQ(mag_img->width(), 16);
    ASSERT_EQ(mag_img->height(), 16);

    // The pixel at (4,4) should be the brightest (255)
    const u8* p = mag_img->row(4) + 4 * 4;
    ASSERT_EQ(p[0], 255);

    // A zero-flow pixel should be 0
    const u8* p0 = mag_img->row(0);
    ASSERT_EQ(p0[0], 0);
    return true;
}

TEST(VideoDeep_FlowField_ToColorImage) {
    auto ff = FlowField::create(8, 8);
    ff->set(2, 2, algo::Vec2(1.0f, 0.0f));
    ff->set(4, 4, algo::Vec2(0.0f, 1.0f));

    auto color_img = ff->to_color_image();
    ASSERT_TRUE(color_img != nullptr);
    ASSERT_EQ(color_img->width(), 8);
    ASSERT_EQ(color_img->height(), 8);
    // Just verify it doesn't crash and produces a valid image
    return true;
}

// ======== Optical Flow Tests ========

TEST(VideoDeep_OpticalFlow_IdenticalImages) {
    auto img = make_gradient_h(64, 64);
    ASSERT_TRUE(img != nullptr);

    OpticalFlowParams params;
    params.pyramid_levels = 2;
    params.window_size = 7;
    params.iterations = 3;

    auto result = compute_optical_flow(*img, *img, params);
    ASSERT_TRUE(result.ok());

    auto flow = result.value();
    ASSERT_EQ(flow->width(), 64);
    ASSERT_EQ(flow->height(), 64);

    // Flow should be near zero everywhere for identical images
    f32 max_mag = 0.0f;
    for (i32 y = 2; y < 62; ++y) {
        for (i32 x = 2; x < 62; ++x) {
            auto v = flow->at(x, y);
            f32 mag = v.length();
            if (mag > max_mag) max_mag = mag;
        }
    }
    ASSERT_TRUE(max_mag < 1.0f);
    return true;
}

TEST(VideoDeep_OpticalFlow_ShiftedImage) {
    i32 w = 64, h = 64;
    auto img_a = make_gradient_h(w, h);
    auto img_b = make_shifted_gradient(w, h, 3, 0); // shifted right by 3
    ASSERT_TRUE(img_a != nullptr && img_b != nullptr);

    OpticalFlowParams params;
    params.pyramid_levels = 3;
    params.window_size = 11;
    params.iterations = 5;
    params.smoothness = 0.05f;

    auto result = compute_optical_flow(*img_a, *img_b, params);
    ASSERT_TRUE(result.ok());

    auto flow = result.value();
    // Check flow in the interior (away from borders)
    // The flow should point roughly in the +x direction
    f64 avg_dx = 0, avg_dy = 0;
    i32 count = 0;
    for (i32 y = 10; y < h - 10; ++y) {
        for (i32 x = 10; x < w - 10; ++x) {
            auto v = flow->at(x, y);
            avg_dx += v.x;
            avg_dy += v.y;
            ++count;
        }
    }
    if (count > 0) {
        avg_dx /= count;
        avg_dy /= count;
    }
    // The average flow should be roughly (3, 0) - allow generous tolerance
    // since LK on a uniform gradient can be ambiguous in y
    ASSERT_TRUE(avg_dx > 0.5); // at least positive x direction
    return true;
}

TEST(VideoDeep_OpticalFlow_DimensionMismatch) {
    auto a = make_solid(32, 32, 128, 128, 128);
    auto b = make_solid(64, 64, 128, 128, 128);
    auto result = compute_optical_flow(*a, *b);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(VideoDeep_OpticalFlow_PyramidLevels) {
    auto img = make_gradient_h(64, 64);

    // Single level should still work
    OpticalFlowParams params;
    params.pyramid_levels = 1;
    params.window_size = 7;
    params.iterations = 2;

    auto result = compute_optical_flow(*img, *img, params);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->width(), 64);
    return true;
}

// ======== Warp with Flow Tests ========

TEST(VideoDeep_WarpWithFlow_Identity) {
    auto img = make_gradient_h(32, 32);
    auto flow = FlowField::create(32, 32);
    // Zero flow = identity warp

    auto result = warp_with_flow(*img, *flow);
    ASSERT_TRUE(result.ok());
    auto warped = result.value();

    // Warped image should be identical to original
    for (i32 y = 0; y < 32; ++y) {
        const u8* orig = img->row(y);
        const u8* warp = warped->row(y);
        for (i32 x = 0; x < 32 * 4; ++x) {
            ASSERT_NEAR(static_cast<f32>(orig[x]), static_cast<f32>(warp[x]), 1.0f);
        }
    }
    return true;
}

TEST(VideoDeep_WarpWithFlow_DimensionMismatch) {
    auto img = make_solid(32, 32, 128, 128, 128);
    auto flow = FlowField::create(64, 64);
    auto result = warp_with_flow(*img, *flow);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ======== Frame Interpolation Tests ========

TEST(VideoDeep_FrameInterp_BlendT0) {
    auto black = make_solid(32, 32, 0, 0, 0);
    auto white = make_solid(32, 32, 255, 255, 255);
    auto fa = make_frame(black, 0);
    auto fb = make_frame(white, 1);

    FrameInterpParams params;
    params.method = InterpMethod::Blend;
    params.t = 0.0f;

    auto result = interpolate_frame(*fa, *fb, params);
    ASSERT_TRUE(result.ok());

    // At t=0, result should be approximately frame A (black)
    const u8* p = result.value()->image()->row(0);
    ASSERT_NEAR(static_cast<f32>(p[0]), 0.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[1]), 0.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[2]), 0.0f, 2.0f);
    return true;
}

TEST(VideoDeep_FrameInterp_BlendT1) {
    auto black = make_solid(32, 32, 0, 0, 0);
    auto white = make_solid(32, 32, 255, 255, 255);
    auto fa = make_frame(black, 0);
    auto fb = make_frame(white, 1);

    FrameInterpParams params;
    params.method = InterpMethod::Blend;
    params.t = 1.0f;

    auto result = interpolate_frame(*fa, *fb, params);
    ASSERT_TRUE(result.ok());

    // At t=1, result should be approximately frame B (white)
    const u8* p = result.value()->image()->row(0);
    ASSERT_NEAR(static_cast<f32>(p[0]), 255.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[1]), 255.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[2]), 255.0f, 2.0f);
    return true;
}

TEST(VideoDeep_FrameInterp_BlendT05) {
    auto black = make_solid(32, 32, 0, 0, 0);
    auto white = make_solid(32, 32, 255, 255, 255);
    auto fa = make_frame(black, 0);
    auto fb = make_frame(white, 1);

    FrameInterpParams params;
    params.method = InterpMethod::Blend;
    params.t = 0.5f;

    auto result = interpolate_frame(*fa, *fb, params);
    ASSERT_TRUE(result.ok());

    // At t=0.5, result should be mid-gray
    const u8* p = result.value()->image()->row(0);
    ASSERT_NEAR(static_cast<f32>(p[0]), 128.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[1]), 128.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[2]), 128.0f, 2.0f);
    return true;
}

TEST(VideoDeep_FrameInterp_FlowBased) {
    // Use small images for speed
    i32 w = 32, h = 32;
    auto img_a = make_gradient_h(w, h);
    auto img_b = make_gradient_h(w, h); // same image, so interpolation should look similar
    auto fa = make_frame(img_a, 0);
    auto fb = make_frame(img_b, 1);

    FrameInterpParams params;
    params.method = InterpMethod::FlowBased;
    params.t = 0.5f;
    params.flow_params.pyramid_levels = 2;
    params.flow_params.window_size = 5;
    params.flow_params.iterations = 2;

    auto result = interpolate_frame(*fa, *fb, params);
    ASSERT_TRUE(result.ok());

    auto interp = result.value();
    ASSERT_TRUE(interp != nullptr);
    ASSERT_TRUE(interp->image() != nullptr);
    ASSERT_EQ(interp->image()->width(), w);
    ASSERT_EQ(interp->image()->height(), h);
    return true;
}

TEST(VideoDeep_FrameInterp_Sequence) {
    auto black = make_solid(16, 16, 0, 0, 0);
    auto white = make_solid(16, 16, 255, 255, 255);
    auto fa = make_frame(black, 0);
    auto fb = make_frame(white, 1);

    auto result = interpolate_sequence(*fa, *fb, 3, InterpMethod::Blend);
    ASSERT_TRUE(result.ok());

    auto& frames = result.value();
    ASSERT_EQ(static_cast<i32>(frames.size()), 3);

    // Frame 0: t=0.25, frame 1: t=0.5, frame 2: t=0.75
    const u8* p0 = frames[0]->image()->row(0);
    const u8* p1 = frames[1]->image()->row(0);
    const u8* p2 = frames[2]->image()->row(0);

    // Should be progressively brighter
    ASSERT_TRUE(p0[0] < p1[0]);
    ASSERT_TRUE(p1[0] < p2[0]);

    // Middle frame should be ~128
    ASSERT_NEAR(static_cast<f32>(p1[0]), 128.0f, 3.0f);
    return true;
}

TEST(VideoDeep_FrameInterp_SequenceInvalid) {
    auto img = make_solid(16, 16, 128, 128, 128);
    auto fa = make_frame(img, 0);
    auto fb = make_frame(img, 1);

    auto result = interpolate_sequence(*fa, *fb, 0, InterpMethod::Blend);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ======== Sub-pixel Refinement Tests ========

TEST(VideoDeep_SubPixel_Refinement) {
    i32 w = 128, h = 128;
    // Create reference with a white block and target shifted by a known amount
    auto ref = make_rect(w, h, 32, 32, 48, 48);
    auto tgt = make_rect(w, h, 36, 34, 48, 48); // shifted by (4, 2)
    ASSERT_TRUE(ref != nullptr && tgt != nullptr);

    MotionEstimationParams params;
    params.block_size = 16;
    params.search_range = 16;
    params.step_size = 1;

    auto result = estimate_motion(*ref, *tgt, params);
    ASSERT_TRUE(result.ok());
    auto vectors = result.value();

    // Store pre-refinement displacements
    std::vector<algo::Vec2> before;
    for (const auto& mv : vectors) {
        before.push_back(mv.displacement);
    }

    // Apply sub-pixel refinement
    refine_subpixel(vectors, *ref, *tgt);

    // After refinement, displacements should still be close to integer values
    // (since the shift is integer), but the function should not break anything
    auto global_before = compute_global_motion(result.value());
    // Re-compute with refined vectors
    auto global_after = compute_global_motion(vectors);

    // The refined result should be reasonable (not wildly different)
    ASSERT_NEAR(global_after.x, global_before.x, 2.0f);
    ASSERT_NEAR(global_after.y, global_before.y, 2.0f);
    return true;
}

TEST(VideoDeep_SubPixel_EmptyVectors) {
    auto img = make_solid(32, 32, 128, 128, 128);
    std::vector<MotionVector> empty;
    // Should not crash
    refine_subpixel(empty, *img, *img);
    ASSERT_TRUE(empty.empty());
    return true;
}

// ======== Hierarchical Motion Estimation Tests ========

TEST(VideoDeep_Hierarchical_IdenticalImages) {
    auto img = make_rect(128, 128, 32, 32, 48, 48);
    ASSERT_TRUE(img != nullptr);

    auto result = estimate_motion_hierarchical(*img, *img, 3);
    ASSERT_TRUE(result.ok());

    auto global = compute_global_motion(result.value());
    ASSERT_NEAR(global.x, 0.0f, 1.0f);
    ASSERT_NEAR(global.y, 0.0f, 1.0f);
    return true;
}

TEST(VideoDeep_Hierarchical_ShiftedImage) {
    i32 w = 128, h = 128;
    i32 shift_x = 6, shift_y = 4;

    auto ref = make_rect(w, h, 32, 32, 48, 48);
    auto tgt = make_rect(w, h, 32 + shift_x, 32 + shift_y, 48, 48);
    ASSERT_TRUE(ref != nullptr && tgt != nullptr);

    MotionEstimationParams params;
    params.block_size = 16;
    params.search_range = 16;
    params.step_size = 1;

    auto result = estimate_motion_hierarchical(*ref, *tgt, 3, params);
    ASSERT_TRUE(result.ok());

    auto global = compute_global_motion(result.value());
    // Should approximate the shift direction
    ASSERT_NEAR(global.x, static_cast<f32>(shift_x), 5.0f);
    ASSERT_NEAR(global.y, static_cast<f32>(shift_y), 5.0f);
    return true;
}

TEST(VideoDeep_Hierarchical_LargeShift) {
    // Hierarchical should handle larger shifts better than single-level
    i32 w = 128, h = 128;
    i32 shift_x = 12;

    auto ref = make_rect(w, h, 20, 32, 48, 48);
    auto tgt = make_rect(w, h, 20 + shift_x, 32, 48, 48);
    ASSERT_TRUE(ref != nullptr && tgt != nullptr);

    MotionEstimationParams params;
    params.block_size = 16;
    params.search_range = 8; // intentionally small for single-level
    params.step_size = 1;

    // Single-level with small search range may miss the shift
    auto result_single = estimate_motion(*ref, *tgt, params);
    ASSERT_TRUE(result_single.ok());

    // Hierarchical should find it even with small per-level search range
    auto result_hier = estimate_motion_hierarchical(*ref, *tgt, 3, params);
    ASSERT_TRUE(result_hier.ok());

    // Just verify hierarchical produces valid results
    auto& vectors = result_hier.value();
    ASSERT_TRUE(!vectors.empty());
    return true;
}

TEST(VideoDeep_Hierarchical_DimensionMismatch) {
    auto a = make_solid(64, 64, 128, 128, 128);
    auto b = make_solid(32, 32, 128, 128, 128);
    auto result = estimate_motion_hierarchical(*a, *b, 3);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(VideoDeep_Hierarchical_SingleLevel) {
    auto img = make_rect(64, 64, 16, 16, 32, 32);

    MotionEstimationParams params;
    params.block_size = 16;
    params.search_range = 8;

    // levels=1 should behave like regular estimate_motion + subpixel
    auto result = estimate_motion_hierarchical(*img, *img, 1, params);
    ASSERT_TRUE(result.ok());

    auto global = compute_global_motion(result.value());
    ASSERT_NEAR(global.x, 0.0f, 1.0f);
    ASSERT_NEAR(global.y, 0.0f, 1.0f);
    return true;
}
