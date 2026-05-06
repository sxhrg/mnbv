#pragma once
#include "hola/img/image.h"
#include <array>

namespace hola::img {

// Brightness/Contrast (-1 to 1 range)
Result<std::shared_ptr<Image>> adjust_brightness_contrast(const Image& src, f32 brightness, f32 contrast);

// Levels (input black/white, output black/white, gamma)
Result<std::shared_ptr<Image>> adjust_levels(const Image& src, f32 in_black, f32 in_white, f32 gamma, f32 out_black = 0.0f, f32 out_white = 1.0f);

// Curves (per-channel lookup, 256 entries each for R,G,B)
Result<std::shared_ptr<Image>> apply_curves(const Image& src, const f32* curve_r, const f32* curve_g, const f32* curve_b);

// Hue/Saturation/Lightness adjustment
Result<std::shared_ptr<Image>> adjust_hsl(const Image& src, f32 hue_shift_deg, f32 saturation_mult, f32 lightness_add);

// Color temperature (Kelvin to RGB tint)
Result<std::shared_ptr<Image>> adjust_temperature(const Image& src, f32 temperature_k, f32 tint = 0.0f);

// Exposure (in stops, EV)
Result<std::shared_ptr<Image>> adjust_exposure(const Image& src, f32 exposure_ev);

// Vibrance (smart saturation that protects skin tones)
Result<std::shared_ptr<Image>> adjust_vibrance(const Image& src, f32 amount);

// Posterize (reduce color levels)
Result<std::shared_ptr<Image>> posterize(const Image& src, i32 levels);

// Threshold (convert to black/white)
Result<std::shared_ptr<Image>> threshold(const Image& src, f32 level);

// Invert colors
Result<std::shared_ptr<Image>> invert(const Image& src);

// Desaturate
Result<std::shared_ptr<Image>> desaturate(const Image& src);

// Channel mixer
Result<std::shared_ptr<Image>> channel_mix(const Image& src,
    f32 rr, f32 rg, f32 rb,  // red output = rr*R + rg*G + rb*B
    f32 gr, f32 gg, f32 gb,  // green output
    f32 br, f32 bg, f32 bb); // blue output

// Histogram computation
struct Histogram {
    std::array<i32, 256> r{}, g{}, b{}, luminance{};
    i32 total_pixels = 0;
};
Histogram compute_histogram(const Image& src);

} // namespace hola::img
