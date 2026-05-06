// hola/core/source_separation.cpp - 对话隔离与源分离实现
#include "hola/core/source_separation.h"
#include "hola/core/spectrum.h"
#include "hola/core/scalar_math.h"
#include <cmath>
#include <algorithm>

namespace hola::audio {

// ============================================================================
// 辅助：线性 -> dB
// ============================================================================
static f64 to_db(f64 linear) {
    return linear > 1e-20 ? 20.0 * std::log10(linear) : -200.0;
}

// ============================================================================
// 频谱门限降噪
// ============================================================================
void spectral_gate(std::span<const f64> input, std::span<f64> output,
                   i32 sample_rate, const SpectralGate& params) {
    size_t n = input.size();
    if (n == 0) return;

    // 确保 output 大小匹配
    // 计算包络平滑系数
    f64 dt = 1.0 / static_cast<f64>(sample_rate);
    f64 attack_coeff  = 1.0 - std::exp(-dt / (params.attack_ms * 0.001));
    f64 release_coeff = 1.0 - std::exp(-dt / (params.release_ms * 0.001));

    // 线性门限
    f64 threshold_linear = std::pow(10.0, params.threshold_db / 20.0);

    f64 envelope = 0.0;

    for (size_t i = 0; i < n; ++i) {
        f64 abs_sample = std::abs(input[i]);

        // 包络跟踪
        if (abs_sample > envelope) {
            envelope += attack_coeff * (abs_sample - envelope);
        } else {
            envelope += release_coeff * (abs_sample - envelope);
        }

        // 门限判断：低于门限则衰减
        f64 gain = 1.0;
        if (envelope < threshold_linear) {
            // 平滑衰减：envelope/threshold 的比值作为增益
            gain = (threshold_linear > 1e-20) ? (envelope / threshold_linear) : 0.0;
            gain = gain * gain; // 二次衰减，更自然
        }

        output[i] = input[i] * gain;
    }
}

// ============================================================================
// 基于能量的 VAD
// ============================================================================
std::vector<bool> energy_vad(std::span<const f64> input, i32 sample_rate,
                             i32 frame_ms, f64 threshold_db) {
    std::vector<bool> result;
    if (input.empty() || sample_rate <= 0 || frame_ms <= 0) return result;

    i32 frame_samples = sample_rate * frame_ms / 1000;
    if (frame_samples <= 0) return result;

    size_t n = input.size();
    size_t num_frames = n / static_cast<size_t>(frame_samples);
    result.reserve(num_frames);

    for (size_t f = 0; f < num_frames; ++f) {
        size_t start = f * frame_samples;
        // 计算帧能量 (RMS -> dB)
        f64 sum_sq = 0.0;
        for (i32 i = 0; i < frame_samples; ++i) {
            f64 s = input[start + i];
            sum_sq += s * s;
        }
        f64 rms = std::sqrt(sum_sq / frame_samples);
        f64 rms_db = to_db(rms);

        result.push_back(rms_db >= threshold_db);
    }

    return result;
}

// ============================================================================
// 频谱减法降噪
// ============================================================================
void spectral_subtract(std::span<const f64> signal, std::span<const f64> noise_profile,
                       std::span<f64> output, i32 fft_size) {
    size_t n = signal.size();
    if (n == 0 || fft_size <= 0) return;

    size_t fft_n = static_cast<size_t>(fft_size);

    // 对噪声轮廓做 FFT 获取噪声幅度谱
    std::vector<f64> noise_padded(fft_n, 0.0);
    size_t noise_copy = std::min(noise_profile.size(), fft_n);
    for (size_t i = 0; i < noise_copy; ++i) {
        noise_padded[i] = noise_profile[i];
    }

    std::vector<Complex> noise_fft;
    fft(std::span<const f64>(noise_padded), noise_fft);

    std::vector<f64> noise_mag;
    magnitude_spectrum(std::span<const Complex>(noise_fft), noise_mag);

    // 分块处理信号
    size_t hop = fft_n;
    for (size_t start = 0; start < n; start += hop) {
        size_t block_len = std::min(hop, n - start);

        // 准备输入块（补零到 fft_size）
        std::vector<f64> block(fft_n, 0.0);
        for (size_t i = 0; i < block_len; ++i) {
            block[i] = signal[start + i];
        }

        // FFT
        std::vector<Complex> block_fft;
        fft(std::span<const f64>(block), block_fft);

        // 频谱减法：减去噪声幅度，保留相位
        for (size_t i = 0; i < block_fft.size(); ++i) {
            f64 mag = block_fft[i].magnitude();
            f64 ph  = block_fft[i].phase();

            f64 noise_m = (i < noise_mag.size()) ? noise_mag[i] : 0.0;
            f64 new_mag = mag - noise_m;
            if (new_mag < 0.0) new_mag = 0.0;

            block_fft[i] = Complex(new_mag * std::cos(ph), new_mag * std::sin(ph));
        }

        // IFFT
        std::vector<f64> recovered;
        ifft(std::span<const Complex>(block_fft), recovered);

        // 写回输出
        for (size_t i = 0; i < block_len; ++i) {
            output[start + i] = recovered[i];
        }
    }
}

} // namespace hola::audio
