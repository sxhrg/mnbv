#include "hola/dsp/waveform_bridge.h"

#include "hola/algo/math_utils.h"
#include "hola/algo/special_functions.h"
#include "hola/algo/statistics.h"
#include "hola/dsp/spectrum.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <stdexcept>

namespace hola::dsp {

namespace {

constexpr f64 kLoudnessOffset = -0.691;
constexpr f64 kMinDb = -120.0;

bool is_power_of_two(i32 value) {
    return value > 0 && (value & (value - 1)) == 0;
}

i32 next_power_of_two(i32 value) {
    i32 result = 1;
    while (result < std::max(1, value)) {
        result <<= 1;
    }
    return result;
}

f64 magnitude_to_db(f64 magnitude, f64 floor_db = kMinDb) {
    if (magnitude <= 1e-20) {
        return floor_db;
    }
    return std::max(floor_db, 20.0 * std::log10(magnitude));
}

std::vector<f32> extract_mono_samples(const AudioBuffer& buffer, i32 channel) {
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

f64 true_peak_linear(std::span<const f32> samples) {
    if (samples.empty()) {
        return 0.0;
    }

    f64 peak = 0.0;
    f32 previous = samples.front();
    peak = std::max(peak, std::abs(static_cast<f64>(previous)));

    for (size_t index = 1; index < samples.size(); ++index) {
        const f32 current = samples[index];
        peak = std::max(peak, std::abs(static_cast<f64>(current)));
        for (i32 step = 1; step < 4; ++step) {
            const f64 t = static_cast<f64>(step) / 4.0;
            const f64 interpolated = previous + (current - previous) * t;
            peak = std::max(peak, std::abs(interpolated));
        }
        previous = current;
    }

    return peak;
}

f64 sequence_step_seconds(const std::vector<AudioFeatureFrame>& frames) {
    if (frames.size() < 2) {
        return 0.0;
    }
    return std::max(0.0, frames[1].time - frames[0].time);
}

f64 sequence_step_seconds(const std::vector<SpectrogramFrame>& frames) {
    if (frames.size() < 2) {
        return 0.0;
    }
    return std::max(0.0, frames[1].time - frames[0].time);
}

template <typename Frame, typename Extractor>
f64 average_frame_value(const std::vector<Frame>& frames,
                        f64 time_seconds,
                        f64 smoothing,
                        Extractor extractor) {
    if (frames.empty()) {
        return 0.0;
    }

    const f64 frame_step = sequence_step_seconds(frames);
    const f64 half_window =
        std::clamp(smoothing, 0.0, 1.0) * std::max(frame_step, 0.01) * 6.0;

    if (half_window <= 1e-9) {
        auto best = frames.begin();
        f64 best_distance = std::abs(best->time - time_seconds);
        for (auto it = frames.begin() + 1; it != frames.end(); ++it) {
            const f64 distance = std::abs(it->time - time_seconds);
            if (distance < best_distance) {
                best = it;
                best_distance = distance;
            }
        }
        return extractor(*best);
    }

    f64 sum = 0.0;
    i32 count = 0;
    for (const auto& frame : frames) {
        if (std::abs(frame.time - time_seconds) <= half_window) {
            sum += extractor(frame);
            ++count;
        }
    }

    if (count == 0) {
        return average_frame_value(frames, time_seconds, 0.0, extractor);
    }
    return sum / static_cast<f64>(count);
}

struct TempoEstimate {
    f64 bpm = 0.0;
    f64 confidence = 0.0;
    i32 lag = 0;
};

TempoEstimate estimate_tempo(const std::vector<f64>& onset_env,
                             i32 sample_rate,
                             const BeatDetector::Config& config) {
    TempoEstimate estimate;
    estimate.bpm = 0.5 * (config.min_bpm + config.max_bpm);
    if (onset_env.size() < 4 || sample_rate <= 0) {
        return estimate;
    }

    const i32 hop = std::max(1, config.hop_size);
    const f64 frame_rate = static_cast<f64>(sample_rate) / static_cast<f64>(hop);
    const f64 min_bpm = std::max(1.0, std::min(config.min_bpm, config.max_bpm));
    const f64 max_bpm = std::max(min_bpm, std::max(config.min_bpm, config.max_bpm));
    const i32 min_lag =
        std::max(1, static_cast<i32>(std::floor(frame_rate * 60.0 / max_bpm)));
    const i32 max_lag =
        std::max(min_lag, static_cast<i32>(std::ceil(frame_rate * 60.0 / min_bpm)));

    std::vector<f64> centered = onset_env;
    const f64 mean = algo::mean(std::span<const f64>(centered.data(), centered.size()));
    for (auto& value : centered) {
        value -= mean;
    }

    f64 best_corr = -1.0;
    i32 best_lag = min_lag;
    const i32 n = static_cast<i32>(centered.size());

    for (i32 lag = min_lag; lag <= std::min(max_lag, n - 1); ++lag) {
        f64 numerator = 0.0;
        f64 energy_a = 0.0;
        f64 energy_b = 0.0;
        for (i32 index = 0; index < n - lag; ++index) {
            const f64 a = centered[static_cast<size_t>(index)];
            const f64 b = centered[static_cast<size_t>(index + lag)];
            numerator += a * b;
            energy_a += a * a;
            energy_b += b * b;
        }

        const f64 denominator = std::sqrt(energy_a * energy_b);
        if (denominator <= 1e-12) {
            continue;
        }

        const f64 correlation = numerator / denominator;
        if (correlation > best_corr) {
            best_corr = correlation;
            best_lag = lag;
        }
    }

    estimate.lag = best_lag;
    estimate.confidence = std::clamp(best_corr, 0.0, 1.0);
    estimate.bpm = 60.0 * frame_rate / static_cast<f64>(best_lag);
    return estimate;
}

} // namespace

void WaveformMipmap::build(const AudioBuffer& buffer, i32 channel, i32 base_reduction) {
    levels_.clear();
    sample_count_ = buffer.sample_count();
    sample_rate_ = buffer.sample_rate();

    if (buffer.sample_count() <= 0 || buffer.channels() <= 0) {
        return;
    }

    const std::vector<f32> mono = extract_mono_samples(buffer, channel);
    i32 reduction = std::max(1, base_reduction);

    while (true) {
        WaveformLevel level;
        level.samples_per_pixel = reduction;

        const i64 pixel_count =
            (sample_count_ + static_cast<i64>(reduction) - 1) / static_cast<i64>(reduction);
        level.data.resize(static_cast<size_t>(pixel_count));

        for (i64 pixel = 0; pixel < pixel_count; ++pixel) {
            const i64 start = pixel * reduction;
            const i64 end = std::min(start + reduction, sample_count_);

            f32 min_value = std::numeric_limits<f32>::max();
            f32 max_value = std::numeric_limits<f32>::lowest();
            algo::RunningMoments moments;

            for (i64 sample_index = start; sample_index < end; ++sample_index) {
                const f32 sample = mono[static_cast<size_t>(sample_index)];
                min_value = std::min(min_value, sample);
                max_value = std::max(max_value, sample);
                moments.push(sample);
            }

            if (start == end) {
                min_value = 0.0f;
                max_value = 0.0f;
            }

            level.data[static_cast<size_t>(pixel)] = {
                min_value,
                max_value,
                static_cast<f32>(moments.empty() ? 0.0 : moments.rms()),
            };
        }

        levels_.push_back(std::move(level));
        if (pixel_count <= 1 || reduction >= sample_count_ ||
            reduction > (std::numeric_limits<i32>::max() / 2)) {
            break;
        }
        reduction *= 2;
    }
}

const WaveformLevel& WaveformMipmap::level_for_zoom(f64 samples_per_pixel) const {
    if (levels_.empty()) {
        throw std::runtime_error("WaveformMipmap has no generated levels");
    }

    const WaveformLevel* best = &levels_.front();
    for (const auto& level : levels_) {
        if (level.samples_per_pixel <= samples_per_pixel) {
            best = &level;
        }
    }
    return *best;
}

std::vector<WaveformSample> WaveformMipmap::query(i64 start_sample,
                                                  i64 end_sample,
                                                  i32 pixel_width) const {
    std::vector<WaveformSample> result;
    if (levels_.empty() || pixel_width <= 0 || end_sample <= start_sample) {
        return result;
    }

    const i64 clamped_start = std::clamp<i64>(start_sample, 0, sample_count_);
    const i64 clamped_end = std::clamp<i64>(end_sample, clamped_start, sample_count_);
    if (clamped_end <= clamped_start) {
        return result;
    }

    result.resize(static_cast<size_t>(pixel_width));

    const f64 samples_per_pixel =
        static_cast<f64>(clamped_end - clamped_start) / static_cast<f64>(pixel_width);
    const auto& level = level_for_zoom(samples_per_pixel);
    const f64 level_ratio =
        samples_per_pixel / static_cast<f64>(std::max(1, level.samples_per_pixel));

    for (i32 pixel = 0; pixel < pixel_width; ++pixel) {
        const f64 source_start =
            (static_cast<f64>(clamped_start) + static_cast<f64>(pixel) * samples_per_pixel) /
            static_cast<f64>(level.samples_per_pixel);
        const f64 source_end = source_start + std::max(1.0, level_ratio);

        const i64 i0 = std::max<i64>(0, static_cast<i64>(std::floor(source_start)));
        const i64 i1 = std::min<i64>(static_cast<i64>(level.data.size()),
                                     static_cast<i64>(std::ceil(source_end)));

        f32 min_value = std::numeric_limits<f32>::max();
        f32 max_value = std::numeric_limits<f32>::lowest();
        algo::RunningMoments moments;

        for (i64 index = i0; index < i1; ++index) {
            const auto& sample = level.data[static_cast<size_t>(index)];
            min_value = std::min(min_value, sample.min_value);
            max_value = std::max(max_value, sample.max_value);
            moments.push(sample.rms);
        }

        if (i0 == i1) {
            min_value = 0.0f;
            max_value = 0.0f;
        }

        result[static_cast<size_t>(pixel)] = {
            min_value,
            max_value,
            static_cast<f32>(moments.empty() ? 0.0 : moments.rms()),
        };
    }

    return result;
}

std::vector<WaveformSample> WaveformMipmap::query_seconds(f64 start_time,
                                                          f64 end_time,
                                                          i32 pixel_width) const {
    if (sample_rate_ <= 0) {
        return {};
    }

    const i64 start_sample = static_cast<i64>(std::llround(start_time * sample_rate_));
    const i64 end_sample = static_cast<i64>(std::llround(end_time * sample_rate_));
    return query(start_sample, end_sample, pixel_width);
}

FFT::FFT(i32 size)
    : size_(size) {
    if (!is_power_of_two(size_)) {
        throw std::invalid_argument("FFT size must be a power of two");
    }
}

void FFT::forward(const f32* input, std::complex<f64>* output) const {
    std::vector<std::complex<f64>> scratch(static_cast<size_t>(size_));
    for (i32 index = 0; index < size_; ++index) {
        scratch[static_cast<size_t>(index)] = {input[index], 0.0};
    }
    dsp::fft(scratch);
    std::copy(scratch.begin(), scratch.end(), output);
}

void FFT::inverse(const std::complex<f64>* input, f32* output) const {
    std::vector<std::complex<f64>> scratch(input, input + size_);
    dsp::ifft(scratch);
    for (i32 index = 0; index < size_; ++index) {
        output[index] = static_cast<f32>(scratch[static_cast<size_t>(index)].real());
    }
}

void FFT::magnitude_spectrum(const std::complex<f64>* freq, f64* magnitudes) const {
    const i32 bins = size_ / 2 + 1;
    for (i32 bin = 0; bin < bins; ++bin) {
        magnitudes[bin] = std::abs(freq[bin]);
    }
}

void FFT::power_spectrum_db(const std::complex<f64>* freq, f64* power_db) const {
    const i32 bins = size_ / 2 + 1;
    for (i32 bin = 0; bin < bins; ++bin) {
        power_db[bin] = magnitude_to_db(std::abs(freq[bin]));
    }
}

std::vector<f64> FFT::create_window(WindowFunction type, i32 size) {
    std::vector<f64> window(static_cast<size_t>(std::max(0, size)), 0.0);
    if (size <= 0) {
        return window;
    }

    const f64 size_minus_one = static_cast<f64>(std::max(1, size - 1));
    switch (type) {
    case WindowFunction::Rectangular:
        std::fill(window.begin(), window.end(), 1.0);
        break;
    case WindowFunction::Hann:
        for (i32 index = 0; index < size; ++index) {
            window[static_cast<size_t>(index)] =
                0.5 * (1.0 - std::cos(algo::two_pi * index / size_minus_one));
        }
        break;
    case WindowFunction::Hamming:
        for (i32 index = 0; index < size; ++index) {
            window[static_cast<size_t>(index)] =
                0.54 - 0.46 * std::cos(algo::two_pi * index / size_minus_one);
        }
        break;
    case WindowFunction::Blackman:
        for (i32 index = 0; index < size; ++index) {
            const f64 phase = algo::two_pi * index / size_minus_one;
            window[static_cast<size_t>(index)] =
                0.42 - 0.5 * std::cos(phase) + 0.08 * std::cos(2.0 * phase);
        }
        break;
    case WindowFunction::BlackmanHarris:
        for (i32 index = 0; index < size; ++index) {
            const f64 phase = algo::two_pi * index / size_minus_one;
            window[static_cast<size_t>(index)] =
                0.35875 - 0.48829 * std::cos(phase) + 0.14128 * std::cos(2.0 * phase) -
                0.01168 * std::cos(3.0 * phase);
        }
        break;
    case WindowFunction::FlatTop:
        for (i32 index = 0; index < size; ++index) {
            const f64 phase = algo::two_pi * index / size_minus_one;
            window[static_cast<size_t>(index)] =
                0.21557895 - 0.41663158 * std::cos(phase) +
                0.277263158 * std::cos(2.0 * phase) -
                0.083578947 * std::cos(3.0 * phase) +
                0.006947368 * std::cos(4.0 * phase);
        }
        break;
    case WindowFunction::Kaiser: {
        const f64 beta = 5.0;
        for (i32 index = 0; index < size; ++index) {
            window[static_cast<size_t>(index)] =
                algo::kaiser_window_sample(index, size, beta);
        }
        break;
    }
    }

    return window;
}

void FFT::apply_window(f32* data, const std::vector<f64>& window) const {
    const i32 count = std::min(size_, static_cast<i32>(window.size()));
    for (i32 index = 0; index < count; ++index) {
        data[index] *= static_cast<f32>(window[static_cast<size_t>(index)]);
    }
}

STFT::STFT()
    : STFT(Config{}) {}

STFT::STFT(const Config& config)
    : config_(config)
    , fft_(next_power_of_two(std::max(4, config.fft_size)))
    , window_(FFT::create_window(config.window, fft_.size())) {
    config_.fft_size = fft_.size();
    config_.hop_size = std::max(1, config.hop_size);
}

std::vector<SpectrogramFrame> STFT::compute(const AudioBuffer& buffer, i32 channel) const {
    std::vector<SpectrogramFrame> frames;
    if (buffer.sample_count() <= 0 || buffer.channels() <= 0) {
        return frames;
    }

    const auto mono = extract_mono_samples(buffer, channel);
    const i64 total_samples = buffer.sample_count();
    frames.reserve(static_cast<size_t>((total_samples + config_.hop_size - 1) / config_.hop_size));
    for (i64 center = 0; center < total_samples; center += config_.hop_size) {
        SpectrogramFrame frame;
        frame.time = static_cast<f64>(center) / static_cast<f64>(buffer.sample_rate());
        frame.magnitudes.resize(static_cast<size_t>(bin_count()),
                                config_.use_db ? config_.db_floor : 0.0);

        std::vector<f32> time_domain(static_cast<size_t>(config_.fft_size), 0.0f);
        const i64 start = center - config_.fft_size / 2;
        for (i32 index = 0; index < config_.fft_size; ++index) {
            const i64 sample_index = start + index;
            if (sample_index >= 0 && sample_index < total_samples) {
                time_domain[static_cast<size_t>(index)] = mono[static_cast<size_t>(sample_index)];
            }
        }
        fft_.apply_window(time_domain.data(), window_);

        std::vector<std::complex<f64>> freq(static_cast<size_t>(config_.fft_size));
        fft_.forward(time_domain.data(), freq.data());

        for (i32 bin = 0; bin < bin_count(); ++bin) {
            const f64 magnitude = std::abs(freq[static_cast<size_t>(bin)]);
            frame.magnitudes[static_cast<size_t>(bin)] = config_.use_db
                                                             ? std::max(config_.db_floor,
                                                                        magnitude_to_db(
                                                                            magnitude,
                                                                            config_.db_floor))
                                                             : magnitude;
        }
        frames.push_back(std::move(frame));
    }
    return frames;
}

SpectrogramFrame STFT::compute_frame(const AudioBuffer& buffer,
                                     i64 center_sample,
                                     i32 channel) const {
    SpectrogramFrame frame;
    if (buffer.sample_rate() <= 0 || buffer.channels() <= 0) {
        return frame;
    }

    const auto mono = extract_mono_samples(buffer, channel);
    const i64 total_samples = static_cast<i64>(mono.size());
    const i32 fft_size = config_.fft_size;
    const i32 bins = bin_count();

    frame.time =
        static_cast<f64>(std::clamp<i64>(center_sample, 0, std::max<i64>(0, total_samples))) /
        static_cast<f64>(buffer.sample_rate());
    frame.magnitudes.resize(static_cast<size_t>(bins), config_.use_db ? config_.db_floor : 0.0);

    std::vector<f32> time_domain(static_cast<size_t>(fft_size), 0.0f);
    const i64 start = center_sample - fft_size / 2;
    for (i32 index = 0; index < fft_size; ++index) {
        const i64 sample_index = start + index;
        if (sample_index >= 0 && sample_index < total_samples) {
            time_domain[static_cast<size_t>(index)] = mono[static_cast<size_t>(sample_index)];
        }
    }
    fft_.apply_window(time_domain.data(), window_);

    std::vector<std::complex<f64>> freq(static_cast<size_t>(fft_size));
    fft_.forward(time_domain.data(), freq.data());

    for (i32 bin = 0; bin < bins; ++bin) {
        const f64 magnitude = std::abs(freq[static_cast<size_t>(bin)]);
        frame.magnitudes[static_cast<size_t>(bin)] =
            config_.use_db ? std::max(config_.db_floor, magnitude_to_db(magnitude, config_.db_floor))
                           : magnitude;
    }

    return frame;
}

f64 STFT::bin_frequency(i32 bin, i32 sample_rate) const {
    if (config_.fft_size <= 0 || sample_rate <= 0) {
        return 0.0;
    }
    return static_cast<f64>(bin) * static_cast<f64>(sample_rate) /
           static_cast<f64>(config_.fft_size);
}

AudioFeatureExtractor::AudioFeatureExtractor()
    : AudioFeatureExtractor(Config{}) {}

AudioFeatureExtractor::AudioFeatureExtractor(const Config& config)
    : config_(config)
    , stft_(STFT::Config{
          std::max(4, config.frame_size),
          std::max(1, config.hop_size),
          WindowFunction::Hann,
          false,
          -80.0,
      }) {
    config_.frame_size = stft_.config().fft_size;
    config_.hop_size = stft_.config().hop_size;
}

std::vector<AudioFeatureFrame> AudioFeatureExtractor::extract(const AudioBuffer& buffer,
                                                              i32 channel) const {
    std::vector<AudioFeatureFrame> features;
    if (buffer.sample_count() <= 0 || buffer.channels() <= 0 || buffer.sample_rate() <= 0) {
        return features;
    }

    const auto mono = extract_mono_samples(buffer, channel);
    const auto spectrogram = stft_.compute(buffer, channel);
    const i64 total_samples = static_cast<i64>(mono.size());
    const i32 frame_size = config_.frame_size;

    std::vector<f64> previous_magnitudes;
    features.reserve(spectrogram.size());

    for (size_t frame_index = 0; frame_index < spectrogram.size(); ++frame_index) {
        const i64 center_sample =
            static_cast<i64>(frame_index) * static_cast<i64>(config_.hop_size);
        const i64 start = std::max<i64>(0, center_sample - frame_size / 2);
        const i64 end = std::min<i64>(total_samples, center_sample + frame_size / 2);

        AudioFeatureFrame feature;
        feature.time = spectrogram[frame_index].time;

        algo::RunningMoments moments;
        f64 peak = 0.0;
        i64 zero_crossings = 0;
        for (i64 sample_index = start; sample_index < end; ++sample_index) {
            const f64 value = mono[static_cast<size_t>(sample_index)];
            moments.push(value);
            peak = std::max(peak, std::abs(value));

            if (sample_index > start) {
                const f64 previous = mono[static_cast<size_t>(sample_index - 1)];
                if ((previous >= 0.0 && value < 0.0) || (previous < 0.0 && value >= 0.0)) {
                    ++zero_crossings;
                }
            }
        }

        const i64 frame_sample_count = end - start;
        feature.rms = moments.empty() ? 0.0 : moments.rms();
        feature.peak = peak;
        feature.loudness_lufs =
            feature.rms > 1e-12 ? kLoudnessOffset + 20.0 * std::log10(feature.rms) : -100.0;
        feature.zero_crossing_rate =
            frame_sample_count > 1 ? static_cast<f64>(zero_crossings) /
                                         static_cast<f64>(frame_sample_count - 1)
                                   : 0.0;

        const auto& magnitudes = spectrogram[frame_index].magnitudes;
        f64 magnitude_sum = 0.0;
        f64 weighted_sum = 0.0;
        f64 total_energy = 0.0;
        for (i32 bin = 0; bin < static_cast<i32>(magnitudes.size()); ++bin) {
            const f64 magnitude = magnitudes[static_cast<size_t>(bin)];
            const f64 frequency = stft_.bin_frequency(bin, buffer.sample_rate());
            magnitude_sum += magnitude;
            weighted_sum += frequency * magnitude;
            total_energy += magnitude * magnitude;
        }
        feature.spectral_centroid =
            magnitude_sum > 1e-12 ? weighted_sum / magnitude_sum : 0.0;
        feature.spectral_rolloff = buffer.sample_rate() * 0.5;
        if (total_energy > 1e-12) {
            f64 cumulative = 0.0;
            for (i32 bin = 0; bin < static_cast<i32>(magnitudes.size()); ++bin) {
                const f64 magnitude = magnitudes[static_cast<size_t>(bin)];
                cumulative += magnitude * magnitude;
                if (cumulative >= total_energy * 0.85) {
                    feature.spectral_rolloff = stft_.bin_frequency(bin, buffer.sample_rate());
                    break;
                }
            }
        }

        feature.onset_strength = 0.0;
        if (!previous_magnitudes.empty() &&
            previous_magnitudes.size() == magnitudes.size()) {
            for (size_t bin = 0; bin < magnitudes.size(); ++bin) {
                const f64 diff = magnitudes[bin] - previous_magnitudes[bin];
                if (diff > 0.0) {
                    feature.onset_strength += diff;
                }
            }
        }
        previous_magnitudes = magnitudes;
        features.push_back(feature);
    }

    return features;
}

f64 AudioFeatureExtractor::integrated_loudness(const AudioBuffer& buffer, i32 channel) const {
    const auto mono = extract_mono_samples(buffer, channel);
    if (mono.empty()) {
        return -100.0;
    }

    const f64 mean_square =
        algo::mean_square(std::span<const f32>(mono.data(), mono.size()));
    return mean_square > 1e-20 ? kLoudnessOffset + 10.0 * std::log10(mean_square) : -100.0;
}

f64 AudioFeatureExtractor::true_peak(const AudioBuffer& buffer, i32 channel) const {
    const auto mono = extract_mono_samples(buffer, channel);
    const f64 peak = true_peak_linear(std::span<const f32>(mono.data(), mono.size()));
    return peak > 1e-20 ? 20.0 * std::log10(peak) : kMinDb;
}

f64 AudioFeatureExtractor::dynamic_range(const AudioBuffer& buffer, i32 channel) const {
    const auto features = extract(buffer, channel);
    std::vector<f64> rms_db;
    rms_db.reserve(features.size());

    for (const auto& feature : features) {
        if (feature.rms > 1e-6) {
            rms_db.push_back(20.0 * std::log10(feature.rms));
        }
    }

    if (rms_db.size() < 2) {
        return 0.0;
    }

    const std::span<const f64> values(rms_db.data(), rms_db.size());
    return algo::percentile(values, 0.95) - algo::percentile(values, 0.10);
}

BeatDetector::BeatDetector()
    : BeatDetector(Config{}) {}

BeatDetector::BeatDetector(const Config& config)
    : config_(config)
    , feature_extractor_(AudioFeatureExtractor::Config{
          std::max(4, config.frame_size),
          std::max(1, config.hop_size),
      }) {}

std::vector<f64> BeatDetector::compute_onset_envelope(const AudioBuffer& buffer,
                                                      i32 channel) const {
    const auto features = feature_extractor_.extract(buffer, channel);
    std::vector<f64> envelope(features.size(), 0.0);
    for (size_t index = 0; index < features.size(); ++index) {
        envelope[index] = features[index].onset_strength;
    }

    if (envelope.empty()) {
        return envelope;
    }

    std::vector<f64> whitened(envelope.size(), 0.0);
    for (size_t index = 0; index < envelope.size(); ++index) {
        const size_t history_start = index > 4 ? index - 4 : 0;
        f64 mean = 0.0;
        for (size_t history = history_start; history < index; ++history) {
            mean += envelope[history];
        }
        const f64 history_count = static_cast<f64>(index - history_start);
        if (history_count > 0.0) {
            mean /= history_count;
        }
        whitened[index] = std::max(0.0, envelope[index] - mean);
    }

    const f64 peak = *std::max_element(whitened.begin(), whitened.end());
    if (peak > 1e-12) {
        for (auto& value : whitened) {
            value /= peak;
        }
    }

    return whitened;
}

f64 BeatDetector::autocorrelation_tempo(const std::vector<f64>& onset_env,
                                        i32 sample_rate) const {
    return estimate_tempo(onset_env, sample_rate, config_).bpm;
}

TempoInfo BeatDetector::detect_tempo(const AudioBuffer& buffer, i32 channel) const {
    TempoInfo tempo;
    const auto onset_env = compute_onset_envelope(buffer, channel);
    if (buffer.sample_rate() <= 0) {
        return tempo;
    }

    const auto estimate = estimate_tempo(onset_env, buffer.sample_rate(), config_);
    tempo.bpm = estimate.bpm;
    tempo.confidence = estimate.confidence;
    tempo.beat_period = estimate.bpm > 1e-9 ? 60.0 / estimate.bpm : 0.0;

    const auto onsets = detect_onsets(buffer, channel);
    tempo.first_beat = 0.0;
    if (!onsets.empty() && tempo.beat_period > 1e-9) {
        f64 best_phase = 0.0;
        f64 best_score = -1.0;
        const f64 tolerance = std::max(tempo.beat_period * 0.1, 1e-3);

        for (f64 onset : onsets) {
            f64 phase = std::fmod(onset, tempo.beat_period);
            if (phase > tempo.beat_period * 0.5) {
                phase -= tempo.beat_period;
            }

            f64 score = 0.0;
            for (f64 candidate : onsets) {
                const f64 relative = candidate - phase;
                const f64 grid_index = std::round(relative / tempo.beat_period);
                const f64 error = std::abs(relative - grid_index * tempo.beat_period);
                score += std::exp(-error / tolerance);
            }

            if (score > best_score) {
                best_score = score;
                best_phase = phase;
            }
        }

        if (std::abs(best_phase) <= tempo.beat_period * 0.15) {
            tempo.first_beat = 0.0;
        } else {
            tempo.first_beat = best_phase > 0.0 ? best_phase : best_phase + tempo.beat_period;
        }
    } else if (!onsets.empty()) {
        tempo.first_beat = onsets.front();
    }
    return tempo;
}

std::vector<BeatInfo> BeatDetector::detect_beats(const AudioBuffer& buffer, i32 channel) const {
    std::vector<BeatInfo> beats;
    if (buffer.sample_count() <= 0 || buffer.sample_rate() <= 0) {
        return beats;
    }

    const auto tempo = detect_tempo(buffer, channel);
    const auto onset_env = compute_onset_envelope(buffer, channel);
    if (tempo.beat_period <= 0.0 || onset_env.empty()) {
        return beats;
    }

    const f64 duration = buffer.duration_seconds();
    const i32 hop = std::max(1, config_.hop_size);
    const i32 sample_rate = buffer.sample_rate();
    const i32 search_radius = std::max(
        1,
        static_cast<i32>(std::round(tempo.beat_period * sample_rate / hop * 0.20)));
    const f64 minimum_gap = tempo.beat_period * 0.35;

    i32 beat_number = 0;
    for (f64 expected_time = tempo.first_beat; expected_time < duration;
         expected_time += tempo.beat_period) {
        const i32 center_frame =
            static_cast<i32>(std::round(expected_time * sample_rate / hop));
        i32 best_index = -1;
        f64 best_strength = 0.0;

        for (i32 frame = center_frame - search_radius; frame <= center_frame + search_radius;
             ++frame) {
            if (frame < 0 || frame >= static_cast<i32>(onset_env.size())) {
                continue;
            }
            const f64 strength = onset_env[static_cast<size_t>(frame)];
            if (strength > best_strength) {
                best_strength = strength;
                best_index = frame;
            }
        }

        BeatInfo beat;
        if (best_index >= 0) {
            beat.time = static_cast<f64>(best_index * hop) / static_cast<f64>(sample_rate);
            beat.strength = best_strength;
        } else {
            beat.time = expected_time;
            beat.strength = 0.0;
        }
        beat.beat_number = beat_number++;

        if (!beats.empty() && (beat.time - beats.back().time) < minimum_gap) {
            if (beat.strength > beats.back().strength) {
                beats.back() = beat;
            }
            continue;
        }

        beats.push_back(beat);
    }

    return beats;
}

std::vector<f64> BeatDetector::detect_onsets(const AudioBuffer& buffer, i32 channel) const {
    std::vector<f64> onset_times;
    const auto onset_env = compute_onset_envelope(buffer, channel);
    if (buffer.sample_rate() <= 0 || onset_env.empty()) {
        return onset_times;
    }

    const i32 hop = std::max(1, config_.hop_size);
    const f64 min_interval = 0.05;

    for (size_t index = 0; index < onset_env.size(); ++index) {
        const f64 value = onset_env[index];
        const f64 previous = index == 0 ? value : onset_env[index - 1];
        const f64 next = (index + 1) < onset_env.size() ? onset_env[index + 1] : value;
        if (value < config_.onset_threshold || value < previous || value < next) {
            continue;
        }

        const f64 time = static_cast<f64>(index * hop) / static_cast<f64>(buffer.sample_rate());
        if (!onset_times.empty() && (time - onset_times.back()) < min_interval) {
            continue;
        }
        onset_times.push_back(time);
    }

    return onset_times;
}

void AudioReactiveBridge::set_audio(std::shared_ptr<AudioBuffer> buffer, i32 analysis_channel) {
    audio_ = std::move(buffer);
    analysis_channel_ = analysis_channel;
    features_.clear();
    spectrogram_.clear();
    beats_.clear();
    tempo_ = {};
}

void AudioReactiveBridge::add_binding(AudioReactiveBinding binding) {
    bindings_.push_back(std::move(binding));
}

void AudioReactiveBridge::remove_binding(std::string_view target_property) {
    bindings_.erase(
        std::remove_if(bindings_.begin(),
                       bindings_.end(),
                       [&](const AudioReactiveBinding& binding) {
                           return binding.target_property == target_property;
                       }),
        bindings_.end());
}

void AudioReactiveBridge::clear_bindings() {
    bindings_.clear();
}

std::vector<AudioReactiveBridge::ReactiveOutput> AudioReactiveBridge::evaluate(
    f64 time_seconds) const {
    std::vector<ReactiveOutput> outputs;
    outputs.reserve(bindings_.size());
    for (const auto& binding : bindings_) {
        outputs.push_back(
            ReactiveOutput{binding.target_property, compute_reactive_value(binding, time_seconds)});
    }
    return outputs;
}

void AudioReactiveBridge::pre_analyze() {
    features_.clear();
    spectrogram_.clear();
    beats_.clear();
    tempo_ = {};

    if (!audio_ || audio_->sample_count() <= 0 || audio_->sample_rate() <= 0) {
        return;
    }

    AudioFeatureExtractor feature_extractor;
    features_ = feature_extractor.extract(*audio_, analysis_channel_);

    STFT stft(STFT::Config{2048, 512, WindowFunction::Hann, false, -80.0});
    spectrogram_ = stft.compute(*audio_, analysis_channel_);

    BeatDetector detector;
    tempo_ = detector.detect_tempo(*audio_, analysis_channel_);
    beats_ = detector.detect_beats(*audio_, analysis_channel_);
}

f64 AudioReactiveBridge::band_energy(f64 time_seconds,
                                     f64 freq_low,
                                     f64 freq_high,
                                     f64 smoothing) const {
    if (spectrogram_.empty() || !audio_) {
        return 0.0;
    }

    const f64 clamped_low = std::max(0.0, std::min(freq_low, freq_high));
    const f64 clamped_high = std::max(clamped_low, std::max(freq_low, freq_high));

    return average_frame_value(
        spectrogram_,
        time_seconds,
        smoothing,
        [&](const SpectrogramFrame& frame) {
            if (frame.magnitudes.empty()) {
                return 0.0;
            }

            f64 energy = 0.0;
            i32 count = 0;
            const i32 fft_size = static_cast<i32>((frame.magnitudes.size() - 1) * 2);
            for (i32 bin = 0; bin < static_cast<i32>(frame.magnitudes.size()); ++bin) {
                const f64 frequency =
                    static_cast<f64>(bin) * static_cast<f64>(audio_->sample_rate()) /
                    static_cast<f64>(std::max(1, fft_size));
                if (frequency >= clamped_low && frequency <= clamped_high) {
                    const f64 magnitude = frame.magnitudes[static_cast<size_t>(bin)];
                    energy += magnitude * magnitude;
                    ++count;
                }
            }
            return count > 0 ? std::sqrt(energy / static_cast<f64>(count)) : 0.0;
        });
}

f64 AudioReactiveBridge::compute_reactive_value(const AudioReactiveBinding& binding,
                                                f64 time_seconds) const {
    const auto feature_value = [&](auto extractor) {
        return average_frame_value(
            features_,
            time_seconds,
            binding.smoothing,
            [&](const AudioFeatureFrame& frame) { return extractor(frame); });
    };

    f64 raw = 0.0;
    switch (binding.mode) {
    case AudioReactiveMode::Amplitude:
        if (!features_.empty()) {
            raw = feature_value([](const AudioFeatureFrame& frame) { return frame.rms; });
        } else if (audio_ && audio_->sample_rate() > 0) {
            const auto mono = extract_mono_samples(*audio_, analysis_channel_);
            const i64 center = static_cast<i64>(std::llround(time_seconds * audio_->sample_rate()));
            const i64 half_window = 1024;
            const i64 start = std::max<i64>(0, center - half_window);
            const i64 end = std::min<i64>(static_cast<i64>(mono.size()), center + half_window);
            if (end > start) {
                raw = algo::rms(std::span<const f32>(mono.data() + start,
                                                     static_cast<size_t>(end - start)));
            }
        }
        break;
    case AudioReactiveMode::Bass:
        raw = band_energy(time_seconds, 20.0, 250.0, binding.smoothing);
        break;
    case AudioReactiveMode::Mid:
        raw = band_energy(time_seconds, 250.0, 4000.0, binding.smoothing);
        break;
    case AudioReactiveMode::Treble:
        raw = band_energy(time_seconds, 4000.0, 20000.0, binding.smoothing);
        break;
    case AudioReactiveMode::Onset:
        raw = features_.empty()
                  ? 0.0
                  : feature_value([](const AudioFeatureFrame& frame) {
                        return frame.onset_strength;
                    });
        break;
    case AudioReactiveMode::Beat: {
        if (!beats_.empty()) {
            f64 nearest_distance = std::numeric_limits<f64>::max();
            for (const auto& beat : beats_) {
                nearest_distance = std::min(nearest_distance, std::abs(time_seconds - beat.time));
            }
            const f64 decay = 0.04 + std::clamp(binding.smoothing, 0.0, 1.0) * 0.18;
            raw = nearest_distance == std::numeric_limits<f64>::max()
                      ? 0.0
                      : std::exp(-nearest_distance / decay);
        }
        break;
    }
    case AudioReactiveMode::Spectrum:
    case AudioReactiveMode::Custom:
        raw = band_energy(time_seconds,
                          binding.freq_low,
                          binding.freq_high,
                          binding.smoothing);
        break;
    }

    raw *= binding.sensitivity;
    if (raw < binding.threshold) {
        raw = 0.0;
    }
    raw = std::clamp(raw, 0.0, 1.0);
    return binding.min_output + raw * (binding.max_output - binding.min_output);
}

} // namespace hola::dsp
