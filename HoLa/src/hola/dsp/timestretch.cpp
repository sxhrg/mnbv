// hola/dsp/timestretch.cpp - phase vocoder time stretching and pitch shifting
#include "hola/dsp/timestretch.h"
#include "hola/dsp/resample.h"
#include "hola/dsp/spectrum.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <complex>

namespace hola::dsp {

using namespace hola;

static i32 next_pow2(i32 n) {
    i32 p = 1;
    while (p < n) p <<= 1;
    return p;
}

namespace {

Result<std::shared_ptr<AudioBuffer>> time_stretch_core(
    const AudioBuffer& input, f64 time_ratio, i32 fft_size, i32 hop_size)
{
    i32 ch = input.channels();
    i32 src_n = input.sample_count();
    i32 sr = input.sample_rate();

    if (ch <= 0 || src_n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid input buffer", "dsp");
    }
    if (time_ratio <= 0.0) {
        return Status::invalid_argument("Time ratio must be positive", "dsp");
    }
    if (fft_size < 4) {
        return Status::invalid_argument("FFT size too small", "dsp");
    }
    if (hop_size <= 0 || hop_size > fft_size) {
        return Status::invalid_argument("Invalid hop size", "dsp");
    }

    i32 fft_n = next_pow2(fft_size);
    i32 analysis_hop = hop_size;
    i32 synthesis_hop = std::max(1, static_cast<i32>(std::round(
        static_cast<f64>(analysis_hop) * time_ratio)));

    // Output length
    i32 num_frames = (src_n - fft_n) / analysis_hop + 1;
    if (num_frames <= 0) {
        return Status::invalid_argument("Input too short for given FFT/hop size", "dsp");
    }
    i32 dst_n = (num_frames - 1) * synthesis_hop + fft_n;

    auto output = AudioBuffer::create(ch, dst_n, sr);
    if (!output) {
        return Status::internal("Failed to allocate output buffer", "dsp");
    }

    auto window = create_window(WindowType::Hann, fft_n);

    // Compute window sum-of-squares for overlap-add normalization
    std::vector<f32> win_sum(dst_n, 0.0f);

    i32 half = fft_n / 2 + 1;

    // Process each channel independently
    for (i32 c = 0; c < ch; ++c) {
        // Extract mono channel
        std::vector<f32> mono(src_n);
        for (i32 i = 0; i < src_n; ++i) {
            mono[i] = input.sample(c, i);
        }

        // Phase accumulator
        std::vector<f64> prev_phase(half, 0.0);
        std::vector<f64> accum_phase(half, 0.0);

        // Output accumulator for this channel
        std::vector<f64> out_accum(dst_n, 0.0);
        std::vector<f64> win_accum(dst_n, 0.0);

        for (i32 frame = 0; frame < num_frames; ++frame) {
            i32 src_start = frame * analysis_hop;
            i32 dst_start = frame * synthesis_hop;

            // Window and FFT
            std::vector<std::complex<f64>> freq(fft_n, {0.0, 0.0});
            for (i32 i = 0; i < fft_n; ++i) {
                freq[i] = {static_cast<f64>(mono[src_start + i]) * window[i], 0.0};
            }
            fft(freq);

            // Phase vocoder processing
            for (i32 k = 0; k < half; ++k) {
                f64 mag = std::abs(freq[k]);
                f64 phase = std::arg(freq[k]);

                // Compute phase difference from previous frame
                f64 dp = phase - prev_phase[k];
                prev_phase[k] = phase;

                // Expected phase advance for this bin
                f64 expected = algo::two_pi * static_cast<f64>(k)
                    * static_cast<f64>(analysis_hop) / static_cast<f64>(fft_n);

                // Deviation from expected
                f64 deviation = dp - expected;

                // Wrap to [-pi, pi]
                deviation = deviation - std::round(deviation / algo::two_pi) * algo::two_pi;

                // True frequency deviation
                f64 true_freq = expected + deviation;

                // Scale phase advance by synthesis/analysis ratio
                f64 phase_advance = true_freq * static_cast<f64>(synthesis_hop)
                    / static_cast<f64>(analysis_hop);

                accum_phase[k] += phase_advance;

                // Reconstruct complex value
                freq[k] = std::polar(mag, accum_phase[k]);

                // Mirror for negative frequencies
                if (k > 0 && k < fft_n / 2) {
                    freq[fft_n - k] = std::conj(freq[k]);
                }
            }

            // IFFT
            ifft(freq);

            // Overlap-add with window
            for (i32 i = 0; i < fft_n; ++i) {
                i32 out_idx = dst_start + i;
                if (out_idx < dst_n) {
                    out_accum[out_idx] += freq[i].real() * window[i];
                    win_accum[out_idx] += static_cast<f64>(window[i]) * window[i];
                }
            }
        }

        // Normalize by window sum and write to output
        for (i32 i = 0; i < dst_n; ++i) {
            f32 val = 0.0f;
            if (win_accum[i] > 1e-8) {
                val = static_cast<f32>(out_accum[i] / win_accum[i]);
            }
            output->set_sample(c, i, val);
        }
    }

    return output;
}

} // namespace

Result<std::shared_ptr<AudioBuffer>> time_stretch(
    const AudioBuffer& input, const TimeStretchParams& params)
{
    if (std::abs(params.pitch_shift) < 1e-9) {
        return time_stretch_core(input, params.time_ratio, params.fft_size, params.hop_size);
    }

    const f64 pitch_ratio = std::pow(2.0, params.pitch_shift / 12.0);
    auto stretched = time_stretch_core(input,
                                       params.time_ratio * pitch_ratio,
                                       params.fft_size,
                                       params.hop_size);
    if (!stretched.ok()) {
        return stretched.error();
    }

    const i32 target_samples = std::max(1, static_cast<i32>(std::round(
        static_cast<f64>(input.sample_count()) * params.time_ratio)));
    const f64 resample_ratio_val = static_cast<f64>(target_samples)
        / static_cast<f64>(stretched.value()->sample_count());

    auto resampled = resample_ratio(*stretched.value(), resample_ratio_val, ResampleQuality::Sinc);
    if (!resampled.ok()) {
        return resampled.error();
    }

    return resampled;
}

Result<std::shared_ptr<AudioBuffer>> pitch_shift(
    const AudioBuffer& input, f64 semitones, i32 fft_size)
{
    if (input.channels() <= 0 || input.sample_count() <= 0) {
        return Status::invalid_argument("Invalid input buffer", "dsp");
    }

    TimeStretchParams ts_params;
    ts_params.time_ratio = 1.0;
    ts_params.pitch_shift = semitones;
    ts_params.fft_size = fft_size;
    ts_params.hop_size = fft_size / 4;
    return time_stretch(input, ts_params);
}

} // namespace hola::dsp
