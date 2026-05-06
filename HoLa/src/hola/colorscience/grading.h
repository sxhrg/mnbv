// hola/colorscience/grading.h - Color grading tools
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

namespace hola::color {

// CDL (Color Decision List) - ASC standard
struct CDL {
    f32 slope[3] = {1, 1, 1};
    f32 offset[3] = {0, 0, 0};
    f32 power[3] = {1, 1, 1};
    f32 saturation = 1.0f;
};

void apply_cdl(f32& r, f32& g, f32& b, const CDL& cdl);
void apply_cdl_buffer(f32* data, i32 pixel_count, i32 channels, const CDL& cdl);

// Lift/Gamma/Gain (standard color wheels)
struct LiftGammaGain {
    f32 lift[3] = {0, 0, 0};    // shadows
    f32 gamma[3] = {1, 1, 1};   // midtones
    f32 gain[3] = {1, 1, 1};    // highlights
};

void apply_lift_gamma_gain(f32& r, f32& g, f32& b, const LiftGammaGain& lgg);
void apply_lift_gamma_gain_buffer(f32* data, i32 pixel_count, i32 channels, const LiftGammaGain& lgg);

// Color balance (shadows/midtones/highlights with range control)
struct ColorBalance {
    f32 shadows[3] = {0, 0, 0};
    f32 midtones[3] = {0, 0, 0};
    f32 highlights[3] = {0, 0, 0};
    f32 shadow_range = 0.33f;
    f32 highlight_range = 0.67f;
};

void apply_color_balance(f32& r, f32& g, f32& b, const ColorBalance& cb);
void apply_color_balance_buffer(f32* data, i32 pixel_count, i32 channels, const ColorBalance& cb);

// White balance from color temperature
void apply_white_balance(f32& r, f32& g, f32& b, f32 temperature_k, f32 tint);
void apply_white_balance_buffer(f32* data, i32 pixel_count, i32 channels, f32 temperature_k, f32 tint);

// Color temperature to RGB multipliers (Planckian locus approximation)
void temperature_to_rgb(f32 kelvin, f32& r, f32& g, f32& b);

} // namespace hola::color
