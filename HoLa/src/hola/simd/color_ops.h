#pragma once

#include "hola/core/types.h"

namespace hola::simd {

// Batch linear -> sRGB gamma conversion (in-place, RGB channels only, alpha preserved)
// Input: f32 RGBA pixels with linear RGB values
void linear_to_srgb(f32* data, i32 pixel_count);

// Batch sRGB -> linear conversion (in-place, RGB channels only, alpha preserved)
void srgb_to_linear(f32* data, i32 pixel_count);

// Apply 3x3 color matrix to batch of RGB pixels (f32 RGBA, alpha preserved)
// matrix is row-major 3x3 (9 floats): [r_out = m[0]*r + m[1]*g + m[2]*b, ...]
void apply_color_matrix_3x3(f32* data, i32 pixel_count, const f32* matrix);

// Batch RGB -> HSV conversion (f32 RGBA, in-place, alpha preserved)
void rgb_to_hsv(f32* data, i32 pixel_count);

// Batch HSV -> RGB conversion (f32 RGBA, in-place, alpha preserved)
void hsv_to_rgb(f32* data, i32 pixel_count);

} // namespace hola::simd
