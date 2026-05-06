// hola/color/color_match.h - 颜色匹配与镜头平衡
// 家族10 色彩科学库 - 组件C
#pragma once

#include "hola/core/types.h"

#include <utility>

namespace hola::color {

// 白平衡参数
struct WhiteBalance {
    f64 temperature;  // 色温 (K)
    f64 tint;         // 色调偏移
};

// 色温转CIE xy（Planckian轨迹近似）
std::pair<f64, f64> temperature_to_xy(f64 kelvin);

// CIE xy转色温
f64 xy_to_temperature(f64 x, f64 y);

// 应用白平衡
void apply_white_balance(f64& r, f64& g, f64& b, const WhiteBalance& wb);

// CIE76色差 (CIELAB空间)
f64 color_distance_cie76(f64 L1, f64 a1, f64 b1, f64 L2, f64 a2, f64 b2);

// sRGB -> CIELAB (D65)
void rgb_to_lab(f64 r, f64 g, f64 b, f64& L, f64& a, f64& lab_b);

// CIELAB -> sRGB (D65)
void lab_to_rgb(f64 L, f64 a, f64 lab_b, f64& r, f64& g, f64& b);

} // namespace hola::color
