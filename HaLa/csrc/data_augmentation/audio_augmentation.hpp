#pragma once

#include "augmentation_base.hpp"
#include <cmath>
#include <algorithm>
#include <complex>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Audio Augmentation
// ============================================================================

// Time stretching
class TimeStretch : public Augmentation<AudioData> {
public:
    TimeStretch(float min_rate, float max_rate)
        : min_rate_(min_rate), max_rate_(max_rate) {}

    AudioData apply(const AudioData& audio) override {
        float rate = RandomUtils::uniform(min_rate_, max_rate_, rng_);
        return stretch(audio, rate);
    }

private:
    float min_rate_, max_rate_;

    AudioData stretch(const AudioData& audio, float rate) {
        int new_length = static_cast<int>(audio.samples.size() / rate);
        AudioData result(audio.sample_rate, audio.channels);
        result.samples.resize(new_length);

        for (int i = 0; i < new_length; ++i) {
            float src_idx = i * rate;
            int idx1 = static_cast<int>(src_idx);
            int idx2 = std::min(idx1 + 1, static_cast<int>(audio.samples.size()) - 1);
            float frac = src_idx - idx1;

            // Linear interpolation
            result.samples[i] = audio.samples[idx1] * (1.0f - frac) +
                               audio.samples[idx2] * frac;
        }

        return result;
    }
};

// Pitch shift
class PitchShift : public Augmentation<AudioData> {
public:
    PitchShift(float min_semitones, float max_semitones)
        : min_semitones_(min_semitones), max_semitones_(max_semitones) {}

    AudioData apply(const AudioData& audio) override {
        float semitones = RandomUtils::uniform(min_semitones_, max_semitones_, rng_);
        float rate = std::pow(2.0f, semitones / 12.0f);
        return shift(audio, rate);
    }

private:
    float min_semitones_, max_semitones_;

    AudioData shift(const AudioData& audio, float rate) {
        AudioData result = audio;

        // Simple pitch shift using resampling
        int new_length = static_cast<int>(audio.samples.size() / rate);
        std::vector<float> temp(new_length);

        for (int i = 0; i < new_length; ++i) {
            float src_idx = i * rate;
            int idx1 = static_cast<int>(src_idx);
            int idx2 = std::min(idx1 + 1, static_cast<int>(audio.samples.size()) - 1);
            float frac = src_idx - idx1;

            temp[i] = audio.samples[idx1] * (1.0f - frac) +
                     audio.samples[idx2] * frac;
        }

        // Resample back to original length
        result.samples.resize(audio.samples.size());
        for (size_t i = 0; i < result.samples.size(); ++i) {
            float src_idx = i * static_cast<float>(new_length) / result.samples.size();
            int idx1 = static_cast<int>(src_idx);
            int idx2 = std::min(idx1 + 1, new_length - 1);
            float frac = src_idx - idx1;

            result.samples[i] = temp[idx1] * (1.0f - frac) + temp[idx2] * frac;
        }

        return result;
    }
};

// Add noise
class AddNoise : public Augmentation<AudioData> {
public:
    AddNoise(float min_snr_db, float max_snr_db)
        : min_snr_db_(min_snr_db), max_snr_db_(max_snr_db) {}

    AudioData apply(const AudioData& audio) override {
        float snr_db = RandomUtils::uniform(min_snr_db_, max_snr_db_, rng_);
        return add_noise(audio, snr_db);
    }

private:
    float min_snr_db_, max_snr_db_;

    AudioData add_noise(const AudioData& audio, float snr_db) {
        AudioData result = audio;

        // Calculate signal power
        float signal_power = 0.0f;
        for (float sample : audio.samples) {
            signal_power += sample * sample;
        }
        signal_power /= audio.samples.size();

        // Calculate noise power from SNR
        float snr_linear = std::pow(10.0f, snr_db / 10.0f);
        float noise_power = signal_power / snr_linear;
        float noise_std = std::sqrt(noise_power);

        // Add Gaussian noise
        for (auto& sample : result.samples) {
            float noise = RandomUtils::normal(0.0f, noise_std, rng_);
            sample = std::clamp(sample + noise, -1.0f, 1.0f);
        }

        return result;
    }
};

// Time masking (SpecAugment)
class TimeMask : public Augmentation<AudioData> {
public:
    TimeMask(int max_mask_length, int n_masks = 1)
        : max_mask_length_(max_mask_length), n_masks_(n_masks) {}

    AudioData apply(const AudioData& audio) override {
        AudioData result = audio;

        for (int i = 0; i < n_masks_; ++i) {
            int mask_length = RandomUtils::randint(1, max_mask_length_, rng_);
            int start = RandomUtils::randint(0,
                std::max(0, static_cast<int>(audio.samples.size()) - mask_length), rng_);

            for (int j = start; j < start + mask_length && j < static_cast<int>(result.samples.size()); ++j) {
                result.samples[j] = 0.0f;
            }
        }

        return result;
    }

private:
    int max_mask_length_, n_masks_;
};

// Frequency masking (requires spectrogram representation)
class FrequencyMask : public Augmentation<AudioData> {
public:
    FrequencyMask(int max_mask_bins, int n_masks = 1)
        : max_mask_bins_(max_mask_bins), n_masks_(n_masks) {}

    AudioData apply(const AudioData& audio) override {
        // For simplicity, apply band-stop filter in time domain
        AudioData result = audio;

        for (int i = 0; i < n_masks_; ++i) {
            // Simple frequency masking by zeroing out frequency bands
            // In practice, this would be done in frequency domain
            int window_size = RandomUtils::randint(10, max_mask_bins_, rng_);

            // Apply simple moving average to simulate low-pass effect
            for (size_t j = 0; j < result.samples.size(); j += window_size) {
                float avg = 0.0f;
                int count = 0;
                for (int k = 0; k < window_size && j + k < result.samples.size(); ++k) {
                    avg += result.samples[j + k];
                    count++;
                }
                avg /= count;

                for (int k = 0; k < window_size && j + k < result.samples.size(); ++k) {
                    result.samples[j + k] = avg;
                }
            }
        }

        return result;
    }

private:
    int max_mask_bins_, n_masks_;
};

// Volume adjustment
class VolumeAdjustment : public Augmentation<AudioData> {
public:
    VolumeAdjustment(float min_gain_db, float max_gain_db)
        : min_gain_db_(min_gain_db), max_gain_db_(max_gain_db) {}

    AudioData apply(const AudioData& audio) override {
        float gain_db = RandomUtils::uniform(min_gain_db_, max_gain_db_, rng_);
        float gain_linear = std::pow(10.0f, gain_db / 20.0f);

        AudioData result = audio;
        for (auto& sample : result.samples) {
            sample = std::clamp(sample * gain_linear, -1.0f, 1.0f);
        }

        return result;
    }

private:
    float min_gain_db_, max_gain_db_;
};

// Polarity inversion
class PolarityInversion : public Augmentation<AudioData> {
public:
    AudioData apply(const AudioData& audio) override {
        AudioData result = audio;
        for (auto& sample : result.samples) {
            sample = -sample;
        }
        return result;
    }
};

// Random gain
class RandomGain : public Augmentation<AudioData> {
public:
    RandomGain(float min_gain, float max_gain)
        : min_gain_(min_gain), max_gain_(max_gain) {}

    AudioData apply(const AudioData& audio) override {
        float gain = RandomUtils::uniform(min_gain_, max_gain_, rng_);
        AudioData result = audio;
        for (auto& sample : result.samples) {
            sample = std::clamp(sample * gain, -1.0f, 1.0f);
        }
        return result;
    }

private:
    float min_gain_, max_gain_;
};

// Clipping distortion
class ClippingDistortion : public Augmentation<AudioData> {
public:
    ClippingDistortion(float min_percentile, float max_percentile)
        : min_percentile_(min_percentile), max_percentile_(max_percentile) {}

    AudioData apply(const AudioData& audio) override {
        float percentile = RandomUtils::uniform(min_percentile_, max_percentile_, rng_);

        // Find threshold based on percentile
        std::vector<float> sorted_abs = audio.samples;
        for (auto& val : sorted_abs) {
            val = std::abs(val);
        }
        std::sort(sorted_abs.begin(), sorted_abs.end());

        int idx = static_cast<int>(sorted_abs.size() * percentile);
        float threshold = sorted_abs[idx];

        AudioData result = audio;
        for (auto& sample : result.samples) {
            sample = std::clamp(sample, -threshold, threshold);
        }

        return result;
    }

private:
    float min_percentile_, max_percentile_;
};

// Reverb (simple implementation)
class SimpleReverb : public Augmentation<AudioData> {
public:
    SimpleReverb(float decay, int delay_samples)
        : decay_(decay), delay_samples_(delay_samples) {}

    AudioData apply(const AudioData& audio) override {
        AudioData result = audio;

        for (size_t i = delay_samples_; i < result.samples.size(); ++i) {
            result.samples[i] += result.samples[i - delay_samples_] * decay_;
            result.samples[i] = std::clamp(result.samples[i], -1.0f, 1.0f);
        }

        return result;
    }

private:
    float decay_;
    int delay_samples_;
};

} // namespace data_augmentation
} // namespace hala
