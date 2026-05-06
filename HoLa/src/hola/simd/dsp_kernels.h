#pragma once

#include "hola/core/types.h"

namespace hola::simd {

// SIMD-optimized audio mixing (dst += src * gain)
void mix_audio(f32* dst, const f32* src, i32 sample_count, f32 gain);

// SIMD-optimized stereo interleave
void interleave_stereo(f32* dst, const f32* left, const f32* right, i32 sample_count);

// SIMD-optimized stereo deinterleave
void deinterleave_stereo(f32* left, f32* right, const f32* src, i32 sample_count);

// SIMD-optimized biquad filter (process block of samples)
void biquad_process_block(f32* output, const f32* input, i32 count,
                          f64 b0, f64 b1, f64 b2, f64 a1, f64 a2,
                          f64& z1, f64& z2);

// SIMD-optimized peak detection
f32 peak_detect(const f32* data, i32 count);

// SIMD-optimized RMS calculation
f32 rms_calculate(const f32* data, i32 count);

// SIMD-optimized sample rate conversion (linear interpolation)
void resample_linear(f32* dst, i32 dst_count,
                     const f32* src, i32 src_count,
                     f64 ratio);

// SIMD-optimized window application (multiply samples by window)
void apply_window(f32* samples, const f32* window, i32 count);

// SIMD-optimized complex multiply (for FFT)
void complex_multiply(f32* dst_re, f32* dst_im,
                      const f32* a_re, const f32* a_im,
                      const f32* b_re, const f32* b_im,
                      i32 count);

} // namespace hola::simd
