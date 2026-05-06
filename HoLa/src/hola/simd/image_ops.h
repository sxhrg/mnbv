#pragma once

#include "hola/core/types.h"

namespace hola::simd {

// Batch premultiply alpha: rgb *= alpha for each RGBA pixel (u8 format)
void premultiply_alpha_u8(u8* data, i32 pixel_count);

// Batch unpremultiply alpha: rgb /= alpha for each RGBA pixel (u8 format)
void unpremultiply_alpha_u8(u8* data, i32 pixel_count);

// Channel swizzle: RGBA -> BGRA (or BGRA -> RGBA, same operation)
void convert_rgba_to_bgra(u8* dst, const u8* src, i32 pixel_count);

// Normal blend mode with alpha (f32 RGBA, premultiplied)
// dst = src + dst * (1 - src_alpha)
void blend_normal_f32(f32* dst, const f32* src, i32 pixel_count);

// 1D LUT application with linear interpolation
// lut has lut_size entries, input values in [0,1] mapped to [0, lut_size-1]
void apply_lut_1d(f32* data, i32 pixel_count, const f32* lut, i32 lut_size);

} // namespace hola::simd
