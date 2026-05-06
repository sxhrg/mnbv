/**
 * bluestein.cpp - Bluestein's algorithm (chirp-z transform)
 *
 * Handles arbitrary-length FFT by reducing to a power-of-2 convolution
 * via the Cooley-Tukey kernel.
 *
 * Identity:  X[k] = sum_{j=0}^{N-1} x[j] * W^{jk}
 * where W = exp(-2*pi*i/N).
 *
 * Using the Bluestein identity:  jk = -(j-k)^2/2 + j^2/2 + k^2/2
 *
 *   X[k] = W^{k^2/2} * sum_j [ x[j]*W^{j^2/2} ] * [ W^{-(j-k)^2/2} ]
 *
 * The inner sum is a linear convolution of:
 *   a[j] = x[j] * W^{j^2/2}
 *   b[j] = W^{-j^2/2}           (the chirp sequence)
 *
 * We compute this convolution via zero-padded power-of-2 FFT.
 */
#define HALA_BUILDING
#include "hala_fft.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Cooley-Tukey in-place FFT from cooley_tukey.cpp */
extern "C" void hala_fft_ct_inplace(hala_complex128_t* buf, int64_t n, bool inverse);

/* ── Helpers ───────────────────────────────────────────────────── */

/** Next power of 2 >= n */
static int64_t next_pow2(int64_t n) {
    int64_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

static inline hala_complex128_t cmul(hala_complex128_t a, hala_complex128_t b) {
    hala_complex128_t r;
    r.real = a.real * b.real - a.imag * b.imag;
    r.imag = a.real * b.imag + a.imag * b.real;
    return r;
}

static inline hala_complex128_t cconj(hala_complex128_t a) {
    hala_complex128_t r;
    r.real = a.real;
    r.imag = -a.imag;
    return r;
}

/* ── Bluestein in-place FFT ────────────────────────────────────── */

extern "C" {

/**
 * In-place Bluestein FFT on a complex buffer of arbitrary length n.
 * Does NOT divide by N for inverse.
 */
void hala_fft_bluestein_inplace(hala_complex128_t* buf, int64_t n, bool inverse) {
    if (n <= 1) return;

    /* Convolution length: need at least 2*n - 1, padded to power of 2 */
    int64_t m = next_pow2(2 * n - 1);

    /* Allocate working buffers */
    hala_complex128_t* a = (hala_complex128_t*)hala_calloc(
        (size_t)m, sizeof(hala_complex128_t));
    hala_complex128_t* b = (hala_complex128_t*)hala_calloc(
        (size_t)m, sizeof(hala_complex128_t));
    if (!a || !b) {
        if (a) hala_free(a);
        if (b) hala_free(b);
        return;
    }

    double sign = inverse ? 1.0 : -1.0;

    /*
     * Build chirp sequences.
     * chirp[j] = exp(sign * i * pi * j^2 / n)
     *
     * a[j] = buf[j] * chirp[j]          for j = 0..n-1, rest zero
     * b[j] = conj(chirp[j])             for j = 0..n-1
     * b[m-j] = conj(chirp[j])           for j = 1..n-1  (wrap-around for circular conv)
     */
    for (int64_t j = 0; j < n; j++) {
        double angle = sign * M_PI * (double)((j * (int64_t)j) % (2 * n)) / (double)n;
        hala_complex128_t chirp;
        chirp.real = cos(angle);
        chirp.imag = sin(angle);

        a[j] = cmul(buf[j], chirp);

        hala_complex128_t chirp_conj = cconj(chirp);
        b[j] = chirp_conj;
        if (j > 0) {
            b[m - j] = chirp_conj;
        }
    }
    /* b[n..m-n] stays zero from calloc */

    /* Circular convolution via FFT: A = FFT(a), B = FFT(b), result = IFFT(A.*B) */
    hala_fft_ct_inplace(a, m, false);
    hala_fft_ct_inplace(b, m, false);

    /* Pointwise multiply */
    for (int64_t i = 0; i < m; i++) {
        a[i] = cmul(a[i], b[i]);
    }

    /* Inverse FFT (without 1/N scaling built in, so we divide manually) */
    hala_fft_ct_inplace(a, m, true);

    double inv_m = 1.0 / (double)m;

    /* Extract result: buf[k] = a[k] * chirp[k] / m */
    for (int64_t k = 0; k < n; k++) {
        double angle = sign * M_PI * (double)((k * (int64_t)k) % (2 * n)) / (double)n;
        hala_complex128_t chirp;
        chirp.real = cos(angle);
        chirp.imag = sin(angle);

        hala_complex128_t conv_k;
        conv_k.real = a[k].real * inv_m;
        conv_k.imag = a[k].imag * inv_m;

        buf[k] = cmul(conv_k, chirp);
    }

    hala_free(a);
    hala_free(b);
}

} /* extern "C" */
