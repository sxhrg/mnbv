// hola/core/source_separation.h - 对话隔离与源分离
// 最小可用的音频分离基元：频谱门限、VAD、频谱减法
#pragma once

#include "hola/core/types.h"
#include <vector>
#include <span>

namespace hola::audio {

using namespace hola;

// 频谱门限参数
struct SpectralGate {
    f64 threshold_db = -40.0;   // 门限（dB）
    f64 attack_ms    = 5.0;     // 包络攻击时间
    f64 release_ms   = 50.0;    // 包络释放时间
};

// 频谱门限降噪
void spectral_gate(std::span<const f64> input, std::span<f64> output,
                   i32 sample_rate, const SpectralGate& params);

// 基于能量的语音活动检测（VAD）
// 返回每帧是否为语音活动（true=语音，false=静音）
std::vector<bool> energy_vad(std::span<const f64> input, i32 sample_rate,
                             i32 frame_ms, f64 threshold_db);

// 频谱减法降噪
void spectral_subtract(std::span<const f64> signal, std::span<const f64> noise_profile,
                       std::span<f64> output, i32 fft_size);

} // namespace hola::audio
