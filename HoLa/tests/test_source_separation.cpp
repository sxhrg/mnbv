// tests/test_source_separation.cpp - 对话隔离与源分离单元测试
#include "test_framework.h"
#include "hola/core/source_separation.h"
#include "hola/core/scalar_math.h"
#include <cmath>
#include <vector>
#include <numeric>

using namespace hola;
using namespace hola::audio;

// ---------------------------------------------------------------------------
// spectral_gate — 噪声被抑制
// ---------------------------------------------------------------------------

TEST(SpectralGate_SilenceStaysSilent) {
    // 全零输入 -> 全零输出
    std::vector<f64> input(1024, 0.0);
    std::vector<f64> output(1024, 999.0);
    SpectralGate params;
    params.threshold_db = -40.0;
    spectral_gate(std::span<const f64>(input), std::span<f64>(output), 48000, params);
    for (auto& v : output) {
        ASSERT_NEAR(v, 0.0, 1e-12);
    }
    return true;
}

TEST(SpectralGate_LoudSignalPassesThrough) {
    // 大幅度正弦信号应基本通过（门限 -60dB，信号幅度 1.0 = 0dB）
    const int N = 4096;
    std::vector<f64> input(N);
    for (int i = 0; i < N; ++i) {
        input[i] = std::sin(hola::math::two_pi * 440.0 * i / 48000.0);
    }
    std::vector<f64> output(N, 0.0);
    SpectralGate params;
    params.threshold_db = -60.0;
    params.attack_ms = 1.0;
    params.release_ms = 10.0;
    spectral_gate(std::span<const f64>(input), std::span<f64>(output), 48000, params);

    // 稳态部分（跳过前100采样的攻击期）应接近原始信号
    f64 max_diff = 0.0;
    for (int i = 200; i < N; ++i) {
        f64 diff = std::abs(output[i] - input[i]);
        if (diff > max_diff) max_diff = diff;
    }
    ASSERT_TRUE(max_diff < 0.1);
    return true;
}

TEST(SpectralGate_QuietNoiseAttenuated) {
    // 低幅度噪声（-80dB）应被门限（-40dB）衰减
    const int N = 4096;
    f64 noise_amp = 0.0001; // 约 -80dB
    std::vector<f64> input(N);
    u64 state = 54321;
    for (int i = 0; i < N; ++i) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        input[i] = noise_amp * (static_cast<f64>(state) / static_cast<f64>(UINT64_MAX) * 2.0 - 1.0);
    }
    std::vector<f64> output(N, 0.0);
    SpectralGate params;
    params.threshold_db = -40.0;
    params.attack_ms = 1.0;
    params.release_ms = 5.0;
    spectral_gate(std::span<const f64>(input), std::span<f64>(output), 48000, params);

    // 输出能量应小于输入能量
    f64 input_energy = 0.0, output_energy = 0.0;
    for (int i = 0; i < N; ++i) {
        input_energy += input[i] * input[i];
        output_energy += output[i] * output[i];
    }
    ASSERT_TRUE(output_energy < input_energy);
    return true;
}

// ---------------------------------------------------------------------------
// energy_vad — 静音/语音检测
// ---------------------------------------------------------------------------

TEST(EnergyVAD_AllSilence) {
    // 全零 -> 全部 false
    std::vector<f64> input(48000, 0.0);
    auto result = energy_vad(std::span<const f64>(input), 48000, 20, -40.0);
    // 48000 / (48000*20/1000) = 48000/960 = 50 帧
    ASSERT_EQ(static_cast<i32>(result.size()), 50);
    for (auto v : result) {
        ASSERT_TRUE(!v);
    }
    return true;
}

TEST(EnergyVAD_AllLoud) {
    // 大幅度正弦 -> 全部 true
    const int N = 48000;
    std::vector<f64> input(N);
    for (int i = 0; i < N; ++i) {
        input[i] = 0.5 * std::sin(hola::math::two_pi * 440.0 * i / 48000.0);
    }
    auto result = energy_vad(std::span<const f64>(input), 48000, 20, -40.0);
    ASSERT_EQ(static_cast<i32>(result.size()), 50);
    for (auto v : result) {
        ASSERT_TRUE(v);
    }
    return true;
}

TEST(EnergyVAD_MixedSignal) {
    // 前半段静音，后半段有信号
    const int N = 48000;
    std::vector<f64> input(N, 0.0);
    // 后半段填充正弦
    for (int i = N / 2; i < N; ++i) {
        input[i] = 0.5 * std::sin(hola::math::two_pi * 440.0 * i / 48000.0);
    }
    auto result = energy_vad(std::span<const f64>(input), 48000, 20, -40.0);
    ASSERT_EQ(static_cast<i32>(result.size()), 50);

    // 前25帧应为静音
    for (int i = 0; i < 25; ++i) {
        ASSERT_TRUE(!result[i]);
    }
    // 后25帧应为语音
    for (int i = 25; i < 50; ++i) {
        ASSERT_TRUE(result[i]);
    }
    return true;
}

TEST(EnergyVAD_EmptyInput) {
    std::vector<f64> input;
    auto result = energy_vad(std::span<const f64>(input), 48000, 20, -40.0);
    ASSERT_EQ(static_cast<i32>(result.size()), 0);
    return true;
}

TEST(EnergyVAD_ThresholdSensitivity) {
    // 低幅度信号，高门限 -> false，低门限 -> true
    const int N = 9600; // 200ms
    std::vector<f64> input(N);
    f64 amp = 0.01; // 约 -40dB
    for (int i = 0; i < N; ++i) {
        input[i] = amp * std::sin(hola::math::two_pi * 440.0 * i / 48000.0);
    }

    // 高门限 -20dB -> 应检测为静音
    auto high = energy_vad(std::span<const f64>(input), 48000, 20, -20.0);
    for (auto v : high) {
        ASSERT_TRUE(!v);
    }

    // 低门限 -60dB -> 应检测为语音
    auto low = energy_vad(std::span<const f64>(input), 48000, 20, -60.0);
    for (auto v : low) {
        ASSERT_TRUE(v);
    }
    return true;
}

// ---------------------------------------------------------------------------
// spectral_subtract — 频谱减法降噪
// ---------------------------------------------------------------------------

TEST(SpectralSubtract_RemoveNoise) {
    // 信号 = 正弦 + 噪声，噪声轮廓 = 纯噪声段
    // 减法后信号能量应更接近纯正弦
    const int N = 256;
    const int fft_size = 256;

    // 纯正弦
    std::vector<f64> sine(N);
    for (int i = 0; i < N; ++i) {
        sine[i] = std::sin(hola::math::two_pi * 8.0 * i / N);
    }

    // 噪声（确定性伪随机）
    std::vector<f64> noise(N);
    u64 state = 99999;
    for (int i = 0; i < N; ++i) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        noise[i] = 0.1 * (static_cast<f64>(state) / static_cast<f64>(UINT64_MAX) * 2.0 - 1.0);
    }

    // 混合信号
    std::vector<f64> mixed(N);
    for (int i = 0; i < N; ++i) {
        mixed[i] = sine[i] + noise[i];
    }

    // 频谱减法
    std::vector<f64> output(N, 0.0);
    spectral_subtract(std::span<const f64>(mixed), std::span<const f64>(noise),
                      std::span<f64>(output), fft_size);

    // 输出与纯正弦的误差应小于混合信号与纯正弦的误差
    f64 mixed_error = 0.0, output_error = 0.0;
    for (int i = 0; i < N; ++i) {
        f64 me = mixed[i] - sine[i];
        f64 oe = output[i] - sine[i];
        mixed_error += me * me;
        output_error += oe * oe;
    }
    ASSERT_TRUE(output_error < mixed_error);
    return true;
}

TEST(SpectralSubtract_ZeroNoise) {
    // 噪声轮廓为零 -> 输出应接近输入
    const int N = 128;
    std::vector<f64> signal(N);
    for (int i = 0; i < N; ++i) {
        signal[i] = std::sin(hola::math::two_pi * 4.0 * i / N);
    }
    std::vector<f64> noise(N, 0.0);
    std::vector<f64> output(N, 0.0);

    spectral_subtract(std::span<const f64>(signal), std::span<const f64>(noise),
                      std::span<f64>(output), N);

    for (int i = 0; i < N; ++i) {
        ASSERT_NEAR(output[i], signal[i], 1e-9);
    }
    return true;
}

TEST(SpectralSubtract_EmptySignal) {
    std::vector<f64> signal;
    std::vector<f64> noise(128, 0.0);
    std::vector<f64> output;
    // 不应崩溃
    spectral_subtract(std::span<const f64>(signal), std::span<const f64>(noise),
                      std::span<f64>(output), 128);
    return true;
}
