// hola/core/spectrum.cpp - 频谱变换与谱图实现
#include "hola/core/spectrum.h"
#include "hola/core/scalar_math.h"
#include <cmath>
#include <algorithm>

namespace hola::audio {

f64 Complex::magnitude() const {
    return std::sqrt(re * re + im * im);
}

f64 Complex::phase() const {
    return std::atan2(im, re);
}

// ============================================================================
// 辅助：判断是否为2的幂
// ============================================================================
static bool is_power_of_two(size_t n) {
    return n > 0 && (n & (n - 1)) == 0;
}

// ============================================================================
// 递归 Cooley-Tukey 基2 FFT
// ============================================================================
static void fft_recursive(Complex* data, size_t n, bool inverse) {
    if (n <= 1) return;

    // 分奇偶
    size_t half = n / 2;
    std::vector<Complex> even(half), odd(half);
    for (size_t i = 0; i < half; ++i) {
        even[i] = data[2 * i];
        odd[i]  = data[2 * i + 1];
    }

    fft_recursive(even.data(), half, inverse);
    fft_recursive(odd.data(), half, inverse);

    f64 angle_sign = inverse ? 1.0 : -1.0;
    for (size_t k = 0; k < half; ++k) {
        f64 angle = angle_sign * hola::math::two_pi * static_cast<f64>(k) / static_cast<f64>(n);
        Complex w(std::cos(angle), std::sin(angle));
        Complex t = w * odd[k];
        data[k]        = even[k] + t;
        data[k + half] = even[k] - t;
    }
}

// ============================================================================
// FFT
// ============================================================================
void fft(std::span<const f64> input, std::vector<Complex>& output) {
    size_t n = input.size();
    output.resize(n);

    if (n == 0) return;

    // 如果不是2的幂，补零到下一个2的幂
    size_t fft_size = n;
    if (!is_power_of_two(n)) {
        fft_size = 1;
        while (fft_size < n) fft_size <<= 1;
        output.resize(fft_size);
    }

    for (size_t i = 0; i < n; ++i) {
        output[i] = Complex(input[i], 0.0);
    }
    for (size_t i = n; i < fft_size; ++i) {
        output[i] = Complex(0.0, 0.0);
    }

    fft_recursive(output.data(), fft_size, false);
}

// ============================================================================
// IFFT
// ============================================================================
void ifft(std::span<const Complex> input, std::vector<f64>& output) {
    size_t n = input.size();
    output.resize(n);

    if (n == 0) return;

    std::vector<Complex> work(input.begin(), input.end());
    fft_recursive(work.data(), n, true);

    f64 inv_n = 1.0 / static_cast<f64>(n);
    for (size_t i = 0; i < n; ++i) {
        output[i] = work[i].re * inv_n;
    }
}

// ============================================================================
// 幅度谱 / 功率谱 / 相位谱
// ============================================================================
void magnitude_spectrum(std::span<const Complex> fft_result, std::vector<f64>& magnitudes) {
    magnitudes.resize(fft_result.size());
    for (size_t i = 0; i < fft_result.size(); ++i) {
        magnitudes[i] = fft_result[i].magnitude();
    }
}

void power_spectrum(std::span<const Complex> fft_result, std::vector<f64>& powers) {
    powers.resize(fft_result.size());
    for (size_t i = 0; i < fft_result.size(); ++i) {
        f64 m = fft_result[i].magnitude();
        powers[i] = m * m;
    }
}

void phase_spectrum(std::span<const Complex> fft_result, std::vector<f64>& phases) {
    phases.resize(fft_result.size());
    for (size_t i = 0; i < fft_result.size(); ++i) {
        phases[i] = fft_result[i].phase();
    }
}

// ============================================================================
// 窗函数
// ============================================================================
void apply_window(std::span<f64> data, WindowFunction win) {
    size_t n = data.size();
    if (n == 0) return;

    const f64 pi = hola::math::pi;
    const f64 two_pi = hola::math::two_pi;

    switch (win) {
    case WindowFunction::Rectangular:
        break;
    case WindowFunction::Hann:
        for (size_t i = 0; i < n; ++i) {
            f64 w = 0.5 * (1.0 - std::cos(two_pi * static_cast<f64>(i) / static_cast<f64>(n - 1)));
            data[i] *= w;
        }
        break;
    case WindowFunction::Hamming:
        for (size_t i = 0; i < n; ++i) {
            f64 w = 0.54 - 0.46 * std::cos(two_pi * static_cast<f64>(i) / static_cast<f64>(n - 1));
            data[i] *= w;
        }
        break;
    case WindowFunction::Blackman:
        for (size_t i = 0; i < n; ++i) {
            f64 t = static_cast<f64>(i) / static_cast<f64>(n - 1);
            f64 w = 0.42 - 0.5 * std::cos(two_pi * t) + 0.08 * std::cos(2.0 * two_pi * t);
            data[i] *= w;
        }
        break;
    }
}

// ============================================================================
// STFT
// ============================================================================
void stft(std::span<const f64> signal, i32 window_size, i32 hop_size,
          WindowFunction win, std::vector<std::vector<Complex>>& frames) {
    frames.clear();
    i32 sig_len = static_cast<i32>(signal.size());
    if (sig_len == 0 || window_size <= 0 || hop_size <= 0) return;

    for (i32 start = 0; start + window_size <= sig_len; start += hop_size) {
        // 提取窗口并应用窗函数
        std::vector<f64> windowed(signal.begin() + start, signal.begin() + start + window_size);
        apply_window(std::span<f64>(windowed), win);

        // FFT
        std::vector<Complex> fft_out;
        fft(std::span<const f64>(windowed), fft_out);
        frames.push_back(std::move(fft_out));
    }
}

} // namespace hola::audio
