#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

namespace hola::simd {

// Batch operations that auto-dispatch to best SIMD path

// Fill array with value
void batch_fill(f32* dst, f32 value, i32 count);

// Copy array
void batch_copy(f32* dst, const f32* src, i32 count);

// Add arrays: dst[i] = a[i] + b[i]
void batch_add(f32* dst, const f32* a, const f32* b, i32 count);

// Multiply arrays: dst[i] = a[i] * b[i]
void batch_mul(f32* dst, const f32* a, const f32* b, i32 count);

// Scale array: dst[i] = src[i] * scale
void batch_scale(f32* dst, const f32* src, f32 scale, i32 count);

// Fused multiply-add: dst[i] = a[i] * b[i] + c[i]
void batch_fma(f32* dst, const f32* a, const f32* b, const f32* c, i32 count);

// Dot product
f32 batch_dot(const f32* a, const f32* b, i32 count);

// Sum of array
f32 batch_sum(const f32* data, i32 count);

// Min/max of array
f32 batch_min(const f32* data, i32 count);
f32 batch_max(const f32* data, i32 count);

// Clamp all values to [lo, hi]
void batch_clamp(f32* data, i32 count, f32 lo, f32 hi);

// Convert f32 array to u8 (with clamping to 0-255)
void batch_f32_to_u8(u8* dst, const f32* src, i32 count);

// Convert u8 array to f32 (normalize to 0-1)
void batch_u8_to_f32(f32* dst, const u8* src, i32 count);

} // namespace hola::simd
