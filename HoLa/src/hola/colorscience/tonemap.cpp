// hola/colorscience/tonemap.cpp - HDR tone mapping implementations
#include "hola/colorscience/tonemap.h"
#include "hola/colorscience/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::color {

// ============================================================
// Individual tone map operators
// ============================================================

f32 tonemap_reinhard(f32 x) {
    return x / (1.0f + x);
}

f32 tonemap_reinhard_extended(f32 x, f32 white_point) {
    f32 wp2 = white_point * white_point;
    return x * (1.0f + x / wp2) / (1.0f + x);
}

// ACES approximate filmic (Narkowicz 2015)
static f32 aces_curve(f32 x) {
    f32 a = 2.51f;
    f32 b = 0.03f;
    f32 c = 2.43f;
    f32 d = 0.59f;
    f32 e = 0.14f;
    return algo::clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0f, 1.0f);
}

void tonemap_aces(f32& r, f32& g, f32& b) {
    // Input transform (approximate sRGB -> ACES)
    f32 ir = r * 0.59719f + g * 0.35458f + b * 0.04823f;
    f32 ig = r * 0.07600f + g * 0.90834f + b * 0.01566f;
    f32 ib = r * 0.02840f + g * 0.13383f + b * 0.83777f;

    // Apply curve
    ir = aces_curve(ir);
    ig = aces_curve(ig);
    ib = aces_curve(ib);

    // Output transform (ACES -> sRGB approximate)
    r = ir *  1.60475f + ig * -0.53108f + ib * -0.07367f;
    g = ir * -0.10208f + ig *  1.10813f + ib * -0.00605f;
    b = ir * -0.00327f + ig * -0.07276f + ib *  1.07602f;

    r = algo::clamp(r, 0.0f, 1.0f);
    g = algo::clamp(g, 0.0f, 1.0f);
    b = algo::clamp(b, 0.0f, 1.0f);
}

// Hable/Uncharted 2 filmic curve
static f32 hable_partial(f32 x) {
    constexpr f32 A = 0.15f;  // shoulder strength
    constexpr f32 B = 0.50f;  // linear strength
    constexpr f32 C = 0.10f;  // linear angle
    constexpr f32 D = 0.20f;  // toe strength
    constexpr f32 E = 0.02f;  // toe numerator
    constexpr f32 F = 0.30f;  // toe denominator
    return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
}

void tonemap_filmic(f32& r, f32& g, f32& b) {
    constexpr f32 W = 11.2f;  // linear white point
    f32 white_scale = 1.0f / hable_partial(W);

    r = hable_partial(r) * white_scale;
    g = hable_partial(g) * white_scale;
    b = hable_partial(b) * white_scale;

    r = algo::clamp(r, 0.0f, 1.0f);
    g = algo::clamp(g, 0.0f, 1.0f);
    b = algo::clamp(b, 0.0f, 1.0f);
}

// AgX tone mapping
// Based on the AgX approach: log encoding -> 3x3 inset matrix -> polynomial curve -> inverse matrix
static f32 agx_default_contrast_approx(f32 x) {
    // 6th order polynomial approximation of the AgX sigmoid
    f32 x2 = x * x;
    f32 x4 = x2 * x2;
    return 15.5f * x4 * x2
         - 40.14f * x4 * x
         + 31.96f * x4
         - 6.868f * x2 * x
         + 0.4298f * x2
         + 0.1191f * x
         - 0.00232f;
}

void tonemap_agx(f32& r, f32& g, f32& b) {
    // AgX inset matrix (sRGB -> AgX log space)
    f32 ar = 0.842479062253094f  * r + 0.0784335999999992f * g + 0.0792237451477643f * b;
    f32 ag = 0.0423282422610123f * r + 0.878468636469772f  * g + 0.0791661274605434f * b;
    f32 ab = 0.0423756549057051f * r + 0.0784336f          * g + 0.879142973793104f  * b;

    // Log2 encoding with clamping
    constexpr f32 min_ev = -12.47393f;
    constexpr f32 max_ev = 4.026069f;
    ar = algo::clamp(std::log2(std::max(ar, 1e-10f)), min_ev, max_ev);
    ag = algo::clamp(std::log2(std::max(ag, 1e-10f)), min_ev, max_ev);
    ab = algo::clamp(std::log2(std::max(ab, 1e-10f)), min_ev, max_ev);

    // Normalize to 0-1
    ar = (ar - min_ev) / (max_ev - min_ev);
    ag = (ag - min_ev) / (max_ev - min_ev);
    ab = (ab - min_ev) / (max_ev - min_ev);

    // Apply sigmoid
    ar = agx_default_contrast_approx(ar);
    ag = agx_default_contrast_approx(ag);
    ab = agx_default_contrast_approx(ab);

    // AgX outset matrix (AgX -> sRGB)
    r =  1.19687900512017f  * ar - 0.0980208811401368f * ag - 0.0990434085113056f * ab;
    g = -0.0528968517574562f * ar + 1.15190312990417f   * ag - 0.0989611768448433f * ab;
    b = -0.0529716355144438f * ar - 0.0980434066481699f * ag + 1.15107367264116f   * ab;

    r = algo::clamp(r, 0.0f, 1.0f);
    g = algo::clamp(g, 0.0f, 1.0f);
    b = algo::clamp(b, 0.0f, 1.0f);
}

// ============================================================
// Inverse tone map
// ============================================================

void inverse_tonemap_reinhard(f32& r, f32& g, f32& b) {
    // Inverse of x/(1+x) is x/(1-x), clamped to avoid singularity at 1.0
    auto inv = [](f32 x) -> f32 {
        x = algo::clamp(x, 0.0f, 0.999f);
        return x / (1.0f - x);
    };
    r = inv(r);
    g = inv(g);
    b = inv(b);
}

// ============================================================
// Composite tone map with exposure/contrast/saturation
// ============================================================

void tonemap_rgb(f32& r, f32& g, f32& b, const ToneMapParams& params) {
    // Apply exposure
    f32 exp_mul = std::pow(2.0f, params.exposure);
    r *= exp_mul;
    g *= exp_mul;
    b *= exp_mul;

    // Apply tone map operator
    switch (params.op) {
        case ToneMapOperator::Reinhard:
            r = tonemap_reinhard(r);
            g = tonemap_reinhard(g);
            b = tonemap_reinhard(b);
            break;
        case ToneMapOperator::ReinhardExtended:
            r = tonemap_reinhard_extended(r, params.white_point);
            g = tonemap_reinhard_extended(g, params.white_point);
            b = tonemap_reinhard_extended(b, params.white_point);
            break;
        case ToneMapOperator::ACES:
            tonemap_aces(r, g, b);
            break;
        case ToneMapOperator::Filmic:
            tonemap_filmic(r, g, b);
            break;
        case ToneMapOperator::AgX:
            tonemap_agx(r, g, b);
            break;
        case ToneMapOperator::Linear:
            r = algo::clamp(r, 0.0f, 1.0f);
            g = algo::clamp(g, 0.0f, 1.0f);
            b = algo::clamp(b, 0.0f, 1.0f);
            break;
    }

    // Post-tonemap contrast (around 0.5 midpoint)
    if (std::abs(params.contrast - 1.0f) > 1e-6f) {
        r = algo::clamp((r - 0.5f) * params.contrast + 0.5f, 0.0f, 1.0f);
        g = algo::clamp((g - 0.5f) * params.contrast + 0.5f, 0.0f, 1.0f);
        b = algo::clamp((b - 0.5f) * params.contrast + 0.5f, 0.0f, 1.0f);
    }

    // Post-tonemap saturation
    if (std::abs(params.saturation - 1.0f) > 1e-6f) {
        f32 lum = luminance_709(r, g, b);
        r = algo::clamp(lum + (r - lum) * params.saturation, 0.0f, 1.0f);
        g = algo::clamp(lum + (g - lum) * params.saturation, 0.0f, 1.0f);
        b = algo::clamp(lum + (b - lum) * params.saturation, 0.0f, 1.0f);
    }
}

void tonemap_buffer(f32* data, i32 pixel_count, i32 channels, const ToneMapParams& params) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        tonemap_rgb(data[off], data[off + 1], data[off + 2], params);
    }
}

} // namespace hola::color
