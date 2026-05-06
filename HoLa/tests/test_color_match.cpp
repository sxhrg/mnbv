// tests/test_color_match.cpp - 颜色匹配与镜头平衡测试
#include "test_framework.h"
#include "hola/color/color_match.h"

#include <cmath>

using namespace hola;
using namespace hola::color;

// ============================================================================
// 色温转换往返
// ============================================================================

TEST(cmatch_temp_to_xy_d65) {
    // D65 ≈ 6504K
    auto [x, y] = temperature_to_xy(6504.0);
    ASSERT_NEAR(x, 0.3127, 0.005);
    ASSERT_NEAR(y, 0.3290, 0.005);
    return true;
}

TEST(cmatch_temp_to_xy_tungsten) {
    // 钨丝灯 ≈ 3200K
    auto [x, y] = temperature_to_xy(3200.0);
    // 暖色温，x应较大
    ASSERT_TRUE(x > 0.4);
    ASSERT_TRUE(y > 0.35);
    return true;
}

TEST(cmatch_temp_roundtrip_6500) {
    f64 T_in = 6500.0;
    auto [x, y] = temperature_to_xy(T_in);
    f64 T_out = xy_to_temperature(x, y);
    ASSERT_NEAR(T_out, T_in, 50.0);  // 近似公式，允许50K误差
    return true;
}

TEST(cmatch_temp_roundtrip_3200) {
    f64 T_in = 3200.0;
    auto [x, y] = temperature_to_xy(T_in);
    f64 T_out = xy_to_temperature(x, y);
    ASSERT_NEAR(T_out, T_in, 80.0);
    return true;
}

TEST(cmatch_temp_roundtrip_5000) {
    f64 T_in = 5000.0;
    auto [x, y] = temperature_to_xy(T_in);
    f64 T_out = xy_to_temperature(x, y);
    ASSERT_NEAR(T_out, T_in, 50.0);
    return true;
}

TEST(cmatch_temp_roundtrip_10000) {
    f64 T_in = 10000.0;
    auto [x, y] = temperature_to_xy(T_in);
    f64 T_out = xy_to_temperature(x, y);
    ASSERT_NEAR(T_out, T_in, 100.0);
    return true;
}

// ============================================================================
// 白平衡
// ============================================================================

TEST(cmatch_wb_neutral) {
    // D65色温 + 0 tint 应基本不改变颜色
    f64 r = 0.5, g = 0.5, b = 0.5;
    WhiteBalance wb{6504.0, 0.0};
    apply_white_balance(r, g, b, wb);
    // 应接近原值（D65是参考白点）
    ASSERT_NEAR(r, 0.5, 0.05);
    ASSERT_NEAR(g, 0.5, 0.05);
    ASSERT_NEAR(b, 0.5, 0.05);
    return true;
}

TEST(cmatch_wb_warm) {
    // 暖色温应增加R，减少B
    f64 r = 0.5, g = 0.5, b = 0.5;
    WhiteBalance wb{3200.0, 0.0};
    apply_white_balance(r, g, b, wb);
    ASSERT_TRUE(r > b);  // 暖色温: R > B
    return true;
}

TEST(cmatch_wb_cool) {
    // 冷色温应增加B，减少R
    f64 r = 0.5, g = 0.5, b = 0.5;
    WhiteBalance wb{10000.0, 0.0};
    apply_white_balance(r, g, b, wb);
    ASSERT_TRUE(b > r);  // 冷色温: B > R
    return true;
}

TEST(cmatch_wb_tint) {
    // tint应影响G通道
    f64 r1 = 0.5, g1 = 0.5, b1 = 0.5;
    WhiteBalance wb1{6504.0, 5.0};
    apply_white_balance(r1, g1, b1, wb1);

    f64 r2 = 0.5, g2 = 0.5, b2 = 0.5;
    WhiteBalance wb2{6504.0, -5.0};
    apply_white_balance(r2, g2, b2, wb2);

    // 正负tint应产生不同的G值
    ASSERT_TRUE(std::abs(g1 - g2) > 0.01);
    return true;
}

// ============================================================================
// CIE76色差
// ============================================================================

TEST(cmatch_cie76_same_color) {
    f64 d = color_distance_cie76(50.0, 20.0, -10.0, 50.0, 20.0, -10.0);
    ASSERT_NEAR(d, 0.0, 1e-15);
    return true;
}

TEST(cmatch_cie76_known_distance) {
    // dL=3, da=4, db=0 => distance = 5
    f64 d = color_distance_cie76(50.0, 20.0, 10.0, 53.0, 24.0, 10.0);
    ASSERT_NEAR(d, 5.0, 1e-10);
    return true;
}

TEST(cmatch_cie76_symmetry) {
    f64 d1 = color_distance_cie76(50.0, 20.0, 10.0, 60.0, 30.0, 20.0);
    f64 d2 = color_distance_cie76(60.0, 30.0, 20.0, 50.0, 20.0, 10.0);
    ASSERT_NEAR(d1, d2, 1e-15);
    return true;
}

TEST(cmatch_cie76_triangle_inequality) {
    f64 d_ab = color_distance_cie76(50.0, 0.0, 0.0, 60.0, 10.0, 5.0);
    f64 d_bc = color_distance_cie76(60.0, 10.0, 5.0, 70.0, 5.0, 10.0);
    f64 d_ac = color_distance_cie76(50.0, 0.0, 0.0, 70.0, 5.0, 10.0);
    ASSERT_TRUE(d_ac <= d_ab + d_bc + 1e-10);
    return true;
}

// ============================================================================
// RGB <-> LAB 往返
// ============================================================================

TEST(cmatch_rgb_lab_roundtrip_gray) {
    f64 L, a, lab_b;
    rgb_to_lab(0.5, 0.5, 0.5, L, a, lab_b);

    // 灰色: a和b应接近0
    ASSERT_NEAR(a, 0.0, 0.5);
    ASSERT_NEAR(lab_b, 0.0, 0.5);
    ASSERT_TRUE(L > 0.0 && L < 100.0);

    f64 r, g, b;
    lab_to_rgb(L, a, lab_b, r, g, b);
    ASSERT_NEAR(r, 0.5, 1e-4);
    ASSERT_NEAR(g, 0.5, 1e-4);
    ASSERT_NEAR(b, 0.5, 1e-4);
    return true;
}

TEST(cmatch_rgb_lab_roundtrip_red) {
    f64 L, a, lab_b;
    rgb_to_lab(0.8, 0.2, 0.1, L, a, lab_b);

    // 红色: a应为正（红-绿轴偏红）
    ASSERT_TRUE(a > 0.0);

    f64 r, g, b;
    lab_to_rgb(L, a, lab_b, r, g, b);
    ASSERT_NEAR(r, 0.8, 1e-4);
    ASSERT_NEAR(g, 0.2, 1e-4);
    ASSERT_NEAR(b, 0.1, 1e-4);
    return true;
}

TEST(cmatch_rgb_lab_roundtrip_green) {
    f64 L, a, lab_b;
    rgb_to_lab(0.1, 0.7, 0.2, L, a, lab_b);

    // 绿色: a应为负
    ASSERT_TRUE(a < 0.0);

    f64 r, g, b;
    lab_to_rgb(L, a, lab_b, r, g, b);
    ASSERT_NEAR(r, 0.1, 1e-4);
    ASSERT_NEAR(g, 0.7, 1e-4);
    ASSERT_NEAR(b, 0.2, 1e-4);
    return true;
}

TEST(cmatch_rgb_lab_roundtrip_blue) {
    f64 L, a, lab_b;
    rgb_to_lab(0.1, 0.2, 0.9, L, a, lab_b);

    // 蓝色: b应为负（黄-蓝轴偏蓝）
    ASSERT_TRUE(lab_b < 0.0);

    f64 r, g, b;
    lab_to_rgb(L, a, lab_b, r, g, b);
    ASSERT_NEAR(r, 0.1, 1e-4);
    ASSERT_NEAR(g, 0.2, 1e-4);
    ASSERT_NEAR(b, 0.9, 1e-4);
    return true;
}

TEST(cmatch_rgb_lab_white) {
    f64 L, a, lab_b;
    rgb_to_lab(1.0, 1.0, 1.0, L, a, lab_b);

    // 白色: L=100, a≈0, b≈0
    ASSERT_NEAR(L, 100.0, 0.1);
    ASSERT_NEAR(a, 0.0, 0.5);
    ASSERT_NEAR(lab_b, 0.0, 0.5);
    return true;
}

TEST(cmatch_rgb_lab_black) {
    f64 L, a, lab_b;
    rgb_to_lab(0.0, 0.0, 0.0, L, a, lab_b);

    // 黑色: L=0
    ASSERT_NEAR(L, 0.0, 0.1);
    return true;
}

TEST(cmatch_rgb_lab_roundtrip_sweep) {
    // 扫描多个颜色值
    f64 vals[] = {0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0};
    for (f64 rv : vals) {
        for (f64 gv : vals) {
            for (f64 bv : vals) {
                f64 L, a, lab_b;
                rgb_to_lab(rv, gv, bv, L, a, lab_b);

                f64 r2, g2, b2;
                lab_to_rgb(L, a, lab_b, r2, g2, b2);

                ASSERT_NEAR(r2, rv, 1e-3);
                ASSERT_NEAR(g2, gv, 1e-3);
                ASSERT_NEAR(b2, bv, 1e-3);
            }
        }
    }
    return true;
}
