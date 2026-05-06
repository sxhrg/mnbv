// hola/colorscience/grading.cpp - Color grading implementations
#include "hola/colorscience/grading.h"
#include "hola/colorscience/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::color {

// ============================================================
// CDL (ASC Color Decision List)
// ============================================================

void apply_cdl(f32& r, f32& g, f32& b, const CDL& cdl) {
    // out = clamp(in * slope + offset, 0, 1) ^ power
    r = std::pow(algo::clamp(r * cdl.slope[0] + cdl.offset[0], 0.0f, 1.0f), cdl.power[0]);
    g = std::pow(algo::clamp(g * cdl.slope[1] + cdl.offset[1], 0.0f, 1.0f), cdl.power[1]);
    b = std::pow(algo::clamp(b * cdl.slope[2] + cdl.offset[2], 0.0f, 1.0f), cdl.power[2]);

    // Saturation adjustment via luminance
    if (std::abs(cdl.saturation - 1.0f) > 1e-6f) {
        f32 lum = luminance_709(r, g, b);
        r = algo::clamp(lum + (r - lum) * cdl.saturation, 0.0f, 1.0f);
        g = algo::clamp(lum + (g - lum) * cdl.saturation, 0.0f, 1.0f);
        b = algo::clamp(lum + (b - lum) * cdl.saturation, 0.0f, 1.0f);
    }
}

void apply_cdl_buffer(f32* data, i32 pixel_count, i32 channels, const CDL& cdl) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        apply_cdl(data[off], data[off + 1], data[off + 2], cdl);
    }
}

// ============================================================
// Lift / Gamma / Gain
// ============================================================

void apply_lift_gamma_gain(f32& r, f32& g, f32& b, const LiftGammaGain& lgg) {
    // out = gain * (in + lift * (1 - in)) ^ (1/gamma)
    auto apply_channel = [](f32 v, f32 lift, f32 gamma, f32 gain) -> f32 {
        f32 lifted = v + lift * (1.0f - v);
        lifted = std::max(lifted, 0.0f);
        f32 inv_gamma = (gamma > 1e-6f) ? (1.0f / gamma) : 1.0f;
        return algo::clamp(gain * std::pow(lifted, inv_gamma), 0.0f, 1.0f);
    };

    r = apply_channel(r, lgg.lift[0], lgg.gamma[0], lgg.gain[0]);
    g = apply_channel(g, lgg.lift[1], lgg.gamma[1], lgg.gain[1]);
    b = apply_channel(b, lgg.lift[2], lgg.gamma[2], lgg.gain[2]);
}

void apply_lift_gamma_gain_buffer(f32* data, i32 pixel_count, i32 channels, const LiftGammaGain& lgg) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        apply_lift_gamma_gain(data[off], data[off + 1], data[off + 2], lgg);
    }
}

// ============================================================
// Color Balance
// ============================================================

void apply_color_balance(f32& r, f32& g, f32& b, const ColorBalance& cb) {
    f32 lum = luminance_709(r, g, b);

    // Shadow weight: 1 at black, 0 at shadow_range
    f32 sw = algo::clamp(1.0f - lum / std::max(cb.shadow_range, 1e-6f), 0.0f, 1.0f);
    sw *= sw; // smooth falloff

    // Highlight weight: 0 below highlight_range, 1 at white
    f32 hw = algo::clamp((lum - cb.highlight_range) / std::max(1.0f - cb.highlight_range, 1e-6f), 0.0f, 1.0f);
    hw *= hw;

    // Midtone weight: complement of shadows and highlights
    f32 mw = 1.0f - sw - hw;
    mw = std::max(mw, 0.0f);

    r = algo::clamp(r + cb.shadows[0] * sw + cb.midtones[0] * mw + cb.highlights[0] * hw, 0.0f, 1.0f);
    g = algo::clamp(g + cb.shadows[1] * sw + cb.midtones[1] * mw + cb.highlights[1] * hw, 0.0f, 1.0f);
    b = algo::clamp(b + cb.shadows[2] * sw + cb.midtones[2] * mw + cb.highlights[2] * hw, 0.0f, 1.0f);
}

void apply_color_balance_buffer(f32* data, i32 pixel_count, i32 channels, const ColorBalance& cb) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        apply_color_balance(data[off], data[off + 1], data[off + 2], cb);
    }
}

// ============================================================
// White Balance / Color Temperature
// ============================================================

void temperature_to_rgb(f32 kelvin, f32& r, f32& g, f32& b) {
    // Tanner Helland approximation (valid ~1000K - 40000K)
    f32 temp = algo::clamp(kelvin, 1000.0f, 40000.0f) / 100.0f;

    // Red
    if (temp <= 66.0f) {
        r = 1.0f;
    } else {
        f32 t = temp - 60.0f;
        r = 329.698727446f * std::pow(t, -0.1332047592f) / 255.0f;
    }

    // Green
    if (temp <= 66.0f) {
        g = (99.4708025861f * std::log(temp) - 161.1195681661f) / 255.0f;
    } else {
        f32 t = temp - 60.0f;
        g = 288.1221695283f * std::pow(t, -0.0755148492f) / 255.0f;
    }

    // Blue
    if (temp >= 66.0f) {
        b = 1.0f;
    } else if (temp <= 19.0f) {
        b = 0.0f;
    } else {
        f32 t = temp - 10.0f;
        b = (138.5177312231f * std::log(t) - 305.0447927307f) / 255.0f;
    }

    r = algo::clamp(r, 0.0f, 1.0f);
    g = algo::clamp(g, 0.0f, 1.0f);
    b = algo::clamp(b, 0.0f, 1.0f);
}

void apply_white_balance(f32& r, f32& g, f32& b, f32 temperature_k, f32 tint) {
    // Compute multipliers relative to D65 (6500K)
    f32 target_r, target_g, target_b;
    temperature_to_rgb(temperature_k, target_r, target_g, target_b);

    f32 ref_r, ref_g, ref_b;
    temperature_to_rgb(6500.0f, ref_r, ref_g, ref_b);

    // Multipliers: ratio of reference to target (we're correcting, not applying)
    f32 mr = (target_r > 1e-6f) ? (ref_r / target_r) : 1.0f;
    f32 mg = (target_g > 1e-6f) ? (ref_g / target_g) : 1.0f;
    f32 mb = (target_b > 1e-6f) ? (ref_b / target_b) : 1.0f;

    // Apply tint (green-magenta axis)
    mg *= (1.0f + tint);

    r *= mr;
    g *= mg;
    b *= mb;
}

void apply_white_balance_buffer(f32* data, i32 pixel_count, i32 channels, f32 temperature_k, f32 tint) {
    // Precompute multipliers once
    f32 target_r, target_g, target_b;
    temperature_to_rgb(temperature_k, target_r, target_g, target_b);

    f32 ref_r, ref_g, ref_b;
    temperature_to_rgb(6500.0f, ref_r, ref_g, ref_b);

    f32 mr = (target_r > 1e-6f) ? (ref_r / target_r) : 1.0f;
    f32 mg = (target_g > 1e-6f) ? (ref_g / target_g) : 1.0f;
    f32 mb = (target_b > 1e-6f) ? (ref_b / target_b) : 1.0f;
    mg *= (1.0f + tint);

    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        data[off]     *= mr;
        data[off + 1] *= mg;
        data[off + 2] *= mb;
    }
}

} // namespace hola::color
