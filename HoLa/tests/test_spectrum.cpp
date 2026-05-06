// tests/test_spectrum.cpp - 频谱变换与谱图单元测试
#include "test_framework.h"
#include "hola/core/spectrum.h"
#include "hola/core/scalar_math.h"
#include <cmath>
#include <vector>

using namespace hola;
using namespace hola::audio;

// ---------------------------------------------------------------------------
// Complex 运算
// ---------------------------------------------------------------------------

TEST(Complex_Add) {
    Complex a(1.0, 2.0), b(3.0, 4.0);
    Complex c = a + b;
    ASSERT_NEAR(c.re, 4.0, 1e-12);
    ASSERT_NEAR(c.im, 6.0, 1e-12);
    return true;
}

TEST(Complex_Sub) {
    Complex a(5.0, 3.0), b(2.0, 1.0);
    Complex c = a - b;
    ASSERT_NEAR(c.re, 3.0, 1e-12);
    ASSERT_NEAR(c.im, 2.0, 1e-12);
    return true;
}

TEST(Complex_Mul) {
    Complex a(1.0, 2.0), b(3.0, 4.0);
    Complex c = a * b;
    // (1+2i)(3+4i) = 3+4i+6i+8i^2 = -5+10i
    ASSERT_NEAR(c.re, -5.0, 1e-12);
    ASSERT_NEAR(c.im, 10.0, 1e-12);
    return true;
}

TEST(Complex_Magnitude) {
    Complex a(3.0, 4.0);
    ASSERT_NEAR(a.magnitude(), 5.0, 1e-12);
    return true;
}

TEST(Complex_Phase) {
    Complex a(1.0, 1.0);
    ASSERT_NEAR(a.phase(), hola::math::pi / 4.0, 1e-12);
    return true;
}

TEST(Complex_Conjugate) {
    Complex a(3.0, -7.0);
    Complex c = a.conjugate();
    ASSERT_NEAR(c.re, 3.0, 1e-12);
    ASSERT_NEAR(c.im, 7.0, 1e-12);
    return true;
}

// ---------------------------------------------------------------------------
// FFT / IFFT 往返
// ---------------------------------------------------------------------------

TEST(FFT_IFFT_Roundtrip_DC) {
    // 全1信号
    std::vector<f64> input(8, 1.0);
    std::vector<Complex> freq;
    fft(std::span<const f64>(input), freq);

    // DC 分量应为 N
    ASSERT_NEAR(freq[0].re, 8.0, 1e-9);
    ASSERT_NEAR(freq[0].im, 0.0, 1e-9);

    // 逆变换恢复
    std::vector<f64> recovered;
    ifft(std::span<const Complex>(freq), recovered);
    for (size_t i = 0; i < input.size(); ++i) {
        ASSERT_NEAR(recovered[i], input[i], 1e-9);
    }
    return true;
}

TEST(FFT_IFFT_Roundtrip_Sine) {
    // 生成一个已知频率的正弦信号
    const size_t N = 256;
    std::vector<f64> input(N);
    for (size_t i = 0; i < N; ++i) {
        input[i] = std::sin(hola::math::two_pi * 4.0 * static_cast<f64>(i) / N);
    }

    std::vector<Complex> freq;
    fft(std::span<const f64>(input), freq);

    // 逆变换恢复
    std::vector<f64> recovered;
    ifft(std::span<const Complex>(freq), recovered);
    for (size_t i = 0; i < N; ++i) {
        ASSERT_NEAR(recovered[i], input[i], 1e-9);
    }
    return true;
}

TEST(FFT_IFFT_Roundtrip_Impulse) {
    // 脉冲信号
    std::vector<f64> input(16, 0.0);
    input[0] = 1.0;

    std::vector<Complex> freq;
    fft(std::span<const f64>(input), freq);

    // 脉冲的FFT应为全1（平坦频谱）
    for (size_t i = 0; i < freq.size(); ++i) {
        ASSERT_NEAR(freq[i].re, 1.0, 1e-9);
        ASSERT_NEAR(freq[i].im, 0.0, 1e-9);
    }

    std::vector<f64> recovered;
    ifft(std::span<const Complex>(freq), recovered);
    ASSERT_NEAR(recovered[0], 1.0, 1e-9);
    for (size_t i = 1; i < recovered.size(); ++i) {
        ASSERT_NEAR(recovered[i], 0.0, 1e-9);
    }
    return true;
}

TEST(FFT_SinePeak) {
    // 256点FFT，4周期正弦 -> bin 4 应有峰值
    const size_t N = 256;
    std::vector<f64> input(N);
    for (size_t i = 0; i < N; ++i) {
        input[i] = std::sin(hola::math::two_pi * 4.0 * static_cast<f64>(i) / N);
    }

    std::vector<Complex> freq;
    fft(std::span<const f64>(input), freq);

    std::vector<f64> mag;
    magnitude_spectrum(std::span<const Complex>(freq), mag);

    // bin 4 和 bin N-4 应有最大幅度
    f64 peak4 = mag[4];
    f64 peak_mirror = mag[N - 4];
    ASSERT_TRUE(peak4 > 100.0);       // N/2 = 128
    ASSERT_TRUE(peak_mirror > 100.0);

    // 其他 bin 应接近零
    for (size_t i = 1; i < N; ++i) {
        if (i == 4 || i == N - 4) continue;
        ASSERT_TRUE(mag[i] < 1e-6);
    }
    return true;
}

// ---------------------------------------------------------------------------
// magnitude / power / phase 谱
// ---------------------------------------------------------------------------

TEST(MagnitudeSpectrum_Basic) {
    std::vector<Complex> data = {{3.0, 4.0}, {0.0, 1.0}, {1.0, 0.0}};
    std::vector<f64> mag;
    magnitude_spectrum(std::span<const Complex>(data), mag);
    ASSERT_EQ(static_cast<i32>(mag.size()), 3);
    ASSERT_NEAR(mag[0], 5.0, 1e-12);
    ASSERT_NEAR(mag[1], 1.0, 1e-12);
    ASSERT_NEAR(mag[2], 1.0, 1e-12);
    return true;
}

TEST(PowerSpectrum_Basic) {
    std::vector<Complex> data = {{3.0, 4.0}, {1.0, 1.0}};
    std::vector<f64> pow;
    power_spectrum(std::span<const Complex>(data), pow);
    ASSERT_NEAR(pow[0], 25.0, 1e-12);
    ASSERT_NEAR(pow[1], 2.0, 1e-12);
    return true;
}

TEST(PhaseSpectrum_Basic) {
    std::vector<Complex> data = {{1.0, 0.0}, {0.0, 1.0}, {-1.0, 0.0}};
    std::vector<f64> ph;
    phase_spectrum(std::span<const Complex>(data), ph);
    ASSERT_NEAR(ph[0], 0.0, 1e-12);
    ASSERT_NEAR(ph[1], hola::math::half_pi, 1e-12);
    ASSERT_NEAR(ph[2], hola::math::pi, 1e-12);
    return true;
}

// ---------------------------------------------------------------------------
// 窗函数
// ---------------------------------------------------------------------------

TEST(Window_Rectangular) {
    std::vector<f64> data(8, 1.0);
    apply_window(std::span<f64>(data), WindowFunction::Rectangular);
    for (auto& v : data) {
        ASSERT_NEAR(v, 1.0, 1e-12);
    }
    return true;
}

TEST(Window_Hann_Endpoints) {
    std::vector<f64> data(64, 1.0);
    apply_window(std::span<f64>(data), WindowFunction::Hann);
    // Hann 窗端点为 0
    ASSERT_NEAR(data[0], 0.0, 1e-12);
    ASSERT_NEAR(data[63], 0.0, 1e-12);
    // 中间应接近 1
    ASSERT_TRUE(data[32] > 0.9);
    return true;
}

TEST(Window_Hamming_Endpoints) {
    std::vector<f64> data(64, 1.0);
    apply_window(std::span<f64>(data), WindowFunction::Hamming);
    // Hamming 窗端点为 0.08
    ASSERT_NEAR(data[0], 0.08, 1e-6);
    ASSERT_NEAR(data[63], 0.08, 1e-6);
    return true;
}

TEST(Window_Blackman_Endpoints) {
    std::vector<f64> data(64, 1.0);
    apply_window(std::span<f64>(data), WindowFunction::Blackman);
    // Blackman 窗端点接近 0
    ASSERT_NEAR(data[0], 0.0, 1e-6);
    ASSERT_NEAR(data[63], 0.0, 1e-6);
    return true;
}

TEST(Window_Hann_Symmetry) {
    std::vector<f64> data(128, 1.0);
    apply_window(std::span<f64>(data), WindowFunction::Hann);
    for (size_t i = 0; i < 64; ++i) {
        ASSERT_NEAR(data[i], data[127 - i], 1e-12);
    }
    return true;
}

// ---------------------------------------------------------------------------
// STFT
// ---------------------------------------------------------------------------

TEST(STFT_FrameCount) {
    // 1024 采样信号，窗口 256，hop 128 -> (1024-256)/128 + 1 = 7 帧
    std::vector<f64> signal(1024, 0.0);
    for (size_t i = 0; i < signal.size(); ++i) {
        signal[i] = std::sin(hola::math::two_pi * 10.0 * static_cast<f64>(i) / 1024.0);
    }

    std::vector<std::vector<Complex>> frames;
    stft(std::span<const f64>(signal), 256, 128, WindowFunction::Hann, frames);

    // 帧数 = floor((1024 - 256) / 128) + 1 = 7
    ASSERT_EQ(static_cast<i32>(frames.size()), 7);
    // 每帧 FFT 大小 = 256
    for (auto& f : frames) {
        ASSERT_EQ(static_cast<i32>(f.size()), 256);
    }
    return true;
}

TEST(STFT_EmptySignal) {
    std::vector<f64> signal;
    std::vector<std::vector<Complex>> frames;
    stft(std::span<const f64>(signal), 256, 128, WindowFunction::Hann, frames);
    ASSERT_EQ(static_cast<i32>(frames.size()), 0);
    return true;
}
