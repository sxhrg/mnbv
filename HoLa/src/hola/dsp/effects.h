// hola/dsp/effects.h - audio effects (reverb, delay, chorus, flanger)
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::dsp {

// Simple delay line
class DelayLine {
public:
    explicit DelayLine(i32 max_samples);
    void write(f32 sample);
    f32 read(f32 delay_samples) const; // fractional delay with linear interpolation
    void clear();
private:
    std::vector<f32> buffer_;
    i32 write_pos_ = 0;
};

// Delay effect
struct DelayParams {
    f32 delay_ms = 500.0f;
    f32 feedback = 0.3f;        // 0-1
    f32 mix = 0.5f;             // dry/wet
    bool ping_pong = false;     // stereo ping-pong
};
Result<void> apply_delay(AudioBuffer& buffer, const DelayParams& params);

// Simple reverb (Schroeder/Moorer style)
struct ReverbParams {
    f32 room_size = 0.5f;       // 0-1
    f32 damping = 0.5f;         // 0-1
    f32 mix = 0.3f;             // dry/wet
    f32 pre_delay_ms = 20.0f;
};
Result<void> apply_reverb(AudioBuffer& buffer, const ReverbParams& params);

// Chorus effect
struct ChorusParams {
    f32 rate_hz = 1.5f;         // LFO rate
    f32 depth_ms = 3.0f;        // modulation depth
    f32 mix = 0.5f;
    i32 voices = 2;
};
Result<void> apply_chorus(AudioBuffer& buffer, const ChorusParams& params);

// Flanger
struct FlangerParams {
    f32 rate_hz = 0.5f;
    f32 depth_ms = 2.0f;
    f32 feedback = 0.5f;
    f32 mix = 0.5f;
};
Result<void> apply_flanger(AudioBuffer& buffer, const FlangerParams& params);

} // namespace hola::dsp
