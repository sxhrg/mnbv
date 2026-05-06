// hola/dsp/audio_buffer.h - interleaved audio buffer in f32 format
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <memory>

namespace hola::dsp {

using namespace hola;

class AudioBuffer {
public:
    static std::shared_ptr<AudioBuffer> create(i32 channels, i32 sample_count, i32 sample_rate);

    i32 channels() const { return channels_; }
    i32 sample_count() const { return sample_count_; }
    i32 sample_rate() const { return sample_rate_; }
    f64 duration_seconds() const;

    f32* data() { return data_.data(); }
    const f32* data() const { return data_.data(); }
    i32 total_samples() const { return static_cast<i32>(data_.size()); }

    // Access sample at (channel, index) in interleaved layout
    f32 sample(i32 channel, i32 index) const;
    void set_sample(i32 channel, i32 index, f32 value);

    void clear();
    void fill_sine(i32 channel, f32 frequency, f32 amplitude = 1.0f);

    Result<void> mix_from(const AudioBuffer& other, f32 gain = 1.0f);
    std::shared_ptr<AudioBuffer> clone() const;

    std::vector<f32> peak_levels() const;
    std::vector<f32> rms_levels() const;

private:
    AudioBuffer() = default;
    std::vector<f32> data_; // interleaved: [L0,R0,L1,R1,...]
    i32 channels_ = 0;
    i32 sample_count_ = 0;
    i32 sample_rate_ = 0;
};

} // namespace hola::dsp
