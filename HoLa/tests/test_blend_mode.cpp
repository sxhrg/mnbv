// tests/test_blend_mode.cpp - 图层混合与通道合成测试
#include "test_framework.h"
#include "hola/img/blend_mode.h"

using namespace hola;
using namespace hola::img;

// ---- blend_pixel 已知值验证 ----

TEST(bm_normal) {
    ASSERT_NEAR(blend_pixel(0.3f, 0.7f, BlendModeEx::Normal), 0.7f, 1e-5f);
    return true;
}

TEST(bm_multiply) {
    ASSERT_NEAR(blend_pixel(0.5f, 0.4f, BlendModeEx::Multiply), 0.2f, 1e-5f);
    ASSERT_NEAR(blend_pixel(1.0f, 0.6f, BlendModeEx::Multiply), 0.6f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.0f, 0.8f, BlendModeEx::Multiply), 0.0f, 1e-5f);
    return true;
}

TEST(bm_screen) {
    // screen(a,b) = 1 - (1-a)(1-b)
    ASSERT_NEAR(blend_pixel(0.5f, 0.5f, BlendModeEx::Screen), 0.75f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.0f, 0.5f, BlendModeEx::Screen), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(1.0f, 0.5f, BlendModeEx::Screen), 1.0f, 1e-5f);
    return true;
}

TEST(bm_overlay) {
    // base < 0.5: 2*a*b, base >= 0.5: 1 - 2*(1-a)*(1-b)
    ASSERT_NEAR(blend_pixel(0.25f, 0.5f, BlendModeEx::Overlay), 0.25f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.75f, 0.5f, BlendModeEx::Overlay), 0.75f, 1e-5f);
    return true;
}

TEST(bm_softlight) {
    // Pegtop: (1-2b)*a^2 + 2b*a
    f32 a = 0.4f, b = 0.6f;
    f32 expected = (1.0f - 2.0f * b) * a * a + 2.0f * b * a;
    ASSERT_NEAR(blend_pixel(a, b, BlendModeEx::SoftLight), expected, 1e-5f);
    return true;
}

TEST(bm_hardlight) {
    // blend < 0.5: 2*a*b, blend >= 0.5: 1 - 2*(1-a)*(1-b)
    ASSERT_NEAR(blend_pixel(0.5f, 0.25f, BlendModeEx::HardLight), 0.25f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.5f, 0.75f, BlendModeEx::HardLight), 0.75f, 1e-5f);
    return true;
}

TEST(bm_darken_lighten) {
    ASSERT_NEAR(blend_pixel(0.3f, 0.7f, BlendModeEx::Darken), 0.3f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.3f, 0.7f, BlendModeEx::Lighten), 0.7f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.9f, 0.1f, BlendModeEx::Darken), 0.1f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.9f, 0.1f, BlendModeEx::Lighten), 0.9f, 1e-5f);
    return true;
}

TEST(bm_color_dodge) {
    // base / (1 - blend), clamped
    ASSERT_NEAR(blend_pixel(0.5f, 0.0f, BlendModeEx::ColorDodge), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.5f, 1.0f, BlendModeEx::ColorDodge), 1.0f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.25f, 0.5f, BlendModeEx::ColorDodge), 0.5f, 1e-5f);
    return true;
}

TEST(bm_color_burn) {
    // 1 - (1-base)/blend, clamped
    ASSERT_NEAR(blend_pixel(0.5f, 1.0f, BlendModeEx::ColorBurn), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.5f, 0.0f, BlendModeEx::ColorBurn), 0.0f, 1e-5f);
    // (1-0.5)/0.5 = 1.0, 1-1=0
    ASSERT_NEAR(blend_pixel(0.5f, 0.5f, BlendModeEx::ColorBurn), 0.0f, 1e-5f);
    return true;
}

TEST(bm_difference) {
    ASSERT_NEAR(blend_pixel(0.8f, 0.3f, BlendModeEx::Difference), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.3f, 0.8f, BlendModeEx::Difference), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.5f, 0.5f, BlendModeEx::Difference), 0.0f, 1e-5f);
    return true;
}

TEST(bm_exclusion) {
    // a + b - 2ab
    ASSERT_NEAR(blend_pixel(0.5f, 0.5f, BlendModeEx::Exclusion), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.0f, 1.0f, BlendModeEx::Exclusion), 1.0f, 1e-5f);
    ASSERT_NEAR(blend_pixel(1.0f, 1.0f, BlendModeEx::Exclusion), 0.0f, 1e-5f);
    return true;
}

TEST(bm_add_subtract) {
    ASSERT_NEAR(blend_pixel(0.6f, 0.3f, BlendModeEx::Add), 0.9f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.8f, 0.5f, BlendModeEx::Add), 1.0f, 1e-5f); // clamped
    ASSERT_NEAR(blend_pixel(0.8f, 0.3f, BlendModeEx::Subtract), 0.5f, 1e-5f);
    ASSERT_NEAR(blend_pixel(0.2f, 0.5f, BlendModeEx::Subtract), 0.0f, 1e-5f); // clamped
    return true;
}

// ---- blend_rgba with opacity ----

TEST(bm_rgba_normal_full_opacity) {
    f32 base[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    f32 over[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    f32 out[4];
    blend_rgba(base, over, out, BlendModeEx::Normal, 1.0f);
    ASSERT_NEAR(out[0], 0.0f, 1e-5f);
    ASSERT_NEAR(out[1], 0.0f, 1e-5f);
    ASSERT_NEAR(out[2], 1.0f, 1e-5f);
    ASSERT_NEAR(out[3], 1.0f, 1e-5f);
    return true;
}

TEST(bm_rgba_normal_half_opacity) {
    f32 base[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    f32 over[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    f32 out[4];
    blend_rgba(base, over, out, BlendModeEx::Normal, 0.5f);
    ASSERT_NEAR(out[0], 0.5f, 1e-3f);
    ASSERT_NEAR(out[2], 0.5f, 1e-3f);
    return true;
}

TEST(bm_rgba_multiply_opacity) {
    f32 base[4] = {0.8f, 0.6f, 0.4f, 1.0f};
    f32 over[4] = {0.5f, 0.5f, 0.5f, 1.0f};
    f32 out[4];
    blend_rgba(base, over, out, BlendModeEx::Multiply, 1.0f);
    ASSERT_NEAR(out[0], 0.4f, 1e-3f);
    ASSERT_NEAR(out[1], 0.3f, 1e-3f);
    ASSERT_NEAR(out[2], 0.2f, 1e-3f);
    return true;
}

TEST(bm_rgba_zero_alpha) {
    f32 base[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    f32 over[4] = {0.0f, 1.0f, 0.0f, 0.0f}; // 完全透明
    f32 out[4];
    blend_rgba(base, over, out, BlendModeEx::Normal, 1.0f);
    // 源alpha=0，结果应保持base
    ASSERT_NEAR(out[0], 1.0f, 1e-3f);
    ASSERT_NEAR(out[1], 0.0f, 1e-3f);
    ASSERT_NEAR(out[2], 0.0f, 1e-3f);
    return true;
}

// ---- scanline 批量 ----

TEST(bm_scanline_4ch) {
    f32 base[8] = {0.5f, 0.5f, 0.5f, 1.0f,  0.2f, 0.3f, 0.4f, 1.0f};
    f32 over[8] = {1.0f, 0.0f, 0.0f, 1.0f,  0.0f, 1.0f, 0.0f, 1.0f};
    f32 out[8];
    blend_scanline(base, over, out, 2, 4, BlendModeEx::Normal, 1.0f);
    // pixel 0: normal over -> over color
    ASSERT_NEAR(out[0], 1.0f, 1e-3f);
    ASSERT_NEAR(out[1], 0.0f, 1e-3f);
    ASSERT_NEAR(out[2], 0.0f, 1e-3f);
    // pixel 1
    ASSERT_NEAR(out[4], 0.0f, 1e-3f);
    ASSERT_NEAR(out[5], 1.0f, 1e-3f);
    ASSERT_NEAR(out[6], 0.0f, 1e-3f);
    return true;
}

TEST(bm_scanline_3ch) {
    f32 base[6] = {0.5f, 0.5f, 0.5f,  0.2f, 0.3f, 0.4f};
    f32 over[6] = {1.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f};
    f32 out[6];
    blend_scanline(base, over, out, 2, 3, BlendModeEx::Normal, 1.0f);
    ASSERT_NEAR(out[0], 1.0f, 1e-3f);
    ASSERT_NEAR(out[1], 0.0f, 1e-3f);
    ASSERT_NEAR(out[3], 0.0f, 1e-3f);
    ASSERT_NEAR(out[4], 1.0f, 1e-3f);
    return true;
}

TEST(bm_scanline_half_opacity) {
    f32 base[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    f32 over[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 out[4];
    blend_scanline(base, over, out, 1, 4, BlendModeEx::Normal, 0.5f);
    ASSERT_NEAR(out[0], 0.5f, 1e-3f);
    ASSERT_NEAR(out[1], 0.5f, 1e-3f);
    ASSERT_NEAR(out[2], 0.5f, 1e-3f);
    return true;
}

// ---- 通道操作 ----

TEST(bm_channel_op_invert) {
    f32 data[4] = {0.0f, 0.25f, 0.5f, 1.0f};
    channel_op_scanline(data, 4, ChannelOp::Invert);
    ASSERT_NEAR(data[0], 1.0f, 1e-5f);
    ASSERT_NEAR(data[1], 0.75f, 1e-5f);
    ASSERT_NEAR(data[2], 0.5f, 1e-5f);
    ASSERT_NEAR(data[3], 0.0f, 1e-5f);
    return true;
}

TEST(bm_channel_op_fill) {
    f32 data[4] = {0.1f, 0.2f, 0.3f, 0.4f};
    channel_op_scanline(data, 4, ChannelOp::Fill, 0.77f);
    ASSERT_NEAR(data[0], 0.77f, 1e-5f);
    ASSERT_NEAR(data[1], 0.77f, 1e-5f);
    ASSERT_NEAR(data[2], 0.77f, 1e-5f);
    ASSERT_NEAR(data[3], 0.77f, 1e-5f);
    return true;
}

TEST(bm_channel_op_swap) {
    f32 data[4] = {0.1f, 0.9f, 0.3f, 0.7f};
    channel_op_scanline(data, 4, ChannelOp::Swap);
    ASSERT_NEAR(data[0], 0.9f, 1e-5f);
    ASSERT_NEAR(data[1], 0.1f, 1e-5f);
    ASSERT_NEAR(data[2], 0.7f, 1e-5f);
    ASSERT_NEAR(data[3], 0.3f, 1e-5f);
    return true;
}

TEST(bm_channel_op_copy) {
    f32 data[3] = {0.1f, 0.2f, 0.3f};
    channel_op_scanline(data, 3, ChannelOp::Copy);
    ASSERT_NEAR(data[0], 0.1f, 1e-5f);
    ASSERT_NEAR(data[1], 0.2f, 1e-5f);
    ASSERT_NEAR(data[2], 0.3f, 1e-5f);
    return true;
}
