#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <complex>

namespace hola::algo {

// In-place radix-2 FFT (size must be power of 2)
void fft_complex(std::complex<f64>* data, i32 size);
void ifft_complex(std::complex<f64>* data, i32 size);

// Real-valued FFT (input real, output complex, size N -> N/2+1 complex values)
std::vector<std::complex<f64>> fft_real(const f64* data, i32 size);
std::vector<f64> ifft_real(const std::complex<f64>* data, i32 original_size);

// 2D FFT (for image processing)
void fft_2d(std::complex<f64>* data, i32 width, i32 height);
void ifft_2d(std::complex<f64>* data, i32 width, i32 height);

// Convolution via FFT (faster than direct for large kernels)
std::vector<f64> convolve_fft(const f64* signal, i32 signal_len, const f64* kernel, i32 kernel_len);

// Cross-correlation via FFT
std::vector<f64> correlate_fft(const f64* a, i32 a_len, const f64* b, i32 b_len);

// Power spectrum
std::vector<f64> power_spectrum(const f64* data, i32 size);

// Next power of 2
i32 next_power_of_2(i32 n);

} // namespace hola::algo
