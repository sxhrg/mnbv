// hola/color/color_match.cpp - 颜色匹配与镜头平衡实现
#include "hola/color/color_match.h"
#include "hola/color/aces_transform.h"
#include "hola/color/color_space_registry.h"

#include <cmath>
#include <algorithm>

namespace hola::color {

// ============================================================================
// D65白点
// ============================================================================
static constexpr f64 D65_X = 0.95047;
static constexpr f64 D65_Y = 1.00000;
static constexpr f64 D65_Z = 1.08883;

// ============================================================================
// 色温 <-> CIE xy
// ============================================================================

// Planckian轨迹近似 (McCamy / Hernandez-Andres)
// 有效范围约 1667K - 25000K
std::pair<f64, f64> temperature_to_xy(f64 kelvin) {
    f64 T = kelvin;
    f64 T2 = T * T;
    f64 T3 = T2 * T;

    f64 x;
    if (T <= 4000.0) {
        x = -0.2661239e9 / T3 - 0.2343589e6 / T2 + 0.8776956e3 / T + 0.179910;
    } else {
        x = -3.0258469e9 / T3 + 2.1070379e6 / T2 + 0.2226347e3 / T + 0.240390;
    }

    f64 x2 = x * x;
    f64 x3 = x2 * x;
    f64 y;
    if (T <= 2222.0) {
        y = -1.1063814 * x3 - 1.34811020 * x2 + 2.18555832 * x - 0.20219683;
    } else if (T <= 4000.0) {
        y = -0.9549476 * x3 - 1.37418593 * x2 + 2.09137015 * x - 0.16748867;
    } else {
        y = 3.0817580 * x3 - 5.87338670 * x2 + 3.75112997 * x - 0.37001483;
    }

    return {x, y};
}

// McCamy反向近似: CCT from CIE xy
f64 xy_to_temperature(f64 x, f64 y) {
    // McCamy's approximation
    // n = (x - 0.3320) / (0.1858 - y)
    // CCT = 449 * n^3 + 3525 * n^2 + 6823.3 * n + 5520.33
    f64 n = (x - 0.3320) / (0.1858 - y);
    f64 n2 = n * n;
    f64 n3 = n2 * n;
    return 449.0 * n3 + 3525.0 * n2 + 6823.3 * n + 5520.33;
}

// ============================================================================
// 白平衡
// ============================================================================

void apply_white_balance(f64& r, f64& g, f64& b, const WhiteBalance& wb) {
    // 计算目标色温对应的白点xy
    auto [tx, ty] = temperature_to_xy(wb.temperature);

    // D65参考白点
    constexpr f64 ref_x = 0.3127;
    constexpr f64 ref_y = 0.3290;

    // 色温偏移量 -> RGB增益
    f64 dx = tx - ref_x;
    f64 dy = ty - ref_y;

    // 简化的色温增益模型：
    // 色温升高(偏暖) -> 增加R，减少B
    // tint偏移 -> 影响G通道
    f64 temp_scale = 1.0 + dx * 3.0;
    f64 tint_scale = 1.0 + wb.tint * 0.02;

    f64 r_gain = temp_scale;
    f64 g_gain = tint_scale;
    f64 b_gain = 1.0 / temp_scale;

    // 归一化使亮度大致不变
    f64 lum = 0.2126 * r_gain + 0.7152 * g_gain + 0.0722 * b_gain;
    if (lum > 0.0) {
        r_gain /= lum;
        g_gain /= lum;
        b_gain /= lum;
    }

    r *= r_gain;
    g *= g_gain;
    b *= b_gain;
}

// ============================================================================
// CIE76色差
// ============================================================================

f64 color_distance_cie76(f64 L1, f64 a1, f64 b1, f64 L2, f64 a2, f64 b2) {
    f64 dL = L1 - L2;
    f64 da = a1 - a2;
    f64 db = b1 - b2;
    return std::sqrt(dL * dL + da * da + db * db);
}

// ============================================================================
// sRGB <-> CIELAB
// ============================================================================

// sRGB -> 线性
static f64 srgb_to_linear(f64 v) {
    if (v <= 0.04045)
        return v / 12.92;
    return std::pow((v + 0.055) / 1.055, 2.4);
}

// 线性 -> sRGB
static f64 linear_to_srgb(f64 v) {
    if (v <= 0.0031308)
        return v * 12.92;
    return 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
}

// sRGB -> XYZ (D65) 矩阵 (IEC 61966-2-1)
static void linear_rgb_to_xyz(f64 r, f64 g, f64 b, f64& X, f64& Y, f64& Z) {
    X = 0.4124564 * r + 0.3575761 * g + 0.1804375 * b;
    Y = 0.2126729 * r + 0.7151522 * g + 0.0721750 * b;
    Z = 0.0193339 * r + 0.1191920 * g + 0.9503041 * b;
}

// XYZ (D65) -> 线性sRGB
static void xyz_to_linear_rgb(f64 X, f64 Y, f64 Z, f64& r, f64& g, f64& b) {
    r =  3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z;
    g = -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z;
    b =  0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z;
}

// Lab f(t) 函数
static f64 lab_f(f64 t) {
    constexpr f64 delta = 6.0 / 29.0;
    constexpr f64 delta3 = delta * delta * delta;
    if (t > delta3)
        return std::cbrt(t);
    return t / (3.0 * delta * delta) + 4.0 / 29.0;
}

// Lab f^-1(t) 函数
static f64 lab_f_inv(f64 t) {
    constexpr f64 delta = 6.0 / 29.0;
    if (t > delta)
        return t * t * t;
    return 3.0 * delta * delta * (t - 4.0 / 29.0);
}

void rgb_to_lab(f64 r, f64 g, f64 b, f64& L, f64& a, f64& lab_b) {
    // sRGB -> 线性
    f64 lr = srgb_to_linear(r);
    f64 lg = srgb_to_linear(g);
    f64 lb = srgb_to_linear(b);

    // 线性RGB -> XYZ
    f64 X, Y, Z;
    linear_rgb_to_xyz(lr, lg, lb, X, Y, Z);

    // XYZ -> Lab
    f64 fx = lab_f(X / D65_X);
    f64 fy = lab_f(Y / D65_Y);
    f64 fz = lab_f(Z / D65_Z);

    L     = 116.0 * fy - 16.0;
    a     = 500.0 * (fx - fy);
    lab_b = 200.0 * (fy - fz);
}

void lab_to_rgb(f64 L, f64 a, f64 lab_b, f64& r, f64& g, f64& b) {
    // Lab -> XYZ
    f64 fy = (L + 16.0) / 116.0;
    f64 fx = a / 500.0 + fy;
    f64 fz = fy - lab_b / 200.0;

    f64 X = D65_X * lab_f_inv(fx);
    f64 Y = D65_Y * lab_f_inv(fy);
    f64 Z = D65_Z * lab_f_inv(fz);

    // XYZ -> 线性RGB
    f64 lr, lg, lb;
    xyz_to_linear_rgb(X, Y, Z, lr, lg, lb);

    // 线性 -> sRGB
    r = linear_to_srgb(std::max(lr, 0.0));
    g = linear_to_srgb(std::max(lg, 0.0));
    b = linear_to_srgb(std::max(lb, 0.0));
}

} // namespace hola::color
