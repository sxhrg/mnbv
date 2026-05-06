// hola/editing/audio_waveform.cpp - Audio waveform analysis implementation
#include "hola/editing/audio_waveform.h"
#include "hola/algo/special_functions.h"
#include "hola/algo/statistics.h"

#include <cassert>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <stdexcept>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace hola {

// ============================================================
// 1. AudioFormat
// ============================================================

i64 AudioFormat::samples_for_duration(f64 seconds) const {
    return static_cast<i64>(std::round(seconds * sample_rate));
}

f64 AudioFormat::duration_for_samples(i64 samples) const {
    if (sample_rate == 0) return 0.0;
    return static_cast<f64>(samples) / sample_rate;
}

i32 AudioFormat::bytes_per_sample() const {
    switch (format) {
        case SampleFormat::U8:
        case SampleFormat::U8P:
            return 1;
        case SampleFormat::S16:
        case SampleFormat::S16P:
            return 2;
        case SampleFormat::S32:
        case SampleFormat::S32P:
        case SampleFormat::F32:
        case SampleFormat::F32P:
            return 4;
        case SampleFormat::F64:
        case SampleFormat::F64P:
            return 8;
        case SampleFormat::None:
            break;
    }
    return 4;
}

// ============================================================
// 2. AudioBuffer
// ============================================================

AudioBuffer::AudioBuffer(const AudioFormat& format, i64 frame_count)
    : format_(format)
    , frame_count_(frame_count)
    , data_(static_cast<size_t>(frame_count * format.channels), 0.0f)
{
}

f32 AudioBuffer::sample(i64 frame, i32 channel) const {
    if (frame < 0 || frame >= frame_count_ || channel < 0 || channel >= format_.channels)
        return 0.0f;
    return data_[static_cast<size_t>(frame * format_.channels + channel)];
}

void AudioBuffer::set_sample(i64 frame, i32 channel, f32 value) {
    if (frame < 0 || frame >= frame_count_ || channel < 0 || channel >= format_.channels)
        return;
    data_[static_cast<size_t>(frame * format_.channels + channel)] = value;
}

void AudioBuffer::clear() {
    std::fill(data_.begin(), data_.end(), 0.0f);
}

AudioBuffer AudioBuffer::mix_down_to_mono() const {
    AudioFormat mono_fmt = format_;
    mono_fmt.channels = 1;
    AudioBuffer result(mono_fmt, frame_count_);
    const i32 ch = format_.channels;
    for (i64 i = 0; i < frame_count_; ++i) {
        f32 sum = 0.0f;
        for (i32 c = 0; c < ch; ++c)
            sum += sample(i, c);
        result.set_sample(i, 0, sum / static_cast<f32>(ch));
    }
    return result;
}

AudioBuffer AudioBuffer::extract_channel(i32 channel) const {
    AudioFormat mono_fmt = format_;
    mono_fmt.channels = 1;
    AudioBuffer result(mono_fmt, frame_count_);
    for (i64 i = 0; i < frame_count_; ++i)
        result.set_sample(i, 0, sample(i, channel));
    return result;
}

// ============================================================
// 3. WaveformMipmap
// ============================================================

void WaveformMipmap::build(const AudioBuffer& mono_buffer, i32 base_reduction) {
    levels_.clear();
    const i64 total_frames = mono_buffer.frame_count();
    if (total_frames == 0) return;

    // Build multiple levels: base_reduction, base*2, base*4, ...
    i32 reduction = base_reduction;
    while (reduction <= total_frames) {
        WaveformLevel level;
        level.samples_per_pixel = reduction;
        const i64 num_pixels = (total_frames + reduction - 1) / reduction;
        level.data.resize(static_cast<size_t>(num_pixels));

        for (i64 p = 0; p < num_pixels; ++p) {
            i64 start = p * reduction;
            i64 end = std::min(start + reduction, total_frames);
            f32 mn = 1.0f, mx = -1.0f;
            algo::RunningMoments rms_moments;
            for (i64 s = start; s < end; ++s) {
                f32 v = mono_buffer.sample(s, 0);
                mn = std::min(mn, v);
                mx = std::max(mx, v);
                rms_moments.push(v);
            }
            level.data[static_cast<size_t>(p)] = {
                mn, mx,
                static_cast<f32>(rms_moments.rms())
            };
        }
        levels_.push_back(std::move(level));

        if (reduction > total_frames / 2) break;
        reduction *= 2;
    }
}

const WaveformLevel& WaveformMipmap::level_for_zoom(f64 samples_per_pixel) const {
    if (levels_.empty())
        throw std::runtime_error("WaveformMipmap: no levels built");

    // Find the level whose samples_per_pixel is closest but <= requested
    const WaveformLevel* best = &levels_.front();
    for (auto& lv : levels_) {
        if (lv.samples_per_pixel <= samples_per_pixel)
            best = &lv;
    }
    return *best;
}

std::vector<WaveformSample> WaveformMipmap::query(
    f64 start_time, f64 end_time, i32 pixel_width, i32 sample_rate) const
{
    std::vector<WaveformSample> result(static_cast<size_t>(pixel_width));
    if (levels_.empty() || pixel_width <= 0 || sample_rate <= 0) return result;

    f64 start_sample = start_time * sample_rate;
    f64 end_sample = end_time * sample_rate;
    f64 samples_per_pixel = (end_sample - start_sample) / pixel_width;

    const auto& level = level_for_zoom(samples_per_pixel);
    f64 ratio = samples_per_pixel / level.samples_per_pixel;

    for (i32 px = 0; px < pixel_width; ++px) {
        f64 src_start = (start_sample + px * samples_per_pixel) / level.samples_per_pixel;
        f64 src_end = src_start + ratio;

        i64 i0 = std::max(i64(0), static_cast<i64>(std::floor(src_start)));
        i64 i1 = std::min(static_cast<i64>(level.data.size()),
                          static_cast<i64>(std::ceil(src_end)));

        f32 mn = 1.0f, mx = -1.0f;
        algo::RunningMoments rms_moments;
        i64 count = 0;
        for (i64 i = i0; i < i1; ++i) {
            const auto& s = level.data[static_cast<size_t>(i)];
            mn = std::min(mn, s.min_val);
            mx = std::max(mx, s.max_val);
            rms_moments.push(s.rms);
            ++count;
        }
        if (count > 0) {
            result[static_cast<size_t>(px)] = {
                mn, mx, static_cast<f32>(rms_moments.rms())
            };
        }
    }
    return result;
}


// ===================================================
// 4. FFT - Cooley-Tukey radix-2
// ===================================================

static bool is_power_of_two(i32 n) {
    return n > 0 && (n & (n - 1)) == 0;
}

FFT::FFT(i32 size) : size_(size) {
    if (!is_power_of_two(size))
        throw std::invalid_argument("FFT size must be a power of 2");

    // Pre-compute twiddle factors for forward FFT
    twiddle_factors_.resize(static_cast<size_t>(size / 2));
    for (i32 k = 0; k < size / 2; ++k) {
        f64 angle = -2.0 * M_PI * k / size;
        twiddle_factors_[static_cast<size_t>(k)] = std::complex<f64>(std::cos(angle), std::sin(angle));
    }
}

void FFT::fft_recursive(std::complex<f64>* data, i32 n, bool inv) const {
    if (n <= 1) return;

    // Iterative bit-reversal permutation
    i32 log2n = 0;
    for (i32 tmp = n; tmp > 1; tmp >>= 1) ++log2n;

    for (i32 i = 0; i < n; ++i) {
        i32 j = 0;
        for (i32 b = 0; b < log2n; ++b) {
            if (i & (1 << b))
                j |= (1 << (log2n - 1 - b));
        }
        if (i < j) std::swap(data[i], data[j]);
    }

    // Cooley-Tukey iterative FFT
    for (i32 len = 2; len <= n; len <<= 1) {
        f64 angle = (inv ? 2.0 : -2.0) * M_PI / len;
        std::complex<f64> wn(std::cos(angle), std::sin(angle));

        for (i32 i = 0; i < n; i += len) {
            std::complex<f64> w(1.0, 0.0);
            for (i32 j = 0; j < len / 2; ++j) {
                std::complex<f64> u = data[i + j];
                std::complex<f64> t = w * data[i + j + len / 2];
                data[i + j]           = u + t;
                data[i + j + len / 2] = u - t;
                w *= wn;
            }
        }
    }

    // Normalize for inverse
    if (inv) {
        for (i32 i = 0; i < n; ++i)
            data[i] /= static_cast<f64>(n);
    }
}

void FFT::forward(const f32* input, std::complex<f64>* output) const {
    for (i32 i = 0; i < size_; ++i)
        output[i] = std::complex<f64>(static_cast<f64>(input[i]), 0.0);
    fft_recursive(output, size_, false);
}

void FFT::inverse(const std::complex<f64>* input, f32* output) const {
    std::vector<std::complex<f64>> buf(input, input + size_);
    fft_recursive(buf.data(), size_, true);
    for (i32 i = 0; i < size_; ++i)
        output[i] = static_cast<f32>(buf[static_cast<size_t>(i)].real());
}

void FFT::magnitude_spectrum(const std::complex<f64>* freq, f64* magnitudes) const {
    const i32 bins = size_ / 2 + 1;
    for (i32 i = 0; i < bins; ++i)
        magnitudes[i] = std::abs(freq[i]);
}

void FFT::power_spectrum_db(const std::complex<f64>* freq, f64* power_db) const {
    const i32 bins = size_ / 2 + 1;
    for (i32 i = 0; i < bins; ++i) {
        f64 mag = std::abs(freq[i]);
        f64 power = mag * mag;
        power_db[i] = 10.0 * std::log10(std::max(power, 1e-12));
    }
}

std::vector<f64> FFT::create_window(WindowFunction type, i32 size) {
    std::vector<f64> w(static_cast<size_t>(size));
    const f64 N = static_cast<f64>(size);

    switch (type) {
        case WindowFunction::Rectangular:
            std::fill(w.begin(), w.end(), 1.0);
            break;

        case WindowFunction::Hann:
            for (i32 i = 0; i < size; ++i)
                w[static_cast<size_t>(i)] = 0.5 * (1.0 - std::cos(2.0 * M_PI * i / (N - 1.0)));
            break;

        case WindowFunction::Hamming:
            for (i32 i = 0; i < size; ++i)
                w[static_cast<size_t>(i)] = 0.54 - 0.46 * std::cos(2.0 * M_PI * i / (N - 1.0));
            break;

        case WindowFunction::Blackman:
            for (i32 i = 0; i < size; ++i) {
                f64 t = 2.0 * M_PI * i / (N - 1.0);
                w[static_cast<size_t>(i)] = 0.42 - 0.5 * std::cos(t) + 0.08 * std::cos(2.0 * t);
            }
            break;

        case WindowFunction::BlackmanHarris:
            for (i32 i = 0; i < size; ++i) {
                f64 t = 2.0 * M_PI * i / (N - 1.0);
                w[static_cast<size_t>(i)] = 0.35875
                    - 0.48829 * std::cos(t)
                    + 0.14128 * std::cos(2.0 * t)
                    - 0.01168 * std::cos(3.0 * t);
            }
            break;

        case WindowFunction::FlatTop:
            for (i32 i = 0; i < size; ++i) {
                f64 t = 2.0 * M_PI * i / (N - 1.0);
                w[static_cast<size_t>(i)] = 0.21557895
                    - 0.41663158 * std::cos(t)
                    + 0.277263158 * std::cos(2.0 * t)
                    - 0.083578947 * std::cos(3.0 * t)
                    + 0.006947368 * std::cos(4.0 * t);
            }
            break;

        case WindowFunction::Kaiser: {
            const f64 beta = 5.0;
            for (i32 i = 0; i < size; ++i) {
                w[static_cast<size_t>(i)] = algo::kaiser_window_sample(i, size, beta);
            }
            break;
        }
    }
    return w;
}

void FFT::apply_window(f32* data, const std::vector<f64>& window) const {
    i32 len = std::min(size_, static_cast<i32>(window.size()));
    for (i32 i = 0; i < len; ++i)
        data[i] *= static_cast<f32>(window[static_cast<size_t>(i)]);
}

// ===================================================
// 5. STFT
// ===================================================

STFT::STFT()
    : STFT(Config{})
{
}

STFT::STFT(const Config& config)
    : config_(config)
    , fft_(config.fft_size)
    , window_(FFT::create_window(config.window, config.fft_size))
{
}

std::vector<SpectrogramFrame> STFT::compute(const AudioBuffer& mono_buffer) const {
    std::vector<SpectrogramFrame> frames;
    const i64 total = mono_buffer.frame_count();
    const i32 fft_size = config_.fft_size;
    const i32 hop = config_.hop_size;
    const i32 bins = bin_count();

    for (i64 center = 0; center < total; center += hop) {
        SpectrogramFrame frame;
        frame.time = mono_buffer.format().duration_for_samples(center);
        frame.magnitudes.resize(static_cast<size_t>(bins));

        // Extract windowed frame
        std::vector<f32> buf(static_cast<size_t>(fft_size), 0.0f);
        i64 start = center - fft_size / 2;
        for (i32 i = 0; i < fft_size; ++i) {
            i64 idx = start + i;
            if (idx >= 0 && idx < total)
                buf[static_cast<size_t>(i)] = mono_buffer.sample(idx, 0);
        }

        // Apply window
        for (i32 i = 0; i < fft_size; ++i)
            buf[static_cast<size_t>(i)] *= static_cast<f32>(window_[static_cast<size_t>(i)]);

        // FFT
        std::vector<std::complex<f64>> freq(static_cast<size_t>(fft_size));
        fft_.forward(buf.data(), freq.data());

        if (config_.use_db) {
            for (i32 i = 0; i < bins; ++i) {
                f64 mag = std::abs(freq[static_cast<size_t>(i)]);
                f64 db = 20.0 * std::log10(std::max(mag, 1e-10));
                frame.magnitudes[static_cast<size_t>(i)] = std::max(db, config_.db_floor);
            }
        } else {
            for (i32 i = 0; i < bins; ++i)
                frame.magnitudes[static_cast<size_t>(i)] = std::abs(freq[static_cast<size_t>(i)]);
        }

        frames.push_back(std::move(frame));
    }
    return frames;
}

SpectrogramFrame STFT::compute_frame(const AudioBuffer& mono_buffer, i64 center_sample) const {
    const i64 total = mono_buffer.frame_count();
    const i32 fft_size = config_.fft_size;
    const i32 bins = bin_count();

    SpectrogramFrame frame;
    frame.time = mono_buffer.format().duration_for_samples(center_sample);
    frame.magnitudes.resize(static_cast<size_t>(bins));

    std::vector<f32> buf(static_cast<size_t>(fft_size), 0.0f);
    i64 start = center_sample - fft_size / 2;
    for (i32 i = 0; i < fft_size; ++i) {
        i64 idx = start + i;
        if (idx >= 0 && idx < total)
            buf[static_cast<size_t>(i)] = mono_buffer.sample(idx, 0);
    }

    for (i32 i = 0; i < fft_size; ++i)
        buf[static_cast<size_t>(i)] *= static_cast<f32>(window_[static_cast<size_t>(i)]);

    std::vector<std::complex<f64>> freq(static_cast<size_t>(fft_size));
    fft_.forward(buf.data(), freq.data());

    if (config_.use_db) {
        for (i32 i = 0; i < bins; ++i) {
            f64 mag = std::abs(freq[static_cast<size_t>(i)]);
            f64 db = 20.0 * std::log10(std::max(mag, 1e-10));
            frame.magnitudes[static_cast<size_t>(i)] = std::max(db, config_.db_floor);
        }
    } else {
        for (i32 i = 0; i < bins; ++i)
            frame.magnitudes[static_cast<size_t>(i)] = std::abs(freq[static_cast<size_t>(i)]);
    }
    return frame;
}

f64 STFT::bin_frequency(i32 bin, i32 sample_rate) const {
    return static_cast<f64>(bin) * sample_rate / config_.fft_size;
}

// ===================================================
// 6. AudioFeatureExtractor
// ===================================================

AudioFeatureExtractor::AudioFeatureExtractor()
    : AudioFeatureExtractor(Config{})
{
}

AudioFeatureExtractor::AudioFeatureExtractor(const Config& config)
    : config_(config)
    , stft_(STFT::Config{config.frame_size, config.hop_size,
                          WindowFunction::Hann, false, -80.0})
{
}

std::vector<AudioFeatureFrame> AudioFeatureExtractor::extract(const AudioBuffer& mono_buffer) const {
    std::vector<AudioFeatureFrame> result;
    const i64 total = mono_buffer.frame_count();
    const i32 frame_size = config_.frame_size;
    const i32 hop = config_.hop_size;
    const i32 sr = mono_buffer.format().sample_rate;

    // Compute spectrogram for spectral features (linear magnitude)
    auto spectrogram = stft_.compute(mono_buffer);

    i32 frame_idx = 0;
    std::vector<f64> prev_mags;

    for (i64 center = 0; center < total; center += hop) {
        AudioFeatureFrame feat;
        feat.time = mono_buffer.format().duration_for_samples(center);

        // RMS and Peak
        algo::RunningMoments rms_moments;
        f64 peak = 0.0;
        i64 start = std::max(i64(0), center - frame_size / 2);
        i64 end = std::min(total, center + frame_size / 2);
        i64 count = end - start;
        for (i64 s = start; s < end; ++s) {
            f64 v = static_cast<f64>(mono_buffer.sample(s, 0));
            rms_moments.push(v);
            peak = std::max(peak, std::abs(v));
        }
        feat.rms = rms_moments.rms();
        feat.peak = peak;

        // Simplified loudness (approximate LUFS from RMS)
        feat.loudness_lufs = -0.691 + 20.0 * std::log10(std::max(feat.rms, 1e-10));

        // Zero crossing rate
        i64 zcr = 0;
        for (i64 s = start + 1; s < end; ++s) {
            f32 prev = mono_buffer.sample(s - 1, 0);
            f32 curr = mono_buffer.sample(s, 0);
            if ((prev >= 0.0f && curr < 0.0f) || (prev < 0.0f && curr >= 0.0f))
                ++zcr;
        }
        feat.zero_crossing_rate = (count > 1) ? static_cast<f64>(zcr) / (count - 1) : 0.0;

        // Spectral features from spectrogram
        if (frame_idx < static_cast<i32>(spectrogram.size())) {
            const auto& mags = spectrogram[static_cast<size_t>(frame_idx)].magnitudes;
            const i32 bins = static_cast<i32>(mags.size());

            // Spectral centroid
            f64 weighted_sum = 0.0, mag_sum = 0.0;
            for (i32 i = 0; i < bins; ++i) {
                f64 freq = stft_.bin_frequency(i, sr);
                weighted_sum += freq * mags[static_cast<size_t>(i)];
                mag_sum += mags[static_cast<size_t>(i)];
            }
            feat.spectral_centroid = (mag_sum > 0.0) ? weighted_sum / mag_sum : 0.0;

            // Spectral rolloff (85% energy)
            f64 total_energy = 0.0;
            for (i32 i = 0; i < bins; ++i)
                total_energy += mags[static_cast<size_t>(i)] * mags[static_cast<size_t>(i)];
            f64 cumulative = 0.0;
            feat.spectral_rolloff = static_cast<f64>(sr) / 2.0;
            for (i32 i = 0; i < bins; ++i) {
                cumulative += mags[static_cast<size_t>(i)] * mags[static_cast<size_t>(i)];
                if (cumulative >= 0.85 * total_energy) {
                    feat.spectral_rolloff = stft_.bin_frequency(i, sr);
                    break;
                }
            }

            // Onset strength (spectral flux)
            f64 flux = 0.0;
            if (!prev_mags.empty()) {
                for (i32 i = 0; i < bins; ++i) {
                    f64 diff = mags[static_cast<size_t>(i)] - prev_mags[static_cast<size_t>(i)];
                    if (diff > 0.0) flux += diff;
                }
            }
            feat.onset_strength = flux;

            prev_mags = mags;
        } else {
            feat.spectral_centroid = 0.0;
            feat.spectral_rolloff = 0.0;
            feat.onset_strength = 0.0;
        }

        result.push_back(feat);
        ++frame_idx;
    }
    return result;
}

f64 AudioFeatureExtractor::integrated_loudness(const AudioBuffer& mono_buffer) const {
    // Simplified EBU R128: compute mean square over entire buffer, convert to LUFS
    const i64 total = mono_buffer.frame_count();
    if (total == 0) return -100.0;

    algo::RunningMoments moments;
    for (i64 i = 0; i < total; ++i) {
        moments.push(static_cast<f64>(mono_buffer.sample(i, 0)));
    }
    f64 mean_sq = moments.mean_square();
    return -0.691 + 10.0 * std::log10(std::max(mean_sq, 1e-10));
}

f64 AudioFeatureExtractor::true_peak(const AudioBuffer& mono_buffer) const {
    const i64 total = mono_buffer.frame_count();
    f64 peak = 0.0;
    for (i64 i = 0; i < total; ++i)
        peak = std::max(peak, std::abs(static_cast<f64>(mono_buffer.sample(i, 0))));
    // Return in dBTP
    return 20.0 * std::log10(std::max(peak, 1e-10));
}

f64 AudioFeatureExtractor::dynamic_range(const AudioBuffer& mono_buffer) const {
    // Dynamic range: difference between peak RMS and minimum RMS across frames
    auto features = extract(mono_buffer);
    if (features.empty()) return 0.0;

    f64 max_rms = 0.0, min_rms = 1e10;
    for (const auto& f : features) {
        if (f.rms > 1e-8) {  // skip silence
            max_rms = std::max(max_rms, f.rms);
            min_rms = std::min(min_rms, f.rms);
        }
    }
    if (min_rms >= max_rms) return 0.0;
    return 20.0 * std::log10(max_rms / std::max(min_rms, 1e-10));
}

// ===================================================
// 7. BeatDetector
// ===================================================

BeatDetector::BeatDetector()
    : BeatDetector(Config{})
{
}

BeatDetector::BeatDetector(const Config& config)
    : config_(config)
    , feature_extractor_(AudioFeatureExtractor::Config{})
{
}

std::vector<f64> BeatDetector::compute_onset_envelope(const AudioBuffer& buf) const {
    auto features = feature_extractor_.extract(buf);
    std::vector<f64> envelope(features.size());
    for (size_t i = 0; i < features.size(); ++i)
        envelope[i] = features[i].onset_strength;

    // Normalize onset envelope
    f64 max_val = 0.0;
    for (auto v : envelope)
        max_val = std::max(max_val, v);
    if (max_val > 1e-10) {
        for (auto& v : envelope)
            v /= max_val;
    }
    return envelope;
}

f64 BeatDetector::autocorrelation_tempo(const std::vector<f64>& onset_env, i32 sr) const {
    // Convert BPM range to lag range in onset frames
    // Onset envelope frame rate = sr / hop_size
    const i32 hop = 512;  // default hop
    const f64 frame_rate = static_cast<f64>(sr) / hop;
    const i32 min_lag = static_cast<i32>(frame_rate * 60.0 / config_.max_bpm);
    const i32 max_lag = static_cast<i32>(frame_rate * 60.0 / config_.min_bpm);
    const i32 n = static_cast<i32>(onset_env.size());

    if (n < max_lag + 1) return (config_.min_bpm + config_.max_bpm) / 2.0;

    // Autocorrelation
    f64 best_corr = -1.0;
    i32 best_lag = min_lag;

    for (i32 lag = min_lag; lag <= std::min(max_lag, n - 1); ++lag) {
        f64 corr = 0.0;
        i32 count = n - lag;
        for (i32 i = 0; i < count; ++i)
            corr += onset_env[static_cast<size_t>(i)] * onset_env[static_cast<size_t>(i + lag)];
        corr /= count;

        if (corr > best_corr) {
            best_corr = corr;
            best_lag = lag;
        }
    }

    // Convert lag to BPM
    f64 beat_period_frames = static_cast<f64>(best_lag);
    f64 bpm = 60.0 * frame_rate / beat_period_frames;
    return bpm;
}

TempoInfo BeatDetector::detect_tempo(const AudioBuffer& mono_buffer) const {
    auto onset_env = compute_onset_envelope(mono_buffer);
    const i32 sr = mono_buffer.format().sample_rate;

    TempoInfo info;
    info.bpm = autocorrelation_tempo(onset_env, sr);
    info.beat_period = 60.0 / info.bpm;

    // Estimate confidence from autocorrelation peak strength
    const i32 hop = 512;
    const f64 frame_rate = static_cast<f64>(sr) / hop;
    const i32 best_lag = static_cast<i32>(std::round(frame_rate * info.beat_period));
    const i32 n = static_cast<i32>(onset_env.size());

    f64 peak_corr = 0.0, zero_corr = 0.0;
    if (best_lag < n && best_lag > 0) {
        i32 count = n - best_lag;
        for (i32 i = 0; i < count; ++i) {
            peak_corr += onset_env[static_cast<size_t>(i)] * onset_env[static_cast<size_t>(i + best_lag)];
            zero_corr += onset_env[static_cast<size_t>(i)] * onset_env[static_cast<size_t>(i)];
        }
        info.confidence = (zero_corr > 1e-10) ? std::min(peak_corr / zero_corr, 1.0) : 0.0;
    } else {
        info.confidence = 0.0;
    }

    // Find first beat: first onset peak above threshold
    info.first_beat = 0.0;
    for (size_t i = 0; i < onset_env.size(); ++i) {
        if (onset_env[i] > config_.onset_threshold) {
            info.first_beat = static_cast<f64>(i) * hop / sr;
            break;
        }
    }

    return info;
}

std::vector<BeatInfo> BeatDetector::detect_beats(const AudioBuffer& mono_buffer) const {
    auto tempo = detect_tempo(mono_buffer);
    auto onset_env = compute_onset_envelope(mono_buffer);
    const i32 sr = mono_buffer.format().sample_rate;
    const i32 hop = 512;
    const f64 duration = mono_buffer.format().duration_for_samples(mono_buffer.frame_count());

    std::vector<BeatInfo> beats;
    f64 beat_time = tempo.first_beat;
    i32 beat_num = 0;

    while (beat_time < duration) {
        // Find nearest onset peak within a small window around expected beat
        i32 center_frame = static_cast<i32>(beat_time * sr / hop);
        i32 search_radius = static_cast<i32>(tempo.beat_period * sr / hop * 0.15);
        search_radius = std::max(search_radius, 1);

        i32 best_idx = center_frame;
        f64 best_strength = 0.0;
        for (i32 i = center_frame - search_radius; i <= center_frame + search_radius; ++i) {
            if (i >= 0 && i < static_cast<i32>(onset_env.size())) {
                if (onset_env[static_cast<size_t>(i)] > best_strength) {
                    best_strength = onset_env[static_cast<size_t>(i)];
                    best_idx = i;
                }
            }
        }

        BeatInfo beat;
        beat.time = static_cast<f64>(best_idx) * hop / sr;
        beat.strength = best_strength;
        beat.beat_number = beat_num++;
        beats.push_back(beat);

        beat_time += tempo.beat_period;
    }
    return beats;
}

std::vector<f64> BeatDetector::detect_onsets(const AudioBuffer& mono_buffer) const {
    auto onset_env = compute_onset_envelope(mono_buffer);
    const i32 sr = mono_buffer.format().sample_rate;
    const i32 hop = 512;

    std::vector<f64> onset_times;
    const i32 n = static_cast<i32>(onset_env.size());

    // Pick peaks above threshold with local maximum constraint
    for (i32 i = 1; i < n - 1; ++i) {
        f64 val = onset_env[static_cast<size_t>(i)];
        if (val > config_.onset_threshold &&
            val >= onset_env[static_cast<size_t>(i - 1)] &&
            val >= onset_env[static_cast<size_t>(i + 1)]) {
            f64 time = static_cast<f64>(i) * hop / sr;
            // Minimum inter-onset interval: 50ms
            if (onset_times.empty() || (time - onset_times.back()) > 0.05)
                onset_times.push_back(time);
        }
    }
    return onset_times;
}

// ===================================================
// 8. AudioReactiveBridge
// ===================================================

void AudioReactiveBridge::set_audio(std::shared_ptr<AudioBuffer> buffer, i32 sample_rate) {
    audio_ = std::move(buffer);
    sample_rate_ = sample_rate;
    // Clear pre-analyzed data
    features_.clear();
    spectrogram_.clear();
    beats_.clear();
    tempo_ = {};
}

void AudioReactiveBridge::add_binding(AudioReactiveBinding binding) {
    bindings_.push_back(std::move(binding));
}

void AudioReactiveBridge::remove_binding(const std::string& target_property) {
    bindings_.erase(
        std::remove_if(bindings_.begin(), bindings_.end(),
            [&](const AudioReactiveBinding& b) {
                return b.target_property == target_property;
            }),
        bindings_.end());
}

void AudioReactiveBridge::clear_bindings() {
    bindings_.clear();
}

std::vector<AudioReactiveBridge::ReactiveOutput>
AudioReactiveBridge::evaluate(f64 time) const {
    std::vector<ReactiveOutput> outputs;
    outputs.reserve(bindings_.size());
    for (const auto& b : bindings_) {
        ReactiveOutput out;
        out.property = b.target_property;
        out.value = compute_reactive_value(b, time);
        outputs.push_back(std::move(out));
    }
    return outputs;
}

void AudioReactiveBridge::pre_analyze() {
    if (!audio_ || audio_->frame_count() == 0) return;

    // Mix down to mono if needed
    AudioBuffer mono = (audio_->format().channels > 1)
        ? audio_->mix_down_to_mono()
        : *audio_;

    // Extract features
    AudioFeatureExtractor extractor;
    features_ = extractor.extract(mono);

    // Compute spectrogram
    STFT stft(STFT::Config{2048, 512, WindowFunction::Hann, false, -80.0});
    spectrogram_ = stft.compute(mono);

    // Detect beats
    BeatDetector detector;
    tempo_ = detector.detect_tempo(mono);
    beats_ = detector.detect_beats(mono);
}

f64 AudioReactiveBridge::band_energy(f64 time, f64 freq_low, f64 freq_high) const {
    if (spectrogram_.empty()) return 0.0;

    // Find nearest spectrogram frame
    size_t best_idx = 0;
    f64 best_dist = std::abs(spectrogram_[0].time - time);
    for (size_t i = 1; i < spectrogram_.size(); ++i) {
        f64 dist = std::abs(spectrogram_[i].time - time);
        if (dist < best_dist) {
            best_dist = dist;
            best_idx = i;
        }
    }

    const auto& mags = spectrogram_[best_idx].magnitudes;
    const i32 fft_size = 2048; // matches pre_analyze
    const i32 bins = static_cast<i32>(mags.size());

    f64 energy = 0.0;
    i32 count = 0;
    for (i32 i = 0; i < bins; ++i) {
        f64 freq = static_cast<f64>(i) * sample_rate_ / fft_size;
        if (freq >= freq_low && freq <= freq_high) {
            energy += mags[static_cast<size_t>(i)] * mags[static_cast<size_t>(i)];
            ++count;
        }
    }
    return (count > 0) ? std::sqrt(energy / count) : 0.0;
}

f64 AudioReactiveBridge::compute_reactive_value(const AudioReactiveBinding& b, f64 time) const {
    f64 raw = 0.0;

    switch (b.mode) {
        case AudioReactiveMode::Amplitude: {
            // Get RMS at this time
            if (!features_.empty()) {
                size_t idx = 0;
                f64 best_d = 1e10;
                for (size_t i = 0; i < features_.size(); ++i) {
                    f64 d = std::abs(features_[i].time - time);
                    if (d < best_d) { best_d = d; idx = i; }
                }
                raw = features_[idx].rms;
            } else if (audio_) {
                // Fallback: compute from raw samples
                i64 center = static_cast<i64>(time * sample_rate_);
                i64 half = 1024;
                i64 start = std::max(i64(0), center - half);
                i64 end = std::min(audio_->frame_count(), center + half);
                algo::RunningMoments rms_moments;
                for (i64 s = start; s < end; ++s) {
                    rms_moments.push(static_cast<f64>(audio_->sample(s, 0)));
                }
                raw = rms_moments.rms();
            }
            break;
        }

        case AudioReactiveMode::Bass:
            raw = band_energy(time, 20.0, 250.0);
            break;

        case AudioReactiveMode::Mid:
            raw = band_energy(time, 250.0, 4000.0);
            break;

        case AudioReactiveMode::Treble:
            raw = band_energy(time, 4000.0, 20000.0);
            break;

        case AudioReactiveMode::Onset: {
            if (!features_.empty()) {
                size_t idx = 0;
                f64 best_d = 1e10;
                for (size_t i = 0; i < features_.size(); ++i) {
                    f64 d = std::abs(features_[i].time - time);
                    if (d < best_d) { best_d = d; idx = i; }
                }
                raw = features_[idx].onset_strength;
            }
            break;
        }

        case AudioReactiveMode::Beat: {
            // Return 1.0 if near a beat, decay otherwise
            f64 min_dist = 1e10;
            for (const auto& beat : beats_) {
                f64 d = time - beat.time;
                if (d >= 0.0 && d < min_dist)
                    min_dist = d;
            }
            // Exponential decay from beat
            raw = std::exp(-min_dist * 10.0);
            break;
        }

        case AudioReactiveMode::Spectrum:
        case AudioReactiveMode::Custom:
            raw = band_energy(time, b.freq_low, b.freq_high);
            break;
    }

    // Apply sensitivity
    raw *= b.sensitivity;

    // Apply threshold
    if (raw < b.threshold) raw = 0.0;

    // Clamp and map to output range
    raw = std::clamp(raw, 0.0, 1.0);
    return b.min_output + raw * (b.max_output - b.min_output);
}

} // namespace hola
