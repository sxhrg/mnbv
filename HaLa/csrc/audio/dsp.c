/**
 * HaLa Audio DSP C Kernels
 *
 * Low-level audio processing: FFT-based spectrum, filters, effects.
 * These are SIMD-optimized hot paths called from Zig I/O layer.
 */

#include "hala.h"
#include "hala_array.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── Audio spectrum analysis ─────────────────────────────────── */

/**
 * Compute power spectrum of audio signal.
 * Input: 1D float64 array (time domain)
 * Output: 1D float64 array (power spectrum, N/2+1 bins)
 */
HALA_EXPORT hala_array_t* hala_audio_power_spectrum(
    const hala_array_t* signal,
    int window_size,
    int hop_size
) {
    if (!signal || signal->ndim != 1) return NULL;

    int64_t n = signal->size;
    int num_frames = (int)((n - window_size) / hop_size) + 1;
    if (num_frames <= 0) return NULL;

    int spec_bins = window_size / 2 + 1;
    int64_t shape[2] = { num_frames, spec_bins };
    hala_array_t* result = hala_array_zeros(2, shape, HALA_F64);
    if (!result) return NULL;

    const double* x = (const double*)signal->data;
    double* out = (double*)result->data;

    /* Hann window */
    double* window = (double*)HALA_ALIGNED_ALLOC(window_size * sizeof(double), 64);
    if (!window) { hala_array_decref(result); return NULL; }

    for (int i = 0; i < window_size; i++) {
        window[i] = 0.5 * (1.0 - cos(2.0 * M_PI * i / (window_size - 1)));
    }

    /* Temporary buffers for DFT */
    double* re = (double*)HALA_ALIGNED_ALLOC(window_size * sizeof(double), 64);
    double* im = (double*)HALA_ALIGNED_ALLOC(window_size * sizeof(double), 64);
    if (!re || !im) {
        HALA_ALIGNED_FREE(window);
        if (re) HALA_ALIGNED_FREE(re);
        if (im) HALA_ALIGNED_FREE(im);
        hala_array_decref(result);
        return NULL;
    }

    for (int f = 0; f < num_frames; f++) {
        int offset = f * hop_size;

        /* Apply window */
        for (int i = 0; i < window_size; i++) {
            re[i] = x[offset + i] * window[i];
            im[i] = 0.0;
        }

        /* Simple DFT for spectrum (use hala_fft for production) */
        for (int k = 0; k < spec_bins; k++) {
            double sum_re = 0.0, sum_im = 0.0;
            for (int n2 = 0; n2 < window_size; n2++) {
                double angle = -2.0 * M_PI * k * n2 / window_size;
                sum_re += re[n2] * cos(angle);
                sum_im += re[n2] * sin(angle);
            }
            out[f * spec_bins + k] = (sum_re * sum_re + sum_im * sum_im) / window_size;
        }
    }

    HALA_ALIGNED_FREE(window);
    HALA_ALIGNED_FREE(re);
    HALA_ALIGNED_FREE(im);

    return result;
}

/* ── Audio filters ───────────────────────────────────────────── */

/**
 * Apply a biquad filter to audio signal.
 * Coefficients: b0, b1, b2, a1, a2 (a0 normalized to 1)
 */
HALA_EXPORT hala_array_t* hala_audio_biquad(
    const hala_array_t* signal,
    double b0, double b1, double b2,
    double a1, double a2
) {
    if (!signal || signal->ndim != 1) return NULL;

    int64_t n = signal->size;
    hala_array_t* result = hala_array_empty(1, &n, HALA_F64);
    if (!result) return NULL;

    const double* x = (const double*)signal->data;
    double* y = (double*)result->data;

    double x1 = 0.0, x2 = 0.0;
    double y1 = 0.0, y2 = 0.0;

    for (int64_t i = 0; i < n; i++) {
        y[i] = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x[i];
        y2 = y1; y1 = y[i];
    }

    return result;
}

/**
 * Design biquad lowpass filter coefficients.
 * Returns array of 5 coefficients: [b0, b1, b2, a1, a2]
 */
HALA_EXPORT hala_array_t* hala_audio_lowpass_coeffs(
    double sample_rate,
    double cutoff_freq,
    double q_factor
) {
    int64_t shape = 5;
    hala_array_t* result = hala_array_empty(1, &shape, HALA_F64);
    if (!result) return NULL;

    double* c = (double*)result->data;
    double w0 = 2.0 * M_PI * cutoff_freq / sample_rate;
    double alpha = sin(w0) / (2.0 * q_factor);
    double cos_w0 = cos(w0);

    double a0 = 1.0 + alpha;
    c[0] = ((1.0 - cos_w0) / 2.0) / a0;  /* b0 */
    c[1] = (1.0 - cos_w0) / a0;            /* b1 */
    c[2] = ((1.0 - cos_w0) / 2.0) / a0;  /* b2 */
    c[3] = (-2.0 * cos_w0) / a0;           /* a1 */
    c[4] = (1.0 - alpha) / a0;             /* a2 */

    return result;
}

/**
 * Design biquad highpass filter coefficients.
 */
HALA_EXPORT hala_array_t* hala_audio_highpass_coeffs(
    double sample_rate,
    double cutoff_freq,
    double q_factor
) {
    int64_t shape = 5;
    hala_array_t* result = hala_array_empty(1, &shape, HALA_F64);
    if (!result) return NULL;

    double* c = (double*)result->data;
    double w0 = 2.0 * M_PI * cutoff_freq / sample_rate;
    double alpha = sin(w0) / (2.0 * q_factor);
    double cos_w0 = cos(w0);

    double a0 = 1.0 + alpha;
    c[0] = ((1.0 + cos_w0) / 2.0) / a0;
    c[1] = -(1.0 + cos_w0) / a0;
    c[2] = ((1.0 + cos_w0) / 2.0) / a0;
    c[3] = (-2.0 * cos_w0) / a0;
    c[4] = (1.0 - alpha) / a0;

    return result;
}

/**
 * Design biquad bandpass filter coefficients.
 */
HALA_EXPORT hala_array_t* hala_audio_bandpass_coeffs(
    double sample_rate,
    double center_freq,
    double q_factor
) {
    int64_t shape = 5;
    hala_array_t* result = hala_array_empty(1, &shape, HALA_F64);
    if (!result) return NULL;

    double* c = (double*)result->data;
    double w0 = 2.0 * M_PI * center_freq / sample_rate;
    double alpha = sin(w0) / (2.0 * q_factor);
    double cos_w0 = cos(w0);

    double a0 = 1.0 + alpha;
    c[0] = alpha / a0;
    c[1] = 0.0;
    c[2] = -alpha / a0;
    c[3] = (-2.0 * cos_w0) / a0;
    c[4] = (1.0 - alpha) / a0;

    return result;
}

/* ── Audio effects ───────────────────────────────────────────── */

/**
 * Apply gain (amplitude scaling) to audio signal.
 */
HALA_EXPORT hala_array_t* hala_audio_gain(
    const hala_array_t* signal,
    double gain_db
) {
    if (!signal) return NULL;

    double gain_linear = pow(10.0, gain_db / 20.0);
    int64_t n = signal->size;
    hala_array_t* result = hala_array_empty(signal->ndim, signal->shape, HALA_F64);
    if (!result) return NULL;

    const double* x = (const double*)signal->data;
    double* y = (double*)result->data;

    for (int64_t i = 0; i < n; i++) {
        y[i] = x[i] * gain_linear;
    }

    return result;
}

/**
 * Normalize audio to peak amplitude of 1.0.
 */
HALA_EXPORT hala_array_t* hala_audio_normalize(const hala_array_t* signal) {
    if (!signal) return NULL;

    int64_t n = signal->size;
    const double* x = (const double*)signal->data;

    /* Find peak */
    double peak = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double a = fabs(x[i]);
        if (a > peak) peak = a;
    }

    if (peak < 1e-15) peak = 1.0; /* avoid division by zero */

    hala_array_t* result = hala_array_empty(signal->ndim, signal->shape, HALA_F64);
    if (!result) return NULL;

    double* y = (double*)result->data;
    double inv_peak = 1.0 / peak;

    for (int64_t i = 0; i < n; i++) {
        y[i] = x[i] * inv_peak;
    }

    return result;
}

/**
 * Mix two audio signals with given weights.
 */
HALA_EXPORT hala_array_t* hala_audio_mix(
    const hala_array_t* a,
    const hala_array_t* b,
    double weight_a,
    double weight_b
) {
    if (!a || !b) return NULL;

    int64_t n = a->size < b->size ? a->size : b->size;
    hala_array_t* result = hala_array_empty(1, &n, HALA_F64);
    if (!result) return NULL;

    const double* xa = (const double*)a->data;
    const double* xb = (const double*)b->data;
    double* y = (double*)result->data;

    for (int64_t i = 0; i < n; i++) {
        y[i] = xa[i] * weight_a + xb[i] * weight_b;
    }

    return result;
}

/**
 * Compute RMS (Root Mean Square) energy of audio signal.
 */
HALA_EXPORT double hala_audio_rms(const hala_array_t* signal) {
    if (!signal || signal->size == 0) return 0.0;

    const double* x = (const double*)signal->data;
    int64_t n = signal->size;
    double sum = 0.0;

    for (int64_t i = 0; i < n; i++) {
        sum += x[i] * x[i];
    }

    return sqrt(sum / n);
}

/**
 * Generate a sine wave tone.
 */
HALA_EXPORT hala_array_t* hala_audio_tone(
    double frequency,
    double duration,
    double sample_rate,
    double amplitude
) {
    int64_t n = (int64_t)(duration * sample_rate);
    hala_array_t* result = hala_array_empty(1, &n, HALA_F64);
    if (!result) return NULL;

    double* y = (double*)result->data;
    double phase_inc = 2.0 * M_PI * frequency / sample_rate;

    for (int64_t i = 0; i < n; i++) {
        y[i] = amplitude * sin(phase_inc * i);
    }

    return result;
}

/**
 * Apply simple delay/echo effect.
 */
HALA_EXPORT hala_array_t* hala_audio_delay(
    const hala_array_t* signal,
    double delay_seconds,
    double sample_rate,
    double feedback,
    double mix
) {
    if (!signal) return NULL;

    int64_t n = signal->size;
    int64_t delay_samples = (int64_t)(delay_seconds * sample_rate);
    if (delay_samples <= 0 || delay_samples >= n) return NULL;

    hala_array_t* result = hala_array_empty(1, &n, HALA_F64);
    if (!result) return NULL;

    const double* x = (const double*)signal->data;
    double* y = (double*)result->data;

    /* Copy dry signal */
    memcpy(y, x, n * sizeof(double));

    /* Add delayed (wet) signal with feedback */
    for (int64_t i = delay_samples; i < n; i++) {
        y[i] = x[i] * (1.0 - mix) + (x[i - delay_samples] + y[i - delay_samples] * feedback) * mix;
    }

    return result;
}
