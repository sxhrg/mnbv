/**
 * HaLa Audio Analysis Implementation
 * Core analysis functions: spectrum, loudness, features
 */

#include "audio_analysis.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Window functions */
static void apply_window(double* data, uint32_t size, const char* window_type) {
    if (strcmp(window_type, "hann") == 0) {
        for (uint32_t i = 0; i < size; i++) {
            data[i] *= 0.5 * (1.0 - cos(2.0 * M_PI * i / (size - 1)));
        }
    } else if (strcmp(window_type, "hamming") == 0) {
        for (uint32_t i = 0; i < size; i++) {
            data[i] *= 0.54 - 0.46 * cos(2.0 * M_PI * i / (size - 1));
        }
    } else if (strcmp(window_type, "blackman") == 0) {
        for (uint32_t i = 0; i < size; i++) {
            double a0 = 0.42, a1 = 0.5, a2 = 0.08;
            data[i] *= a0 - a1 * cos(2.0 * M_PI * i / (size - 1))
                       + a2 * cos(4.0 * M_PI * i / (size - 1));
        }
    }
    /* "rectangular" or unknown: no windowing */
}

/* Simple DFT for spectrum computation */
static void compute_dft(const double* input, double* mag, double* phase, uint32_t size) {
    uint32_t num_bins = size / 2 + 1;

    for (uint32_t k = 0; k < num_bins; k++) {
        double re = 0.0, im = 0.0;
        for (uint32_t n = 0; n < size; n++) {
            double angle = -2.0 * M_PI * k * n / size;
            re += input[n] * cos(angle);
            im += input[n] * sin(angle);
        }
        mag[k] = sqrt(re * re + im * im) / size;
        phase[k] = atan2(im, re);
    }
}

HALA_EXPORT hala_spectrum_t* hala_audio_compute_spectrum(
    const hala_audio_buffer_t* buffer,
    uint32_t fft_size, uint32_t hop_size,
    const char* window_type
) {
    if (!buffer || fft_size == 0 || hop_size == 0) return NULL;

    /* Use first channel for mono analysis */
    const double* audio = (const double*)buffer->data->data;
    uint64_t num_samples = buffer->metadata.num_frames;

    uint64_t num_frames = (num_samples - fft_size) / hop_size + 1;
    uint32_t num_bins = fft_size / 2 + 1;

    hala_spectrum_t* spec = (hala_spectrum_t*)calloc(1, sizeof(hala_spectrum_t));
    if (!spec) return NULL;

    spec->num_frames = num_frames;
    spec->fft_size = fft_size;
    spec->hop_size = hop_size;
    spec->num_bins = num_bins;

    spec->frequencies = (double*)malloc(num_bins * sizeof(double));
    spec->magnitudes = (double*)calloc(num_frames * num_bins, sizeof(double));
    spec->phases = (double*)calloc(num_frames * num_bins, sizeof(double));

    if (!spec->frequencies || !spec->magnitudes || !spec->phases) {
        hala_spectrum_free(spec);
        return NULL;
    }

    /* Compute frequency bins */
    double freq_resolution = (double)buffer->metadata.sample_rate / fft_size;
    for (uint32_t i = 0; i < num_bins; i++) {
        spec->frequencies[i] = i * freq_resolution;
    }

    /* Compute spectrum for each frame */
    double* frame_buffer = (double*)malloc(fft_size * sizeof(double));
    if (!frame_buffer) {
        hala_spectrum_free(spec);
        return NULL;
    }

    for (uint64_t frame = 0; frame < num_frames; frame++) {
        uint64_t offset = frame * hop_size;

        /* Copy and window frame */
        memcpy(frame_buffer, audio + offset, fft_size * sizeof(double));
        apply_window(frame_buffer, fft_size, window_type);

        /* Compute DFT */
        compute_dft(frame_buffer,
                   spec->magnitudes + frame * num_bins,
                   spec->phases + frame * num_bins,
                   fft_size);
    }

    free(frame_buffer);
    return spec;
}

HALA_EXPORT void hala_spectrum_free(hala_spectrum_t* spectrum) {
    if (!spectrum) return;
    if (spectrum->frequencies) free(spectrum->frequencies);
    if (spectrum->magnitudes) free(spectrum->magnitudes);
    if (spectrum->phases) free(spectrum->phases);
    free(spectrum);
}

HALA_EXPORT hala_array_t* hala_spectrum_to_db(const hala_spectrum_t* spectrum) {
    if (!spectrum) return NULL;

    int64_t shape[2] = { spectrum->num_frames, spectrum->num_bins };
    hala_array_t* result = hala_array_empty(2, shape, HALA_F64);
    if (!result) return NULL;

    double* out = (double*)result->data;
    uint64_t total = spectrum->num_frames * spectrum->num_bins;

    for (uint64_t i = 0; i < total; i++) {
        double mag = spectrum->magnitudes[i];
        out[i] = 20.0 * log10(mag + 1e-10);  /* Avoid log(0) */
    }

    return result;
}

/* Loudness measurement (simplified) */
HALA_EXPORT hala_loudness_result_t hala_audio_measure_loudness(
    const hala_audio_buffer_t* buffer
) {
    hala_loudness_result_t result = {0};

    if (!buffer) return result;

    const double* data = (const double*)buffer->data->data;
    uint64_t total_samples = buffer->metadata.num_frames * buffer->metadata.channels;

    /* Compute RMS */
    double sum_squares = 0.0;
    double peak = 0.0;

    for (uint64_t i = 0; i < total_samples; i++) {
        double sample = data[i];
        sum_squares += sample * sample;
        double abs_sample = fabs(sample);
        if (abs_sample > peak) peak = abs_sample;
    }

    double rms = sqrt(sum_squares / total_samples);

    /* Convert to LUFS (simplified, not full ITU-R BS.1770) */
    result.integrated_loudness = -0.691 + 10.0 * log10(rms + 1e-10);
    result.true_peak = 20.0 * log10(peak + 1e-10);
    result.momentary_max = result.integrated_loudness;
    result.short_term_max = result.integrated_loudness;
    result.loudness_range = 0.0;

    return result;
}

HALA_EXPORT double hala_audio_measure_rms(const hala_audio_buffer_t* buffer) {
    if (!buffer) return 0.0;

    const double* data = (const double*)buffer->data->data;
    uint64_t total_samples = buffer->metadata.num_frames * buffer->metadata.channels;

    double sum = 0.0;
    for (uint64_t i = 0; i < total_samples; i++) {
        sum += data[i] * data[i];
    }

    return sqrt(sum / total_samples);
}

HALA_EXPORT double hala_audio_measure_peak(const hala_audio_buffer_t* buffer) {
    if (!buffer) return 0.0;

    const double* data = (const double*)buffer->data->data;
    uint64_t total_samples = buffer->metadata.num_frames * buffer->metadata.channels;

    double peak = 0.0;
    for (uint64_t i = 0; i < total_samples; i++) {
        double abs_val = fabs(data[i]);
        if (abs_val > peak) peak = abs_val;
    }

    return peak;
}

HALA_EXPORT double hala_audio_measure_crest_factor(const hala_audio_buffer_t* buffer) {
    double peak = hala_audio_measure_peak(buffer);
    double rms = hala_audio_measure_rms(buffer);

    if (rms < 1e-10) return 0.0;
    return 20.0 * log10(peak / rms);
}

/* Spectral features */
HALA_EXPORT double hala_audio_spectral_centroid(
    const hala_spectrum_t* spectrum, uint64_t frame_index
) {
    if (!spectrum || frame_index >= spectrum->num_frames) return 0.0;

    const double* mag = spectrum->magnitudes + frame_index * spectrum->num_bins;
    const double* freq = spectrum->frequencies;

    double weighted_sum = 0.0;
    double total_mag = 0.0;

    for (uint32_t i = 0; i < spectrum->num_bins; i++) {
        weighted_sum += freq[i] * mag[i];
        total_mag += mag[i];
    }

    return (total_mag > 1e-10) ? (weighted_sum / total_mag) : 0.0;
}

HALA_EXPORT double hala_audio_spectral_rolloff(
    const hala_spectrum_t* spectrum, uint64_t frame_index, double percentile
) {
    if (!spectrum || frame_index >= spectrum->num_frames) return 0.0;

    const double* mag = spectrum->magnitudes + frame_index * spectrum->num_bins;
    const double* freq = spectrum->frequencies;

    /* Compute total energy */
    double total_energy = 0.0;
    for (uint32_t i = 0; i < spectrum->num_bins; i++) {
        total_energy += mag[i];
    }

    double threshold = total_energy * percentile;
    double cumulative = 0.0;

    for (uint32_t i = 0; i < spectrum->num_bins; i++) {
        cumulative += mag[i];
        if (cumulative >= threshold) {
            return freq[i];
        }
    }

    return freq[spectrum->num_bins - 1];
}

HALA_EXPORT double hala_audio_spectral_flatness(
    const hala_spectrum_t* spectrum, uint64_t frame_index
) {
    if (!spectrum || frame_index >= spectrum->num_frames) return 0.0;

    const double* mag = spectrum->magnitudes + frame_index * spectrum->num_bins;

    double geometric_mean = 0.0;
    double arithmetic_mean = 0.0;

    for (uint32_t i = 0; i < spectrum->num_bins; i++) {
        geometric_mean += log(mag[i] + 1e-10);
        arithmetic_mean += mag[i];
    }

    geometric_mean = exp(geometric_mean / spectrum->num_bins);
    arithmetic_mean /= spectrum->num_bins;

    return (arithmetic_mean > 1e-10) ? (geometric_mean / arithmetic_mean) : 0.0;
}

/* Zero-crossing rate */
HALA_EXPORT hala_array_t* hala_audio_zero_crossing_rate(
    const hala_audio_buffer_t* buffer,
    uint32_t frame_length, uint32_t hop_length
) {
    if (!buffer || frame_length == 0 || hop_length == 0) return NULL;

    const double* audio = (const double*)buffer->data->data;
    uint64_t num_samples = buffer->metadata.num_frames;

    uint64_t num_frames = (num_samples - frame_length) / hop_length + 1;
    int64_t shape = num_frames;

    hala_array_t* result = hala_array_empty(1, &shape, HALA_F64);
    if (!result) return NULL;

    double* out = (double*)result->data;

    for (uint64_t frame = 0; frame < num_frames; frame++) {
        uint64_t offset = frame * hop_length;
        uint32_t crossings = 0;

        for (uint32_t i = 1; i < frame_length; i++) {
            if ((audio[offset + i] >= 0.0 && audio[offset + i - 1] < 0.0) ||
                (audio[offset + i] < 0.0 && audio[offset + i - 1] >= 0.0)) {
                crossings++;
            }
        }

        out[frame] = (double)crossings / frame_length;
    }

    return result;
}

/* Autocorrelation */
HALA_EXPORT hala_array_t* hala_audio_autocorrelation(
    const hala_audio_buffer_t* buffer, uint32_t max_lag
) {
    if (!buffer || max_lag == 0) return NULL;

    const double* audio = (const double*)buffer->data->data;
    uint64_t num_samples = buffer->metadata.num_frames;

    if (max_lag > num_samples) max_lag = num_samples;

    int64_t shape = max_lag;
    hala_array_t* result = hala_array_empty(1, &shape, HALA_F64);
    if (!result) return NULL;

    double* out = (double*)result->data;

    for (uint32_t lag = 0; lag < max_lag; lag++) {
        double sum = 0.0;
        for (uint64_t i = 0; i < num_samples - lag; i++) {
            sum += audio[i] * audio[i + lag];
        }
        out[lag] = sum / (num_samples - lag);
    }

    return result;
}

/* Silence detection */
HALA_EXPORT hala_silence_region_t* hala_audio_detect_silence(
    const hala_audio_buffer_t* buffer,
    double threshold_db, uint32_t min_silence_frames,
    uint64_t* num_regions
) {
    if (!buffer || !num_regions) return NULL;

    const double* audio = (const double*)buffer->data->data;
    uint64_t num_samples = buffer->metadata.num_frames;

    double threshold_linear = pow(10.0, threshold_db / 20.0);

    /* First pass: count regions */
    uint64_t count = 0;
    bool in_silence = false;
    uint64_t silence_start = 0;
    uint32_t silence_length = 0;

    for (uint64_t i = 0; i < num_samples; i++) {
        bool is_silent = fabs(audio[i]) < threshold_linear;

        if (is_silent) {
            if (!in_silence) {
                silence_start = i;
                silence_length = 1;
                in_silence = true;
            } else {
                silence_length++;
            }
        } else {
            if (in_silence && silence_length >= min_silence_frames) {
                count++;
            }
            in_silence = false;
            silence_length = 0;
        }
    }

    if (in_silence && silence_length >= min_silence_frames) {
        count++;
    }

    *num_regions = count;
    if (count == 0) return NULL;

    hala_silence_region_t* regions = (hala_silence_region_t*)malloc(
        count * sizeof(hala_silence_region_t)
    );
    if (!regions) return NULL;

    /* Second pass: fill regions */
    uint64_t region_idx = 0;
    in_silence = false;
    silence_length = 0;

    for (uint64_t i = 0; i < num_samples; i++) {
        bool is_silent = fabs(audio[i]) < threshold_linear;

        if (is_silent) {
            if (!in_silence) {
                silence_start = i;
                silence_length = 1;
                in_silence = true;
            } else {
                silence_length++;
            }
        } else {
            if (in_silence && silence_length >= min_silence_frames) {
                regions[region_idx].start_frame = silence_start;
                regions[region_idx].end_frame = i;
                region_idx++;
            }
            in_silence = false;
            silence_length = 0;
        }
    }

    if (in_silence && silence_length >= min_silence_frames) {
        regions[region_idx].start_frame = silence_start;
        regions[region_idx].end_frame = num_samples;
    }

    return regions;
}

/* Mel scale conversion */
static double hz_to_mel(double hz) {
    return 2595.0 * log10(1.0 + hz / 700.0);
}

static double mel_to_hz(double mel) {
    return 700.0 * (pow(10.0, mel / 2595.0) - 1.0);
}

/* Mel spectrogram */
HALA_EXPORT hala_mel_spectrum_t* hala_audio_compute_mel_spectrum(
    const hala_audio_buffer_t* buffer,
    uint32_t fft_size, uint32_t hop_size,
    uint32_t num_mels, double fmin, double fmax
) {
    if (!buffer || num_mels == 0) return NULL;

    /* First compute regular spectrum */
    hala_spectrum_t* spec = hala_audio_compute_spectrum(
        buffer, fft_size, hop_size, "hann"
    );
    if (!spec) return NULL;

    hala_mel_spectrum_t* mel_spec = (hala_mel_spectrum_t*)calloc(
        1, sizeof(hala_mel_spectrum_t)
    );
    if (!mel_spec) {
        hala_spectrum_free(spec);
        return NULL;
    }

    mel_spec->num_frames = spec->num_frames;
    mel_spec->num_mels = num_mels;
    mel_spec->mel_frequencies = (double*)malloc(num_mels * sizeof(double));
    mel_spec->mel_spectrogram = (double*)calloc(
        spec->num_frames * num_mels, sizeof(double)
    );

    if (!mel_spec->mel_frequencies || !mel_spec->mel_spectrogram) {
        hala_mel_spectrum_free(mel_spec);
        hala_spectrum_free(spec);
        return NULL;
    }

    /* Create mel filterbank */
    double mel_min = hz_to_mel(fmin);
    double mel_max = hz_to_mel(fmax);

    for (uint32_t i = 0; i < num_mels; i++) {
        double mel = mel_min + (mel_max - mel_min) * i / (num_mels - 1);
        mel_spec->mel_frequencies[i] = mel_to_hz(mel);
    }

    /* Apply mel filterbank to spectrum */
    for (uint64_t frame = 0; frame < spec->num_frames; frame++) {
        for (uint32_t mel = 0; mel < num_mels; mel++) {
            double sum = 0.0;
            /* Simplified: just average nearby bins */
            for (uint32_t bin = 0; bin < spec->num_bins; bin++) {
                double freq = spec->frequencies[bin];
                if (freq >= fmin && freq <= fmax) {
                    sum += spec->magnitudes[frame * spec->num_bins + bin];
                }
            }
            mel_spec->mel_spectrogram[frame * num_mels + mel] = sum / spec->num_bins;
        }
    }

    hala_spectrum_free(spec);
    return mel_spec;
}

HALA_EXPORT void hala_mel_spectrum_free(hala_mel_spectrum_t* mel_spec) {
    if (!mel_spec) return;
    if (mel_spec->mel_frequencies) free(mel_spec->mel_frequencies);
    if (mel_spec->mel_spectrogram) free(mel_spec->mel_spectrogram);
    free(mel_spec);
}
