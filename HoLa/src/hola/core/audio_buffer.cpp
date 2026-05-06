// hola/core/audio_buffer.cpp - 音频缓冲与采样格式实现
#include "hola/core/audio_buffer.h"
#include "hola/core/scalar_math.h"
#include <cstring>

namespace hola::audio {

AudioBuffer::AudioBuffer(i32 sample_rate_, i32 channels_, i32 frame_count_)
    : sample_rate(sample_rate_)
    , channels(channels_)
    , frame_count(frame_count_)
    , format(SampleFormat::F32)
    , data(static_cast<size_t>(channels_) * frame_count_, 0.0f)
{
}

f32& AudioBuffer::sample(i32 frame, i32 channel) {
    return data[static_cast<size_t>(frame) * channels + channel];
}

const f32& AudioBuffer::sample(i32 frame, i32 channel) const {
    return data[static_cast<size_t>(frame) * channels + channel];
}

void AudioBuffer::fill(f32 value) {
    for (auto& s : data) s = value;
}

void AudioBuffer::fill_silence() {
    fill(0.0f);
}

Status AudioBuffer::mix_from(const AudioBuffer& src, f32 gain) {
    if (src.sample_rate != sample_rate || src.channels != channels || src.frame_count != frame_count) {
        return Status::invalid_argument("mix_from: buffer format mismatch", "audio_buffer");
    }
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] += src.data[i] * gain;
    }
    return {};
}

Status AudioBuffer::copy_from(const AudioBuffer& src) {
    if (src.sample_rate != sample_rate || src.channels != channels || src.frame_count != frame_count) {
        return Status::invalid_argument("copy_from: buffer format mismatch", "audio_buffer");
    }
    data = src.data;
    return {};
}

f64 AudioBuffer::duration_seconds() const {
    if (sample_rate <= 0) return 0.0;
    return static_cast<f64>(frame_count) / static_cast<f64>(sample_rate);
}

i64 AudioBuffer::total_samples() const {
    return static_cast<i64>(channels) * frame_count;
}

bool AudioBuffer::is_valid() const {
    return sample_rate > 0 && channels > 0 && frame_count > 0
        && static_cast<i64>(data.size()) == total_samples();
}

Result<AudioBuffer> AudioBuffer::create(i32 sr, i32 ch, i32 frames) {
    if (sr <= 0 || ch <= 0 || frames <= 0) {
        return Status::invalid_argument("create: invalid parameters", "audio_buffer");
    }
    return AudioBuffer(sr, ch, frames);
}

// 生成正弦波
void generate_sine(AudioBuffer& buf, f32 frequency, f32 amplitude, f32 phase) {
    const f64 two_pi = hola::math::two_pi;
    for (i32 f = 0; f < buf.frame_count; ++f) {
        f64 t = static_cast<f64>(f) / static_cast<f64>(buf.sample_rate);
        f32 val = amplitude * static_cast<f32>(std::sin(two_pi * frequency * t + phase));
        for (i32 c = 0; c < buf.channels; ++c) {
            buf.sample(f, c) = val;
        }
    }
}

// 生成白噪声 — xorshift64
void generate_white_noise(AudioBuffer& buf, f32 amplitude, u64 seed) {
    u64 state = seed;
    auto next = [&]() -> f64 {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        // 映射到 [-1, 1]
        return static_cast<f64>(state) / static_cast<f64>(UINT64_MAX) * 2.0 - 1.0;
    };
    for (i32 f = 0; f < buf.frame_count; ++f) {
        for (i32 c = 0; c < buf.channels; ++c) {
            buf.sample(f, c) = amplitude * static_cast<f32>(next());
        }
    }
}

} // namespace hola::audio
