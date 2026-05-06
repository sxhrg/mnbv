/**
 * resampling.cpp - Signal Resampling and Interpolation for HaLa
 *
 * Implements:
 *   - Upsampling and downsampling
 *   - Polyphase filtering
 *   - Rational resampling
 *   - Interpolation (linear, cubic, sinc)
 *   - Decimation with anti-aliasing
 */

#define HALA_BUILDING
#include "../include/hala_signal.h"
#include "../include/hala_array.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ═══════════════════════════════════════════════════════════════════
 * Linear Interpolation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_interp_linear(
    const hala_array_t* signal,
    int64_t new_length)
{
    if (!signal || signal->ndim != 1 || new_length <= 0) return NULL;

    int64_t old_length = signal->shape[0];
    int64_t out_shape[1] = { new_length };

    hala_array_t* output = hala_array_empty(1, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;
    double scale = (double)(old_length - 1) / (double)(new_length - 1);

    for (int64_t i = 0; i < new_length; i++) {
        double pos = i * scale;
        int64_t idx0 = (int64_t)floor(pos);
        int64_t idx1 = idx0 + 1;

        if (idx1 >= old_length) {
            idx1 = old_length - 1;
            idx0 = idx1;
        }

        double frac = pos - idx0;
        double val0 = hala_array_get_f64(signal, idx0);
        double val1 = hala_array_get_f64(signal, idx1);

        out_data[i] = val0 + frac * (val1 - val0);
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Cubic Interpolation
 * ═══════════════════════════════════════════════════════════════════ */

static double cubic_hermite(double p0, double p1, double p2, double p3, double t) {
    double a = -0.5 * p0 + 1.5 * p1 - 1.5 * p2 + 0.5 * p3;
    double b = p0 - 2.5 * p1 + 2.0 * p2 - 0.5 * p3;
    double c = -0.5 * p0 + 0.5 * p2;
    double d = p1;

    return a * t * t * t + b * t * t + c * t + d;
}

HALA_EXPORT hala_array_t* hala_interp_cubic(
    const hala_array_t* signal,
    int64_t new_length)
{
    if (!signal || signal->ndim != 1 || new_length <= 0) return NULL;

    int64_t old_length = signal->shape[0];
    int64_t out_shape[1] = { new_length };

    hala_array_t* output = hala_array_empty(1, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;
    double scale = (double)(old_length - 1) / (double)(new_length - 1);

    for (int64_t i = 0; i < new_length; i++) {
        double pos = i * scale;
        int64_t idx1 = (int64_t)floor(pos);
        int64_t idx0 = (idx1 > 0) ? idx1 - 1 : 0;
        int64_t idx2 = (idx1 + 1 < old_length) ? idx1 + 1 : old_length - 1;
        int64_t idx3 = (idx1 + 2 < old_length) ? idx1 + 2 : old_length - 1;

        double frac = pos - idx1;
        double p0 = hala_array_get_f64(signal, idx0);
        double p1 = hala_array_get_f64(signal, idx1);
        double p2 = hala_array_get_f64(signal, idx2);
        double p3 = hala_array_get_f64(signal, idx3);

        out_data[i] = cubic_hermite(p0, p1, p2, p3, frac);
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Sinc Interpolation (Band-limited)
 * ═══════════════════════════════════════════════════════════════════ */

static double sinc(double x) {
    if (fabs(x) < 1e-10) return 1.0;
    double px = M_PI * x;
    return sin(px) / px;
}

HALA_EXPORT hala_array_t* hala_interp_sinc(
    const hala_array_t* signal,
    int64_t new_length,
    int32_t window_size)
{
    if (!signal || signal->ndim != 1 || new_length <= 0) return NULL;
    if (window_size <= 0) window_size = 32;

    int64_t old_length = signal->shape[0];
    int64_t out_shape[1] = { new_length };

    hala_array_t* output = hala_array_empty(1, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;
    double scale = (double)(old_length - 1) / (double)(new_length - 1);

    for (int64_t i = 0; i < new_length; i++) {
        double pos = i * scale;
        int64_t center = (int64_t)round(pos);

        double sum = 0.0;
        double weight_sum = 0.0;

        for (int32_t j = -window_size; j <= window_size; j++) {
            int64_t idx = center + j;
            if (idx < 0 || idx >= old_length) continue;

            double x = pos - idx;
            double weight = sinc(x);

            // Apply Hamming window
            double window = 0.54 + 0.46 * cos(M_PI * j / window_size);
            weight *= window;

            sum += hala_array_get_f64(signal, idx) * weight;
            weight_sum += weight;
        }

        out_data[i] = (weight_sum > 1e-10) ? (sum / weight_sum) : 0.0;
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Upsampling (Zero-insertion)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_upsample(
    const hala_array_t* signal,
    int32_t factor)
{
    if (!signal || signal->ndim != 1 || factor <= 0) return NULL;

    int64_t n = signal->shape[0];
    int64_t new_length = n * factor;
    int64_t out_shape[1] = { new_length };

    hala_array_t* output = hala_array_zeros(1, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;

    for (int64_t i = 0; i < n; i++) {
        out_data[i * factor] = hala_array_get_f64(signal, i);
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Downsampling (Decimation)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_downsample(
    const hala_array_t* signal,
    int32_t factor)
{
    if (!signal || signal->ndim != 1 || factor <= 0) return NULL;

    int64_t n = signal->shape[0];
    int64_t new_length = (n + factor - 1) / factor;
    int64_t out_shape[1] = { new_length };

    hala_array_t* output = hala_array_empty(1, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;

    for (int64_t i = 0; i < new_length; i++) {
        int64_t idx = i * factor;
        if (idx < n) {
            out_data[i] = hala_array_get_f64(signal, idx);
        }
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Rational Resampling (L/M)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_resample_rational(
    const hala_array_t* signal,
    int32_t up_factor,
    int32_t down_factor)
{
    if (!signal || signal->ndim != 1) return NULL;
    if (up_factor <= 0 || down_factor <= 0) return NULL;

    // Upsample by L
    hala_array_t* upsampled = hala_upsample(signal, up_factor);
    if (!upsampled) return NULL;

    // Apply low-pass filter to remove imaging artifacts
    // Simplified: use moving average filter
    int64_t n_up = upsampled->shape[0];
    int32_t filter_len = up_factor * 2 + 1;

    double* filtered = (double*)hala_alloc(n_up * sizeof(double));
    if (!filtered) {
        hala_array_decref(upsampled);
        return NULL;
    }

    double* up_data = (double*)upsampled->data;

    for (int64_t i = 0; i < n_up; i++) {
        double sum = 0.0;
        int32_t count = 0;

        for (int32_t j = -filter_len / 2; j <= filter_len / 2; j++) {
            int64_t idx = i + j;
            if (idx >= 0 && idx < n_up) {
                sum += up_data[idx];
                count++;
            }
        }

        filtered[i] = (count > 0) ? (sum / count) : 0.0;
    }

    memcpy(up_data, filtered, n_up * sizeof(double));
    hala_free(filtered);

    // Downsample by M
    hala_array_t* result = hala_downsample(upsampled, down_factor);
    hala_array_decref(upsampled);

    return result;
}

/* ═══════════════════════════════════════════════════════════════════
 * Resample to Target Sample Rate
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_resample(
    const hala_array_t* signal,
    double orig_rate,
    double target_rate)
{
    if (!signal || signal->ndim != 1) return NULL;
    if (orig_rate <= 0.0 || target_rate <= 0.0) return NULL;

    int64_t orig_length = signal->shape[0];
    int64_t new_length = (int64_t)round(orig_length * target_rate / orig_rate);

    // Use sinc interpolation for high-quality resampling
    return hala_interp_sinc(signal, new_length, 32);
}

/* ═══════════════════════════════════════════════════════════════════
 * Polyphase Filtering
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t up_factor;
    int32_t down_factor;
    int32_t n_phases;
    int32_t filter_len;
    double** phase_filters;  // Array of polyphase filter banks
} hala_polyphase_filter_t;

HALA_EXPORT hala_polyphase_filter_t* hala_polyphase_create(
    int32_t up_factor,
    int32_t down_factor,
    int32_t filter_len)
{
    if (up_factor <= 0 || down_factor <= 0 || filter_len <= 0) return NULL;

    hala_polyphase_filter_t* pf = (hala_polyphase_filter_t*)hala_alloc(
        sizeof(hala_polyphase_filter_t));
    if (!pf) return NULL;

    pf->up_factor = up_factor;
    pf->down_factor = down_factor;
    pf->n_phases = up_factor;
    pf->filter_len = filter_len;

    pf->phase_filters = (double**)hala_alloc(up_factor * sizeof(double*));
    if (!pf->phase_filters) {
        hala_free(pf);
        return NULL;
    }

    // Design low-pass filter and decompose into polyphase components
    double cutoff = 0.5 / (double)up_factor;

    for (int32_t phase = 0; phase < up_factor; phase++) {
        int32_t phase_len = (filter_len + up_factor - 1) / up_factor;
        pf->phase_filters[phase] = (double*)hala_alloc(phase_len * sizeof(double));

        if (!pf->phase_filters[phase]) {
            for (int32_t i = 0; i < phase; i++) {
                hala_free(pf->phase_filters[i]);
            }
            hala_free(pf->phase_filters);
            hala_free(pf);
            return NULL;
        }

        // Extract polyphase component
        for (int32_t i = 0; i < phase_len; i++) {
            int32_t n = i * up_factor + phase;
            if (n < filter_len) {
                // Sinc filter with Hamming window
                double x = (n - filter_len / 2.0) * cutoff;
                double h = sinc(x);
                double w = 0.54 - 0.46 * cos(2.0 * M_PI * n / (filter_len - 1));
                pf->phase_filters[phase][i] = h * w;
            } else {
                pf->phase_filters[phase][i] = 0.0;
            }
        }
    }

    return pf;
}

HALA_EXPORT void hala_polyphase_destroy(hala_polyphase_filter_t* pf) {
    if (!pf) return;

    if (pf->phase_filters) {
        for (int32_t i = 0; i < pf->n_phases; i++) {
            hala_free(pf->phase_filters[i]);
        }
        hala_free(pf->phase_filters);
    }

    hala_free(pf);
}

/* ═══════════════════════════════════════════════════════════════════
 * Anti-aliasing Decimation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_decimate(
    const hala_array_t* signal,
    int32_t factor,
    int32_t filter_order)
{
    if (!signal || signal->ndim != 1 || factor <= 0) return NULL;
    if (filter_order <= 0) filter_order = 8 * factor;

    int64_t n = signal->shape[0];

    // Design anti-aliasing low-pass filter
    double cutoff = 0.8 / (double)factor;  // 80% of Nyquist after decimation
    int32_t filt_len = filter_order;

    double* lpf = (double*)hala_alloc(filt_len * sizeof(double));
    if (!lpf) return NULL;

    // Sinc filter with Hamming window
    for (int32_t i = 0; i < filt_len; i++) {
        double x = (i - filt_len / 2.0) * cutoff;
        lpf[i] = sinc(x);
        double w = 0.54 - 0.46 * cos(2.0 * M_PI * i / (filt_len - 1));
        lpf[i] *= w;
    }

    // Normalize
    double sum = 0.0;
    for (int32_t i = 0; i < filt_len; i++) sum += lpf[i];
    for (int32_t i = 0; i < filt_len; i++) lpf[i] /= sum;

    // Apply filter
    double* filtered = (double*)hala_alloc(n * sizeof(double));
    if (!filtered) {
        hala_free(lpf);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        double sum = 0.0;
        for (int32_t j = 0; j < filt_len; j++) {
            int64_t idx = i - filt_len / 2 + j;
            if (idx >= 0 && idx < n) {
                sum += hala_array_get_f64(signal, idx) * lpf[j];
            }
        }
        filtered[i] = sum;
    }

    hala_free(lpf);

    // Downsample
    int64_t new_length = (n + factor - 1) / factor;
    int64_t out_shape[1] = { new_length };
    hala_array_t* output = hala_array_empty(1, out_shape, HALA_F64);
    if (!output) {
        hala_free(filtered);
        return NULL;
    }

    double* out_data = (double*)output->data;
    for (int64_t i = 0; i < new_length; i++) {
        int64_t idx = i * factor;
        if (idx < n) {
            out_data[i] = filtered[idx];
        }
    }

    hala_free(filtered);
    return output;
}

} /* extern "C" */
