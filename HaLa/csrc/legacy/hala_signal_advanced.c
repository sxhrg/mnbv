/******************************************************************************
 * hala_signal_advanced.c
 *
 * Signal-processing algorithms: LMS, RLS adaptive filters, STFT, MFCC,
 * Hilbert transform, Empirical Mode Decomposition, peak detection,
 * sinc-based resampling, and smoke tests.
 *
 * Pure C11, no external dependencies beyond math.h / stdlib.h / string.h /
 * stdio.h / float.h.
 *
 * Copyright (c) HaLa Project
 ******************************************************************************/

#include "hala_algorithms.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SA_SINC_A    16   /* half-width of windowed-sinc kernel */
#define SA_SIFT_MAX  100  /* max sifting iterations for EMD     */

/* ========================================================================== */
/*  INTERNAL: radix-2 Cooley-Tukey FFT (in-place, DIT)                        */
/* ========================================================================== */

static int sa_next_pow2(int n)
{
    if (n <= 1) return 1;
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

static void sa_bit_reverse(double *re, double *im, int n)
{
    int j = 0;
    for (int i = 0; i < n - 1; ++i) {
        if (i < j) {
            double t;
            t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
        int m = n >> 1;
        while (m >= 1 && j >= m) { j -= m; m >>= 1; }
        j += m;
    }
}

/**
 * In-place radix-2 FFT.  inverse != 0 means IFFT (result NOT divided by n).
 * n must be a power of 2.
 */
static void sa_fft(double *re, double *im, int n, int inverse)
{
    if (n <= 1) return;
    sa_bit_reverse(re, im, n);
    double angle_sign = inverse ? 1.0 : -1.0;
    for (int len = 2; len <= n; len <<= 1) {
        double ang = angle_sign * 2.0 * M_PI / len;
        double wRe = cos(ang), wIm = sin(ang);
        int half = len >> 1;
        for (int i = 0; i < n; i += len) {
            double curRe = 1.0, curIm = 0.0;
            for (int j = 0; j < half; ++j) {
                int u = i + j, v = u + half;
                double tRe = curRe * re[v] - curIm * im[v];
                double tIm = curRe * im[v] + curIm * re[v];
                re[v] = re[u] - tRe;
                im[v] = im[u] - tIm;
                re[u] += tRe;
                im[u] += tIm;
                double tmp = curRe * wRe - curIm * wIm;
                curIm = curRe * wIm + curIm * wRe;
                curRe = tmp;
            }
        }
    }
}

/** Forward FFT wrapper. */
static void sa_fft_forward(double *re, double *im, int n)
{
    sa_fft(re, im, n, 0);
}

/** Inverse FFT wrapper (divides by n). */
static void sa_ifft(double *re, double *im, int n)
{
    sa_fft(re, im, n, 1);
    double inv = 1.0 / (double)n;
    for (int i = 0; i < n; ++i) { re[i] *= inv; im[i] *= inv; }
}

/* ========================================================================== */
/*  INTERNAL: Hann window                                                      */
/* ========================================================================== */

static void sa_hann(double *w, int n)
{
    for (int i = 0; i < n; ++i)
        w[i] = 0.5 * (1.0 - cos(2.0 * M_PI * i / (n - 1)));
}

/* ========================================================================== */
/*  INTERNAL: linear interpolation for envelope fitting (EMD)                  */
/* ========================================================================== */

static void sa_interp_envelope(const int *idx, const double *val, int ni,
                                double *out, int n)
{
    if (ni < 2) {
        double v = (ni == 1) ? val[0] : 0.0;
        for (int i = 0; i < n; ++i) out[i] = v;
        return;
    }
    int seg = 0;
    for (int i = 0; i < n; ++i) {
        while (seg < ni - 2 && i > idx[seg + 1]) ++seg;
        if (idx[seg + 1] == idx[seg])
            out[i] = val[seg];
        else {
            double t = (double)(i - idx[seg]) / (double)(idx[seg + 1] - idx[seg]);
            out[i] = val[seg] * (1.0 - t) + val[seg + 1] * t;
        }
    }
}

/* ========================================================================== */
/*  INTERNAL: windowed-sinc interpolation for resampling                       */
/* ========================================================================== */

static double sa_sinc(double x)
{
    if (fabs(x) < 1e-12) return 1.0;
    return sin(M_PI * x) / (M_PI * x);
}

static double sa_lanczos_window(double x, int a)
{
    if (fabs(x) >= a) return 0.0;
    return sa_sinc(x) * sa_sinc(x / a);
}

/* ========================================================================== */
/*  1. LMS Adaptive Filter                                                     */
/*  Header: void hala_signal_lms(const double* x, const double* d,            */
/*              double* w, double* y, int n, int order, double mu);            */
/* ========================================================================== */

void hala_signal_lms(const double *x, const double *d,
                     double *w, double *y,
                     int n, int order, double mu)
{
    memset(w, 0, (size_t)order * sizeof(double));
    for (int i = 0; i < n; ++i) {
        double sum = 0.0;
        for (int j = 0; j < order; ++j) {
            int idx = i - j;
            if (idx >= 0) sum += w[j] * x[idx];
        }
        y[i] = sum;
        double err = d[i] - y[i];
        for (int j = 0; j < order; ++j) {
            int idx = i - j;
            if (idx >= 0) w[j] += 2.0 * mu * err * x[idx];
        }
    }
}

/* ========================================================================== */
/*  2. RLS Adaptive Filter                                                     */
/*  Header: void hala_signal_rls(const double* x, const double* d,            */
/*              double* w, double* y, int n, int order, double lambda);        */
/* ========================================================================== */

void hala_signal_rls(const double *x, const double *d,
                     double *w, double *y,
                     int n, int order, double lambda)
{
    double delta = 1e-2;
    int p = order;
    double *P  = (double *)calloc((size_t)(p * p), sizeof(double));
    double *k  = (double *)malloc((size_t)p * sizeof(double));
    double *Px = (double *)malloc((size_t)p * sizeof(double));
    if (!P || !k || !Px) { free(P); free(k); free(Px); return; }

    memset(w, 0, (size_t)p * sizeof(double));
    for (int i = 0; i < p; ++i) P[i * p + i] = 1.0 / delta;

    for (int i = 0; i < n; ++i) {
        double sum = 0.0;
        for (int j = 0; j < p; ++j) {
            int idx = i - j;
            double xv = (idx >= 0) ? x[idx] : 0.0;
            sum += w[j] * xv;
        }
        y[i] = sum;
        double err = d[i] - y[i];

        for (int j = 0; j < p; ++j) {
            Px[j] = 0.0;
            for (int m = 0; m < p; ++m) {
                int idx2 = i - m;
                double xv2 = (idx2 >= 0) ? x[idx2] : 0.0;
                Px[j] += P[j * p + m] * xv2;
            }
        }

        double denom = lambda;
        for (int j = 0; j < p; ++j) {
            int idx = i - j;
            double xv = (idx >= 0) ? x[idx] : 0.0;
            denom += xv * Px[j];
        }

        for (int j = 0; j < p; ++j) k[j] = Px[j] / denom;
        for (int j = 0; j < p; ++j) w[j] += k[j] * err;

        double inv_lam = 1.0 / lambda;
        for (int r = 0; r < p; ++r)
            for (int c = 0; c < p; ++c)
                P[r * p + c] = inv_lam * (P[r * p + c] - k[r] * Px[c]);
    }
    free(P); free(k); free(Px);
}

/* ========================================================================== */
/*  3. STFT (Short-Time Fourier Transform)                                     */
/*  Header: void hala_signal_stft(const double* x, int n,                     */
/*              double* out_real, double* out_imag,                            */
/*              int fft_size, int hop, int win_size);                          */
/* ========================================================================== */

void hala_signal_stft(const double *x, int n,
                      double *out_real, double *out_imag,
                      int fft_size, int hop, int win_size)
{
    int N = sa_next_pow2(fft_size);
    int bins = N / 2 + 1;

    double *re = (double *)calloc((size_t)N, sizeof(double));
    double *im = (double *)calloc((size_t)N, sizeof(double));
    double *win = (double *)malloc((size_t)win_size * sizeof(double));
    if (!re || !im || !win) { free(re); free(im); free(win); return; }

    sa_hann(win, win_size);

    int frame = 0;
    for (int start = 0; start + win_size <= n; start += hop) {
        memset(re, 0, (size_t)N * sizeof(double));
        memset(im, 0, (size_t)N * sizeof(double));

        for (int i = 0; i < win_size; ++i)
            re[i] = x[start + i] * win[i];

        sa_fft_forward(re, im, N);

        for (int i = 0; i < bins; ++i) {
            out_real[frame * bins + i] = re[i];
            out_imag[frame * bins + i] = im[i];
        }
        frame++;
    }

    free(re); free(im); free(win);
}

/* ========================================================================== */
/*  4. MFCC (Mel-Frequency Cepstral Coefficients)                              */
/*  Header: void hala_signal_mfcc(const double* x, int n,                     */
/*              double* mfcc, int n_mfcc, int n_fft, int hop, int sr);        */
/* ========================================================================== */

static double sa_hz_to_mel(double hz) { return 2595.0 * log10(1.0 + hz / 700.0); }
static double sa_mel_to_hz(double mel) { return 700.0 * (pow(10.0, mel / 2595.0) - 1.0); }

void hala_signal_mfcc(const double *x, int n,
                      double *mfcc, int n_mfcc,
                      int n_fft, int hop, int sr)
{
    (void)hop; /* single-frame extraction */

    int frame_len = (n < n_fft) ? n : n_fft;
    int N = sa_next_pow2(n_fft);
    int bins = N / 2 + 1;
    int num_filters = 26;

    double *re = (double *)calloc((size_t)N, sizeof(double));
    double *im = (double *)calloc((size_t)N, sizeof(double));
    double *power = (double *)malloc((size_t)bins * sizeof(double));
    double *mel_e = (double *)calloc((size_t)num_filters, sizeof(double));
    double *win = (double *)malloc((size_t)frame_len * sizeof(double));
    if (!re || !im || !power || !mel_e || !win) {
        free(re); free(im); free(power); free(mel_e); free(win);
        return;
    }

    /* Hamming window + copy */
    for (int i = 0; i < frame_len; ++i) {
        double w = 0.54 - 0.46 * cos(2.0 * M_PI * (double)i / (double)(frame_len - 1));
        re[i] = x[i] * w;
    }

    sa_fft_forward(re, im, N);

    for (int i = 0; i < bins; ++i)
        power[i] = (re[i] * re[i] + im[i] * im[i]) / (double)N;

    /* Mel filterbank */
    double mel_low = sa_hz_to_mel(0.0);
    double mel_high = sa_hz_to_mel((double)sr / 2.0);
    double *mel_pts = (double *)malloc((size_t)(num_filters + 2) * sizeof(double));
    int *bin_pts = (int *)malloc((size_t)(num_filters + 2) * sizeof(int));
    if (!mel_pts || !bin_pts) {
        free(re); free(im); free(power); free(mel_e); free(win);
        free(mel_pts); free(bin_pts);
        return;
    }

    for (int i = 0; i < num_filters + 2; ++i) {
        mel_pts[i] = mel_low + (mel_high - mel_low) * (double)i / (double)(num_filters + 1);
        double hz = sa_mel_to_hz(mel_pts[i]);
        bin_pts[i] = (int)floor((double)(2 * (bins - 1)) * hz / (double)sr);
    }

    for (int m = 0; m < num_filters; ++m) {
        mel_e[m] = 0.0;
        for (int k = bin_pts[m]; k <= bin_pts[m + 1] && k < bins; ++k) {
            if (bin_pts[m + 1] != bin_pts[m]) {
                double w = (double)(k - bin_pts[m]) / (double)(bin_pts[m + 1] - bin_pts[m]);
                mel_e[m] += w * power[k];
            }
        }
        for (int k = bin_pts[m + 1]; k <= bin_pts[m + 2] && k < bins; ++k) {
            if (bin_pts[m + 2] != bin_pts[m + 1]) {
                double w = (double)(bin_pts[m + 2] - k) / (double)(bin_pts[m + 2] - bin_pts[m + 1]);
                mel_e[m] += w * power[k];
            }
        }
    }

    /* Log + DCT-II */
    for (int i = 0; i < num_filters; ++i)
        mel_e[i] = log(mel_e[i] + 1e-10);

    for (int k = 0; k < n_mfcc && k < num_filters; ++k) {
        double sum = 0.0;
        for (int i = 0; i < num_filters; ++i)
            sum += mel_e[i] * cos(M_PI * (double)k * ((double)i + 0.5) / (double)num_filters);
        mfcc[k] = sum;
    }

    free(re); free(im); free(power); free(mel_e); free(win);
    free(mel_pts); free(bin_pts);
}

/* ========================================================================== */
/*  5. Hilbert Transform                                                       */
/*  Header: void hala_signal_hilbert(const double* x, double* env,            */
/*              double* phase, int n);                                         */
/* ========================================================================== */

void hala_signal_hilbert(const double *x, double *env, double *phase, int n)
{
    int N = sa_next_pow2(n);
    double *re = (double *)calloc((size_t)N, sizeof(double));
    double *im = (double *)calloc((size_t)N, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }

    for (int i = 0; i < n; ++i) re[i] = x[i];

    sa_fft_forward(re, im, N);

    /* Hilbert spectral filter: DC unchanged, positive freqs x2, negative freqs zeroed */
    for (int i = 1; i < N / 2; ++i) {
        re[i] *= 2.0; im[i] *= 2.0;
    }
    /* Nyquist unchanged */
    for (int i = N / 2 + 1; i < N; ++i) {
        re[i] = 0.0; im[i] = 0.0;
    }

    sa_ifft(re, im, N);

    for (int i = 0; i < n; ++i) {
        env[i] = sqrt(re[i] * re[i] + im[i] * im[i]);
        if (phase) phase[i] = atan2(im[i], re[i]);
    }

    free(re); free(im);
}

/* ========================================================================== */
/*  6. EMD (Empirical Mode Decomposition)                                      */
/*  Header: void hala_signal_emd(const double* x, double* imfs,              */
/*              int n, int max_imfs, int* n_imfs);                            */
/* ========================================================================== */

void hala_signal_emd(const double *x, double *imfs,
                     int n, int max_imfs, int *n_imfs)
{
    double *residual = (double *)malloc((size_t)n * sizeof(double));
    double *h        = (double *)malloc((size_t)n * sizeof(double));
    double *upper    = (double *)malloc((size_t)n * sizeof(double));
    double *lower    = (double *)malloc((size_t)n * sizeof(double));
    int    *mx_idx   = (int *)malloc((size_t)n * sizeof(int));
    int    *mn_idx   = (int *)malloc((size_t)n * sizeof(int));
    double *mx_val   = (double *)malloc((size_t)n * sizeof(double));
    double *mn_val   = (double *)malloc((size_t)n * sizeof(double));
    if (!residual || !h || !upper || !lower ||
        !mx_idx || !mn_idx || !mx_val || !mn_val) {
        free(residual); free(h); free(upper); free(lower);
        free(mx_idx); free(mn_idx); free(mx_val); free(mn_val);
        *n_imfs = 0; return;
    }

    memcpy(residual, x, (size_t)n * sizeof(double));
    int count = 0;

    while (count < max_imfs) {
        memcpy(h, residual, (size_t)n * sizeof(double));

        for (int sift = 0; sift < SA_SIFT_MAX; ++sift) {
            int nmax = 0, nmin = 0;
            for (int i = 1; i < n - 1; ++i) {
                if (h[i] > h[i-1] && h[i] > h[i+1]) {
                    mx_idx[nmax] = i; mx_val[nmax] = h[i]; nmax++;
                }
                if (h[i] < h[i-1] && h[i] < h[i+1]) {
                    mn_idx[nmin] = i; mn_val[nmin] = h[i]; nmin++;
                }
            }
            if (nmax < 2 || nmin < 2) break;

            sa_interp_envelope(mx_idx, mx_val, nmax, upper, n);
            sa_interp_envelope(mn_idx, mn_val, nmin, lower, n);

            double sd = 0.0;
            for (int i = 0; i < n; ++i) {
                double mean = 0.5 * (upper[i] + lower[i]);
                double old  = h[i];
                h[i] -= mean;
                double d = old - h[i];
                sd += d * d / (old * old + 1e-15);
            }
            sd /= (double)n;
            if (sd < 0.01) break;
        }

        memcpy(imfs + (size_t)count * (size_t)n, h, (size_t)n * sizeof(double));
        for (int i = 0; i < n; ++i) residual[i] -= h[i];
        count++;

        /* stop if residual is monotonic */
        int mono = 1;
        for (int i = 1; i < n - 1; ++i) {
            if ((residual[i] > residual[i-1] && residual[i] > residual[i+1]) ||
                (residual[i] < residual[i-1] && residual[i] < residual[i+1])) {
                mono = 0; break;
            }
        }
        if (mono) break;
    }

    *n_imfs = count;
    free(residual); free(h); free(upper); free(lower);
    free(mx_idx); free(mn_idx); free(mx_val); free(mn_val);
}

/* ========================================================================== */
/*  7. Peak Detection                                                          */
/*  Header: void hala_signal_peak_detect(const double* x, int n,             */
/*              int* peaks, int* n_peaks,                                     */
/*              double min_height, int min_distance);                         */
/* ========================================================================== */

void hala_signal_peak_detect(const double *x, int n,
                             int *peaks, int *n_peaks,
                             double min_height, int min_distance)
{
    int count = 0;
    for (int i = 1; i < n - 1; ++i) {
        if (x[i] > x[i - 1] && x[i] > x[i + 1] && x[i] >= min_height) {
            if (count > 0 && (i - peaks[count - 1]) < min_distance)
                continue;
            peaks[count++] = i;
        }
    }
    *n_peaks = count;
}

/* ========================================================================== */
/*  8. Sinc-based Resampling                                                   */
/*  Header: void hala_signal_resample(const double* x, int n_in,             */
/*              double* y, int n_out);                                        */
/* ========================================================================== */

void hala_signal_resample(const double *x, int n_in, double *y, int n_out)
{
    if (n_in <= 0 || n_out <= 0) return;

    double ratio = (double)n_in / (double)n_out;
    int a = SA_SINC_A;

    for (int i = 0; i < n_out; ++i) {
        double center = (double)i * ratio;
        double sum = 0.0;
        int lo = (int)ceil(center - a);
        int hi = (int)floor(center + a);
        if (lo < 0) lo = 0;
        if (hi >= n_in) hi = n_in - 1;
        for (int j = lo; j <= hi; ++j)
            sum += x[j] * sa_lanczos_window(center - (double)j, a);
        y[i] = sum;
    }
}

/* ========================================================================== */
/*  9. Smoke Tests                                                             */
/*  Header: void hala_signal_adv_run_tests(void);                            */
/* ========================================================================== */

void hala_signal_adv_run_tests(void)
{
    int pass = 1;

    /* --- LMS --- */
    {
        double x[8] = {1,0,1,0,1,0,1,0};
        double d[8] = {0.5,0,0.5,0,0.5,0,0.5,0};
        double w[4], y[8];
        hala_signal_lms(x, d, w, y, 8, 4, 0.01);
        if (y[7] == 0.0 && w[0] == 0.0) pass = 0;
    }

    /* --- RLS --- */
    {
        double x[8] = {1,0,1,0,1,0,1,0};
        double d[8] = {0.5,0,0.5,0,0.5,0,0.5,0};
        double w[4], y[8];
        hala_signal_rls(x, d, w, y, 8, 4, 0.99);
        if (y[7] == 0.0 && w[0] == 0.0) pass = 0;
    }

    /* --- STFT --- */
    {
        double x[64];
        for (int i = 0; i < 64; ++i)
            x[i] = sin(2.0 * M_PI * 4.0 * (double)i / 64.0);
        double out_r[7 * 9], out_i[7 * 9];
        memset(out_r, 0, sizeof(out_r));
        memset(out_i, 0, sizeof(out_i));
        hala_signal_stft(x, 64, out_r, out_i, 16, 8, 16);
        double sum = 0.0;
        for (int i = 0; i < 7 * 9; ++i) sum += fabs(out_r[i]) + fabs(out_i[i]);
        if (sum < 1e-10) pass = 0;
    }

    /* --- MFCC --- */
    {
        double x[256];
        for (int i = 0; i < 256; ++i)
            x[i] = sin(2.0 * M_PI * 440.0 * (double)i / 16000.0);
        double mc[13] = {0};
        hala_signal_mfcc(x, 256, mc, 13, 256, 128, 16000);
        double sum = 0.0;
        for (int i = 0; i < 13; ++i) sum += fabs(mc[i]);
        if (sum < 1e-10) pass = 0;
    }

    /* --- Hilbert --- */
    {
        double x[64];
        for (int i = 0; i < 64; ++i)
            x[i] = sin(2.0 * M_PI * 4.0 * (double)i / 64.0);
        double env[64] = {0}, ph[64] = {0};
        hala_signal_hilbert(x, env, ph, 64);
        if (env[32] < 0.5) pass = 0;
    }

    /* --- EMD --- */
    {
        double x[128];
        for (int i = 0; i < 128; ++i)
            x[i] = sin(2.0 * M_PI * 2.0 * (double)i / 128.0)
                  + 0.5 * sin(2.0 * M_PI * 10.0 * (double)i / 128.0);
        double imfs[3 * 128];
        int ni = 0;
        memset(imfs, 0, sizeof(imfs));
        hala_signal_emd(x, imfs, 128, 3, &ni);
        if (ni < 1) pass = 0;
    }

    /* --- Peak detection --- */
    {
        double x[16] = {0,1,0,2,0,3,0,2,0,1,0,4,0,1,0,0};
        int pk[16] = {0};
        int np = 0;
        hala_signal_peak_detect(x, 16, pk, &np, 0.5, 1);
        if (np < 1) pass = 0;
    }

    /* --- Resample --- */
    {
        double x[16];
        for (int i = 0; i < 16; ++i) x[i] = (double)i;
        double y[32] = {0};
        hala_signal_resample(x, 16, y, 32);
        double sum = 0.0;
        for (int i = 0; i < 32; ++i) sum += fabs(y[i]);
        if (sum < 1e-10) pass = 0;
    }

    printf("hala_signal_adv_run_tests: %s\n", pass ? "ALL PASSED" : "SOME FAILED");
}






