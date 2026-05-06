#pragma once

#include "hola/core/types.h"

namespace hola::simd {

// Mix two stereo buffers with independent L/R gain: dst[i] += src[i] * gain
void mix_stereo(f32* dst, const f32* src, i32 frame_count, f32 gain_l, f32 gain_r);

// Apply linear gain ramp from gain_start to gain_end over the buffer
void apply_gain_ramp(f32* data, i32 sample_count, f32 gain_start, f32 gain_end);

// Interleave mono L/R channels into stereo interleaved buffer
void interleave_channels(f32* dst, const f32* left, const f32* right, i32 frame_count);

// Deinterleave stereo interleaved buffer into separate L/R channels
void deinterleave_channels(f32* left, f32* right, const f32* src, i32 frame_count);

// Find peak absolute sample value in buffer
f32 peak_sample(const f32* data, i32 sample_count);

// Compute RMS level of buffer
f32 rms_level(const f32* data, i32 sample_count);

} // namespace hola::simd
