// tests/test_color_deep.cpp - Deep color science tests (convert, tonemap, grading)
#include "test_framework.h"
#include "hola/colorscience/convert.h"
#include "hola/colorscience/tonemap.h"
#include "hola/colorscience/grading.h"
#include "hola/core/types.h"

#include <cmath>

using namespace hola;
using namespace hola::color;

// ============================================================
// Convert tests
// ============================================================

TEST(color_deep_rgb_hsv_roundtrip) {
    f32 test_colors[][3] = {
        {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.3f, 0.6f, 0.9f},
        {0.8f, 0.2f, 0.5f},
    };
    for (auto& c : test_colors) {
        f32 h, s, v;
        rgb_to_hsv(c[0], c[1], c[2], h, s, v);
        f32 r2, g2, b2;
        hsv_to_rgb(h, s, v, r2, g2, b2);
        ASSERT_NEAR(r2, c[0], 1e-4f);
        ASSERT_NEAR(g2, c[1], 1e-4f);
        ASSERT_NEAR(b2, c[2], 1e-4f);
    }
    return true;
}

TEST(color_deep_rgb_hsl_roundtrip) {
    f32 test_colors[][3] = {
        {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.4f, 0.7f, 0.2f},
    };
    for (auto& c : test_colors) {
        f32 h, s, l;
        rgb_to_hsl(c[0], c[1], c[2], h, s, l);
        f32 r2, g2, b2;
        hsl_to_rgb(h, s, l, r2, g2, b2);
        ASSERT_NEAR(r2, c[0], 1e-4f);
        ASSERT_NEAR(g2, c[1], 1e-4f);
        ASSERT_NEAR(b2, c[2], 1e-4f);
    }
    return true;
}

TEST(color_deep_rgb_lab_roundtrip) {
    f32 test_colors[][3] = {
        {0.2f, 0.4f, 0.6f}, {0.8f, 0.1f, 0.3f}, {0.5f, 0.5f, 0.5f},
        {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f},
    };
    for (auto& c : test_colors) {
        f32 L, a, lab_b;
        rgb_to_lab(c[0], c[1], c[2], L, a, lab_b, ColorSpace::sRGB);
        f32 r2, g2, b2;
        lab_to_rgb(L, a, lab_b, r2, g2, b2, ColorSpace::sRGB);
        ASSERT_NEAR(r2, c[0], 1e-3f);
        ASSERT_NEAR(g2, c[1], 1e-3f);
        ASSERT_NEAR(b2, c[2], 1e-3f);
    }
    return true;
}

TEST(color_deep_rgb_xyz_roundtrip) {
    f32 test_colors[][3] = {
        {0.3f, 0.5f, 0.7f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f},
    };
    for (auto& c : test_colors) {
        f32 x, y, z;
        rgb_to_xyz(c[0], c[1], c[2], x, y, z, ColorSpace::sRGB);
        f32 r2, g2, b2;
        xyz_to_rgb(x, y, z, r2, g2, b2, ColorSpace::sRGB);
        ASSERT_NEAR(r2, c[0], 1e-3f);
        ASSERT_NEAR(g2, c[1], 1e-3f);
        ASSERT_NEAR(b2, c[2], 1e-3f);
    }
    return true;
}

TEST(color_deep_rgb_ycbcr_709_roundtrip) {
    f32 test_colors[][3] = {
        {0.2f, 0.5f, 0.8f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
    };
    for (auto& c : test_colors) {
        f32 y, cb, cr;
        rgb_to_ycbcr_709(c[0], c[1], c[2], y, cb, cr);
        f32 r2, g2, b2;
        ycbcr_709_to_rgb(y, cb, cr, r2, g2, b2);
        ASSERT_NEAR(r2, c[0], 1e-4f);
        ASSERT_NEAR(g2, c[1], 1e-4f);
        ASSERT_NEAR(b2, c[2], 1e-4f);
    }
    return true;
}

TEST(color_deep_rgb_ycbcr_601_roundtrip) {
    f32 test_colors[][3] = {
        {0.3f, 0.6f, 0.1f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f},
    };
    for (auto& c : test_colors) {
        f32 y, cb, cr;
        rgb_to_ycbcr_601(c[0], c[1], c[2], y, cb, cr);
        f32 r2, g2, b2;
        ycbcr_601_to_rgb(y, cb, cr, r2, g2, b2);
        ASSERT_NEAR(r2, c[0], 1e-4f);
        ASSERT_NEAR(g2, c[1], 1e-4f);
        ASSERT_NEAR(b2, c[2], 1e-4f);
    }
    return true;
}

TEST(color_deep_rgb_ycbcr_2020_roundtrip) {
    f32 test_colors[][3] = {
        {0.4f, 0.2f, 0.7f}, {0.9f, 0.9f, 0.9f},
    };
    for (auto& c : test_colors) {
        f32 y, cb, cr;
        rgb_to_ycbcr_2020(c[0], c[1], c[2], y, cb, cr);
        f32 r2, g2, b2;
        ycbcr_2020_to_rgb(y, cb, cr, r2, g2, b2);
        ASSERT_NEAR(r2, c[0], 1e-4f);
        ASSERT_NEAR(g2, c[1], 1e-4f);
        ASSERT_NEAR(b2, c[2], 1e-4f);
    }
    return true;
}

TEST(color_deep_luminance_white) {
    f32 lum = luminance_709(1.0f, 1.0f, 1.0f);
    ASSERT_NEAR(lum, 1.0f, 1e-4f);
    return true;
}

TEST(color_deep_luminance_black) {
    f32 lum = luminance_709(0.0f, 0.0f, 0.0f);
    ASSERT_NEAR(lum, 0.0f, 1e-6f);
    return true;
}

TEST(color_deep_delta_e_identical) {
    f32 de = delta_e_2000(50.0f, 20.0f, -10.0f, 50.0f, 20.0f, -10.0f);
    ASSERT_NEAR(de, 0.0f, 1e-4f);
    return true;
}

TEST(color_deep_delta_e_different) {
    // Two clearly different colors should have dE > 0
    f32 de = delta_e_2000(50.0f, 0.0f, 0.0f, 80.0f, 30.0f, -20.0f);
    ASSERT_TRUE(de > 1.0f);
    return true;
}

TEST(color_deep_batch_hsv_roundtrip) {
    f32 data[] = {0.3f, 0.6f, 0.9f, 0.8f, 0.2f, 0.5f};
    f32 orig[] = {0.3f, 0.6f, 0.9f, 0.8f, 0.2f, 0.5f};
    batch_rgb_to_hsv(data, 2);
    batch_hsv_to_rgb(data, 2);
    for (int i = 0; i < 6; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-4f);
    return true;
}

TEST(color_deep_batch_lab_roundtrip) {
    f32 data[] = {0.4f, 0.5f, 0.6f, 0.1f, 0.2f, 0.3f};
    f32 orig[] = {0.4f, 0.5f, 0.6f, 0.1f, 0.2f, 0.3f};
    batch_rgb_to_lab(data, 2, ColorSpace::sRGB);
    batch_lab_to_rgb(data, 2, ColorSpace::sRGB);
    for (int i = 0; i < 6; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-3f);
    return true;
}

// ============================================================
// Tonemap tests
// ============================================================

TEST(color_deep_tonemap_reinhard_zero) {
    f32 v = tonemap_reinhard(0.0f);
    ASSERT_NEAR(v, 0.0f, 1e-6f);
    return true;
}

TEST(color_deep_tonemap_reinhard_positive) {
    // Reinhard should map positive values to (0, 1)
    f32 v1 = tonemap_reinhard(1.0f);
    ASSERT_NEAR(v1, 0.5f, 1e-5f);
    f32 v2 = tonemap_reinhard(10.0f);
    ASSERT_TRUE(v2 > 0.0f && v2 < 1.0f);
    return true;
}

TEST(color_deep_tonemap_aces_near_black) {
    f32 r = 0.001f, g = 0.001f, b = 0.001f;
    tonemap_aces(r, g, b);
    // Near-black should stay near-black
    ASSERT_TRUE(r < 0.05f && r >= 0.0f);
    ASSERT_TRUE(g < 0.05f && g >= 0.0f);
    ASSERT_TRUE(b < 0.05f && b >= 0.0f);
    return true;
}

TEST(color_deep_tonemap_all_operators_range) {
    // All operators should produce values in [0,1] for positive input
    f32 test_vals[] = {0.0f, 0.1f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f};

    for (f32 v : test_vals) {
        // Reinhard
        f32 rv = tonemap_reinhard(v);
        ASSERT_TRUE(rv >= 0.0f && rv <= 1.0f);

        // Reinhard extended
        f32 re = tonemap_reinhard_extended(v, 4.0f);
        ASSERT_TRUE(re >= 0.0f && re <= 1.01f); // slight overshoot allowed

        // ACES
        f32 ar = v, ag = v, ab = v;
        tonemap_aces(ar, ag, ab);
        ASSERT_TRUE(ar >= 0.0f && ar <= 1.0f);
        ASSERT_TRUE(ag >= 0.0f && ag <= 1.0f);
        ASSERT_TRUE(ab >= 0.0f && ab <= 1.0f);

        // Filmic
        f32 fr = v, fg = v, fb = v;
        tonemap_filmic(fr, fg, fb);
        ASSERT_TRUE(fr >= 0.0f && fr <= 1.0f);
        ASSERT_TRUE(fg >= 0.0f && fg <= 1.0f);
        ASSERT_TRUE(fb >= 0.0f && fb <= 1.0f);

        // AgX
        f32 xr = v, xg = v, xb = v;
        tonemap_agx(xr, xg, xb);
        ASSERT_TRUE(xr >= 0.0f && xr <= 1.0f);
        ASSERT_TRUE(xg >= 0.0f && xg <= 1.0f);
        ASSERT_TRUE(xb >= 0.0f && xb <= 1.0f);
    }
    return true;
}

TEST(color_deep_tonemap_exposure) {
    // +1 EV should double the light before tone mapping
    f32 r1 = 0.5f, g1 = 0.5f, b1 = 0.5f;
    ToneMapParams p1;
    p1.op = ToneMapOperator::Linear;
    p1.exposure = 0.0f;
    tonemap_rgb(r1, g1, b1, p1);

    f32 r2 = 0.25f, g2 = 0.25f, b2 = 0.25f;
    ToneMapParams p2;
    p2.op = ToneMapOperator::Linear;
    p2.exposure = 1.0f; // +1 EV doubles 0.25 -> 0.5
    tonemap_rgb(r2, g2, b2, p2);

    ASSERT_NEAR(r1, r2, 1e-5f);
    ASSERT_NEAR(g1, g2, 1e-5f);
    ASSERT_NEAR(b1, b2, 1e-5f);
    return true;
}

TEST(color_deep_tonemap_buffer) {
    f32 data[] = {0.5f, 0.5f, 0.5f, 1.0f, 2.0f, 1.0f, 1.0f, 1.0f};
    ToneMapParams params;
    params.op = ToneMapOperator::Reinhard;
    tonemap_buffer(data, 2, 4, params);
    // All RGB values should be in [0,1]
    ASSERT_TRUE(data[0] >= 0.0f && data[0] <= 1.0f);
    ASSERT_TRUE(data[4] >= 0.0f && data[4] <= 1.0f);
    return true;
}

TEST(color_deep_inverse_reinhard) {
    f32 r = 0.3f, g = 0.5f, b = 0.7f;
    // Apply Reinhard then inverse
    f32 tr = tonemap_reinhard(r);
    f32 tg = tonemap_reinhard(g);
    f32 tb = tonemap_reinhard(b);
    inverse_tonemap_reinhard(tr, tg, tb);
    ASSERT_NEAR(tr, r, 1e-3f);
    ASSERT_NEAR(tg, g, 1e-3f);
    ASSERT_NEAR(tb, b, 1e-3f);
    return true;
}

// ============================================================
// Grading tests
// ============================================================

TEST(color_deep_cdl_identity) {
    CDL cdl; // default: slope=1, offset=0, power=1, sat=1
    f32 r = 0.4f, g = 0.6f, b = 0.8f;
    apply_cdl(r, g, b, cdl);
    ASSERT_NEAR(r, 0.4f, 1e-5f);
    ASSERT_NEAR(g, 0.6f, 1e-5f);
    ASSERT_NEAR(b, 0.8f, 1e-5f);
    return true;
}

TEST(color_deep_cdl_slope) {
    CDL cdl;
    cdl.slope[0] = 2.0f; cdl.slope[1] = 0.5f; cdl.slope[2] = 1.0f;
    f32 r = 0.3f, g = 0.6f, b = 0.5f;
    apply_cdl(r, g, b, cdl);
    ASSERT_NEAR(r, 0.6f, 1e-4f);
    ASSERT_NEAR(g, 0.3f, 1e-4f);
    ASSERT_NEAR(b, 0.5f, 1e-4f);
    return true;
}

TEST(color_deep_cdl_buffer) {
    CDL cdl; // identity
    f32 data[] = {0.2f, 0.4f, 0.6f, 1.0f, 0.8f, 0.1f, 0.3f, 1.0f};
    f32 orig[] = {0.2f, 0.4f, 0.6f, 1.0f, 0.8f, 0.1f, 0.3f, 1.0f};
    apply_cdl_buffer(data, 2, 4, cdl);
    for (int i = 0; i < 8; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-5f);
    return true;
}

TEST(color_deep_lgg_identity) {
    LiftGammaGain lgg; // default: lift=0, gamma=1, gain=1
    f32 r = 0.3f, g = 0.5f, b = 0.7f;
    apply_lift_gamma_gain(r, g, b, lgg);
    ASSERT_NEAR(r, 0.3f, 1e-4f);
    ASSERT_NEAR(g, 0.5f, 1e-4f);
    ASSERT_NEAR(b, 0.7f, 1e-4f);
    return true;
}

TEST(color_deep_lgg_gain) {
    LiftGammaGain lgg;
    lgg.gain[0] = 0.5f; lgg.gain[1] = 0.5f; lgg.gain[2] = 0.5f;
    f32 r = 0.6f, g = 0.8f, b = 1.0f;
    apply_lift_gamma_gain(r, g, b, lgg);
    ASSERT_NEAR(r, 0.3f, 1e-3f);
    ASSERT_NEAR(g, 0.4f, 1e-3f);
    ASSERT_NEAR(b, 0.5f, 1e-3f);
    return true;
}

TEST(color_deep_lgg_buffer_identity) {
    LiftGammaGain lgg;
    f32 data[] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
    f32 orig[] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
    apply_lift_gamma_gain_buffer(data, 2, 3, lgg);
    for (int i = 0; i < 6; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-4f);
    return true;
}

TEST(color_deep_white_balance_6500k_neutral) {
    // At 6500K with tint=0, white balance should be near-neutral
    f32 r = 0.5f, g = 0.5f, b = 0.5f;
    apply_white_balance(r, g, b, 6500.0f, 0.0f);
    ASSERT_NEAR(r, 0.5f, 0.02f);
    ASSERT_NEAR(g, 0.5f, 0.02f);
    ASSERT_NEAR(b, 0.5f, 0.02f);
    return true;
}

TEST(color_deep_temperature_to_rgb_6500k) {
    f32 r, g, b;
    temperature_to_rgb(6500.0f, r, g, b);
    // At D65 (6500K), should be approximately (1, 1, 1)
    ASSERT_NEAR(r, 1.0f, 0.05f);
    ASSERT_NEAR(g, 1.0f, 0.05f);
    ASSERT_NEAR(b, 1.0f, 0.05f);
    return true;
}

TEST(color_deep_temperature_warm_cool) {
    f32 wr, wg, wb;
    temperature_to_rgb(3000.0f, wr, wg, wb);
    // Warm (low K) should be reddish: r > b
    ASSERT_TRUE(wr > wb);

    f32 cr, cg, cb;
    temperature_to_rgb(10000.0f, cr, cg, cb);
    // Cool (high K) should be bluish: b > r
    ASSERT_TRUE(cb > cr);
    return true;
}

TEST(color_deep_color_balance_identity) {
    ColorBalance cb; // all zeros
    f32 r = 0.5f, g = 0.5f, b = 0.5f;
    apply_color_balance(r, g, b, cb);
    ASSERT_NEAR(r, 0.5f, 1e-4f);
    ASSERT_NEAR(g, 0.5f, 1e-4f);
    ASSERT_NEAR(b, 0.5f, 1e-4f);
    return true;
}

TEST(color_deep_color_balance_buffer) {
    ColorBalance cb; // identity
    f32 data[] = {0.3f, 0.5f, 0.7f, 0.2f, 0.4f, 0.6f};
    f32 orig[] = {0.3f, 0.5f, 0.7f, 0.2f, 0.4f, 0.6f};
    apply_color_balance_buffer(data, 2, 3, cb);
    for (int i = 0; i < 6; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-4f);
    return true;
}

// ============================================================
// GradingStack tests (grading_engine)
// ============================================================

#include "hola/color/grading_engine.h"

TEST(color_deep_grading_stack_empty_passthrough) {
    // An empty grading stack should not modify the buffer
    GradingStack stack;
    f32 data[] = {0.3f, 0.5f, 0.7f, 1.0f, 0.8f, 0.2f, 0.4f, 1.0f};
    f32 orig[] = {0.3f, 0.5f, 0.7f, 1.0f, 0.8f, 0.2f, 0.4f, 1.0f};
    auto result = stack.apply_buffer(data, 2);
    ASSERT_TRUE(result.ok());
    for (int i = 0; i < 8; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-6f);
    return true;
}

TEST(color_deep_grading_stack_cdl_identity) {
    GradingStack stack;
    GradeOp op;
    op.type = GradeOp::Type::CDL;
    // Default CDL is identity: slope=1, offset=0, power=1, sat=1
    stack.add_op(op);
    f32 data[] = {0.4f, 0.6f, 0.8f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(data[0], 0.4f, 1e-4f);
    ASSERT_NEAR(data[1], 0.6f, 1e-4f);
    ASSERT_NEAR(data[2], 0.8f, 1e-4f);
    return true;
}

TEST(color_deep_grading_stack_exposure_plus1ev) {
    // +1 EV should double brightness
    GradingStack stack;
    GradeOp op;
    op.type = GradeOp::Type::Exposure;
    op.exposure_ev = 1.0f;
    stack.add_op(op);
    f32 data[] = {0.25f, 0.125f, 0.0625f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(data[0], 0.5f, 1e-5f);
    ASSERT_NEAR(data[1], 0.25f, 1e-5f);
    ASSERT_NEAR(data[2], 0.125f, 1e-5f);
    ASSERT_NEAR(data[3], 1.0f, 1e-6f); // alpha untouched
    return true;
}

TEST(color_deep_grading_stack_lgg_identity) {
    GradingStack stack;
    GradeOp op;
    op.type = GradeOp::Type::LiftGammaGain;
    // Default LGG is identity
    stack.add_op(op);
    f32 data[] = {0.3f, 0.5f, 0.7f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(data[0], 0.3f, 1e-4f);
    ASSERT_NEAR(data[1], 0.5f, 1e-4f);
    ASSERT_NEAR(data[2], 0.7f, 1e-4f);
    return true;
}

TEST(color_deep_grading_stack_tonemap_aces) {
    GradingStack stack;
    GradeOp op;
    op.type = GradeOp::Type::ToneMap;
    op.tonemap_params.op = color::ToneMapOperator::ACES;
    op.tonemap_params.exposure = 0.0f;
    stack.add_op(op);
    f32 data[] = {2.0f, 1.0f, 0.5f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    // ACES should compress HDR values into [0,1]
    ASSERT_TRUE(data[0] >= 0.0f && data[0] <= 1.0f);
    ASSERT_TRUE(data[1] >= 0.0f && data[1] <= 1.0f);
    ASSERT_TRUE(data[2] >= 0.0f && data[2] <= 1.0f);
    return true;
}

TEST(color_deep_grading_stack_chain_multiple_ops) {
    // Chain: exposure +1EV then saturation 0 (desaturate)
    GradingStack stack;

    GradeOp exp_op;
    exp_op.type = GradeOp::Type::Exposure;
    exp_op.exposure_ev = 1.0f;
    stack.add_op(exp_op);

    GradeOp sat_op;
    sat_op.type = GradeOp::Type::Saturation;
    sat_op.saturation = 0.0f;
    stack.add_op(sat_op);

    f32 data[] = {0.25f, 0.125f, 0.0625f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    // After +1EV: 0.5, 0.25, 0.125
    // After sat=0: all channels should equal luminance
    ASSERT_NEAR(data[0], data[1], 1e-5f);
    ASSERT_NEAR(data[1], data[2], 1e-5f);
    return true;
}

TEST(color_deep_grading_stack_disabled_op_skipped) {
    GradingStack stack;
    GradeOp op;
    op.type = GradeOp::Type::Exposure;
    op.exposure_ev = 4.0f; // huge exposure
    op.enabled = false;
    stack.add_op(op);
    f32 data[] = {0.5f, 0.5f, 0.5f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(data[0], 0.5f, 1e-6f);
    ASSERT_NEAR(data[1], 0.5f, 1e-6f);
    ASSERT_NEAR(data[2], 0.5f, 1e-6f);
    return true;
}

TEST(color_deep_grading_stack_remove_op) {
    GradingStack stack;
    GradeOp op1; op1.type = GradeOp::Type::Exposure; op1.exposure_ev = 1.0f;
    GradeOp op2; op2.type = GradeOp::Type::Contrast; op2.contrast = 2.0f;
    stack.add_op(op1);
    stack.add_op(op2);
    ASSERT_EQ(stack.op_count(), 2);
    stack.remove_op(0);
    ASSERT_EQ(stack.op_count(), 1);
    // Remaining op should be contrast
    ASSERT_TRUE(stack.ops()[0].type == GradeOp::Type::Contrast);
    return true;
}

TEST(color_deep_grading_stack_move_op) {
    GradingStack stack;
    GradeOp op1; op1.type = GradeOp::Type::Exposure;
    GradeOp op2; op2.type = GradeOp::Type::Contrast;
    GradeOp op3; op3.type = GradeOp::Type::Saturation;
    stack.add_op(op1);
    stack.add_op(op2);
    stack.add_op(op3);
    stack.move_op(2, 0);
    ASSERT_TRUE(stack.ops()[0].type == GradeOp::Type::Saturation);
    ASSERT_TRUE(stack.ops()[1].type == GradeOp::Type::Exposure);
    ASSERT_TRUE(stack.ops()[2].type == GradeOp::Type::Contrast);
    return true;
}

TEST(color_deep_grading_stack_huesat) {
    GradingStack stack;
    GradeOp op;
    op.type = GradeOp::Type::HueSat;
    op.hue_shift = 0.0f; // no shift should be passthrough
    stack.add_op(op);
    f32 data[] = {0.8f, 0.2f, 0.4f, 1.0f};
    f32 orig[] = {0.8f, 0.2f, 0.4f, 1.0f};
    auto result = stack.apply_buffer(data, 1);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(data[0], orig[0], 1e-3f);
    ASSERT_NEAR(data[1], orig[1], 1e-3f);
    ASSERT_NEAR(data[2], orig[2], 1e-3f);
    return true;
}

// ============================================================
// ScopeRenderer tests
// ============================================================

#include "hola/color/scope_renderer.h"
#include "hola/img/image.h"

TEST(color_deep_scope_waveform_correct_size) {
    // Create a small test image
    auto img_r = img::Image::create(16, 16, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(0.5f, 0.5f, 0.5f, 1.0f);

    ScopeSettings settings;
    settings.width = 64;
    settings.height = 64;

    auto result = render_waveform(*image, settings);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    ASSERT_EQ(scope->width(), 64);
    ASSERT_EQ(scope->height(), 64);
    ASSERT_TRUE(scope->data() != nullptr);
    return true;
}

TEST(color_deep_scope_waveform_nonempty) {
    auto img_r = img::Image::create(8, 8, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(0.8f, 0.3f, 0.1f, 1.0f);

    auto result = render_waveform(*image);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    // Check that at least some pixels differ from background
    const u8* px = scope->data();
    bool has_nonbg = false;
    i32 total = scope->width() * scope->height();
    for (i32 i = 0; i < total; ++i) {
        if (px[i * 4 + 0] != 0x1A || px[i * 4 + 1] != 0x1A || px[i * 4 + 2] != 0x1A) {
            has_nonbg = true;
            break;
        }
    }
    ASSERT_TRUE(has_nonbg);
    return true;
}

TEST(color_deep_scope_vectorscope_correct_size) {
    auto img_r = img::Image::create(16, 16, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(1.0f, 0.0f, 0.0f, 1.0f); // pure red

    ScopeSettings settings;
    settings.width = 128;
    settings.height = 128;

    auto result = render_vectorscope(*image, settings);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    ASSERT_EQ(scope->width(), 128);
    ASSERT_EQ(scope->height(), 128);
    return true;
}

TEST(color_deep_scope_histogram_correct_size) {
    auto img_r = img::Image::create(8, 8, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(0.5f, 0.5f, 0.5f, 1.0f);

    ScopeSettings settings;
    settings.width = 256;
    settings.height = 200;

    auto result = render_histogram(*image, settings);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    ASSERT_EQ(scope->width(), 256);
    ASSERT_EQ(scope->height(), 200);
    return true;
}

TEST(color_deep_scope_histogram_nonempty) {
    auto img_r = img::Image::create(8, 8, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(0.2f, 0.7f, 0.9f, 1.0f);

    auto result = render_histogram(*image);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    const u8* px = scope->data();
    bool has_nonbg = false;
    i32 total = scope->width() * scope->height();
    for (i32 i = 0; i < total; ++i) {
        if (px[i * 4 + 0] != 0x1A || px[i * 4 + 1] != 0x1A || px[i * 4 + 2] != 0x1A) {
            has_nonbg = true;
            break;
        }
    }
    ASSERT_TRUE(has_nonbg);
    return true;
}

TEST(color_deep_scope_parade_correct_size) {
    auto img_r = img::Image::create(16, 16, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(0.3f, 0.6f, 0.9f, 1.0f);

    ScopeSettings settings;
    settings.width = 384;
    settings.height = 256;

    auto result = render_parade(*image, settings);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    ASSERT_EQ(scope->width(), 384);
    ASSERT_EQ(scope->height(), 256);
    return true;
}

TEST(color_deep_scope_parade_nonempty) {
    auto img_r = img::Image::create(8, 8, PixelFormat::RGBAF32);
    ASSERT_TRUE(img_r.ok());
    auto& image = img_r.value();
    image->fill(0.5f, 0.5f, 0.5f, 1.0f);

    auto result = render_parade(*image);
    ASSERT_TRUE(result.ok());
    auto& scope = result.value();
    const u8* px = scope->data();
    bool has_nonbg = false;
    i32 total = scope->width() * scope->height();
    for (i32 i = 0; i < total; ++i) {
        if (px[i * 4 + 0] != 0x1A || px[i * 4 + 1] != 0x1A || px[i * 4 + 2] != 0x1A) {
            has_nonbg = true;
            break;
        }
    }
    ASSERT_TRUE(has_nonbg);
    return true;
}
