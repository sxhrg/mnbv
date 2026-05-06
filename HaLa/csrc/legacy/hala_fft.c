/**
 * hala_fft.c -- HaLa C core: FFT and spectral analysis routines
 *
 * Pure C11, self-contained. Implements Cooley-Tukey radix-2 DIT FFT,
 * real FFT, 2D FFT, DCT Type-II / Type-III, and power spectrum.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  1. hala_next_pow2 -- smallest power of 2 >= n                      */
/* ================================================================== */

/**
 * Return the smallest power of two that is >= n.
 * For n <= 0 returns 1.
 */
int hala_next_pow2(int n)
{
    if (n <= 1) return 1;
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

/* ------------------------------------------------------------------ */
/*  Internal: bit-reversal permutation                                 */
/* ------------------------------------------------------------------ */

/**
 * In-place bit-reversal permutation of arrays re[] and im[] of length n.
 * n must be a power of 2.
 */
static void bit_reverse(double *re, double *im, int n)
{
    int j = 0;
    for (int i = 0; i < n - 1; ++i) {
        if (i < j) {
            double tmp;
            tmp = re[i]; re[i] = re[j]; re[j] = tmp;
            tmp = im[i]; im[i] = im[j]; im[j] = tmp;
        }
        int m = n >> 1;
        while (m >= 1 && j >= m) {
            j -= m;
            m >>= 1;
        }
        j += m;
    }
}

/* ================================================================== */
/*  2. hala_fft -- in-place Cooley-Tukey radix-2 DIT FFT               */
/* ================================================================== */

/**
 * In-place complex FFT using the Cooley-Tukey radix-2 decimation-in-time
 * algorithm.  n must be a power of 2.
 *
 * @param re  Real parts (length n), modified in-place.
 * @param im  Imaginary parts (length n), modified in-place.
 * @param n   Transform length (must be power of 2).
 */
void hala_fft(double *re, double *im, int n)
{
    if (n <= 1) return;

    bit_reverse(re, im, n);

    for (int len = 2; len <= n; len <<= 1) {
        double angle = -2.0 * M_PI / (double)len;
        double w_re = cos(angle);
        double w_im = sin(angle);

        for (int i = 0; i < n; i += len) {
            double cur_re = 1.0, cur_im = 0.0;
            int half = len >> 1;
            for (int j = 0; j < half; ++j) {
                int u = i + j;
                int v = u + half;
                /* Butterfly: twiddle * X[v] */
                double t_re = cur_re * re[v] - cur_im * im[v];
                double t_im = cur_re * im[v] + cur_im * re[v];

                re[v] = re[u] - t_re;
                im[v] = im[u] - t_im;
                re[u] += t_re;
                im[u] += t_im;

                /* Advance twiddle factor */
                double tmp = cur_re * w_re - cur_im * w_im;
                cur_im    = cur_re * w_im + cur_im * w_re;
                cur_re    = tmp;
            }
        }
    }
}

/* ================================================================== */
/*  3. hala_ifft -- inverse FFT                                        */
/* ================================================================== */

/**
 * In-place inverse FFT.  Conjugates, applies forward FFT, then scales
 * by 1/n.
 *
 * @param re  Real parts (length n), modified in-place.
 * @param im  Imaginary parts (length n), modified in-place.
 * @param n   Transform length (must be power of 2).
 */
void hala_ifft(double *re, double *im, int n)
{
    if (n <= 1) return;

    /* Conjugate */
    for (int i = 0; i < n; ++i)
        im[i] = -im[i];

    hala_fft(re, im, n);

    /* Conjugate and scale */
    double inv = 1.0 / (double)n;
    for (int i = 0; i < n; ++i) {
        re[i] *=  inv;
        im[i] *= -inv;
    }
}

/* ================================================================== */
/*  4. hala_rfft -- real-input FFT, outputs N/2+1 complex values       */
/* ================================================================== */

/**
 * FFT of a real-valued signal.  Outputs N/2+1 complex values (the
 * non-redundant half of the symmetric spectrum).
 *
 * @param x   Input real signal (length n).
 * @param re  Output real parts (length n/2+1).
 * @param im  Output imaginary parts (length n/2+1).
 * @param n   Signal length (must be power of 2).
 */
void hala_rfft(const double *x, double *re, double *im, int n)
{
    if (n <= 0) return;

    /* Allocate temporary complex arrays */
    double *tmp_re = (double *)malloc((size_t)n * sizeof(double));
    double *tmp_im = (double *)malloc((size_t)n * sizeof(double));
    if (!tmp_re || !tmp_im) { free(tmp_re); free(tmp_im); return; }

    memcpy(tmp_re, x, (size_t)n * sizeof(double));
    memset(tmp_im, 0, (size_t)n * sizeof(double));

    hala_fft(tmp_re, tmp_im, n);

    /* Copy non-redundant bins */
    int half = n / 2 + 1;
    memcpy(re, tmp_re, (size_t)half * sizeof(double));
    memcpy(im, tmp_im, (size_t)half * sizeof(double));

    free(tmp_re);
    free(tmp_im);
}

/* ================================================================== */
/*  5. hala_irfft -- inverse real FFT                                  */
/* ================================================================== */

/**
 * Inverse FFT producing a real-valued signal from N/2+1 complex bins.
 * Reconstructs the full symmetric spectrum, applies IFFT, and returns
 * the real part.
 *
 * @param re  Input real parts (length n/2+1).
 * @param im  Input imaginary parts (length n/2+1).
 * @param x   Output real signal (length n).
 * @param n   Signal length (must be power of 2).
 */
void hala_irfft(const double *re, const double *im, double *x, int n)
{
    if (n <= 0) return;

    double *tmp_re = (double *)malloc((size_t)n * sizeof(double));
    double *tmp_im = (double *)malloc((size_t)n * sizeof(double));
    if (!tmp_re || !tmp_im) { free(tmp_re); free(tmp_im); return; }

    int half = n / 2 + 1;

    /* Copy provided bins */
    memcpy(tmp_re, re, (size_t)half * sizeof(double));
    memcpy(tmp_im, im, (size_t)half * sizeof(double));

    /* Reconstruct conjugate-symmetric upper half: X[n-k] = conj(X[k]) */
    for (int k = 1; k < n / 2; ++k) {
        tmp_re[n - k] =  re[k];
        tmp_im[n - k] = -im[k];
    }

    hala_ifft(tmp_re, tmp_im, n);

    /* Output real part only */
    memcpy(x, tmp_re, (size_t)n * sizeof(double));

    free(tmp_re);
    free(tmp_im);
}

/* ================================================================== */
/*  6. hala_fft2d -- 2D FFT (row FFTs then column FFTs)                */
/* ================================================================== */

/**
 * In-place 2D FFT on a rows x cols matrix stored in row-major order.
 * Both rows and cols must be powers of 2.
 *
 * @param re    Real parts (rows * cols), modified in-place.
 * @param im    Imaginary parts (rows * cols), modified in-place.
 * @param rows  Number of rows (power of 2).
 * @param cols  Number of columns (power of 2).
 */
void hala_fft2d(double *re, double *im, int rows, int cols)
{
    /* Row-wise FFTs */
    for (int r = 0; r < rows; ++r)
        hala_fft(re + r * cols, im + r * cols, cols);

    /* Column-wise FFTs: extract column, transform, write back */
    double *col_re = (double *)malloc((size_t)rows * sizeof(double));
    double *col_im = (double *)malloc((size_t)rows * sizeof(double));
    if (!col_re || !col_im) { free(col_re); free(col_im); return; }

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            col_re[r] = re[r * cols + c];
            col_im[r] = im[r * cols + c];
        }
        hala_fft(col_re, col_im, rows);
        for (int r = 0; r < rows; ++r) {
            re[r * cols + c] = col_re[r];
            im[r * cols + c] = col_im[r];
        }
    }

    free(col_re);
    free(col_im);
}

/* ================================================================== */
/*  7. hala_ifft2d -- 2D inverse FFT                                   */
/* ================================================================== */

/**
 * In-place 2D inverse FFT.  Reverses hala_fft2d.
 *
 * @param re    Real parts (rows * cols), modified in-place.
 * @param im    Imaginary parts (rows * cols), modified in-place.
 * @param rows  Number of rows (power of 2).
 * @param cols  Number of columns (power of 2).
 */
void hala_ifft2d(double *re, double *im, int rows, int cols)
{
    /* Column-wise IFFTs */
    double *col_re = (double *)malloc((size_t)rows * sizeof(double));
    double *col_im = (double *)malloc((size_t)rows * sizeof(double));
    if (!col_re || !col_im) { free(col_re); free(col_im); return; }

    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            col_re[r] = re[r * cols + c];
            col_im[r] = im[r * cols + c];
        }
        hala_ifft(col_re, col_im, rows);
        for (int r = 0; r < rows; ++r) {
            re[r * cols + c] = col_re[r];
            im[r * cols + c] = col_im[r];
        }
    }

    free(col_re);
    free(col_im);

    /* Row-wise IFFTs */
    for (int r = 0; r < rows; ++r)
        hala_ifft(re + r * cols, im + r * cols, cols);
}

/* ================================================================== */
/*  8. hala_dct -- Type-II Discrete Cosine Transform                   */
/* ================================================================== */

/**
 * Type-II DCT (the "standard" DCT used in JPEG, etc.).
 *
 *   X[k] = 2 * sum_{j=0}^{n-1} x[j] * cos(pi*(2j+1)*k / (2n))
 *
 * @param x    Input signal (length n).
 * @param out  Output coefficients (length n).
 * @param n    Transform length.
 */
void hala_dct(const double *x, double *out, int n)
{
    if (n <= 0) return;

    for (int k = 0; k < n; ++k) {
        double sum = 0.0;
        for (int j = 0; j < n; ++j)
            sum += x[j] * cos(M_PI * (2.0 * j + 1.0) * k / (2.0 * n));
        out[k] = 2.0 * sum;
    }
}

/* ================================================================== */
/*  9. hala_idct -- Type-III DCT (inverse of Type-II)                  */
/* ================================================================== */

/**
 * Type-III DCT, which is the inverse of the Type-II DCT (up to a
 * scale factor of 1/n applied here so that idct(dct(x)) == x).
 *
 *   x[j] = (1/n) * [ X[0]/2 + sum_{k=1}^{n-1} X[k]*cos(pi*k*(2j+1)/(2n)) ]
 *
 * @param x    Input coefficients (length n).
 * @param out  Output signal (length n).
 * @param n    Transform length.
 */
void hala_idct(const double *x, double *out, int n)
{
    if (n <= 0) return;

    for (int j = 0; j < n; ++j) {
        double sum = x[0] * 0.5;
        for (int k = 1; k < n; ++k)
            sum += x[k] * cos(M_PI * k * (2.0 * j + 1.0) / (2.0 * n));
        out[j] = sum / (double)n;
    }
}

/* ================================================================== */
/*  10. hala_power_spectrum -- |X[k]|^2                                */
/* ================================================================== */

/**
 * Compute the power spectrum: ps[k] = re[k]^2 + im[k]^2.
 *
 * @param re  Real parts of spectrum (length n).
 * @param im  Imaginary parts of spectrum (length n).
 * @param ps  Output power spectrum (length n).
 * @param n   Number of spectral bins.
 */
void hala_power_spectrum(const double *re, const double *im, double *ps, int n)
{
    for (int k = 0; k < n; ++k)
        ps[k] = re[k] * re[k] + im[k] * im[k];
}
