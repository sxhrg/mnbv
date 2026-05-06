// hola/dsp/dynamics.h - dynamics processing (compressor, limiter, gate)
#pragma once

#include "hola/dsp/audio_buffer.h"
#include <cmath>

namespace hola::dsp {

struct CompressorParams {
    f32 threshold_db = -20.0f;
    f32 ratio = 4.0f;
    f32 attack_ms = 10.0f;
    f32 release_ms = 100.0f;
    f32 makeup_gain_db = 0.0f;
    f32 knee_db = 0.0f;
};

struct LimiterParams {
    f32 ceiling_db = -0.3f;
    f32 release_ms = 50.0f;
};

struct GateParams {
    f32 threshold_db = -40.0f;
    f32 attack_ms = 1.0f;
    f32 release_ms = 50.0f;
    f32 range_db = -80.0f;
};

Result<void> apply_compressor(AudioBuffer& buffer, const CompressorParams& params);
Result<void> apply_limiter(AudioBuffer& buffer, const LimiterParams& params);
Result<void> apply_gate(AudioBuffer& buffer, const GateParams& params);
Result<void> normalize(AudioBuffer& buffer, f32 target_db = -1.0f);
void apply_gain(AudioBuffer& buffer, f32 gain_db);

inline f32 linear_to_db(f32 linear) { return (linear > 0.0f) ? 20.0f * std::log10(linear) : -120.0f; }
inline f32 db_to_linear(f32 db) { return std::pow(10.0f, db / 20.0f); }

} // namespace hola::dsp
