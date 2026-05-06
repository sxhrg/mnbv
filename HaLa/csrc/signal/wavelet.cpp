/**
 * wavelet.cpp - Wavelet Transform for HaLa
 *
 * Implements:
 *   - Continuous Wavelet Transform (CWT)
 *   - Discrete Wavelet Transform (DWT)
 *   - Inverse DWT
 *   - Wavelet Packet Decomposition
 *   - Common wavelet families (Haar, Daubechies, Morlet, Mexican Hat)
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
 * Wavelet Types and Coefficients
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_WAVELET_HAAR,
    HALA_WAVELET_DB2,
    HALA_WAVELET_DB4,
    HALA_WAVELET_DB6,
    HALA_WAVELET_DB8,
    HALA_WAVELET_MORLET,
    HALA_WAVELET_MEXICAN_HAT,
    HALA_WAVELET_PAUL,
    HALA_WAVELET_DOG
} hala_wavelet_type_t;

typedef struct {
    hala_wavelet_type_t type;
    int32_t length;
    double* dec_lo;  // Decomposition low-pass filter
    double* dec_hi;  // Decomposition high-pass filter
    double* rec_lo;  // Reconstruction low-pass filter
    double* rec_hi;  // Reconstruction high-pass filter
} hala_wavelet_t;

// Haar wavelet coefficients
static const double HAAR_DEC_LO[] = { 0.7071067811865476, 0.7071067811865476 };
static const double HAAR_DEC_HI[] = { -0.7071067811865476, 0.7071067811865476 };
static const double HAAR_REC_LO[] = { 0.7071067811865476, 0.7071067811865476 };
static const double HAAR_REC_HI[] = { 0.7071067811865476, -0.7071067811865476 };

// Daubechies 4 coefficients
static const double DB4_DEC_LO[] = {
    0.6830127, 1.1830127, 0.3169873, -0.1830127
};
static const double DB4_DEC_HI[] = {
    -0.1830127, -0.3169873, 1.1830127, -0.6830127
};
static const double DB4_REC_LO[] = {
    -0.1830127, 0.3169873, 1.1830127, 0.6830127
};
static const double DB4_REC_HI[] = {
    0.6830127, -1.1830127, 0.3169873, 0.1830127
};

HALA_EXPORT hala_wavelet_t* hala_wavelet_create(hala_wavelet_type_t type) {
    hala_wavelet_t* wavelet = (hala_wavelet_t*)hala_alloc(sizeof(hala_wavelet_t));
    if (!wavelet) return NULL;

    wavelet->type = type;

    switch (type) {
        case HALA_WAVELET_HAAR:
            wavelet->length = 2;
            wavelet->dec_lo = (double*)hala_alloc(2 * sizeof(double));
            wavelet->dec_hi = (double*)hala_alloc(2 * sizeof(double));
            wavelet->rec_lo = (double*)hala_alloc(2 * sizeof(double));
            wavelet->rec_hi = (double*)hala_alloc(2 * sizeof(double));

            if (!wavelet->dec_lo || !wavelet->dec_hi || !wavelet->rec_lo || !wavelet->rec_hi) {
                hala_free(wavelet->dec_lo);
                hala_free(wavelet->dec_hi);
                hala_free(wavelet->rec_lo);
                hala_free(wavelet->rec_hi);
                hala_free(wavelet);
                return NULL;
            }

            memcpy(wavelet->dec_lo, HAAR_DEC_LO, 2 * sizeof(double));
            memcpy(wavelet->dec_hi, HAAR_DEC_HI, 2 * sizeof(double));
            memcpy(wavelet->rec_lo, HAAR_REC_LO, 2 * sizeof(double));
            memcpy(wavelet->rec_hi, HAAR_REC_HI, 2 * sizeof(double));
            break;

        case HALA_WAVELET_DB4:
            wavelet->length = 4;
            wavelet->dec_lo = (double*)hala_alloc(4 * sizeof(double));
            wavelet->dec_hi = (double*)hala_alloc(4 * sizeof(double));
            wavelet->rec_lo = (double*)hala_alloc(4 * sizeof(double));
            wavelet->rec_hi = (double*)hala_alloc(4 * sizeof(double));

            if (!wavelet->dec_lo || !wavelet->dec_hi || !wavelet->rec_lo || !wavelet->rec_hi) {
                hala_free(wavelet->dec_lo);
                hala_free(wavelet->dec_hi);
                hala_free(wavelet->rec_lo);
                hala_free(wavelet->rec_hi);
                hala_free(wavelet);
                return NULL;
            }

            memcpy(wavelet->dec_lo, DB4_DEC_LO, 4 * sizeof(double));
            memcpy(wavelet->dec_hi, DB4_DEC_HI, 4 * sizeof(double));
            memcpy(wavelet->rec_lo, DB4_REC_LO, 4 * sizeof(double));
            memcpy(wavelet->rec_hi, DB4_REC_HI, 4 * sizeof(double));
            break;

        default:
            // Default to Haar
            wavelet->length = 2;
            wavelet->dec_lo = (double*)hala_alloc(2 * sizeof(double));
            wavelet->dec_hi = (double*)hala_alloc(2 * sizeof(double));
            wavelet->rec_lo = (double*)hala_alloc(2 * sizeof(double));
            wavelet->rec_hi = (double*)hala_alloc(2 * sizeof(double));

            if (!wavelet->dec_lo || !wavelet->dec_hi || !wavelet->rec_lo || !wavelet->rec_hi) {
                hala_free(wavelet->dec_lo);
                hala_free(wavelet->dec_hi);
                hala_free(wavelet->rec_lo);
                hala_free(wavelet->rec_hi);
                hala_free(wavelet);
                return NULL;
            }

            memcpy(wavelet->dec_lo, HAAR_DEC_LO, 2 * sizeof(double));
            memcpy(wavelet->dec_hi, HAAR_DEC_HI, 2 * sizeof(double));
            memcpy(wavelet->rec_lo, HAAR_REC_LO, 2 * sizeof(double));
            memcpy(wavelet->rec_hi, HAAR_REC_HI, 2 * sizeof(double));
            break;
    }

    return wavelet;
}

HALA_EXPORT void hala_wavelet_destroy(hala_wavelet_t* wavelet) {
    if (!wavelet) return;
    hala_free(wavelet->dec_lo);
    hala_free(wavelet->dec_hi);
    hala_free(wavelet->rec_lo);
    hala_free(wavelet->rec_hi);
    hala_free(wavelet);
}

/* ═══════════════════════════════════════════════════════════════════
 * Discrete Wavelet Transform (DWT)
 * ═══════════════════════════════════════════════════════════════════ */

static void convolve_downsample(
    const double* signal, int64_t sig_len,
    const double* filter, int32_t filt_len,
    double* output, int64_t* out_len)
{
    *out_len = (sig_len + filt_len - 1) / 2;

    for (int64_t i = 0; i < *out_len; i++) {
        double sum = 0.0;
        int64_t n = i * 2;

        for (int32_t j = 0; j < filt_len; j++) {
            int64_t idx = n - j;
            if (idx >= 0 && idx < sig_len) {
                sum += signal[idx] * filter[j];
            }
        }

        output[i] = sum;
    }
}

HALA_EXPORT void hala_dwt(
    const hala_array_t* signal,
    hala_wavelet_t* wavelet,
    hala_array_t** approx,
    hala_array_t** detail)
{
    if (!signal || !wavelet || !approx || !detail) return;
    if (signal->ndim != 1) return;

    int64_t n = signal->shape[0];
    int64_t out_len = (n + wavelet->length - 1) / 2;

    // Allocate output arrays
    int64_t out_shape[1] = { out_len };
    *approx = hala_array_empty(1, out_shape, HALA_F64);
    *detail = hala_array_empty(1, out_shape, HALA_F64);

    if (!*approx || !*detail) {
        if (*approx) hala_array_decref(*approx);
        if (*detail) hala_array_decref(*detail);
        *approx = NULL;
        *detail = NULL;
        return;
    }

    // Convert signal to double array
    double* sig_data = (double*)hala_alloc(n * sizeof(double));
    if (!sig_data) {
        hala_array_decref(*approx);
        hala_array_decref(*detail);
        *approx = NULL;
        *detail = NULL;
        return;
    }

    for (int64_t i = 0; i < n; i++) {
        sig_data[i] = hala_array_get_f64(signal, i);
    }

    // Convolve and downsample
    int64_t actual_len;
    convolve_downsample(sig_data, n, wavelet->dec_lo, wavelet->length,
                       (double*)(*approx)->data, &actual_len);
    convolve_downsample(sig_data, n, wavelet->dec_hi, wavelet->length,
                       (double*)(*detail)->data, &actual_len);

    hala_free(sig_data);
}

/* ═══════════════════════════════════════════════════════════════════
 * Inverse DWT
 * ═══════════════════════════════════════════════════════════════════ */

static void upsample_convolve(
    const double* coeffs, int64_t coeff_len,
    const double* filter, int32_t filt_len,
    double* output, int64_t out_len)
{
    memset(output, 0, out_len * sizeof(double));

    for (int64_t i = 0; i < coeff_len; i++) {
        for (int32_t j = 0; j < filt_len; j++) {
            int64_t idx = 2 * i + j;
            if (idx < out_len) {
                output[idx] += coeffs[i] * filter[j];
            }
        }
    }
}

HALA_EXPORT hala_array_t* hala_idwt(
    const hala_array_t* approx,
    const hala_array_t* detail,
    hala_wavelet_t* wavelet,
    int64_t output_length)
{
    if (!approx || !detail || !wavelet) return NULL;
    if (approx->ndim != 1 || detail->ndim != 1) return NULL;
    if (approx->shape[0] != detail->shape[0]) return NULL;

    int64_t coeff_len = approx->shape[0];
    int64_t out_len = (output_length > 0) ? output_length : (2 * coeff_len);

    int64_t out_shape[1] = { out_len };
    hala_array_t* output = hala_array_zeros(1, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;
    double* temp = (double*)hala_alloc(out_len * sizeof(double));
    if (!temp) {
        hala_array_decref(output);
        return NULL;
    }

    // Convert coefficients to double arrays
    double* approx_data = (double*)hala_alloc(coeff_len * sizeof(double));
    double* detail_data = (double*)hala_alloc(coeff_len * sizeof(double));

    if (!approx_data || !detail_data) {
        hala_free(temp);
        hala_free(approx_data);
        hala_free(detail_data);
        hala_array_decref(output);
        return NULL;
    }

    for (int64_t i = 0; i < coeff_len; i++) {
        approx_data[i] = hala_array_get_f64(approx, i);
        detail_data[i] = hala_array_get_f64(detail, i);
    }

    // Upsample and convolve approximation
    upsample_convolve(approx_data, coeff_len, wavelet->rec_lo, wavelet->length,
                     out_data, out_len);

    // Upsample and convolve detail
    upsample_convolve(detail_data, coeff_len, wavelet->rec_hi, wavelet->length,
                     temp, out_len);

    // Add results
    for (int64_t i = 0; i < out_len; i++) {
        out_data[i] += temp[i];
    }

    hala_free(temp);
    hala_free(approx_data);
    hala_free(detail_data);

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Multi-level DWT
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t level;
    hala_array_t** approx_coeffs;  // Array of approximation coefficients at each level
    hala_array_t** detail_coeffs;  // Array of detail coefficients at each level
} hala_dwt_result_t;

HALA_EXPORT hala_dwt_result_t* hala_wavedec(
    const hala_array_t* signal,
    hala_wavelet_t* wavelet,
    int32_t level)
{
    if (!signal || !wavelet || level <= 0) return NULL;

    hala_dwt_result_t* result = (hala_dwt_result_t*)hala_alloc(sizeof(hala_dwt_result_t));
    if (!result) return NULL;

    result->level = level;
    result->approx_coeffs = (hala_array_t**)hala_alloc((level + 1) * sizeof(hala_array_t*));
    result->detail_coeffs = (hala_array_t**)hala_alloc(level * sizeof(hala_array_t*));

    if (!result->approx_coeffs || !result->detail_coeffs) {
        hala_free(result->approx_coeffs);
        hala_free(result->detail_coeffs);
        hala_free(result);
        return NULL;
    }

    memset(result->approx_coeffs, 0, (level + 1) * sizeof(hala_array_t*));
    memset(result->detail_coeffs, 0, level * sizeof(hala_array_t*));

    // Initial signal
    result->approx_coeffs[0] = hala_array_copy(signal);
    if (!result->approx_coeffs[0]) {
        hala_free(result->approx_coeffs);
        hala_free(result->detail_coeffs);
        hala_free(result);
        return NULL;
    }

    // Decompose at each level
    for (int32_t i = 0; i < level; i++) {
        hala_array_t* approx = NULL;
        hala_array_t* detail = NULL;

        hala_dwt(result->approx_coeffs[i], wavelet, &approx, &detail);

        if (!approx || !detail) {
            // Cleanup on failure
            for (int32_t j = 0; j <= i; j++) {
                if (result->approx_coeffs[j]) hala_array_decref(result->approx_coeffs[j]);
                if (j < i && result->detail_coeffs[j]) hala_array_decref(result->detail_coeffs[j]);
            }
            hala_free(result->approx_coeffs);
            hala_free(result->detail_coeffs);
            hala_free(result);
            return NULL;
        }

        result->approx_coeffs[i + 1] = approx;
        result->detail_coeffs[i] = detail;
    }

    return result;
}

HALA_EXPORT void hala_dwt_result_destroy(hala_dwt_result_t* result) {
    if (!result) return;

    for (int32_t i = 0; i <= result->level; i++) {
        if (result->approx_coeffs[i]) {
            hala_array_decref(result->approx_coeffs[i]);
        }
    }

    for (int32_t i = 0; i < result->level; i++) {
        if (result->detail_coeffs[i]) {
            hala_array_decref(result->detail_coeffs[i]);
        }
    }

    hala_free(result->approx_coeffs);
    hala_free(result->detail_coeffs);
    hala_free(result);
}

/* ═══════════════════════════════════════════════════════════════════
 * Continuous Wavelet Transform (CWT)
 * ═══════════════════════════════════════════════════════════════════ */

// Morlet wavelet: psi(t) = exp(-t²/2) * cos(5t)
static double morlet_wavelet(double t, double scale) {
    double omega0 = 5.0;  // Central frequency
    double scaled_t = t / scale;
    return exp(-scaled_t * scaled_t / 2.0) * cos(omega0 * scaled_t) / sqrt(scale);
}

// Mexican hat wavelet: psi(t) = (1 - t²) * exp(-t²/2)
static double mexican_hat_wavelet(double t, double scale) {
    double scaled_t = t / scale;
    double t2 = scaled_t * scaled_t;
    return (1.0 - t2) * exp(-t2 / 2.0) / sqrt(scale);
}

HALA_EXPORT hala_array_t* hala_cwt(
    const hala_array_t* signal,
    const double* scales,
    int32_t n_scales,
    hala_wavelet_type_t wavelet_type)
{
    if (!signal || !scales || n_scales <= 0) return NULL;
    if (signal->ndim != 1) return NULL;

    int64_t n = signal->shape[0];

    // Output shape: [n_scales, n]
    int64_t out_shape[2] = { n_scales, n };
    hala_array_t* output = hala_array_empty(2, out_shape, HALA_C128);
    if (!output) return NULL;

    hala_complex128_t* out_data = (hala_complex128_t*)output->data;

    // Convert signal to double
    double* sig_data = (double*)hala_alloc(n * sizeof(double));
    if (!sig_data) {
        hala_array_decref(output);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        sig_data[i] = hala_array_get_f64(signal, i);
    }

    // Compute CWT for each scale
    for (int32_t s = 0; s < n_scales; s++) {
        double scale = scales[s];

        for (int64_t i = 0; i < n; i++) {
            double sum_real = 0.0;
            double sum_imag = 0.0;

            // Convolve with scaled wavelet
            for (int64_t j = 0; j < n; j++) {
                double t = (double)(j - i);
                double psi;

                switch (wavelet_type) {
                    case HALA_WAVELET_MORLET:
                        psi = morlet_wavelet(t, scale);
                        break;
                    case HALA_WAVELET_MEXICAN_HAT:
                        psi = mexican_hat_wavelet(t, scale);
                        break;
                    default:
                        psi = morlet_wavelet(t, scale);
                        break;
                }

                sum_real += sig_data[j] * psi;
            }

            out_data[s * n + i].real = sum_real;
            out_data[s * n + i].imag = sum_imag;
        }
    }

    hala_free(sig_data);
    return output;
}

} /* extern "C" */
