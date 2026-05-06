// hola/dsp/audio_buffer.cpp
#include "hola/dsp/audio_buffer.h"
#include "hola/algo/math_utils.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

namespace hola::dsp {

using namespace hola;

std::shared_ptr<AudioBuffer> AudioBuffer::create(i32 channels, i32 sample_count, i32 sample_rate) {
    if (channels <= 0 || sample_count <= 0 || sample_rate <= 0) return nullptr;
    auto buf = std::shared_ptr<AudioBuffer>(new AudioBuffer());
    buf->channels_ = channels;
    buf->sample_count_ = sample_count;
    buf->sample_rate_ = sample_rate;
    buf->data_.resize(static_cast<size_t>(channels) * sample_count, 0.0f);
    return buf;
}

f64 AudioBuffer::duration_seconds() const {
    if (sample_rate_ <= 0) return 0.0;
    return static_cast<f64>(sample_count_) / static_cast<f64>(sample_rate_);
}

f32 AudioBuffer::sample(i32 channel, i32 index) const {
    return data_[static_cast<size_t>(index) * channels_ + channel];
}

void AudioBuffer::set_sample(i32 channel, i32 index, f32 value) {
    data_[static_cast<size_t>(index) * channels_ + channel] = value;
}

void AudioBuffer::clear() {
    std::fill(data_.begin(), data_.end(), 0.0f);
}

void AudioBuffer::fill_sine(i32 channel, f32 frequency, f32 amplitude) {
    if (channel < 0 || channel >= channels_ || sample_rate_ <= 0) return;
    const f64 phase_inc = algo::two_pi * static_cast<f64>(frequency) / static_cast<f64>(sample_rate_);
    for (i32 i = 0; i < sample_count_; ++i) {
        f32 val = amplitude * static_cast<f32>(std::sin(phase_inc * i));
        data_[static_cast<size_t>(i) * channels_ + channel] = val;
    }
}

Result<void> AudioBuffer::mix_from(const AudioBuffer& other, f32 gain) {
    if (other.channels_ != channels_) {
        return Status::invalid_argument("Channel count mismatch in mix_from", "dsp");
    }
    i32 n = std::min(sample_count_, other.sample_count_);
    i32 total = n * channels_;
    for (i32 i = 0; i < total; ++i) {
        data_[i] += other.data_[i] * gain;
    }
    return {};
}

std::shared_ptr<AudioBuffer> AudioBuffer::clone() const {
    auto buf = create(channels_, sample_count_, sample_rate_);
    if (buf) {
        std::copy(data_.begin(), data_.end(), buf->data_.begin());
    }
    return buf;
}

std::vector<f32> AudioBuffer::peak_levels() const {
    std::vector<f32> peaks(channels_, 0.0f);
    for (i32 i = 0; i < sample_count_; ++i) {
        for (i32 ch = 0; ch < channels_; ++ch) {
            f32 abs_val = std::abs(data_[static_cast<size_t>(i) * channels_ + ch]);
            if (abs_val > peaks[ch]) peaks[ch] = abs_val;
        }
    }
    return peaks;
}

std::vector<f32> AudioBuffer::rms_levels() const {
    std::vector<f64> sums(channels_, 0.0);
    for (i32 i = 0; i < sample_count_; ++i) {
        for (i32 ch = 0; ch < channels_; ++ch) {
            f64 s = static_cast<f64>(data_[static_cast<size_t>(i) * channels_ + ch]);
            sums[ch] += s * s;
        }
    }
    std::vector<f32> rms(channels_);
    for (i32 ch = 0; ch < channels_; ++ch) {
        rms[ch] = static_cast<f32>(std::sqrt(sums[ch] / sample_count_));
    }
    return rms;
}

} // namespace hola::dsp
