#pragma once

#include "hola/core/types.h"

namespace hola::simd {

// SIMD-optimized pixel format conversion
void convert_rgba8_to_f32(f32* dst, const u8* src, i32 pixel_count);
void convert_f32_to_rgba8(u8* dst, const f32* src, i32 pixel_count);
void convert_bgra8_to_rgba8(u8* dst, const u8* src, i32 pixel_count);

// SIMD-optimized alpha blending (premultiplied)
// dst = src + dst * (1 - src_alpha), all RGBA8
void blend_over_rgba8(u8* dst, const u8* src, i32 pixel_count);

// SIMD-optimized alpha blending with opacity
void blend_over_rgba8_opacity(u8* dst, const u8* src, i32 pixel_count, u8 opacity);

// SIMD-optimized image scaling (nearest neighbor, for thumbnails)
void scale_nearest_rgba8(u8* dst, i32 dst_w, i32 dst_h,
                         const u8* src, i32 src_w, i32 src_h);

// SIMD-optimized horizontal box blur pass (f32 RGBA)
void box_blur_h_f32(f32* dst, const f32* src, i32 width, i32 height, i32 radius);

// SIMD-optimized vertical box blur pass
void box_blur_v_f32(f32* dst, const f32* src, i32 width, i32 height, i32 radius);

// SIMD-optimized brightness/contrast (f32 RGBA, in-place)
void adjust_brightness_contrast_f32(f32* data, i32 pixel_count, f32 brightness, f32 contrast);

// SIMD-optimized desaturate (f32 RGB -> grayscale using BT.709 weights)
void desaturate_f32(f32* data, i32 pixel_count);

// SIMD-optimized premultiply alpha (f32 RGBA, in-place)
void premultiply_alpha_f32(f32* data, i32 pixel_count);

// SIMD-optimized unpremultiply alpha (f32 RGBA, in-place)
void unpremultiply_alpha_f32(f32* data, i32 pixel_count);

} // namespace hola::simd
