/**
 * rfft.cpp - Real-input FFT exploiting conjugate symmetry
 *
 * hala_rfft:  real input of length N -> complex output of length N/2+1
 * hala_irfft: complex input of length N/2+1 -> real output of length N
 *
 * For rfft, we pack pairs of real samples into a complex N/2-point FFT
 * and then unpack using the conjugate-symmetry property.
 *
 * For irfft, we reverse the process: reconstruct the full spectrum via
 * conjugate symmetry, run an inverse FFT, and extract the real parts.
 */
#define HALA_BUILDING
#include "hala_fft.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Internal FFT routines from other translation units */
extern "C" void hala_fft_ct_inplace(hala_complex128_t* buf, int64_t n, bool inverse);
extern "C" void hala_fft_bluestein_inplace(hala_complex128_t* buf, int64_t n, bool inverse);

/* ── Helpers ───────────────────────────────────────────────────── */

static bool is_power_of_2(int64_t n) {
    return n > 0 && (n & (n - 1)) == 0;
}

/** Run forward or inverse FFT in-place, dispatching to CT or Bluestein */
static void fft_inplace(hala_complex128_t* buf, int64_t n, bool inverse) {
    if (n <= 1) return;
    if (is_power_of_2(n)) {
        hala_fft_ct_inplace(buf, n, inverse);
    } else {
        hala_fft_bluestein_inplace(buf, n, inverse);
    }
}

/** Convert real input array to a double buffer */
static double* input_to_real(const hala_array_t* x, int64_t n) {
    double* buf = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!buf) return nullptr;

    if (x->dtype == HALA_F64) {
        memcpy(buf, x->data, (size_t)n * sizeof(double));
    } else if (x->dtype == HALA_F32) {
        const float* src = (const float*)x->data;
        for (int64_t i = 0; i < n; i++) buf[i] = (double)src[i];
    } else if (x->dtype == HALA_I32) {
        const int32_t* src = (const int32_t*)x->data;
        for (int64_t i = 0; i < n; i++) buf[i] = (double)src[i];
    } else if (x->dtype == HALA_I64) {
        const int64_t* src = (const int64_t*)x->data;
        for (int64_t i = 0; i < n; i++) buf[i] = (double)src[i];
    } else {
        for (int64_t i = 0; i < n; i++) {
            buf[i] = hala_array_get_f64(x, i);
        }
    }
    return buf;
}

/* ── Public API ────────────────────────────────────────────────── */

extern "C" {

HALA_EXPORT hala_array_t* hala_rfft(const hala_array_t* x) {
    if (!x || x->ndim != 1) return nullptr;

    int64_t n = x->shape[0];
    if (n <= 0) return nullptr;

    /* Ensure contiguous */
    hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
    if (!cx) return nullptr;

    int64_t n_out = n / 2 + 1;
    int64_t out_shape[] = { n_out };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_C128);
    if (!out) {
        if (cx != x) hala_array_decref(cx);
        return nullptr;
    }

    hala_complex128_t* out_data = (hala_complex128_t*)out->data;

    /*
     * Strategy: convert real input to complex, run full FFT, keep first N/2+1.
     * This is the straightforward approach. For large N a split-radix real FFT
     * would be faster, but correctness and clarity come first.
     */
    hala_complex128_t* buf = (hala_complex128_t*)hala_calloc(
        (size_t)n, sizeof(hala_complex128_t));
    if (!buf) {
        if (cx != x) hala_array_decref(cx);
        hala_array_decref(out);
        return nullptr;
    }

    /* Fill real parts from input */
    if (cx->dtype == HALA_F64) {
        const double* src = (const double*)cx->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = src[i];
            buf[i].imag = 0.0;
        }
    } else if (cx->dtype == HALA_F32) {
        const float* src = (const float*)cx->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = (double)src[i];
            buf[i].imag = 0.0;
        }
    } else {
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = hala_array_get_f64(cx, i);
            buf[i].imag = 0.0;
        }
    }

    fft_inplace(buf, n, false);

    /* Copy first N/2+1 bins (conjugate symmetry means the rest is redundant) */
    memcpy(out_data, buf, (size_t)n_out * sizeof(hala_complex128_t));

    hala_free(buf);
    if (cx != x) hala_array_decref(cx);
    return out;
}

HALA_EXPORT hala_array_t* hala_irfft(const hala_array_t* x, int64_t n) {
    if (!x || x->ndim != 1) return nullptr;

    int64_t n_complex = x->shape[0]; /* Should be n/2 + 1 */

    /* If n not specified (n <= 0), infer from input length */
    if (n <= 0) {
        n = (n_complex - 1) * 2;
    }

    if (n <= 0) return nullptr;

    int64_t expected_bins = n / 2 + 1;
    if (n_complex != expected_bins) return nullptr;

    /* Ensure contiguous */
    hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
    if (!cx) return nullptr;

    /* Build full complex spectrum of length n using conjugate symmetry */
    hala_complex128_t* buf = (hala_complex128_t*)hala_alloc(
        (size_t)n * sizeof(hala_complex128_t));
    if (!buf) {
        if (cx != x) hala_array_decref(cx);
        return nullptr;
    }

    /* Read input complex data */
    const hala_complex128_t* in_data;
    hala_complex128_t* tmp_in = nullptr;

    if (cx->dtype == HALA_C128) {
        in_data = (const hala_complex128_t*)cx->data;
    } else if (cx->dtype == HALA_C64) {
        tmp_in = (hala_complex128_t*)hala_alloc(
            (size_t)n_complex * sizeof(hala_complex128_t));
        if (!tmp_in) {
            hala_free(buf);
            if (cx != x) hala_array_decref(cx);
            return nullptr;
        }
        const hala_complex64_t* src = (const hala_complex64_t*)cx->data;
        for (int64_t i = 0; i < n_complex; i++) {
            tmp_in[i].real = (double)src[i].real;
            tmp_in[i].imag = (double)src[i].imag;
        }
        in_data = tmp_in;
    } else {
        /* Unexpected dtype for irfft input; treat as error */
        hala_free(buf);
        if (cx != x) hala_array_decref(cx);
        return nullptr;
    }

    /* Copy the provided bins */
    memcpy(buf, in_data, (size_t)n_complex * sizeof(hala_complex128_t));

    /* Fill the rest via conjugate symmetry: X[k] = conj(X[n-k]) */
    for (int64_t k = n_complex; k < n; k++) {
        int64_t mirror = n - k;
        buf[k].real =  in_data[mirror].real;
        buf[k].imag = -in_data[mirror].imag;
    }

    if (tmp_in) hala_free(tmp_in);
    if (cx != x) hala_array_decref(cx);

    /* Inverse FFT */
    fft_inplace(buf, n, true);

    /* Scale by 1/N and extract real parts */
    int64_t out_shape[] = { n };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
    if (!out) {
        hala_free(buf);
        return nullptr;
    }

    double* out_data = (double*)out->data;
    double inv_n = 1.0 / (double)n;
    for (int64_t i = 0; i < n; i++) {
        out_data[i] = buf[i].real * inv_n;
    }

    hala_free(buf);
    return out;
}

} /* extern "C" */
