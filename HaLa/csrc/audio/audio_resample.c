/**
 * HaLa Audio Resampling Implementation
 *
 * Sinc-based resampling with windowed interpolation
 * Anti-aliasing filters for high-quality sample rate conversion
 */

#include "audio_resample.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Resampler state structure */
struct hala_resampler_state {
    uint32_t input_rate;
    uint32_t output_rate;
    uint16_t channels;
    hala_resample_quality_t quality;

    double ratio;  /* output_rate / input_rate */
    int filter_length;
    double* filter_coeffs;

    /* Ring buffer for history */
    double** history;  /* [channels][filter_length] */
    int history_pos;

    double phase;  /* Current fractional position */
};

/* Sinc function */
static inline double sinc(double x) {
    if (fabs(x) < 1e-10) return 1.0;
    double px = M_PI * x;
    return sin(px) / px;
}

/* Kaiser window */
static double kaiser_window(int n, int N, double beta) {
    double alpha = (N - 1) / 2.0;
    double x = (n - alpha) / alpha;

    /* Modified Bessel function I0 approximation */
    double i0_beta = 1.0;
    double term = 1.0;
    for (int k = 1; k < 20; k++) {
        term *= (beta * beta / 4.0) / (k * k);
        i0_beta += term;
    }

    double i0_arg = 1.0;
    term = 1.0;
    double arg = beta * sqrt(1.0 - x * x);
    for (int k = 1; k < 20; k++) {
        term *= (arg * arg / 4.0) / (k * k);
        i0_arg += term;
    }

    return i0_arg / i0_beta;
}

/* Create resampler state */
HALA_EXPORT hala_resampler_state_t* hala_resampler_create(
    uint32_t input_rate,
    uint32_t output_rate,
    uint16_t channels,
    hala_resample_quality_t quality
) {
    if (input_rate == 0 || output_rate == 0 || channels == 0) {
        return NULL;
    }

    hala_resampler_state_t* state = (hala_resampler_state_t*)calloc(1, sizeof(hala_resampler_state_t));
    if (!state) return NULL;

    state->input_rate = input_rate;
    state->output_rate = output_rate;
    state->channels = channels;
    state->quality = quality;
    state->ratio = (double)output_rate / input_rate;
    state->phase = 0.0;

    /* Determine filter length based on quality */
    switch (quality) {
        case HALA_RESAMPLE_QUALITY_FAST:
            state->filter_length = 4;
            break;
        case HALA_RESAMPLE_QUALITY_MEDIUM:
            state->filter_length = 32;
            break;
        case HALA_RESAMPLE_QUALITY_HIGH:
            state->filter_length = 128;
            break;
        case HALA_RESAMPLE_QUALITY_BEST:
            state->filter_length = 512;
            break;
        default:
            state->filter_length = 32;
    }

    /* Allocate filter coefficients */
    state->filter_coeffs = (double*)calloc(state->filter_length, sizeof(double));
    if (!state->filter_coeffs) {
        free(state);
        return NULL;
    }

    /* Generate windowed sinc filter */
    double cutoff = (state->ratio < 1.0) ? state->ratio : 1.0;
    cutoff *= 0.95;  /* Leave some margin */

    for (int i = 0; i < state->filter_length; i++) {
        double x = (i - state->filter_length / 2.0) * cutoff;
        state->filter_coeffs[i] = sinc(x) * kaiser_window(i, state->filter_length, 8.0);
    }

    /* Normalize filter */
    double sum = 0.0;
    for (int i = 0; i < state->filter_length; i++) {
        sum += state->filter_coeffs[i];
    }
    for (int i = 0; i < state->filter_length; i++) {
        state->filter_coeffs[i] /= sum;
    }

    /* Allocate history buffers */
    state->history = (double**)calloc(channels, sizeof(double*));
    if (!state->history) {
        free(state->filter_coeffs);
        free(state);
        return NULL;
    }

    for (uint16_t ch = 0; ch < channels; ch++) {
        state->history[ch] = (double*)calloc(state->filter_length, sizeof(double));
        if (!state->history[ch]) {
            for (uint16_t j = 0; j < ch; j++) {
                free(state->history[j]);
            }
            free(state->history);
            free(state->filter_coeffs);
            free(state);
            return NULL;
        }
    }

    state->history_pos = 0;

    return state;
}

/* Free resampler state */
HALA_EXPORT void hala_resampler_free(hala_resampler_state_t* state) {
    if (!state) return;

    if (state->filter_coeffs) {
        free(state->filter_coeffs);
    }

    if (state->history) {
        for (uint16_t ch = 0; ch < state->channels; ch++) {
            if (state->history[ch]) {
                free(state->history[ch]);
            }
        }
        free(state->history);
    }

    free(state);
}

/* Reset resampler state */
HALA_EXPORT void hala_resampler_reset(hala_resampler_state_t* state) {
    if (!state) return;

    state->phase = 0.0;
    state->history_pos = 0;

    for (uint16_t ch = 0; ch < state->channels; ch++) {
        memset(state->history[ch], 0, state->filter_length * sizeof(double));
    }
}

/* Process audio through resampler */
HALA_EXPORT hala_audio_buffer_t* hala_resampler_process(
    hala_resampler_state_t* state,
    const hala_audio_buffer_t* input
) {
    if (!state || !input || input->metadata.channels != state->channels) {
        return NULL;
    }

    uint64_t output_frames = (uint64_t)(input->metadata.num_frames * state->ratio + 0.5);

    hala_audio_buffer_t* output = hala_audio_buffer_create(
        state->output_rate,
        state->channels,
        output_frames,
        input->metadata.sample_format
    );

    if (!output) return NULL;

    const double* in = (const double*)input->data->data;
    double* out = (double*)output->data->data;

    double phase_inc = 1.0 / state->ratio;

    for (uint16_t ch = 0; ch < state->channels; ch++) {
        const double* in_ch = in + ch * input->metadata.num_frames;
        double* out_ch = out + ch * output_frames;

        double phase = state->phase;

        for (uint64_t i = 0; i < output_frames; i++) {
            int64_t base_idx = (int64_t)floor(phase);
            double frac = phase - base_idx;

            double sample = 0.0;

            /* Windowed sinc interpolation */
            for (int j = 0; j < state->filter_length; j++) {
                int64_t idx = base_idx + j - state->filter_length / 2;

                double input_sample;
                if (idx < 0) {
                    /* Use history */
                    int hist_idx = (state->history_pos + state->filter_length + idx) % state->filter_length;
                    input_sample = state->history[ch][hist_idx];
                } else if (idx < (int64_t)input->metadata.num_frames) {
                    input_sample = in_ch[idx];
                } else {
                    input_sample = 0.0;
                }

                /* Apply windowed sinc with fractional delay */
                double x = (j - state->filter_length / 2.0 - frac);
                double h = sinc(x) * state->filter_coeffs[j];
                sample += input_sample * h;
            }

            out_ch[i] = sample;
            phase += phase_inc;
        }

        /* Update history */
        int history_samples = (state->filter_length < (int)input->metadata.num_frames)
                              ? state->filter_length
                              : (int)input->metadata.num_frames;

        for (int j = 0; j < history_samples; j++) {
            int hist_idx = (state->history_pos + j) % state->filter_length;
            state->history[ch][hist_idx] = in_ch[input->metadata.num_frames - history_samples + j];
        }
    }

    state->phase = fmod(state->phase + input->metadata.num_frames * state->ratio, 1.0);
    state->history_pos = (state->history_pos + input->metadata.num_frames) % state->filter_length;

    return output;
}

/* One-shot resampling */
HALA_EXPORT hala_audio_buffer_t* hala_audio_resample(
    const hala_audio_buffer_t* buffer,
    uint32_t target_sample_rate,
    hala_resample_quality_t quality
) {
    if (!buffer || target_sample_rate == 0) return NULL;

    if (buffer->metadata.sample_rate == target_sample_rate) {
        return hala_audio_buffer_clone(buffer);
    }

    hala_resampler_state_t* state = hala_resampler_create(
        buffer->metadata.sample_rate,
        target_sample_rate,
        buffer->metadata.channels,
        quality
    );

    if (!state) return NULL;

    hala_audio_buffer_t* result = hala_resampler_process(state, buffer);

    hala_resampler_free(state);

    return result;
}

/* Resample by ratio */
HALA_EXPORT hala_audio_buffer_t* hala_audio_resample_ratio(
    const hala_audio_buffer_t* buffer,
    double ratio,
    hala_resample_quality_t quality
) {
    if (!buffer || ratio <= 0.0) return NULL;

    uint32_t target_rate = (uint32_t)(buffer->metadata.sample_rate * ratio + 0.5);

    return hala_audio_resample(buffer, target_rate, quality);
}

/* Pitch shift using resampling */
HALA_EXPORT hala_audio_buffer_t* hala_audio_pitch_shift(
    const hala_audio_buffer_t* buffer,
    double semitones
) {
    if (!buffer) return NULL;

    /* Convert semitones to ratio */
    double ratio = pow(2.0, semitones / 12.0);

    return hala_audio_resample_ratio(buffer, ratio, HALA_RESAMPLE_QUALITY_HIGH);
}

/* Time stretching (simplified - just resample and adjust metadata) */
HALA_EXPORT hala_audio_buffer_t* hala_audio_time_stretch(
    const hala_audio_buffer_t* buffer,
    double ratio
) {
    if (!buffer || ratio <= 0.0) return NULL;

    /* For proper time stretching, we'd need phase vocoder or similar
     * This is a simplified version that just resamples */

    hala_audio_buffer_t* result = hala_audio_resample_ratio(
        buffer, 1.0 / ratio, HALA_RESAMPLE_QUALITY_HIGH
    );

    if (result) {
        /* Adjust sample rate back to original */
        result->metadata.sample_rate = buffer->metadata.sample_rate;
        result->metadata.duration_seconds = (double)result->metadata.num_frames / result->metadata.sample_rate;
    }

    return result;
}

/* Bit depth conversion with dithering */
HALA_EXPORT hala_audio_buffer_t* hala_audio_convert_bit_depth(
    const hala_audio_buffer_t* buffer,
    uint16_t target_bits,
    bool dither
) {
    if (!buffer) return NULL;

    /* Clone buffer (we work in float64 internally) */
    hala_audio_buffer_t* result = hala_audio_buffer_clone(buffer);
    if (!result) return NULL;

    if (dither && target_bits < 24) {
        /* Apply triangular dither */
        double* data = (double*)result->data->data;
        uint64_t total_samples = result->metadata.num_frames * result->metadata.channels;

        double dither_amp = 1.0 / (1 << target_bits);

        for (uint64_t i = 0; i < total_samples; i++) {
            /* Triangular dither: sum of two uniform random values */
            double r1 = ((double)rand() / RAND_MAX) - 0.5;
            double r2 = ((double)rand() / RAND_MAX) - 0.5;
            double dither_val = (r1 + r2) * dither_amp;

            data[i] += dither_val;
        }
    }

    result->metadata.bits_per_sample = target_bits;

    return result;
}

/* Apply dithering */
HALA_EXPORT hala_audio_buffer_t* hala_audio_apply_dither(
    const hala_audio_buffer_t* buffer,
    uint16_t target_bits
) {
    return hala_audio_convert_bit_depth(buffer, target_bits, true);
}
