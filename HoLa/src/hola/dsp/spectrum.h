// hola/dsp/spectrum.h - FFT and spectral analysis
#pragma once

#include "hola/dsp/audio_buffer.h"
#include <vector>
#include <complex>

namespace hola::dsp {

// Radix-2 Cooley-Tukey FFT (size must be power of 2)
void fft(std::vector<std::complex<f64>>& data);
void ifft(std::vector<std::complex<f64>>& data);

std::vector<f32> compute_magnitude_spectrum(const f32* samples, i32 count);
std::vector<f32> compute_power_spectrum(const f32* samples, i32 count);

enum class WindowType { Rectangular, Hann, Hamming, Blackman };
std::vector<f32> create_window(WindowType type, i32 size);
void apply_window(f32* samples, const f32* window, i32 count);

struct SpectrogramParams {
    i32 fft_size = 2048;
    i32 hop_size = 512;
    WindowType window = WindowType::Hann;
};

struct Spectrogram {
    std::vector<std::vector<f32>> frames;
    i32 fft_size = 0;
    i32 hop_size = 0;
    i32 sample_rate = 0;

    f64 time_at_frame(i32 frame) const;
    f64 freq_at_bin(i32 bin) const;
};

// When channel < 0, mixes all input channels down to mono before analysis.
// A trailing partial hop is zero-padded into a final analysis frame.
Result<Spectrogram> compute_spectrogram(const AudioBuffer& buffer, i32 channel,
                                        const SpectrogramParams& params = {});

} // namespace hola::dsp
