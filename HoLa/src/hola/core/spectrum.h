// hola/core/spectrum.h - 频谱变换与谱图
// 自研FFT，零外部依赖
#pragma once

#include "hola/core/types.h"
#include <vector>
#include <span>

namespace hola::audio {

using namespace hola;

// 复数
struct Complex {
    f64 re = 0.0;
    f64 im = 0.0;

    Complex() = default;
    Complex(f64 r, f64 i) : re(r), im(i) {}

    Complex operator+(const Complex& o) const { return {re + o.re, im + o.im}; }
    Complex operator-(const Complex& o) const { return {re - o.re, im - o.im}; }
    Complex operator*(const Complex& o) const {
        return {re * o.re - im * o.im, re * o.im + im * o.re};
    }

    f64 magnitude() const;
    f64 phase() const;
    Complex conjugate() const { return {re, -im}; }
};

// 基2 FFT（输入长度必须是2的幂）
void fft(std::span<const f64> input, std::vector<Complex>& output);

// 逆FFT
void ifft(std::span<const Complex> input, std::vector<f64>& output);

// 幅度谱
void magnitude_spectrum(std::span<const Complex> fft_result, std::vector<f64>& magnitudes);

// 功率谱
void power_spectrum(std::span<const Complex> fft_result, std::vector<f64>& powers);

// 相位谱
void phase_spectrum(std::span<const Complex> fft_result, std::vector<f64>& phases);

// 窗函数
enum class WindowFunction : i32 {
    Rectangular,
    Hann,
    Hamming,
    Blackman,
};

// 应用窗函数
void apply_window(std::span<f64> data, WindowFunction win);

// 短时傅里叶变换
void stft(std::span<const f64> signal, i32 window_size, i32 hop_size,
          WindowFunction win, std::vector<std::vector<Complex>>& frames);

} // namespace hola::audio
