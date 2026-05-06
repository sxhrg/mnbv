// hola/core/audio_buffer.h - 音频缓冲与采样格式
// 零外部依赖，提供交错存储的音频缓冲区及测试信号生成
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::audio {

using namespace hola;

class AudioBuffer {
public:
    AudioBuffer() = default;
    AudioBuffer(i32 sample_rate, i32 channels, i32 frame_count);

    // 采样访问（交错存储：ch0_s0, ch1_s0, ch0_s1, ch1_s1...）
    f32& sample(i32 frame, i32 channel);
    const f32& sample(i32 frame, i32 channel) const;

    // 填充
    void fill(f32 value);
    void fill_silence();

    // 混入：将 src 按 gain 混入当前缓冲区
    Status mix_from(const AudioBuffer& src, f32 gain = 1.0f);

    // 复制
    Status copy_from(const AudioBuffer& src);

    // 查询
    f64 duration_seconds() const;
    i64 total_samples() const;
    bool is_valid() const;

    // 静态工厂
    static Result<AudioBuffer> create(i32 sr, i32 ch, i32 frames);

    // 公开成员
    i32 sample_rate = 0;
    i32 channels = 0;
    i32 frame_count = 0;
    SampleFormat format = SampleFormat::F32;
    std::vector<f32> data;
};

// 生成正弦波（测试用）
void generate_sine(AudioBuffer& buf, f32 frequency, f32 amplitude = 1.0f, f32 phase = 0.0f);

// 生成白噪声
void generate_white_noise(AudioBuffer& buf, f32 amplitude = 1.0f, u64 seed = 12345);

} // namespace hola::audio
