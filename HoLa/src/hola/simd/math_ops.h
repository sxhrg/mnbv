#pragma once

#include "hola/core/types.h"

namespace hola::simd {

// Fast exponential approximation for array of floats
void fast_exp(f32* dst, const f32* src, i32 count);

// Fast natural log approximation for array of floats
void fast_log(f32* dst, const f32* src, i32 count);

// Fast power: dst[i] = src[i] ^ exponent
void fast_pow(f32* dst, const f32* src, f32 exponent, i32 count);

// Fast sin/cos pair: compute both sin and cos for array of angles (radians)
void fast_sin_cos(f32* out_sin, f32* out_cos, const f32* angles, i32 count);

// Dot product of two float arrays
f32 dot_product(const f32* a, const f32* b, i32 count);

// 4x4 matrix multiply: dst = a * b (column-major, 16 floats each)
void matrix4x4_mul(f32* dst, const f32* a, const f32* b);

// Normalize array of vec3s in-place (tightly packed, 3 floats per vector)
void normalize_vec3_array(f32* data, i32 vec_count);

} // namespace hola::simd
