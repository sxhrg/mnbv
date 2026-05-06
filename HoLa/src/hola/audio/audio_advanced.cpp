// hola/audio/audio_advanced.cpp - 高级音频处理实现
#include "hola/audio/audio_advanced.h"
#include "hola/algo/statistics.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <span>

namespace hola {

static constexpr f64 kPi = 3.14159265358979323846;
static constexpr f64 kTwoPi = 2.0 * kPi;
static constexpr f64 kLoudnessOffset = -0.691;
static constexpr i32 kPitchShifterBufferSize = 8192;

namespace {

f64 power_to_lufs(f64 power) {
    return power > 1e-30 ? kLoudnessOffset + 10.0 * std::log10(power) : -100.0;
}

f64 lufs_to_power(f64 lufs) {
    return std::pow(10.0, lufs / 10.0);
}

f64 mean_or_zero(const std::vector<f64>& values) {
    return values.empty() ? 0.0 : algo::mean(std::span<const f64>(values.data(), values.size()));
}

} // namespace

// ============================================================================
// FFT - Cooley-Tukey radix-2
// ============================================================================

FFT::FFT(i32 size) {
    set_size(size);
    build_window(WindowType::Hann);
}

FFT::~FFT() = default;

void FFT::set_size(i32 size) {
    i32 s = 1;
    while (s < size) s <<= 1;
    size_ = s;
    window_.resize(size_, 1.0f);
    work_buf_.resize(size_);
}

void FFT::build_window(WindowType type) {
    window_type_ = type;
    window_.resize(size_);
    f64 N = static_cast<f64>(size_);
    for (i32 i = 0; i < size_; ++i) {
        f64 n = static_cast<f64>(i);
        switch (type) {
        case WindowType::Rectangular:
            window_[i] = 1.0f;
            break;
        case WindowType::Hann:
            window_[i] = static_cast<f32>(0.5 * (1.0 - std::cos(kTwoPi * n / (N - 1.0))));
            break;
        case WindowType::Hamming:
            window_[i] = static_cast<f32>(0.54 - 0.46 * std::cos(kTwoPi * n / (N - 1.0)));
            break;
        case WindowType::Blackman:
            window_[i] = static_cast<f32>(
                0.42 - 0.5 * std::cos(kTwoPi * n / (N - 1.0))
                     + 0.08 * std::cos(2.0 * kTwoPi * n / (N - 1.0)));
            break;
        case WindowType::BlackmanHarris:
            window_[i] = static_cast<f32>(
                0.35875 - 0.48829 * std::cos(kTwoPi * n / (N - 1.0))
                        + 0.14128 * std::cos(2.0 * kTwoPi * n / (N - 1.0))
                        - 0.01168 * std::cos(3.0 * kTwoPi * n / (N - 1.0)));
            break;
        case WindowType::FlatTop:
            window_[i] = static_cast<f32>(
                0.21557895 - 0.41663158 * std::cos(kTwoPi * n / (N - 1.0))
                           + 0.27726316 * std::cos(2.0 * kTwoPi * n / (N - 1.0))
                           - 0.08357895 * std::cos(3.0 * kTwoPi * n / (N - 1.0))
                           + 0.00694737 * std::cos(4.0 * kTwoPi * n / (N - 1.0)));
            break;
        }
    }
}

void FFT::apply_window(const f32* input, f32* windowed, i32 count) const {
    i32 n = std::min(count, size_);
    for (i32 i = 0; i < n; ++i) {
        windowed[i] = input[i] * window_[i];
    }
    for (i32 i = n; i < size_; ++i) {
        windowed[i] = 0.0f;
    }
}

void FFT::bit_reverse_permutation(std::complex<f64>* data, i32 n) {
    i32 j = 0;
    for (i32 i = 0; i < n; ++i) {
        if (i < j) std::swap(data[i], data[j]);
        i32 m = n >> 1;
        while (m >= 1 && j >= m) {
            j -= m;
            m >>= 1;
        }
        j += m;
    }
}

void FFT::fft_radix2(std::complex<f64>* data, i32 n, bool inv) {
    bit_reverse_permutation(data, n);

    for (i32 len = 2; len <= n; len <<= 1) {
        f64 angle = (inv ? kTwoPi : -kTwoPi) / len;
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

    if (inv) {
        f64 inv_n = 1.0 / n;
        for (i32 i = 0; i < n; ++i) {
            data[i] *= inv_n;
        }
    }
}

void FFT::forward(const f32* time_domain, std::complex<f64>* freq_domain) {
    work_buf_.resize(size_);
    for (i32 i = 0; i < size_; ++i) {
        work_buf_[i] = std::complex<f64>(time_domain[i], 0.0);
    }
    fft_radix2(work_buf_.data(), size_, false);
    i32 bins = size_ / 2 + 1;
    for (i32 i = 0; i < bins; ++i) {
        freq_domain[i] = work_buf_[i];
    }
}

void FFT::inverse(const std::complex<f64>* freq_domain, f32* time_domain) {
    work_buf_.resize(size_);
    i32 bins = size_ / 2 + 1;
    for (i32 i = 0; i < bins; ++i) {
        work_buf_[i] = freq_domain[i];
    }
    for (i32 i = bins; i < size_; ++i) {
        work_buf_[i] = std::conj(work_buf_[size_ - i]);
    }
    fft_radix2(work_buf_.data(), size_, true);
    for (i32 i = 0; i < size_; ++i) {
        time_domain[i] = static_cast<f32>(work_buf_[i].real());
    }
}

void FFT::magnitude_db(const std::complex<f64>* freq_domain, f32* mag_db, i32 num_bins) const {
    for (i32 i = 0; i < num_bins; ++i) {
        f64 mag = std::abs(freq_domain[i]);
        mag_db[i] = static_cast<f32>(mag > 1e-20 ? 20.0 * std::log10(mag) : -200.0);
    }
}

void FFT::phase(const std::complex<f64>* freq_domain, f32* phase_out, i32 num_bins) const {
    for (i32 i = 0; i < num_bins; ++i) {
        phase_out[i] = static_cast<f32>(std::arg(freq_domain[i]));
    }
}
// ============================================================================
// SpectralAnalyzer
// ============================================================================

SpectralAnalyzer::SpectralAnalyzer() {
    set_fft_size(2048);
}

SpectralAnalyzer::~SpectralAnalyzer() = default;

void SpectralAnalyzer::set_fft_size(i32 size) {
    fft_.set_size(size);
    fft_size_ = fft_.size();
    fft_.build_window(WindowType::Hann);
    ring_buffer_.resize(static_cast<size_t>(fft_size_) * 2u, 0.0f);
    ring_write_pos_ = 0;
    samples_since_last_ = 0;
    i32 bins = fft_size_ / 2 + 1;
    spectrum_db_.assign(bins, -100.0f);
    peak_db_.assign(bins, -100.0f);
    peak_timer_.assign(bins, 0.0f);
}

void SpectralAnalyzer::set_overlap(f32 overlap) {
    overlap_ = std::max(0.0f, std::min(0.875f, overlap));
}

void SpectralAnalyzer::set_smoothing(f32 alpha) {
    smoothing_ = std::max(0.0f, std::min(0.99f, alpha));
}

void SpectralAnalyzer::set_peak_hold_time(f32 seconds) {
    peak_hold_time_ = std::max(0.0f, seconds);
}

void SpectralAnalyzer::push_samples(const f32* data, i32 num_samples) {
    i32 buf_size = static_cast<i32>(ring_buffer_.size());
    for (i32 i = 0; i < num_samples; ++i) {
        ring_buffer_[ring_write_pos_] = data[i];
        ring_write_pos_ = (ring_write_pos_ + 1) % buf_size;
    }
    samples_since_last_ += num_samples;
}

void SpectralAnalyzer::update() {
    i32 hop = static_cast<i32>(fft_size_ * (1.0f - overlap_));
    if (hop < 1) hop = 1;
    if (samples_since_last_ < hop) return;
    samples_since_last_ = 0;

    std::vector<f32> frame(fft_size_);
    i32 buf_size = static_cast<i32>(ring_buffer_.size());
    i32 start = (ring_write_pos_ - fft_size_ + buf_size) % buf_size;
    for (i32 i = 0; i < fft_size_; ++i) {
        frame[i] = ring_buffer_[(start + i) % buf_size];
    }

    std::vector<f32> windowed(fft_size_);
    fft_.apply_window(frame.data(), windowed.data(), fft_size_);

    i32 bins = fft_size_ / 2 + 1;
    std::vector<std::complex<f64>> freq(bins);
    fft_.forward(windowed.data(), freq.data());

    std::vector<f32> mag(bins);
    fft_.magnitude_db(freq.data(), mag.data(), bins);

    f32 dt = static_cast<f32>(hop) / sample_rate_;
    for (i32 i = 0; i < bins; ++i) {
        spectrum_db_[i] = smoothing_ * spectrum_db_[i] + (1.0f - smoothing_) * mag[i];
        if (mag[i] > peak_db_[i]) {
            peak_db_[i] = mag[i];
            peak_timer_[i] = peak_hold_time_;
        } else {
            peak_timer_[i] -= dt;
            if (peak_timer_[i] <= 0.0f) {
                peak_db_[i] -= 20.0f * dt;
                if (peak_db_[i] < spectrum_db_[i]) peak_db_[i] = spectrum_db_[i];
            }
        }
    }
}

f32 SpectralAnalyzer::band_energy(f32 freq_lo, f32 freq_hi) const {
    i32 bin_lo = fft_.freq_to_bin(freq_lo, sample_rate_);
    i32 bin_hi = fft_.freq_to_bin(freq_hi, sample_rate_);
    i32 bins = static_cast<i32>(spectrum_db_.size());
    bin_lo = std::max(0, std::min(bin_lo, bins - 1));
    bin_hi = std::max(bin_lo, std::min(bin_hi, bins - 1));
    if (bin_lo == bin_hi) return spectrum_db_[bin_lo];
    f64 sum = 0.0;
    for (i32 i = bin_lo; i <= bin_hi; ++i) {
        sum += std::pow(10.0, spectrum_db_[i] / 10.0);
    }
    return static_cast<f32>(10.0 * std::log10(sum / (bin_hi - bin_lo + 1)));
}
// ============================================================================
// NoiseGate
// ============================================================================

NoiseGate::NoiseGate() {
    sc_hpf_coeffs_ = fx::biquad_calc(fx::BiquadType::HighPass, 48000.0, sidechain_hpf_, 0.707, 0.0);
}

void NoiseGate::reset() {
    envelope_ = 0.0f;
    gain_ = 0.0f;
    hold_counter_ = 0;
    gain_reduction_db_ = 0.0f;
    sc_hpf_states_.clear();
    lookahead_buf_.clear();
    lookahead_pos_ = 0;
}

void NoiseGate::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_) return;
    if (num_channels <= 0) return;

    sc_hpf_coeffs_ = fx::biquad_calc(fx::BiquadType::HighPass,
                                      static_cast<f64>(sample_rate),
                                      static_cast<f64>(sidechain_hpf_), 0.707, 0.0);
    if (static_cast<i32>(sc_hpf_states_.size()) != num_channels) {
        sc_hpf_states_.assign(static_cast<size_t>(num_channels), fx::BiquadState{});
    }

    f32 threshold_lin = std::pow(10.0f, threshold_db_ / 20.0f);
    f32 range_lin = std::pow(10.0f, range_db_ / 20.0f);
    f32 attack_coeff = std::exp(-1.0f / (attack_ms_ * 0.001f * sample_rate));
    f32 release_coeff = std::exp(-1.0f / (release_ms_ * 0.001f * sample_rate));
    i32 hold_samples = static_cast<i32>(hold_ms_ * 0.001f * sample_rate);

    lookahead_samples_ = static_cast<i32>(lookahead_ms_ * 0.001f * sample_rate);
    if (lookahead_samples_ > 0) {
        const i32 lookahead_size = lookahead_samples_ * num_channels;
        if (static_cast<i32>(lookahead_buf_.size()) != lookahead_size) {
            lookahead_buf_.assign(lookahead_size, 0.0f);
            lookahead_pos_ = 0;
        }
    } else {
        lookahead_buf_.clear();
        lookahead_pos_ = 0;
    }

    i32 frames = num_samples / num_channels;
    for (i32 i = 0; i < frames; ++i) {
        f32 sc_level = 0.0f;
        for (i32 ch = 0; ch < num_channels; ++ch) {
            const f32 sidechain_sample = static_cast<f32>(
                sc_hpf_states_[static_cast<size_t>(ch)].process(
                    sc_hpf_coeffs_, buffer[i * num_channels + ch]));
            sc_level = std::max(sc_level, std::abs(sidechain_sample));
        }

        if (sc_level > envelope_)
            envelope_ = attack_coeff * envelope_ + (1.0f - attack_coeff) * sc_level;
        else
            envelope_ = release_coeff * envelope_ + (1.0f - release_coeff) * sc_level;

        f32 target_gain;
        if (envelope_ >= threshold_lin) {
            target_gain = 1.0f;
            hold_counter_ = hold_samples;
        } else if (hold_counter_ > 0) {
            target_gain = 1.0f;
            hold_counter_--;
        } else {
            target_gain = range_lin;
        }

        if (target_gain > gain_)
            gain_ += (1.0f - attack_coeff) * (target_gain - gain_);
        else
            gain_ += (1.0f - release_coeff) * (target_gain - gain_);

        for (i32 ch = 0; ch < num_channels; ++ch) {
            const i32 index = i * num_channels + ch;
            const f32 input_sample = buffer[index];
            if (lookahead_samples_ > 0) {
                const i32 delayed_index = lookahead_pos_ * num_channels + ch;
                const f32 delayed_sample = lookahead_buf_[delayed_index];
                lookahead_buf_[delayed_index] = input_sample;
                buffer[index] = delayed_sample * gain_;
            } else {
                buffer[index] = input_sample * gain_;
            }
        }

        if (lookahead_samples_ > 0) {
            lookahead_pos_ = (lookahead_pos_ + 1) % lookahead_samples_;
        }
    }

    gain_reduction_db_ = gain_ > 1e-10f ? 20.0f * std::log10(gain_) : -100.0f;
}
// ============================================================================
// SpectralDenoiser
// ============================================================================

SpectralDenoiser::SpectralDenoiser() : fft_(2048) {
    set_fft_size(2048);
}

void SpectralDenoiser::reset() {
    std::fill(overlap_buf_.begin(), overlap_buf_.end(), 0.0f);
    std::fill(input_buf_.begin(), input_buf_.end(), 0.0f);
    channel_count_ = 0;
    input_pos_ = 0;
}

void SpectralDenoiser::set_fft_size(i32 size) {
    fft_.set_size(size);
    const i32 normalized_size = fft_.size();
    const bool geometry_changed = (fft_size_ != normalized_size);
    fft_size_ = normalized_size;
    fft_.build_window(WindowType::Hann);
    hop_size_ = fft_size_ / 4;
    overlap_buf_.clear();
    input_buf_.clear();
    channel_count_ = 0;
    input_pos_ = 0;
    if (geometry_changed) {
        clear_noise_profile();
    }
}

void SpectralDenoiser::clear_noise_profile() {
    noise_profile_.clear();
    noise_profile_channels_ = 0;
}

void SpectralDenoiser::learn_noise_profile(const f32* noise_samples, i32 num_samples, i32 sample_rate) {
    learn_noise_profile(noise_samples, num_samples, 1, sample_rate);
}

void SpectralDenoiser::learn_noise_profile(const f32* noise_samples,
                                           i32 num_samples,
                                           i32 num_channels,
                                           i32 sample_rate) {
    (void)sample_rate;
    if (noise_samples == nullptr || num_samples <= 0 || num_channels <= 0) {
        clear_noise_profile();
        return;
    }
    if ((num_samples % num_channels) != 0) {
        clear_noise_profile();
        return;
    }

    i32 bins = fft_size_ / 2 + 1;
    i32 frames = num_samples / num_channels;
    if (frames < fft_size_) {
        clear_noise_profile();
        return;
    }

    noise_profile_.assign(static_cast<size_t>(bins) * static_cast<size_t>(num_channels), 0.0);
    noise_profile_channels_ = num_channels;
    i32 num_frames = 0;

    std::vector<f32> channel_input(fft_size_);
    std::vector<f32> windowed(fft_size_);
    std::vector<std::complex<f64>> freq(bins);

    for (i32 offset = 0; offset + fft_size_ <= frames; offset += hop_size_) {
        for (i32 ch = 0; ch < num_channels; ++ch) {
            for (i32 i = 0; i < fft_size_; ++i) {
                channel_input[static_cast<size_t>(i)] =
                    noise_samples[static_cast<size_t>(offset + i) *
                                      static_cast<size_t>(num_channels) +
                                  static_cast<size_t>(ch)];
            }

            fft_.apply_window(channel_input.data(), windowed.data(), fft_size_);
            fft_.forward(windowed.data(), freq.data());

            auto* profile =
                noise_profile_.data() + static_cast<size_t>(ch) * static_cast<size_t>(bins);
            for (i32 i = 0; i < bins; ++i) {
                f64 mag = std::abs(freq[i]);
                profile[i] += mag * mag;
            }
        }
        num_frames++;
    }

    if (num_frames > 0) {
        for (f64& value : noise_profile_) {
            value /= num_frames;
        }
    } else {
        clear_noise_profile();
    }
}

void SpectralDenoiser::process_stream(const f32* input,
                                      i32 num_samples,
                                      std::vector<f32>& output,
                                      i32 num_channels,
                                      i32 sample_rate,
                                      bool final_block) {
    output.clear();
    (void)sample_rate;
    if (num_channels <= 0) {
        if (final_block) {
            reset();
        }
        return;
    }

    const i32 frames = (input != nullptr && num_samples > 0) ? (num_samples / num_channels) : 0;
    if (!enabled_ || noise_profile_.empty()) {
        if (input != nullptr && frames > 0) {
            output.assign(input, input + static_cast<size_t>(frames) * static_cast<size_t>(num_channels));
        }
        if (final_block) {
            reset();
        }
        return;
    }

    i32 bins = fft_size_ / 2 + 1;
    const size_t profile_stride = static_cast<size_t>(bins);
    const i32 profile_channels = noise_profile_channels_ > 0 ? noise_profile_channels_ : 1;
    const size_t channel_stride = static_cast<size_t>(fft_size_);

    if (channel_count_ != num_channels ||
        overlap_buf_.size() != channel_stride * static_cast<size_t>(num_channels) ||
        input_buf_.size() != channel_stride * static_cast<size_t>(num_channels)) {
        overlap_buf_.assign(channel_stride * static_cast<size_t>(num_channels), 0.0f);
        input_buf_.assign(channel_stride * static_cast<size_t>(num_channels), 0.0f);
        channel_count_ = num_channels;
        input_pos_ = 0;
    }

    auto process_ready_frame = [&](i32 output_frames) {
        if (output_frames <= 0) {
            return;
        }
        std::vector<f32> windowed(fft_size_);
        std::vector<std::complex<f64>> freq(bins);
        std::vector<f32> time_output(fft_size_);

        for (i32 ch = 0; ch < num_channels; ++ch) {
            auto* channel_input =
                input_buf_.data() + static_cast<size_t>(ch) * channel_stride;
            auto* channel_overlap =
                overlap_buf_.data() + static_cast<size_t>(ch) * channel_stride;
            const size_t profile_channel =
                profile_channels == num_channels ? static_cast<size_t>(ch) : 0;
            const auto* profile =
                noise_profile_.data() + profile_channel * profile_stride;

            fft_.apply_window(channel_input, windowed.data(), fft_size_);
            fft_.forward(windowed.data(), freq.data());

            // Spectral subtraction + Wiener filter
            f64 noise_floor_lin = std::pow(10.0, noise_floor_db_ / 20.0);
            for (i32 i = 0; i < bins; ++i) {
                f64 power = std::norm(freq[i]);
                f64 noise_power = profile[i] * oversubtraction_;
                f64 gain = 1.0;
                if (power > 1e-30) {
                    f64 snr = power / (power + noise_power * reduction_);
                    gain = std::max(snr, noise_floor_lin);
                }
                freq[i] *= gain;
            }

            fft_.inverse(freq.data(), time_output.data());

            for (i32 i = 0; i < fft_size_; ++i) {
                channel_overlap[i] += time_output[i];
            }
        }

        const size_t write_start = output.size();
        output.resize(write_start +
                      static_cast<size_t>(output_frames) * static_cast<size_t>(num_channels));
        for (i32 i = 0; i < output_frames; ++i) {
            for (i32 ch = 0; ch < num_channels; ++ch) {
                output[write_start +
                       static_cast<size_t>(i) * static_cast<size_t>(num_channels) +
                       static_cast<size_t>(ch)] =
                    overlap_buf_[static_cast<size_t>(ch) * channel_stride +
                                 static_cast<size_t>(i)];
            }
        }

        for (i32 ch = 0; ch < num_channels; ++ch) {
            auto* channel_overlap =
                overlap_buf_.data() + static_cast<size_t>(ch) * channel_stride;
            auto* channel_input =
                input_buf_.data() + static_cast<size_t>(ch) * channel_stride;

            std::memmove(channel_overlap, channel_overlap + hop_size_,
                         sizeof(f32) * (fft_size_ - hop_size_));
            std::memset(channel_overlap + fft_size_ - hop_size_, 0,
                        sizeof(f32) * hop_size_);

            std::memmove(channel_input, channel_input + hop_size_,
                         sizeof(f32) * (fft_size_ - hop_size_));
        }
        input_pos_ = fft_size_ - hop_size_;
    };

    for (i32 s = 0; s < frames; ++s) {
        for (i32 ch = 0; ch < num_channels; ++ch) {
            input_buf_[static_cast<size_t>(ch) * channel_stride +
                       static_cast<size_t>(input_pos_)] = input[s * num_channels + ch];
        }
        input_pos_++;

        if (input_pos_ >= fft_size_) {
            process_ready_frame(hop_size_);
        }
    }

    if (final_block) {
        i32 pending_frames = input_pos_;
        while (pending_frames > 0) {
            while (input_pos_ < fft_size_) {
                for (i32 ch = 0; ch < num_channels; ++ch) {
                    input_buf_[static_cast<size_t>(ch) * channel_stride +
                               static_cast<size_t>(input_pos_)] = 0.0f;
                }
                input_pos_++;
            }
            const i32 frames_to_output = std::min(hop_size_, pending_frames);
            process_ready_frame(frames_to_output);
            pending_frames -= frames_to_output;
        }
        reset();
    }
}

void SpectralDenoiser::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (buffer == nullptr || num_samples <= 0 || num_channels <= 0) {
        return;
    }

    std::vector<f32> output;
    process_stream(buffer, num_samples, output, num_channels, sample_rate, true);
    const size_t produced_samples =
        std::min(output.size(),
                 static_cast<size_t>(num_samples / num_channels) *
                     static_cast<size_t>(num_channels));
    std::copy_n(output.begin(), produced_samples, buffer);
}

// ============================================================================
// DeEsser
// ============================================================================

DeEsser::DeEsser() {
    f64 center = (freq_low_ + freq_high_) * 0.5;
    f64 q = center / (freq_high_ - freq_low_);
    bp_coeffs_ = fx::biquad_calc(fx::BiquadType::BandPass, 48000.0, center, q, 0.0);
}

void DeEsser::reset() {
    envelope_ = 0.0f;
    current_reduction_db_ = 0.0f;
    for (auto& state : bp_states_) {
        state.reset();
    }
    channel_count_ = 0;
}

void DeEsser::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_) return;
    if (num_channels <= 0) return;

    if (channel_count_ != num_channels) {
        bp_states_.assign(static_cast<size_t>(num_channels), fx::BiquadState{});
        channel_count_ = num_channels;
    }

    // Update bandpass filter for sibilance detection
    f64 center = (freq_low_ + freq_high_) * 0.5;
    f64 q = center / (freq_high_ - freq_low_);
    bp_coeffs_ = fx::biquad_calc(fx::BiquadType::BandPass,
                                  static_cast<f64>(sample_rate), center, q, 0.0);

    f32 threshold_lin = std::pow(10.0f, threshold_db_ / 20.0f);
    f32 max_reduction_lin = std::pow(10.0f, max_reduction_db_ / 20.0f);

    // Smooth envelope follower coefficients
    f32 attack_coeff = std::exp(-1.0f / (0.001f * sample_rate));   // 1ms attack
    f32 release_coeff = std::exp(-1.0f / (0.050f * sample_rate));  // 50ms release

    i32 frames = num_samples / num_channels;
    std::vector<f32> bandpassed(static_cast<size_t>(num_channels), 0.0f);
    for (i32 i = 0; i < frames; ++i) {
        // Extract sibilance band
        f32 sibilance_level = 0.0f;
        for (i32 ch = 0; ch < num_channels; ++ch) {
            const f32 input_sample = buffer[i * num_channels + ch];
            bandpassed[static_cast<size_t>(ch)] =
                static_cast<f32>(bp_states_[static_cast<size_t>(ch)].process(bp_coeffs_,
                                                                             input_sample));
            sibilance_level = std::max(sibilance_level,
                                       std::abs(bandpassed[static_cast<size_t>(ch)]));
        }

        // Envelope follower
        if (sibilance_level > envelope_)
            envelope_ = attack_coeff * envelope_ + (1.0f - attack_coeff) * sibilance_level;
        else
            envelope_ = release_coeff * envelope_ + (1.0f - release_coeff) * sibilance_level;

        // Compute gain reduction
        f32 gain = 1.0f;
        if (envelope_ > threshold_lin) {
            f32 over = envelope_ / threshold_lin;
            f32 reduction = 1.0f / over;
            gain = std::max(reduction, max_reduction_lin);
        }

        if (listen_mode_) {
            // Output only the sibilance band (for monitoring)
            for (i32 ch = 0; ch < num_channels; ++ch) {
                buffer[i * num_channels + ch] = bandpassed[static_cast<size_t>(ch)];
            }
        } else {
            // Apply gain reduction to full signal
            for (i32 ch = 0; ch < num_channels; ++ch) {
                buffer[i * num_channels + ch] *= gain;
            }
        }
    }

    current_reduction_db_ = 20.0f * std::log10(std::max(0.0001f,
        envelope_ > std::pow(10.0f, threshold_db_ / 20.0f)
            ? std::max(std::pow(10.0f, threshold_db_ / 20.0f) / envelope_, max_reduction_lin)
            : 1.0f));
}

// ============================================================================
// PitchShifter - PSOLA
// ============================================================================

PitchShifter::PitchShifter() {
    input_buf_.resize(kPitchShifterBufferSize, 0.0f);
    output_buf_.resize(kPitchShifterBufferSize, 0.0f);
}

f64 PitchShifter::pitch_ratio() const {
    return std::pow(2.0, (semitones_ + cents_ / 100.0) / 12.0);
}

void PitchShifter::reset() {
    std::fill(input_buf_.begin(), input_buf_.end(), 0.0f);
    std::fill(output_buf_.begin(), output_buf_.end(), 0.0f);
    channel_count_ = 0;
    input_pos_ = 0;
    output_phase_ = 0.0;
}

void PitchShifter::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_) return;
    (void)sample_rate;
    if (num_channels <= 0) return;

    f64 ratio = pitch_ratio();
    if (std::abs(ratio - 1.0) < 0.001) return;  // No shift needed

    const i32 safe_grain_size = std::max(4, grain_size_);
    if (channel_count_ != num_channels) {
        input_buf_.assign(static_cast<size_t>(kPitchShifterBufferSize) *
                              static_cast<size_t>(num_channels),
                          0.0f);
        output_buf_.assign(static_cast<size_t>(kPitchShifterBufferSize) *
                               static_cast<size_t>(num_channels),
                           0.0f);
        channel_count_ = num_channels;
        input_pos_ = 0;
        output_phase_ = 0.0;
    }

    i32 frames = num_samples / num_channels;
    const i32 buf_size = static_cast<i32>(
        input_buf_.size() / static_cast<size_t>(channel_count_));

    for (i32 i = 0; i < frames; ++i) {
        const i32 write_idx = input_pos_ % buf_size;
        for (i32 ch = 0; ch < num_channels; ++ch) {
            input_buf_[static_cast<size_t>(ch) * static_cast<size_t>(buf_size) +
                       static_cast<size_t>(write_idx)] = buffer[i * num_channels + ch];
        }
        input_pos_++;
    }

    std::vector<f32> window(static_cast<size_t>(safe_grain_size));

    // Hann window for grains
    for (i32 i = 0; i < safe_grain_size; ++i) {
        f64 t = static_cast<f64>(i) / (safe_grain_size - 1);
        window[static_cast<size_t>(i)] = static_cast<f32>(0.5 * (1.0 - std::cos(kTwoPi * t)));
    }

    i32 overlap_samples = std::clamp(static_cast<i32>(safe_grain_size * overlap_ratio_),
                                     0,
                                     safe_grain_size - 1);
    i32 hop_out = std::max(1, safe_grain_size - overlap_samples);
    i32 num_grains = (frames + hop_out - 1) / hop_out;

    for (i32 ch = 0; ch < num_channels; ++ch) {
        std::vector<f32> result(frames, 0.0f);
        const f32* channel_input =
            input_buf_.data() + static_cast<size_t>(ch) * static_cast<size_t>(buf_size);

        for (i32 g = 0; g < num_grains; ++g) {
            i32 out_pos = g * hop_out;
            // Source position in input (shifted by pitch ratio)
            f64 src_pos = out_pos * ratio;
            i32 src_start = static_cast<i32>(src_pos) % buf_size;

            for (i32 i = 0; i < safe_grain_size; ++i) {
                i32 idx = (src_start + i) % buf_size;
                f32 sample = channel_input[idx] * window[static_cast<size_t>(i)];
                i32 out_idx = out_pos + i;
                if (out_idx < frames) {
                    result[out_idx] += sample;
                }
            }
        }

        for (i32 i = 0; i < frames; ++i) {
            buffer[i * num_channels + ch] = result[i];
        }
    }
}

// ============================================================================
// TimeStretcher - WSOLA
// ============================================================================

TimeStretcher::TimeStretcher() = default;
TimeStretcher::~TimeStretcher() = default;

void TimeStretcher::reset() {}

i32 TimeStretcher::find_best_overlap(const f32* input, i32 input_len,
                                      const f32* prev_tail, i32 overlap_len,
                                      i32 search_range) {
    // Cross-correlation to find best overlap position
    f64 best_corr = -1e30;
    i32 best_offset = 0;

    for (i32 offset = -search_range; offset <= search_range; ++offset) {
        f64 corr = 0.0;
        f64 norm_a = 0.0;
        f64 norm_b = 0.0;
        for (i32 i = 0; i < overlap_len; ++i) {
            i32 idx = offset + i;
            if (idx < 0 || idx >= input_len) continue;
            f64 a = prev_tail[i];
            f64 b = input[idx];
            corr += a * b;
            norm_a += a * a;
            norm_b += b * b;
        }
        f64 denom = std::sqrt(norm_a * norm_b);
        if (denom > 1e-20) corr /= denom;
        if (corr > best_corr) {
            best_corr = corr;
            best_offset = offset;
        }
    }
    return best_offset;
}

void TimeStretcher::process(const f32* input, i32 input_samples,
                             std::vector<f32>& output, i32 num_channels) {
    if (input == nullptr || input_samples <= 0 || num_channels <= 0) {
        output.clear();
        return;
    }

    if (std::abs(ratio_ - 1.0) < 0.001) {
        output.assign(input, input + input_samples * num_channels);
        return;
    }

    const i32 safe_grain_size = std::max(4, grain_size_);
    i32 input_frames = input_samples;
    i32 output_frames = std::max(1, static_cast<i32>(std::llround(
        static_cast<f64>(input_frames) * ratio_)));
    i32 overlap_len = std::clamp(static_cast<i32>(safe_grain_size * overlap_ratio_),
                                 0,
                                 safe_grain_size - 1);
    i32 hop_in = std::max(1, safe_grain_size - overlap_len);
    i32 hop_out = static_cast<i32>(hop_in * ratio_);
    if (hop_out < 1) hop_out = 1;
    i32 search_range = hop_in / 4;

    output.assign(output_frames * num_channels, 0.0f);

    // Hann window for crossfade
    std::vector<f32> window(static_cast<size_t>(overlap_len), 1.0f);
    if (overlap_len > 1) {
        for (i32 i = 0; i < overlap_len; ++i) {
            f64 t = static_cast<f64>(i) / (overlap_len - 1);
            window[static_cast<size_t>(i)] =
                static_cast<f32>(0.5 * (1.0 - std::cos(kTwoPi * t)));
        }
    }

    for (i32 ch = 0; ch < num_channels; ++ch) {
        std::vector<f32> channel_in(input_frames);
        for (i32 i = 0; i < input_frames; ++i) {
            channel_in[i] = input[i * num_channels + ch];
        }

        std::vector<f32> channel_out(output_frames, 0.0f);
        std::vector<f32> prev_tail(overlap_len, 0.0f);

        f64 read_pos = 0.0;
        i32 write_pos = 0;

        while (write_pos < output_frames &&
               static_cast<i32>(read_pos) + safe_grain_size <= input_frames) {
            i32 src = static_cast<i32>(read_pos);

            i32 best_off = 0;
            if (write_pos > 0 && overlap_len > 0) {
                best_off = find_best_overlap(channel_in.data() + src, input_frames - src,
                                             prev_tail.data(), overlap_len, search_range);
            }
            src += best_off;
            if (src < 0) src = 0;
            if (src + safe_grain_size > input_frames) break;

            for (i32 i = 0; i < overlap_len && (write_pos + i) < output_frames; ++i) {
                if (overlap_len > 1) {
                    f32 fade_in = window[static_cast<size_t>(i)];
                    f32 fade_out = 1.0f - fade_in;
                    channel_out[write_pos + i] = channel_out[write_pos + i] * fade_out
                                               + channel_in[src + i] * fade_in;
                } else {
                    channel_out[write_pos + i] = channel_in[src + i];
                }
            }

            for (i32 i = overlap_len; i < safe_grain_size && (write_pos + i) < output_frames; ++i) {
                channel_out[write_pos + i] = channel_in[src + i];
            }

            i32 tail_start = safe_grain_size - overlap_len;
            for (i32 i = 0; i < overlap_len; ++i) {
                prev_tail[i] = channel_in[src + tail_start + i];
            }

            read_pos += hop_in;
            write_pos += hop_out;
        }

        for (i32 i = 0; i < output_frames; ++i) {
            output[i * num_channels + ch] = channel_out[i];
        }
    }
}

// ============================================================================
// LoudnessAnalyzer - EBU R128 K-weighted loudness
// ============================================================================

LoudnessAnalyzer::LoudnessAnalyzer() {
    set_sample_rate(48000);
}

LoudnessAnalyzer::~LoudnessAnalyzer() = default;

void LoudnessAnalyzer::set_sample_rate(i32 rate) {
    sample_rate_ = rate;
    block_size_ = rate / 10;  // 100ms blocks
    update_k_weight_coeffs();
    reset();
}

void LoudnessAnalyzer::update_k_weight_coeffs() {
    // Stage 1: Pre-filter (high shelf +4dB at ~1681 Hz)
    // Coefficients from ITU-R BS.1770-4
    f64 fs = static_cast<f64>(sample_rate_);

    // Pre-filter: high-frequency shelving
    f64 Vh = std::pow(10.0, 4.0 / 20.0);  // +4 dB
    f64 Vb = std::pow(Vh, 0.4996667741545416);
    f64 fc_pre = 1681.974450955533;
    f64 Q_pre = 0.7071752369554196;
    f64 K = std::tan(kPi * fc_pre / fs);
    f64 K2 = K * K;

    f64 a0 = 1.0 + K / (Q_pre * Vb) + K2;
    pre_filter_.b0 = (Vh + Vb * K / Q_pre + K2) / a0;
    pre_filter_.b1 = 2.0 * (K2 - Vh) / a0;
    pre_filter_.b2 = (Vh - Vb * K / Q_pre + K2) / a0;
    pre_filter_.a0 = 1.0;
    pre_filter_.a1 = 2.0 * (K2 - 1.0) / a0;
    pre_filter_.a2 = (1.0 - K / (Q_pre * Vb) + K2) / a0;

    // Stage 2: RLB (Revised Low-frequency B-weighting) high-pass
    f64 fc_rlb = 38.13547087602444;
    f64 Q_rlb = 0.5003270373238773;
    f64 Kr = std::tan(kPi * fc_rlb / fs);
    f64 Kr2 = Kr * Kr;

    f64 a0r = 1.0 + Kr / Q_rlb + Kr2;
    rlb_filter_.b0 = 1.0 / a0r;
    rlb_filter_.b1 = -2.0 / a0r;
    rlb_filter_.b2 = 1.0 / a0r;
    rlb_filter_.a0 = 1.0;
    rlb_filter_.a1 = 2.0 * (Kr2 - 1.0) / a0r;
    rlb_filter_.a2 = (1.0 - Kr / Q_rlb + Kr2) / a0r;
}

void LoudnessAnalyzer::ensure_channel_state(i32 num_channels) {
    if (channel_count_ == num_channels &&
        pre_states_.size() == static_cast<size_t>(num_channels) &&
        rlb_states_.size() == static_cast<size_t>(num_channels) &&
        block_sums_.size() == static_cast<size_t>(num_channels)) {
        return;
    }

    channel_count_ = num_channels;
    pre_states_.assign(static_cast<size_t>(num_channels), fx::BiquadState{});
    rlb_states_.assign(static_cast<size_t>(num_channels), fx::BiquadState{});
    block_sums_.assign(static_cast<size_t>(num_channels), 0.0);
}

void LoudnessAnalyzer::reset() {
    blocks_.clear();
    momentary_buf_.clear();
    short_term_buf_.clear();
    channel_count_ = 0;
    pre_states_.clear();
    rlb_states_.clear();
    block_sums_.clear();
    block_sample_count_ = 0;
    momentary_lufs_ = -100.0;
    short_term_lufs_ = -100.0;
    integrated_lufs_ = -100.0;
    loudness_range_ = 0.0;
    true_peak_dbtp_ = -100.0;
}

void LoudnessAnalyzer::push_samples(const f32* data, i32 num_samples, i32 num_channels) {
    if (data == nullptr || num_samples <= 0 || num_channels <= 0) {
        return;
    }

    if (channel_count_ != 0 && channel_count_ != num_channels) {
        reset();
    }
    ensure_channel_state(num_channels);
    i32 frames = num_samples / num_channels;

    for (i32 i = 0; i < frames; ++i) {
        // True peak detection (sample-level approximation)
        f64 peak = 0.0;
        for (i32 ch = 0; ch < num_channels; ++ch) {
            const f64 sample = data[i * num_channels + ch];
            peak = std::max(peak, std::abs(sample));

            f64 weighted = pre_states_[static_cast<size_t>(ch)].process(pre_filter_, sample);
            weighted = rlb_states_[static_cast<size_t>(ch)].process(rlb_filter_, weighted);
            block_sums_[static_cast<size_t>(ch)] += weighted * weighted;
        }
        f64 peak_db = peak > 1e-20 ? 20.0 * std::log10(peak) : -100.0;
        if (peak_db > true_peak_dbtp_) true_peak_dbtp_ = peak_db;
        block_sample_count_++;

        if (block_sample_count_ >= block_size_) {
            finish_block();
        }
    }
}

void LoudnessAnalyzer::finish_block() {
    if (block_sample_count_ == 0 || block_sums_.empty()) return;

    // Mean square for this 100ms block
    f64 block_power = 0.0;
    for (f64 channel_sum : block_sums_) {
        block_power += channel_sum / block_sample_count_;
    }
    f64 block_lufs = power_to_lufs(block_power);

    blocks_.push_back({block_lufs});

    // Momentary loudness (400ms = 4 blocks)
    momentary_buf_.push_back(block_power);
    if (static_cast<i32>(momentary_buf_.size()) > 4) {
        momentary_buf_.erase(momentary_buf_.begin());
    }
    momentary_lufs_ = power_to_lufs(mean_or_zero(momentary_buf_));

    // Short-term loudness (3s = 30 blocks)
    short_term_buf_.push_back(block_power);
    if (static_cast<i32>(short_term_buf_.size()) > 30) {
        short_term_buf_.erase(short_term_buf_.begin());
    }
    short_term_lufs_ = power_to_lufs(mean_or_zero(short_term_buf_));

    // Update integrated loudness
    compute_integrated();

    std::fill(block_sums_.begin(), block_sums_.end(), 0.0);
    block_sample_count_ = 0;
}

void LoudnessAnalyzer::compute_integrated() {
    if (blocks_.empty()) return;

    // EBU R128 gated measurement
    // Pass 1: absolute gate at -70 LUFS
    std::vector<f64> abs_gated_powers;
    abs_gated_powers.reserve(blocks_.size());
    for (auto& b : blocks_) {
        if (b.loudness > -70.0) {
            abs_gated_powers.push_back(lufs_to_power(b.loudness));
        }
    }
    if (abs_gated_powers.empty()) { integrated_lufs_ = -100.0; loudness_range_ = 0.0; return; }

    f64 gate1_lufs = power_to_lufs(algo::mean(
        std::span<const f64>(abs_gated_powers.data(), abs_gated_powers.size())));

    // Pass 2: relative gate at (gate1 - 10) LUFS
    f64 relative_gate = gate1_lufs - 10.0;
    std::vector<f64> rel_gated_powers;
    std::vector<f64> rel_gated_loudness;
    rel_gated_powers.reserve(blocks_.size());
    rel_gated_loudness.reserve(blocks_.size());
    for (auto& b : blocks_) {
        if (b.loudness > relative_gate) {
            rel_gated_powers.push_back(lufs_to_power(b.loudness));
            rel_gated_loudness.push_back(b.loudness);
        }
    }
    if (rel_gated_powers.empty()) { integrated_lufs_ = -100.0; loudness_range_ = 0.0; return; }

    integrated_lufs_ = power_to_lufs(algo::mean(
        std::span<const f64>(rel_gated_powers.data(), rel_gated_powers.size())));

    // Loudness Range (LRA) - simplified: difference between 10th and 95th percentile
    if (rel_gated_loudness.size() >= 2) {
        std::span<const f64> gated_loudness(rel_gated_loudness.data(), rel_gated_loudness.size());
        loudness_range_ = algo::percentile(gated_loudness, 0.95) -
                          algo::percentile(gated_loudness, 0.10);
    } else {
        loudness_range_ = 0.0;
    }
}

// ============================================================================
// LoudnessNormalizer
// ============================================================================

LoudnessNormalizer::LoudnessNormalizer() = default;
LoudnessNormalizer::~LoudnessNormalizer() = default;

void LoudnessNormalizer::set_standard(LoudnessStandard s) {
    standard_ = s;
    switch (s) {
    case LoudnessStandard::EBU_R128:    target_lufs_ = -23.0; break;
    case LoudnessStandard::ATSC_A85:    target_lufs_ = -24.0; break;
    case LoudnessStandard::YouTube:     target_lufs_ = -14.0; break;
    case LoudnessStandard::Spotify:     target_lufs_ = -14.0; break;
    case LoudnessStandard::AppleMusic:  target_lufs_ = -16.0; break;
    case LoudnessStandard::Custom:      break;
    }
}

void LoudnessNormalizer::normalize(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    // Pass 1: Measure integrated loudness
    LoudnessAnalyzer analyzer;
    analyzer.set_sample_rate(sample_rate);
    analyzer.push_samples(buffer, num_samples, num_channels);

    f64 current_lufs = analyzer.integrated_lufs();
    if (current_lufs < -70.0) {
        applied_gain_db_ = 0.0;
        return;  // Too quiet to measure
    }

    // Calculate required gain
    f64 gain_db = target_lufs_ - current_lufs;
    f64 gain_lin = std::pow(10.0, gain_db / 20.0);

    // Pass 2: Apply gain and check true peak
    i32 frames = num_samples / num_channels;
    f64 max_peak = 0.0;
    for (i32 i = 0; i < frames * num_channels; ++i) {
        f64 val = buffer[i] * gain_lin;
        f64 abs_val = std::abs(val);
        if (abs_val > max_peak) max_peak = abs_val;
    }

    // Check if true peak limit would be exceeded
    f64 peak_db = max_peak > 1e-20 ? 20.0 * std::log10(max_peak) : -100.0;
    if (peak_db > true_peak_limit_) {
        // Reduce gain to meet true peak limit
        f64 peak_reduction = true_peak_limit_ - peak_db;
        gain_db += peak_reduction;
        gain_lin = std::pow(10.0, gain_db / 20.0);
    }

    // Apply final gain
    for (i32 i = 0; i < frames * num_channels; ++i) {
        buffer[i] = static_cast<f32>(buffer[i] * gain_lin);
    }

    applied_gain_db_ = gain_db;
}

// ============================================================================
// SpatialAudio - Surround / Ambisonics / Binaural
// ============================================================================

SpatialAudio::SpatialAudio() {
    hrtf_state_.delay_buf_l.resize(256, 0.0f);
    hrtf_state_.delay_buf_r.resize(256, 0.0f);
    hrtf_state_.delay_pos = 0;
}

SpatialAudio::~SpatialAudio() = default;

void SpatialAudio::reset() {
    std::fill(hrtf_state_.delay_buf_l.begin(), hrtf_state_.delay_buf_l.end(), 0.0f);
    std::fill(hrtf_state_.delay_buf_r.begin(), hrtf_state_.delay_buf_r.end(), 0.0f);
    hrtf_state_.delay_pos = 0;
    hrtf_state_.head_shadow_l.reset();
    hrtf_state_.head_shadow_r.reset();
}

f32 SpatialAudio::distance_attenuation(f32 distance) const {
    if (distance <= 1.0f) return 1.0f;
    return 1.0f / distance;
}

void SpatialAudio::process(const f32* mono_input, f32* output, i32 num_samples, i32 sample_rate) {
    switch (mode_) {
    case SpatialMode::Stereo: {
        f32 az_rad = position_.azimuth * static_cast<f32>(kPi) / 180.0f;
        f32 pan = std::sin(az_rad);
        f32 angle = (pan + 1.0f) * 0.25f * static_cast<f32>(kPi);
        f32 gain_l = std::cos(angle) * distance_attenuation(position_.distance);
        f32 gain_r = std::sin(angle) * distance_attenuation(position_.distance);
        for (i32 i = 0; i < num_samples; ++i) {
            output[i * 2] = mono_input[i] * gain_l;
            output[i * 2 + 1] = mono_input[i] * gain_r;
        }
        break;
    }
    case SpatialMode::Surround_5_1: {
        f32 az = position_.azimuth;
        f32 dist_gain = distance_attenuation(position_.distance);
        f32 az_rad = az * static_cast<f32>(kPi) / 180.0f;
        f32 cos_az = std::cos(az_rad);
        f32 sin_az = std::sin(az_rad);
        f32 gain_c = std::max(0.0f, cos_az) * dist_gain;
        f32 gain_l = std::max(0.0f, cos_az * 0.5f - sin_az * 0.5f) * dist_gain;
        f32 gain_r = std::max(0.0f, cos_az * 0.5f + sin_az * 0.5f) * dist_gain;
        f32 gain_ls = std::max(0.0f, -cos_az * 0.5f - sin_az * 0.5f) * dist_gain;
        f32 gain_rs = std::max(0.0f, -cos_az * 0.5f + sin_az * 0.5f) * dist_gain;
        f32 gain_lfe = 0.1f * dist_gain;
        for (i32 i = 0; i < num_samples; ++i) {
            f32 s = mono_input[i];
            output[i * 6 + 0] = s * gain_l;
            output[i * 6 + 1] = s * gain_r;
            output[i * 6 + 2] = s * gain_c;
            output[i * 6 + 3] = s * gain_lfe;
            output[i * 6 + 4] = s * gain_ls;
            output[i * 6 + 5] = s * gain_rs;
        }
        break;
    }
    case SpatialMode::Surround_7_1: {
        f32 az_rad = position_.azimuth * static_cast<f32>(kPi) / 180.0f;
        f32 dist_gain = distance_attenuation(position_.distance);
        f32 cos_az = std::cos(az_rad);
        f32 sin_az = std::sin(az_rad);
        f32 gain_c = std::max(0.0f, cos_az) * dist_gain;
        f32 gain_l = std::max(0.0f, cos_az * 0.5f - sin_az * 0.5f) * dist_gain;
        f32 gain_r = std::max(0.0f, cos_az * 0.5f + sin_az * 0.5f) * dist_gain;
        f32 gain_ls = std::max(0.0f, -sin_az * 0.7f) * dist_gain;
        f32 gain_rs = std::max(0.0f, sin_az * 0.7f) * dist_gain;
        f32 gain_lb = std::max(0.0f, -cos_az * 0.5f - sin_az * 0.3f) * dist_gain;
        f32 gain_rb = std::max(0.0f, -cos_az * 0.5f + sin_az * 0.3f) * dist_gain;
        f32 gain_lfe = 0.1f * dist_gain;
        for (i32 i = 0; i < num_samples; ++i) {
            f32 s = mono_input[i];
            output[i * 8 + 0] = s * gain_l;
            output[i * 8 + 1] = s * gain_r;
            output[i * 8 + 2] = s * gain_c;
            output[i * 8 + 3] = s * gain_lfe;
            output[i * 8 + 4] = s * gain_ls;
            output[i * 8 + 5] = s * gain_rs;
            output[i * 8 + 6] = s * gain_lb;
            output[i * 8 + 7] = s * gain_rb;
        }
        break;
    }
    case SpatialMode::Ambisonics_FOA: {
        encode_ambisonics(mono_input, output, num_samples, position_);
        break;
    }
    case SpatialMode::Binaural: {
        render_binaural(mono_input, output, num_samples, sample_rate, position_);
        break;
    }
    }
}
void SpatialAudio::encode_ambisonics(const f32* mono_input, f32* wxyz_output,
                                      i32 num_samples, const SpatialPosition& pos) {
    f32 az_rad = pos.azimuth * static_cast<f32>(kPi) / 180.0f;
    f32 el_rad = pos.elevation * static_cast<f32>(kPi) / 180.0f;
    f32 dist_gain = distance_attenuation(pos.distance);

    f32 cos_az = std::cos(az_rad);
    f32 sin_az = std::sin(az_rad);
    f32 cos_el = std::cos(el_rad);
    f32 sin_el = std::sin(el_rad);

    // ACN channel ordering, SN3D normalization
    f32 w_coeff = 0.707107f * dist_gain;
    f32 y_coeff = sin_az * cos_el * dist_gain;
    f32 z_coeff = sin_el * dist_gain;
    f32 x_coeff = cos_az * cos_el * dist_gain;

    for (i32 i = 0; i < num_samples; ++i) {
        f32 s = mono_input[i];
        wxyz_output[i * 4 + 0] = s * w_coeff;
        wxyz_output[i * 4 + 1] = s * y_coeff;
        wxyz_output[i * 4 + 2] = s * z_coeff;
        wxyz_output[i * 4 + 3] = s * x_coeff;
    }
}

void SpatialAudio::decode_ambisonics(const f32* wxyz_input, f32* speaker_output,
                                      i32 num_samples, SpatialMode target_layout) {
    struct SpeakerPos { f32 az, el; };

    std::vector<SpeakerPos> speakers;
    switch (target_layout) {
    case SpatialMode::Stereo:
        speakers = {{-30, 0}, {30, 0}};
        break;
    case SpatialMode::Surround_5_1:
        speakers = {{-30, 0}, {30, 0}, {0, 0}, {0, 0}, {-110, 0}, {110, 0}};
        break;
    case SpatialMode::Surround_7_1:
        speakers = {{-30, 0}, {30, 0}, {0, 0}, {0, 0}, {-90, 0}, {90, 0}, {-135, 0}, {135, 0}};
        break;
    default:
        speakers = {{-30, 0}, {30, 0}};
        break;
    }

    i32 num_spk = static_cast<i32>(speakers.size());

    for (i32 i = 0; i < num_samples; ++i) {
        f32 w = wxyz_input[i * 4 + 0];
        f32 y = wxyz_input[i * 4 + 1];
        f32 z = wxyz_input[i * 4 + 2];
        f32 x = wxyz_input[i * 4 + 3];

        for (i32 s = 0; s < num_spk; ++s) {
            f32 az_rad = speakers[s].az * static_cast<f32>(kPi) / 180.0f;
            f32 el_rad = speakers[s].el * static_cast<f32>(kPi) / 180.0f;

            f32 sig = w * 0.707107f
                    + x * std::cos(az_rad) * std::cos(el_rad)
                    + y * std::sin(az_rad) * std::cos(el_rad)
                    + z * std::sin(el_rad);

            speaker_output[i * num_spk + s] = sig;
        }
    }
}

void SpatialAudio::render_binaural(const f32* mono_input, f32* stereo_output,
                                    i32 num_samples, i32 sample_rate,
                                    const SpatialPosition& pos) {
    f32 az_rad = pos.azimuth * static_cast<f32>(kPi) / 180.0f;
    f32 dist_gain = distance_attenuation(pos.distance);

    // Head radius ~8.75cm, speed of sound ~343 m/s
    f64 head_radius = 0.0875;
    f64 speed_of_sound = 343.0;

    // ITD: Woodworth formula
    f64 itd_seconds = (head_radius / speed_of_sound) * (std::sin(std::abs(az_rad)) + std::abs(az_rad));
    i32 itd_samples = static_cast<i32>(itd_seconds * sample_rate + 0.5);
    i32 max_delay = static_cast<i32>(hrtf_state_.delay_buf_l.size()) - 1;
    itd_samples = std::min(itd_samples, max_delay);

    f32 ild_factor = 1.0f - 0.4f * std::abs(std::sin(az_rad));

    f64 shadow_freq = 4000.0 + 8000.0 * (1.0 - std::abs(std::sin(az_rad)));
    fx::BiquadCoeffs shadow_coeffs = fx::biquad_calc(
        fx::BiquadType::LowPass, static_cast<f64>(sample_rate), shadow_freq, 0.707, 0.0);

    bool source_on_right = (pos.azimuth > 0.0f);
    i32 delay_near = 0;
    i32 delay_far = itd_samples;
    i32 buf_size = static_cast<i32>(hrtf_state_.delay_buf_l.size());

    for (i32 i = 0; i < num_samples; ++i) {
        f32 s = mono_input[i] * dist_gain;

        hrtf_state_.delay_buf_l[hrtf_state_.delay_pos] = s;
        hrtf_state_.delay_buf_r[hrtf_state_.delay_pos] = s;

        i32 near_idx = (hrtf_state_.delay_pos - delay_near + buf_size) % buf_size;
        i32 far_idx = (hrtf_state_.delay_pos - delay_far + buf_size) % buf_size;

        f32 near_sample, far_sample;
        if (source_on_right) {
            near_sample = hrtf_state_.delay_buf_r[near_idx];
            far_sample = hrtf_state_.delay_buf_l[far_idx] * ild_factor;
            far_sample = static_cast<f32>(hrtf_state_.head_shadow_l.process(shadow_coeffs, far_sample));
            stereo_output[i * 2 + 0] = far_sample;
            stereo_output[i * 2 + 1] = near_sample;
        } else {
            near_sample = hrtf_state_.delay_buf_l[near_idx];
            far_sample = hrtf_state_.delay_buf_r[far_idx] * ild_factor;
            far_sample = static_cast<f32>(hrtf_state_.head_shadow_r.process(shadow_coeffs, far_sample));
            stereo_output[i * 2 + 0] = near_sample;
            stereo_output[i * 2 + 1] = far_sample;
        }

        hrtf_state_.delay_pos = (hrtf_state_.delay_pos + 1) % buf_size;
    }
}
// ============================================================================
// ADRAligner - Cross-correlation based dialogue alignment
// ============================================================================

ADRAligner::ADRAligner() = default;
ADRAligner::~ADRAligner() = default;

void ADRAligner::set_reference(const f32* data, i32 num_samples, i32 sample_rate) {
    reference_.assign(data, data + num_samples);
    ref_sample_rate_ = sample_rate;
}

i32 ADRAligner::cross_correlate_offset(const f32* ref, i32 ref_len,
                                        const f32* input, i32 input_len,
                                        i32 max_offset, f64& out_correlation) {
    // Normalized cross-correlation to find time offset
    f64 best_corr = -1.0;
    i32 best_offset = 0;

    // Pre-compute reference energy
    f64 ref_energy = 0.0;
    for (i32 i = 0; i < ref_len; ++i) {
        ref_energy += ref[i] * ref[i];
    }
    if (ref_energy < 1e-20) {
        out_correlation = 0.0;
        return 0;
    }

    // Search over offset range
    for (i32 offset = -max_offset; offset <= max_offset; ++offset) {
        f64 corr = 0.0;
        f64 input_energy = 0.0;
        i32 overlap_count = 0;

        for (i32 i = 0; i < ref_len; ++i) {
            i32 j = i + offset;
            if (j < 0 || j >= input_len) continue;
            corr += ref[i] * input[j];
            input_energy += input[j] * input[j];
            overlap_count++;
        }

        if (overlap_count < ref_len / 4) continue;  // Too little overlap

        f64 denom = std::sqrt(ref_energy * input_energy);
        if (denom > 1e-20) {
            f64 norm_corr = corr / denom;
            if (norm_corr > best_corr) {
                best_corr = norm_corr;
                best_offset = offset;
            }
        }
    }

    out_correlation = best_corr;
    return best_offset;
}

ADRAligner::AlignResult ADRAligner::align(const f32* replacement, i32 num_samples, i32 sample_rate) {
    AlignResult result;
    result.stretch_ratio = 1.0;
    result.correlation = 0.0;
    result.offset_samples = 0;

    if (reference_.empty()) {
        result.aligned_audio.assign(replacement, replacement + num_samples);
        return result;
    }

    i32 max_offset = max_offset_ms_ * sample_rate / 1000;

    // Step 1: Find time offset via cross-correlation
    f64 correlation = 0.0;
    i32 offset = cross_correlate_offset(
        reference_.data(), static_cast<i32>(reference_.size()),
        replacement, num_samples,
        max_offset, correlation);

    result.offset_samples = offset;
    result.correlation = correlation;

    // Step 2: Optionally stretch to match reference duration
    if (auto_stretch_ && reference_.size() > 0) {
        // Estimate duration ratio from envelope matching
        // Simple approach: ratio of reference length to replacement length
        f64 ref_duration = static_cast<f64>(reference_.size()) / ref_sample_rate_;
        f64 rep_duration = static_cast<f64>(num_samples) / sample_rate;

        if (rep_duration > 0.01 && ref_duration > 0.01) {
            f64 stretch = ref_duration / rep_duration;
            // Limit stretch range to reasonable values
            stretch = std::max(0.5, std::min(2.0, stretch));
            result.stretch_ratio = stretch;

            if (std::abs(stretch - 1.0) > 0.02) {
                // Apply time stretching
                TimeStretcher stretcher;
                stretcher.set_ratio(stretch);
                stretcher.set_grain_size(2048);
                std::vector<f32> stretched;
                stretcher.process(replacement, num_samples, stretched, 1);

                // Apply offset
                i32 stretched_len = static_cast<i32>(stretched.size());
                i32 out_len = static_cast<i32>(reference_.size());
                result.aligned_audio.resize(out_len, 0.0f);

                for (i32 i = 0; i < out_len; ++i) {
                    i32 src = i - offset;
                    if (src >= 0 && src < stretched_len) {
                        result.aligned_audio[i] = stretched[src];
                    }
                }
                return result;
            }
        }
    }

    // No stretching: just apply offset
    i32 out_len = static_cast<i32>(reference_.size());
    result.aligned_audio.resize(out_len, 0.0f);
    for (i32 i = 0; i < out_len; ++i) {
        i32 src = i - offset;
        if (src >= 0 && src < num_samples) {
            result.aligned_audio[i] = replacement[src];
        }
    }

    return result;
}

} // namespace hola
