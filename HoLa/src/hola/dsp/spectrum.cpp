// hola/dsp/spectrum.cpp - FFT and spectral analysis implementation
#include "hola/dsp/spectrum.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::dsp {

using namespace hola;

static i32 next_power_of_2(i32 n) {
    i32 p = 1;
    while (p < n) p <<= 1;
    return p;
}

static std::vector<f32> extract_mono_samples(const AudioBuffer& buffer, i32 channel) {
    std::vector<f32> mono(static_cast<size_t>(std::max(0, buffer.sample_count())), 0.0f);
    if (buffer.channels() <= 0 || buffer.sample_count() <= 0) {
        return mono;
    }

    if (channel >= 0 && channel < buffer.channels()) {
        for (i32 frame = 0; frame < buffer.sample_count(); ++frame) {
            mono[static_cast<size_t>(frame)] = buffer.sample(channel, frame);
        }
        return mono;
    }

    const f64 inv_channels = 1.0 / static_cast<f64>(buffer.channels());
    for (i32 frame = 0; frame < buffer.sample_count(); ++frame) {
        f64 sum = 0.0;
        for (i32 ch = 0; ch < buffer.channels(); ++ch) {
            sum += buffer.sample(ch, frame);
        }
        mono[static_cast<size_t>(frame)] = static_cast<f32>(sum * inv_channels);
    }
    return mono;
}

// Bit-reversal permutation
static void bit_reverse(std::vector<std::complex<f64>>& data) {
    i32 n = static_cast<i32>(data.size());
    for (i32 i = 1, j = 0; i < n; ++i) {
        i32 bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) std::swap(data[i], data[j]);
    }
}

void fft(std::vector<std::complex<f64>>& data) {
    i32 n = static_cast<i32>(data.size());
    if (n <= 1) return;

    bit_reverse(data);

    for (i32 len = 2; len <= n; len <<= 1) {
        f64 angle = -algo::two_pi / len;
        std::complex<f64> wn(std::cos(angle), std::sin(angle));
        for (i32 i = 0; i < n; i += len) {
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

void ifft(std::vector<std::complex<f64>>& data) {
    // Conjugate, FFT, conjugate, divide by N
    for (auto& c : data) c = std::conj(c);
    fft(data);
    f64 inv_n = 1.0 / static_cast<f64>(data.size());
    for (auto& c : data) {
        c = std::conj(c);
        c *= inv_n;
    }
}

std::vector<f32> compute_magnitude_spectrum(const f32* samples, i32 count) {
    i32 n = next_power_of_2(count);
    std::vector<std::complex<f64>> buf(n, {0.0, 0.0});
    for (i32 i = 0; i < count; ++i) {
        buf[i] = {static_cast<f64>(samples[i]), 0.0};
    }
    fft(buf);

    i32 half = n / 2 + 1;
    std::vector<f32> mag(half);
    for (i32 i = 0; i < half; ++i) {
        mag[i] = static_cast<f32>(std::abs(buf[i]));
    }
    return mag;
}

std::vector<f32> compute_power_spectrum(const f32* samples, i32 count) {
    auto mag = compute_magnitude_spectrum(samples, count);
    for (auto& v : mag) v = v * v;
    return mag;
}

std::vector<f32> create_window(WindowType type, i32 size) {
    std::vector<f32> w(size);
    if (size <= 0) return w;

    f64 N = static_cast<f64>(size);
    for (i32 i = 0; i < size; ++i) {
        f64 n = static_cast<f64>(i);
        switch (type) {
            case WindowType::Rectangular:
                w[i] = 1.0f;
                break;
            case WindowType::Hann:
                w[i] = static_cast<f32>(0.5 * (1.0 - std::cos(algo::two_pi * n / (N - 1.0))));
                break;
            case WindowType::Hamming:
                w[i] = static_cast<f32>(0.54 - 0.46 * std::cos(algo::two_pi * n / (N - 1.0)));
                break;
            case WindowType::Blackman:
                w[i] = static_cast<f32>(0.42 - 0.5 * std::cos(algo::two_pi * n / (N - 1.0))
                                        + 0.08 * std::cos(2.0 * algo::two_pi * n / (N - 1.0)));
                break;
        }
    }
    return w;
}

void apply_window(f32* samples, const f32* window, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        samples[i] *= window[i];
    }
}

f64 Spectrogram::time_at_frame(i32 frame) const {
    if (sample_rate <= 0) return 0.0;
    return static_cast<f64>(frame) * hop_size / sample_rate;
}

f64 Spectrogram::freq_at_bin(i32 bin) const {
    if (fft_size <= 0) return 0.0;
    return static_cast<f64>(bin) * sample_rate / fft_size;
}

Result<Spectrogram> compute_spectrogram(const AudioBuffer& buffer, i32 channel,
                                        const SpectrogramParams& params) {
    if (buffer.channels() <= 0) {
        return Status::invalid_argument("Buffer has no channels", "dsp");
    }
    if (channel >= buffer.channels()) {
        return Status::invalid_argument("Invalid channel index", "dsp");
    }
    if (params.fft_size <= 0) {
        return Status::invalid_argument("FFT size must be positive", "dsp");
    }
    if (params.hop_size <= 0) {
        return Status::invalid_argument("Hop size must be positive", "dsp");
    }
    i32 fft_n = next_power_of_2(params.fft_size);
    i32 n = buffer.sample_count();
    if (n < fft_n) {
        return Status::invalid_argument("Buffer too short for FFT size", "dsp");
    }

    auto window = create_window(params.window, fft_n);
    i32 half = fft_n / 2 + 1;

    Spectrogram spec;
    spec.fft_size = fft_n;
    spec.hop_size = params.hop_size;
    spec.sample_rate = buffer.sample_rate();

    std::vector<f32> mono = extract_mono_samples(buffer, channel);
    auto append_frame = [&](i32 start) {
        std::vector<std::complex<f64>> frame(fft_n, {0.0, 0.0});
        const i32 available = std::max(0, std::min(fft_n, n - start));
        for (i32 i = 0; i < available; ++i) {
            frame[i] = {static_cast<f64>(mono[start + i]) * window[i], 0.0};
        }
        fft(frame);

        std::vector<f32> mag(half);
        for (i32 i = 0; i < half; ++i) {
            mag[i] = static_cast<f32>(std::abs(frame[i]));
        }
        spec.frames.push_back(std::move(mag));
    };

    i32 start = 0;
    for (; start + fft_n <= n; start += params.hop_size) {
        append_frame(start);
    }

    if (start < n) {
        append_frame(start);
    }

    return spec;
}

} // namespace hola::dsp
