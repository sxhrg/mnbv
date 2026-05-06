#include "hola/algo/fft.h"
#include <cmath>
#include <algorithm>

namespace hola::algo {

static constexpr f64 kPi = 3.14159265358979323846;

i32 next_power_of_2(i32 n) {
    if (n <= 1) return 1;
    i32 p = 1;
    while (p < n) p <<= 1;
    return p;
}

// Bit-reversal permutation
static void bit_reverse(std::complex<f64>* data, i32 size) {
    i32 j = 0;
    for (i32 i = 0; i < size - 1; ++i) {
        if (i < j) std::swap(data[i], data[j]);
        i32 m = size >> 1;
        while (m >= 1 && j >= m) {
            j -= m;
            m >>= 1;
        }
        j += m;
    }
}

void fft_complex(std::complex<f64>* data, i32 size) {
    if (size <= 1) return;

    bit_reverse(data, size);

    for (i32 len = 2; len <= size; len <<= 1) {
        f64 angle = -2.0 * kPi / static_cast<f64>(len);
        std::complex<f64> wn(std::cos(angle), std::sin(angle));
        for (i32 i = 0; i < size; i += len) {
            std::complex<f64> w(1.0, 0.0);
            for (i32 j = 0; j < len / 2; ++j) {
                std::complex<f64> u = data[i + j];
                std::complex<f64> t = w * data[i + j + len / 2];
                data[i + j] = u + t;
                data[i + j + len / 2] = u - t;
                w *= wn;
            }
        }
    }
}

void ifft_complex(std::complex<f64>* data, i32 size) {
    if (size <= 1) return;

    // Conjugate
    for (i32 i = 0; i < size; ++i) {
        data[i] = std::conj(data[i]);
    }

    fft_complex(data, size);

    // Conjugate and scale
    f64 inv = 1.0 / static_cast<f64>(size);
    for (i32 i = 0; i < size; ++i) {
        data[i] = std::conj(data[i]) * inv;
    }
}

std::vector<std::complex<f64>> fft_real(const f64* data, i32 size) {
    i32 n = next_power_of_2(size);
    std::vector<std::complex<f64>> c(n);
    for (i32 i = 0; i < size; ++i) {
        c[i] = std::complex<f64>(data[i], 0.0);
    }
    for (i32 i = size; i < n; ++i) {
        c[i] = std::complex<f64>(0.0, 0.0);
    }

    fft_complex(c.data(), n);

    // Return only N/2+1 values (the rest are conjugate symmetric)
    std::vector<std::complex<f64>> result(n / 2 + 1);
    for (i32 i = 0; i <= n / 2; ++i) {
        result[i] = c[i];
    }
    return result;
}

std::vector<f64> ifft_real(const std::complex<f64>* data, i32 original_size) {
    i32 n = next_power_of_2(original_size);
    std::vector<std::complex<f64>> c(n);

    // Reconstruct full spectrum from half
    i32 half = n / 2;
    for (i32 i = 0; i <= half; ++i) {
        c[i] = data[i];
    }
    for (i32 i = half + 1; i < n; ++i) {
        c[i] = std::conj(data[n - i]);
    }

    ifft_complex(c.data(), n);

    std::vector<f64> result(original_size);
    for (i32 i = 0; i < original_size; ++i) {
        result[i] = c[i].real();
    }
    return result;
}

void fft_2d(std::complex<f64>* data, i32 width, i32 height) {
    // FFT on each row
    for (i32 y = 0; y < height; ++y) {
        fft_complex(data + y * width, width);
    }

    // FFT on each column
    std::vector<std::complex<f64>> col(height);
    for (i32 x = 0; x < width; ++x) {
        for (i32 y = 0; y < height; ++y) {
            col[y] = data[y * width + x];
        }
        fft_complex(col.data(), height);
        for (i32 y = 0; y < height; ++y) {
            data[y * width + x] = col[y];
        }
    }
}

void ifft_2d(std::complex<f64>* data, i32 width, i32 height) {
    // IFFT on each row
    for (i32 y = 0; y < height; ++y) {
        ifft_complex(data + y * width, height);
    }

    // IFFT on each column
    std::vector<std::complex<f64>> col(height);
    for (i32 x = 0; x < width; ++x) {
        for (i32 y = 0; y < height; ++y) {
            col[y] = data[y * width + x];
        }
        ifft_complex(col.data(), height);
        for (i32 y = 0; y < height; ++y) {
            data[y * width + x] = col[y];
        }
    }
}

std::vector<f64> convolve_fft(const f64* signal, i32 signal_len, const f64* kernel, i32 kernel_len) {
    i32 out_len = signal_len + kernel_len - 1;
    i32 n = next_power_of_2(out_len);

    std::vector<std::complex<f64>> sa(n), ka(n);
    for (i32 i = 0; i < signal_len; ++i) sa[i] = {signal[i], 0.0};
    for (i32 i = 0; i < kernel_len; ++i) ka[i] = {kernel[i], 0.0};

    fft_complex(sa.data(), n);
    fft_complex(ka.data(), n);

    for (i32 i = 0; i < n; ++i) {
        sa[i] *= ka[i];
    }

    ifft_complex(sa.data(), n);

    std::vector<f64> result(out_len);
    for (i32 i = 0; i < out_len; ++i) {
        result[i] = sa[i].real();
    }
    return result;
}

std::vector<f64> correlate_fft(const f64* a, i32 a_len, const f64* b, i32 b_len) {
    i32 out_len = a_len + b_len - 1;
    i32 n = next_power_of_2(out_len);

    std::vector<std::complex<f64>> fa(n), fb(n);
    for (i32 i = 0; i < a_len; ++i) fa[i] = {a[i], 0.0};
    for (i32 i = 0; i < b_len; ++i) fb[i] = {b[i], 0.0};

    fft_complex(fa.data(), n);
    fft_complex(fb.data(), n);

    // Correlation = IFFT(conj(A) * B)
    for (i32 i = 0; i < n; ++i) {
        fa[i] = std::conj(fa[i]) * fb[i];
    }

    ifft_complex(fa.data(), n);

    std::vector<f64> result(out_len);
    for (i32 i = 0; i < out_len; ++i) {
        result[i] = fa[i].real();
    }
    return result;
}

std::vector<f64> power_spectrum(const f64* data, i32 size) {
    auto freq = fft_real(data, size);
    std::vector<f64> ps(freq.size());
    for (size_t i = 0; i < freq.size(); ++i) {
        ps[i] = std::norm(freq[i]); // |z|^2
    }
    return ps;
}

} // namespace hola::algo
