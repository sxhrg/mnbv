// hola/dsp/timestretch.h - time stretching and pitch shifting
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/core/status.h"

namespace hola::dsp {

struct TimeStretchParams {
    f64 time_ratio = 1.0;       // >1 = slower, <1 = faster
    f64 pitch_shift = 0.0;      // in semitones (0 = no shift)
    i32 fft_size = 2048;
    i32 hop_size = 512;         // analysis hop
};

// Phase vocoder time stretching (preserves pitch while changing speed)
Result<std::shared_ptr<AudioBuffer>> time_stretch(
    const AudioBuffer& input, const TimeStretchParams& params);

// Pitch shift (preserves duration while changing pitch)
// Implemented as time_stretch + resample
Result<std::shared_ptr<AudioBuffer>> pitch_shift(
    const AudioBuffer& input, f64 semitones, i32 fft_size = 2048);

} // namespace hola::dsp
