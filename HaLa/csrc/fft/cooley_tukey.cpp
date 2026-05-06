/**
 * cooley_tukey.cpp - Cooley-Tukey radix-2 DIT FFT (iterative)
 *
 * Provides the core power-of-2 FFT, inverse FFT, and fftfreq.
 */
#define HALA_BUILDING
#include "hala_fft.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── Internal helpers (file-local) ─────────────────────────────── */

/** Check if n is a power of 2 */
static bool is_power_of_2(int64_t n) {
    return n > 0 && (n & (n - 1)) == 0;
}

/**
 * Iterative bit-reversal permutation.
 * Swaps elements in-place so that element at index i moves to bit_reverse(i).
 */
static void bit_reverse_permute(hala_complex128_t* buf, int64_t n) {
    int64_t log2n = 0;
    {
        int64_t tmp = n;
        while (tmp > 1) { tmp >>= 1; log2n++; }
    }

    for (int64_t i = 0; i < n; i++) {
        int64_t j = 0;
        int64_t x = i;
        for (int64_t bit = 0; bit < log2n; bit++) {
            j = (j << 1) | (x & 1);
            x >>= 1;
        }
        if (j > i) {
            hala_complex128_t tmp = buf[i];
            buf[i] = buf[j];
            buf[j] = tmp;
        }
    }
}

/**
 * Core iterative Cooley-Tukey radix-2 DIT butterfly.
 *
 * @param buf     Complex buffer of length n (already bit-reversed).
 * @param n       Must be a power of 2.
 * @param inverse If true, compute the inverse DFT (without 1/N scaling).
 */
static void ct_butterfly(hala_complex128_t* buf, int64_t n, bool inverse) {
    double angle_sign = inverse ? 1.0 : -1.0;

    for (int64_t len = 2; len <= n; len <<= 1) {
        double angle = angle_sign * 2.0 * M_PI / (double)len;
        hala_complex128_t wlen;
        wlen.real = cos(angle);
        wlen.imag = sin(angle);

        for (int64_t i = 0; i < n; i += len) {
            hala_complex128_t w;
            w.real = 1.0;
            w.imag = 0.0;

            int64_t half = len >> 1;
            for (int64_t j = 0; j < half; j++) {
                hala_complex128_t u = buf[i + j];
                hala_complex128_t v;
                /* v = w * buf[i + j + half] */
                v.real = w.real * buf[i + j + half].real - w.imag * buf[i + j + half].imag;
                v.imag = w.real * buf[i + j + half].imag + w.imag * buf[i + j + half].real;

                buf[i + j].real = u.real + v.real;
                buf[i + j].imag = u.imag + v.imag;
                buf[i + j + half].real = u.real - v.real;
                buf[i + j + half].imag = u.imag - v.imag;

                /* w *= wlen */
                double wr = w.real * wlen.real - w.imag * wlen.imag;
                double wi = w.real * wlen.imag + w.imag * wlen.real;
                w.real = wr;
                w.imag = wi;
            }
        }
    }
}

/* ── Internal API used by other FFT files ──────────────────────── */

/**
 * In-place Cooley-Tukey FFT on a complex buffer.
 * n must be a power of 2.  Does NOT divide by N for inverse.
 */
extern "C" void hala_fft_ct_inplace(hala_complex128_t* buf, int64_t n, bool inverse) {
    if (n <= 1) return;
    bit_reverse_permute(buf, n);
    ct_butterfly(buf, n, inverse);
}

/* ── Convert input array to a complex128 buffer ────────────────── */

static hala_complex128_t* input_to_complex(const hala_array_t* x, int64_t n) {
    hala_complex128_t* buf = (hala_complex128_t*)hala_alloc(
        (size_t)n * sizeof(hala_complex128_t));
    if (!buf) return nullptr;

    if (x->dtype == HALA_C128) {
        const hala_complex128_t* src = (const hala_complex128_t*)x->data;
        memcpy(buf, src, (size_t)n * sizeof(hala_complex128_t));
    } else if (x->dtype == HALA_C64) {
        const hala_complex64_t* src = (const hala_complex64_t*)x->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = (double)src[i].real;
            buf[i].imag = (double)src[i].imag;
        }
    } else if (x->dtype == HALA_F64) {
        const double* src = (const double*)x->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = src[i];
            buf[i].imag = 0.0;
        }
    } else if (x->dtype == HALA_F32) {
        const float* src = (const float*)x->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = (double)src[i];
            buf[i].imag = 0.0;
        }
    } else if (x->dtype == HALA_I32) {
        const int32_t* src = (const int32_t*)x->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = (double)src[i];
            buf[i].imag = 0.0;
        }
    } else if (x->dtype == HALA_I64) {
        const int64_t* src = (const int64_t*)x->data;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = (double)src[i];
            buf[i].imag = 0.0;
        }
    } else {
        /* Fallback: use hala_array_get_f64 */
        for (int64_t i = 0; i < n; i++) {
            buf[i].real = hala_array_get_f64(x, i);
            buf[i].imag = 0.0;
        }
    }
    return buf;
}

/* ── Bluestein forward declaration ─────────────────────────────── */

extern "C" void hala_fft_bluestein_inplace(hala_complex128_t* buf, int64_t n, bool inverse);

/* ── Public API ────────────────────────────────────────────────── */

extern "C" {

HALA_EXPORT hala_array_t* hala_fft(const hala_array_t* x) {
    if (!x || x->ndim < 1) return nullptr;

    int64_t n = x->shape[x->ndim - 1];
    if (n <= 0) return nullptr;

    /* Flatten to last-axis length */
    int64_t total = x->size;
    int64_t batch = total / n;

    int64_t out_shape[] = { total };
    if (x->ndim == 1) {
        out_shape[0] = n;
    }

    /* Allocate output */
    hala_array_t* out = hala_array_empty(x->ndim, x->shape, HALA_C128);
    if (!out) return nullptr;

    /* Process each batch (row) along the last axis */
    hala_complex128_t* out_data = (hala_complex128_t*)out->data;

    /* We need a contiguous view of the input */
    hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
    if (!cx) { hala_array_decref(out); return nullptr; }

    for (int64_t b = 0; b < batch; b++) {
        /* Build a temporary 1D array descriptor pointing into the batch */
        hala_array_t slice_desc;
        memset(&slice_desc, 0, sizeof(slice_desc));
        slice_desc.ndim = 1;
        slice_desc.shape[0] = n;
        slice_desc.size = n;
        slice_desc.dtype = cx->dtype;
        slice_desc.strides[0] = (int64_t)hala_dtype_size(cx->dtype);
        slice_desc.data = (char*)cx->data + b * n * hala_dtype_size(cx->dtype);

        hala_complex128_t* buf = input_to_complex(&slice_desc, n);
        if (!buf) {
            if (cx != x) hala_array_decref(cx);
            hala_array_decref(out);
            return nullptr;
        }

        if (is_power_of_2(n)) {
            hala_fft_ct_inplace(buf, n, false);
        } else {
            hala_fft_bluestein_inplace(buf, n, false);
        }

        memcpy(out_data + b * n, buf, (size_t)n * sizeof(hala_complex128_t));
        hala_free(buf);
    }

    if (cx != x) hala_array_decref(cx);
    return out;
}

HALA_EXPORT hala_array_t* hala_ifft(const hala_array_t* x) {
    if (!x || x->ndim < 1) return nullptr;

    int64_t n = x->shape[x->ndim - 1];
    if (n <= 0) return nullptr;

    int64_t total = x->size;
    int64_t batch = total / n;

    hala_array_t* out = hala_array_empty(x->ndim, x->shape, HALA_C128);
    if (!out) return nullptr;

    hala_complex128_t* out_data = (hala_complex128_t*)out->data;

    hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
    if (!cx) { hala_array_decref(out); return nullptr; }

    for (int64_t b = 0; b < batch; b++) {
        hala_array_t slice_desc;
        memset(&slice_desc, 0, sizeof(slice_desc));
        slice_desc.ndim = 1;
        slice_desc.shape[0] = n;
        slice_desc.size = n;
        slice_desc.dtype = cx->dtype;
        slice_desc.strides[0] = (int64_t)hala_dtype_size(cx->dtype);
        slice_desc.data = (char*)cx->data + b * n * hala_dtype_size(cx->dtype);

        hala_complex128_t* buf = input_to_complex(&slice_desc, n);
        if (!buf) {
            if (cx != x) hala_array_decref(cx);
            hala_array_decref(out);
            return nullptr;
        }

        if (is_power_of_2(n)) {
            hala_fft_ct_inplace(buf, n, true);
        } else {
            hala_fft_bluestein_inplace(buf, n, true);
        }

        /* Divide by N */
        double inv_n = 1.0 / (double)n;
        for (int64_t i = 0; i < n; i++) {
            buf[i].real *= inv_n;
            buf[i].imag *= inv_n;
        }

        memcpy(out_data + b * n, buf, (size_t)n * sizeof(hala_complex128_t));
        hala_free(buf);
    }

    if (cx != x) hala_array_decref(cx);
    return out;
}

HALA_EXPORT hala_array_t* hala_fftfreq(int64_t n, double d) {
    if (n <= 0 || d == 0.0) return nullptr;

    int64_t shape[] = { n };
    hala_array_t* out = hala_array_empty(1, shape, HALA_F64);
    if (!out) return nullptr;

    double* data = (double*)out->data;
    double factor = 1.0 / ((double)n * d);

    /*
     * fftfreq layout: [0, 1, 2, ..., n/2-1, -n/2, -n/2+1, ..., -1] / (n*d)
     * For odd n:      [0, 1, 2, ..., (n-1)/2, -(n-1)/2, ..., -1] / (n*d)
     */
    int64_t half = (n - 1) / 2 + 1; /* ceil(n/2) */
    for (int64_t i = 0; i < half; i++) {
        data[i] = (double)i * factor;
    }
    for (int64_t i = half; i < n; i++) {
        data[i] = (double)(i - n) * factor;
    }

    return out;
}

} /* extern "C" */
