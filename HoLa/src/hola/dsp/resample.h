// hola/dsp/resample.h - sample rate conversion
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/core/status.h"

namespace hola::dsp {

enum class ResampleQuality {
    Nearest,    // zero-order hold
    Linear,     // linear interpolation
    Sinc,       // windowed sinc (high quality)
};

// Resample audio to a new sample rate
Result<std::shared_ptr<AudioBuffer>> resample(
    const AudioBuffer& input,
    i32 target_sample_rate,
    ResampleQuality quality = ResampleQuality::Sinc);

// Resample by a ratio (e.g., 0.5 = half the samples)
Result<std::shared_ptr<AudioBuffer>> resample_ratio(
    const AudioBuffer& input,
    f64 ratio,
    ResampleQuality quality = ResampleQuality::Sinc);

} // namespace hola::dsp
