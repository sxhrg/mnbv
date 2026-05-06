// hola/colorscience/gamut.h - Color space primaries and conversion matrices
#pragma once

#include "hola/core/types.h"
#include "hola/algo/matrix.h"
#include "hola/algo/vec.h"

namespace hola::color {

// CIE xy chromaticity coordinates for a color space
struct Primaries {
    algo::Vec2 red;
    algo::Vec2 green;
    algo::Vec2 blue;
    algo::Vec2 white;
};

// Get primaries for a known color space
const Primaries& get_primaries(ColorSpace cs);

// Compute 3x3 matrix to convert from one color space to another
algo::Mat3 compute_conversion_matrix(ColorSpace src, ColorSpace dst);
algo::Mat3 compute_conversion_matrix(const Primaries& src, const Primaries& dst);

// Convert RGB values between color spaces
void convert_rgb(const f32* src_rgb, f32* dst_rgb, i32 pixel_count, ColorSpace src_cs, ColorSpace dst_cs);
void convert_rgb(const f32* src_rgb,
                 f32* dst_rgb,
                 i32 pixel_count,
                 i32 channels,
                 ColorSpace src_cs,
                 ColorSpace dst_cs);

// Chromatic adaptation (Bradford transform)
algo::Mat3 bradford_adaptation(const algo::Vec2& src_white, const algo::Vec2& dst_white);

} // namespace hola::color
