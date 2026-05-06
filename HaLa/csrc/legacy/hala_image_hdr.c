/**
 * hala_image_hdr.c -- HaLa C core: HDR, tone mapping, deblurring, super-resolution
 *
 * Pure C11, self-contained (no external dependency).
 * All images are row-major, single-channel double arrays [h][w].
 *
 * Copyright (c) HaLa Project
 */

#include "hala_algorithms.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ */
/*  Internal helpers                                                   */
/* ------------------------------------------------------------------ */

static inline double hdr_clamp01(double v)
{
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static inline int hdr_clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline double hdr_px(const double *img, int w, int h, int x, int y)
{
    x = hdr_clampi(x, 0, w - 1);
    y = hdr_clampi(y, 0, h - 1);
    return img[y * w + x];
}

static inline double hdr_maxd(double a, double b) { return a > b ? a : b; }
static inline double hdr_mind(double a, double b) { return a < b ? a : b; }
static inline double hdr_absd(double v) { return v < 0.0 ? -v : v; }

/* ================================================================== */
/*  Gaussian blur (separable, internal)                                */
/* ================================================================== */

static void hdr_gaussian_blur(const double *src, double *dst, int w, int h,
                               double sigma)
{
    if (sigma <= 0.0) { memcpy(dst, src, (size_t)w * h * sizeof(double)); return; }
    int r = (int)ceil(3.0 * sigma);
    int ksize = 2 * r + 1;
    double *kernel = (double *)malloc(ksize * sizeof(double));
    if (!kernel) { memcpy(dst, src, (size_t)w * h * sizeof(double)); return; }

    double sum = 0.0;
    for (int i = 0; i < ksize; ++i) {
        double d = (double)(i - r);
        kernel[i] = exp(-0.5 * d * d / (sigma * sigma));
        sum += kernel[i];
    }
    for (int i = 0; i < ksize; ++i) kernel[i] /= sum;

    double *tmp = (double *)malloc((size_t)w * h * sizeof(double));
    if (!tmp) { free(kernel); memcpy(dst, src, (size_t)w * h * sizeof(double)); return; }

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -r; k <= r; ++k)
                acc += hdr_px(src, w, h, x + k, y) * kernel[k + r];
            tmp[y * w + x] = acc;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -r; k <= r; ++k)
                acc += hdr_px(tmp, w, h, x, y + k) * kernel[k + r];
            dst[y * w + x] = acc;
        }

    free(tmp);
    free(kernel);
}

/* ================================================================== */
/*  Bilinear upsample / downsample                                     */
/* ================================================================== */

static void hdr_bilinear_upsample(const double *src, int sw, int sh,
                                    double *dst, int dw, int dh)
{
    for (int y = 0; y < dh; ++y)
        for (int x = 0; x < dw; ++x) {
            double sy = (double)y * sh / dh;
            double sx = (double)x * sw / dw;
            int y0 = (int)sy, x0 = (int)sx;
            int y1 = y0 + 1 < sh ? y0 + 1 : sh - 1;
            int x1 = x0 + 1 < sw ? x0 + 1 : sw - 1;
            double fy = sy - y0, fx = sx - x0;
            dst[y * dw + x] = (1 - fy) * (1 - fx) * src[y0 * sw + x0]
                             + (1 - fy) * fx       * src[y0 * sw + x1]
                             + fy       * (1 - fx) * src[y1 * sw + x0]
                             + fy       * fx       * src[y1 * sw + x1];
        }
}

static void hdr_downsample_2x(const double *src, int w, int h,
                                double *dst, int *ow, int *oh)
{
    *ow = w / 2; *oh = h / 2;
    if (*ow < 1) *ow = 1;
    if (*oh < 1) *oh = 1;
    for (int y = 0; y < *oh; ++y)
        for (int x = 0; x < *ow; ++x)
            dst[y * (*ow) + x] = src[(y * 2) * w + (x * 2)];
}

/* ================================================================== */
/*  Simple 2D FFT (Cooley-Tukey radix-2)                               */
/* ================================================================== */

static int hdr_next_pow2(int n)
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

static void hdr_fft1d(double *re, double *im, int n, int inv)
{
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            double t;
            t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        double ang = 2.0 * M_PI / len * (inv ? -1 : 1);
        double wre = cos(ang), wim = sin(ang);
        for (int i = 0; i < n; i += len) {
            double cur_re = 1.0, cur_im = 0.0;
            for (int j = 0; j < len / 2; ++j) {
                double ure = re[i + j], uim = im[i + j];
                double vre = re[i + j + len/2] * cur_re - im[i + j + len/2] * cur_im;
                double vim = re[i + j + len/2] * cur_im + im[i + j + len/2] * cur_re;
                re[i + j] = ure + vre;
                im[i + j] = uim + vim;
                re[i + j + len/2] = ure - vre;
                im[i + j + len/2] = uim - vim;
                double tmp = cur_re * wre - cur_im * wim;
                cur_im = cur_re * wim + cur_im * wre;
                cur_re = tmp;
            }
        }
    }
    if (inv)
        for (int i = 0; i < n; ++i) { re[i] /= n; im[i] /= n; }
}

static void hdr_fft2d(double *re, double *im, int w, int h, int inv)
{
    double *row_re = (double *)malloc(w * sizeof(double));
    double *row_im = (double *)malloc(w * sizeof(double));
    if (!row_re || !row_im) { free(row_re); free(row_im); return; }
    for (int y = 0; y < h; ++y) {
        memcpy(row_re, re + y * w, w * sizeof(double));
        memcpy(row_im, im + y * w, w * sizeof(double));
        hdr_fft1d(row_re, row_im, w, inv);
        memcpy(re + y * w, row_re, w * sizeof(double));
        memcpy(im + y * w, row_im, w * sizeof(double));
    }
    free(row_re); free(row_im);

    double *col_re = (double *)malloc(h * sizeof(double));
    double *col_im = (double *)malloc(h * sizeof(double));
    if (!col_re || !col_im) { free(col_re); free(col_im); return; }
    for (int x = 0; x < w; ++x) {
        for (int y = 0; y < h; ++y) { col_re[y] = re[y * w + x]; col_im[y] = im[y * w + x]; }
        hdr_fft1d(col_re, col_im, h, inv);
        for (int y = 0; y < h; ++y) { re[y * w + x] = col_re[y]; im[y * w + x] = col_im[y]; }
    }
    free(col_re); free(col_im);
}

/** Pad PSF to (pw x ph) with center at origin for FFT convolution. */
static void hdr_pad_psf(const double *psf, int kw, int kh,
                          double *out_re, double *out_im, int pw, int ph)
{
    memset(out_re, 0, (size_t)pw * ph * sizeof(double));
    memset(out_im, 0, (size_t)pw * ph * sizeof(double));
    int cx = kw / 2, cy = kh / 2;
    for (int y = 0; y < kh; ++y)
        for (int x = 0; x < kw; ++x) {
            int dy = (y - cy + ph) % ph;
            int dx = (x - cx + pw) % pw;
            out_re[dy * pw + dx] = psf[y * kw + x];
        }
}

/* ================================================================== */
/*  HDR: Camera response curve estimation (Debevec & Malik)            */
/* ================================================================== */

/**
 * Estimate camera response curve from multiple exposures.
 *
 * images:    array of n_images pointers, each pointing to w*h uint8 image
 * exp_times: array of n_images exposure times
 * n_images:  number of exposures
 * n_samples: number of pixel samples
 * smoothness: smoothness weight (lambda)
 * response:  output array of 256 doubles (log response curve g[z])
 */
void hala_image_hdr_response_curve(const uint8_t **images, const double *exp_times,
                                    int n_images, int w, int h,
                                    int n_samples, double smoothness,
                                    double *response)
{
    if (!images || !exp_times || !response || n_images < 2 || w <= 0 || h <= 0) return;
    if (n_samples <= 0) n_samples = 256;
    int n_total = w * h;
    if (n_samples > n_total) n_samples = n_total;

    /* Hat-shaped weight function */
    double weight[256];
    for (int z = 0; z < 256; ++z) {
        weight[z] = (z <= 127) ? (double)z : (double)(255 - z);
        if (weight[z] < 1.0) weight[z] = 1.0;
    }

    /* Sample pixel indices (deterministic stride) */
    int stride = n_total / n_samples;
    if (stride < 1) stride = 1;

    int n_levels = 256;
    int n_unknowns = n_levels + n_samples;
    int n_eq = n_samples * n_images + (n_levels - 2) + 1;

    /* Allocate A (n_eq x n_unknowns) and b (n_eq) -- stored row-major */
    double *A = (double *)calloc((size_t)n_eq * n_unknowns, sizeof(double));
    double *b = (double *)calloc(n_eq, sizeof(double));
    if (!A || !b) { free(A); free(b); return; }

    int k = 0;
    /* Data fitting equations */
    for (int i = 0; i < n_samples; ++i) {
        int pidx = (i * stride) % n_total;
        for (int j = 0; j < n_images; ++j) {
            int z = (int)images[j][pidx];
            if (z < 0) z = 0; if (z > 255) z = 255;
            double wij = weight[z];
            A[k * n_unknowns + z] = wij;
            A[k * n_unknowns + n_levels + i] = -wij;
            b[k] = wij * log(exp_times[j]);
            k++;
        }
    }

    /* Fix g(128) = 0 */
    A[k * n_unknowns + 128] = 1.0;
    b[k] = 0.0;
    k++;

    /* Smoothness constraints */
    for (int z = 1; z < n_levels - 1; ++z) {
        double wz = weight[z];
        A[k * n_unknowns + z - 1] = smoothness * wz;
        A[k * n_unknowns + z]     = -2.0 * smoothness * wz;
        A[k * n_unknowns + z + 1] = smoothness * wz;
        b[k] = 0.0;
        k++;
    }

    /* Solve via normal equations: (A^T A) x = A^T b */
    int m = n_unknowns;
    double *AtA = (double *)calloc((size_t)m * m, sizeof(double));
    double *Atb = (double *)calloc(m, sizeof(double));
    if (!AtA || !Atb) { free(A); free(b); free(AtA); free(Atb); return; }

    for (int eq = 0; eq < n_eq; ++eq) {
        const double *row = A + eq * n_unknowns;
        for (int i = 0; i < m; ++i) {
            if (row[i] == 0.0) continue;
            Atb[i] += row[i] * b[eq];
            for (int j = i; j < m; ++j) {
                double v = row[i] * row[j];
                AtA[i * m + j] += v;
                if (i != j) AtA[j * m + i] += v;
            }
        }
    }

    /* Gauss elimination with partial pivoting */
    for (int col = 0; col < m; ++col) {
        /* Find pivot */
        int pivot = col;
        double pmax = hdr_absd(AtA[col * m + col]);
        for (int row = col + 1; row < m; ++row) {
            double v = hdr_absd(AtA[row * m + col]);
            if (v > pmax) { pmax = v; pivot = row; }
        }
        if (pmax < 1e-15) continue;
        if (pivot != col) {
            for (int j = 0; j < m; ++j) {
                double t = AtA[col * m + j]; AtA[col * m + j] = AtA[pivot * m + j]; AtA[pivot * m + j] = t;
            }
            double t = Atb[col]; Atb[col] = Atb[pivot]; Atb[pivot] = t;
        }
        double diag = AtA[col * m + col];
        for (int row = col + 1; row < m; ++row) {
            double factor = AtA[row * m + col] / diag;
            for (int j = col; j < m; ++j)
                AtA[row * m + j] -= factor * AtA[col * m + j];
            Atb[row] -= factor * Atb[col];
        }
    }
    /* Back substitution */
    for (int i = m - 1; i >= 0; --i) {
        double s = Atb[i];
        for (int j = i + 1; j < m; ++j)
            s -= AtA[i * m + j] * Atb[j];
        if (hdr_absd(AtA[i * m + i]) > 1e-15)
            Atb[i] = s / AtA[i * m + i];
        else
            Atb[i] = 0.0;
    }

    for (int i = 0; i < 256; ++i)
        response[i] = Atb[i];

    free(A); free(b); free(AtA); free(Atb);
}

/* ================================================================== */
/*  HDR: Merge multiple exposures into HDR radiance map                */
/* ================================================================== */

void hala_image_hdr_merge(const uint8_t **images, const double *exp_times,
                           int n_images, int w, int h,
                           const double *response, double *hdr_out)
{
    if (!images || !exp_times || !response || !hdr_out) return;
    if (n_images < 1 || w <= 0 || h <= 0) return;

    double weight[256];
    for (int z = 0; z < 256; ++z) {
        weight[z] = (z <= 127) ? (double)z : (double)(255 - z);
        if (weight[z] < 1.0) weight[z] = 1.0;
    }

    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; ++i) {
        double wsum = 0.0, vsum = 0.0;
        for (int j = 0; j < n_images; ++j) {
            int z = (int)images[j][i];
            if (z < 0) z = 0; if (z > 255) z = 255;
            double wt = weight[z];
            double radiance = exp(response[z] - log(exp_times[j]));
            vsum += wt * radiance;
            wsum += wt;
        }
        hdr_out[i] = (wsum > 0.0) ? vsum / wsum : 0.0;
    }
}

/* ================================================================== */
/*  Tone mapping: Reinhard global operator                             */
/* ================================================================== */

void hala_image_tonemap_reinhard(const double *hdr, double *ldr,
                                  int w, int h, double key, double white)
{
    if (!hdr || !ldr || w <= 0 || h <= 0) return;
    if (key <= 0.0) key = 0.18;
    size_t n = (size_t)w * h;

    /* Compute log-average luminance */
    double log_sum = 0.0;
    double delta = 1e-6;
    for (size_t i = 0; i < n; ++i)
        log_sum += log(hdr_maxd(hdr[i], delta));
    double log_avg = exp(log_sum / (double)n);

    double white2 = white * white;
    if (white2 <= 0.0) white2 = 1e30; /* effectively no white clipping */

    for (size_t i = 0; i < n; ++i) {
        double L = key * hdr[i] / log_avg;
        double Ld = L * (1.0 + L / white2) / (1.0 + L);
        ldr[i] = hdr_clamp01(Ld);
    }
}

/* ================================================================== */
/*  Tone mapping: Reinhard local operator (Dodging & Burning)          */
/* ================================================================== */

void hala_image_tonemap_reinhard_local(const double *hdr, double *ldr,
                                        int w, int h, double key,
                                        double phi, double epsilon, int n_scales)
{
    if (!hdr || !ldr || w <= 0 || h <= 0) return;
    if (key <= 0.0) key = 0.18;
    if (phi <= 0.0) phi = 8.0;
    if (epsilon <= 0.0) epsilon = 0.05;
    if (n_scales <= 0) n_scales = 8;
    size_t n = (size_t)w * h;

    double delta = 1e-6;
    double log_sum = 0.0;
    for (size_t i = 0; i < n; ++i)
        log_sum += log(hdr_maxd(hdr[i], delta));
    double log_avg = exp(log_sum / (double)n);

    /* Scaled luminance */
    double *Ls = (double *)malloc(n * sizeof(double));
    if (!Ls) return;
    for (size_t i = 0; i < n; ++i)
        Ls[i] = key * hdr[i] / log_avg;

    double *blur_prev = (double *)malloc(n * sizeof(double));
    double *blur_curr = (double *)malloc(n * sizeof(double));
    double *V = (double *)malloc(n * sizeof(double));
    if (!blur_prev || !blur_curr || !V) {
        free(Ls); free(blur_prev); free(blur_curr); free(V);
        return;
    }

    /* Initialize V with the finest scale */
    hdr_gaussian_blur(Ls, blur_prev, w, h, 1.0);
    memcpy(V, blur_prev, n * sizeof(double));

    double alpha = 1.0 / (2.0 * pow(2.0, phi));

    for (int s = 1; s < n_scales; ++s) {
        double sigma = pow(1.6, (double)s);
        hdr_gaussian_blur(Ls, blur_curr, w, h, sigma);

        for (size_t i = 0; i < n; ++i) {
            double diff = (blur_prev[i] - blur_curr[i]) /
                          (alpha * key / (sigma * sigma) + blur_prev[i]);
            if (hdr_absd(diff) < epsilon)
                V[i] = blur_curr[i];
        }

        double *tmp = blur_prev;
        blur_prev = blur_curr;
        blur_curr = tmp;
    }

    for (size_t i = 0; i < n; ++i) {
        double Ld = Ls[i] / (1.0 + hdr_maxd(V[i], delta));
        ldr[i] = hdr_clamp01(Ld);
    }

    free(Ls); free(blur_prev); free(blur_curr); free(V);
}

/* ================================================================== */
/*  Tone mapping: Drago logarithmic                                    */
/* ================================================================== */

void hala_image_tonemap_drago(const double *hdr, double *ldr,
                               int w, int h, double bias, double Ldmax)
{
    if (!hdr || !ldr || w <= 0 || h <= 0) return;
    if (bias <= 0.0) bias = 0.85;
    if (Ldmax <= 0.0) Ldmax = 100.0;
    size_t n = (size_t)w * h;

    double delta = 1e-6;
    double Lmax = 0.0;
    double log_sum = 0.0;
    for (size_t i = 0; i < n; ++i) {
        double v = hdr_maxd(hdr[i], delta);
        if (v > Lmax) Lmax = v;
        log_sum += log(v);
    }
    double Lwa = exp(log_sum / (double)n);
    double log10_Lmax = log10(hdr_maxd(Lmax / Lwa, delta));

    for (size_t i = 0; i < n; ++i) {
        double Lw = hdr_maxd(hdr[i] / Lwa, delta);
        double num = log(1.0 + Lw);
        double base = log(2.0 + 8.0 * pow(Lw / Lmax, log(bias) / log(0.5)));
        double Ld = (Ldmax / (log10_Lmax > 0.0 ? log10_Lmax : 1.0)) * num / hdr_maxd(base, delta);
        ldr[i] = hdr_clamp01(Ld / Ldmax);
    }
}

/* ================================================================== */
/*  Tone mapping: Durand bilateral (fast approximation)                */
/* ================================================================== */

void hala_image_tonemap_durand(const double *hdr, double *ldr,
                                int w, int h, double sigma_s,
                                double sigma_r, double contrast)
{
    if (!hdr || !ldr || w <= 0 || h <= 0) return;
    if (sigma_s <= 0.0) sigma_s = 2.0;
    if (sigma_r <= 0.0) sigma_r = 0.4;
    if (contrast <= 0.0) contrast = 5.0;
    size_t n = (size_t)w * h;
    double delta = 1e-6;

    /* Log luminance */
    double *logL = (double *)malloc(n * sizeof(double));
    if (!logL) return;
    for (size_t i = 0; i < n; ++i)
        logL[i] = log(hdr_maxd(hdr[i], delta));

    /* Approximate bilateral filter with Gaussian (simplified) */
    double *base = (double *)malloc(n * sizeof(double));
    if (!base) { free(logL); return; }
    hdr_gaussian_blur(logL, base, w, h, sigma_s);

    /* Detail layer */
    double *detail = (double *)malloc(n * sizeof(double));
    if (!detail) { free(logL); free(base); return; }
    for (size_t i = 0; i < n; ++i)
        detail[i] = logL[i] - base[i];

    /* Compress base layer */
    double base_min = base[0], base_max = base[0];
    for (size_t i = 1; i < n; ++i) {
        if (base[i] < base_min) base_min = base[i];
        if (base[i] > base_max) base_max = base[i];
    }
    double compression = log(contrast) / (base_max - base_min + delta);

    for (size_t i = 0; i < n; ++i) {
        double new_log = compression * (base[i] - base_max) + detail[i];
        ldr[i] = hdr_clamp01(exp(new_log));
    }

    free(logL); free(base); free(detail);
}

/* ================================================================== */
/*  Deblurring: Wiener deconvolution (FFT-based)                       */
/* ================================================================== */

void hala_image_deblur_wiener(const double *img, double *out,
                               int w, int h,
                               const double *psf, int kw, int kh,
                               double noise_var)
{
    if (!img || !out || !psf || w <= 0 || h <= 0 || kw <= 0 || kh <= 0) return;
    if (noise_var < 0.0) noise_var = 0.001;

    int pw = hdr_next_pow2(w + kw - 1);
    int ph = hdr_next_pow2(h + kh - 1);
    size_t pn = (size_t)pw * ph;

    double *img_re = (double *)calloc(pn, sizeof(double));
    double *img_im = (double *)calloc(pn, sizeof(double));
    double *psf_re = (double *)calloc(pn, sizeof(double));
    double *psf_im = (double *)calloc(pn, sizeof(double));
    double *out_re = (double *)calloc(pn, sizeof(double));
    double *out_im = (double *)calloc(pn, sizeof(double));
    if (!img_re || !img_im || !psf_re || !psf_im || !out_re || !out_im) {
        free(img_re); free(img_im); free(psf_re); free(psf_im);
        free(out_re); free(out_im);
        return;
    }

    /* Pad image */
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            img_re[y * pw + x] = img[y * w + x];

    /* Pad PSF */
    hdr_pad_psf(psf, kw, kh, psf_re, psf_im, pw, ph);

    /* Forward FFT */
    hdr_fft2d(img_re, img_im, pw, ph, 0);
    hdr_fft2d(psf_re, psf_im, pw, ph, 0);

    /* Wiener filter: Out = conj(H) * G / (|H|^2 + NSR) */
    for (size_t i = 0; i < pn; ++i) {
        double hr = psf_re[i], hi = psf_im[i];
        double gr = img_re[i], gi = img_im[i];
        double mag2 = hr * hr + hi * hi;
        double denom = mag2 + noise_var;
        /* conj(H) * G */
        double nr = hr * gr + hi * gi;
        double ni = hr * gi - hi * gr;
        out_re[i] = nr / denom;
        out_im[i] = ni / denom;
    }

    /* Inverse FFT */
    hdr_fft2d(out_re, out_im, pw, ph, 1);

    /* Extract result */
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            out[y * w + x] = out_re[y * pw + x];

    free(img_re); free(img_im); free(psf_re); free(psf_im);
    free(out_re); free(out_im);
}

/* ================================================================== */
/*  Deblurring: Richardson-Lucy iterative deconvolution                */
/* ================================================================== */

void hala_image_deblur_richardson_lucy(const double *img, double *out,
                                        int w, int h,
                                        const double *psf, int kw, int kh,
                                        int iterations)
{
    if (!img || !out || !psf || w <= 0 || h <= 0 || kw <= 0 || kh <= 0) return;
    if (iterations <= 0) iterations = 20;
    size_t n = (size_t)w * h;
    double delta = 1e-10;

    /* Build flipped PSF */
    double *psf_flip = (double *)malloc((size_t)kw * kh * sizeof(double));
    if (!psf_flip) return;
    for (int y = 0; y < kh; ++y)
        for (int x = 0; x < kw; ++x)
            psf_flip[y * kw + x] = psf[(kh - 1 - y) * kw + (kw - 1 - x)];

    /* Initialize estimate to input */
    double *est = (double *)malloc(n * sizeof(double));
    double *conv = (double *)malloc(n * sizeof(double));
    double *ratio = (double *)malloc(n * sizeof(double));
    double *corr = (double *)malloc(n * sizeof(double));
    if (!est || !conv || !ratio || !corr) {
        free(psf_flip); free(est); free(conv); free(ratio); free(corr);
        return;
    }
    memcpy(est, img, n * sizeof(double));

    int hkw = kw / 2, hkh = kh / 2;

    for (int iter = 0; iter < iterations; ++iter) {
        /* Convolve estimate with PSF */
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                double acc = 0.0;
                for (int ky2 = 0; ky2 < kh; ++ky2)
                    for (int kx2 = 0; kx2 < kw; ++kx2) {
                        int sy = y + ky2 - hkh;
                        int sx = x + kx2 - hkw;
                        acc += hdr_px(est, w, h, sx, sy) * psf[ky2 * kw + kx2];
                    }
                conv[y * w + x] = acc;
            }

        /* Compute ratio: observed / convolved */
        for (size_t i = 0; i < n; ++i)
            ratio[i] = img[i] / hdr_maxd(conv[i], delta);

        /* Correlate ratio with flipped PSF */
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                double acc = 0.0;
                for (int ky2 = 0; ky2 < kh; ++ky2)
                    for (int kx2 = 0; kx2 < kw; ++kx2) {
                        int sy = y + ky2 - hkh;
                        int sx = x + kx2 - hkw;
                        acc += hdr_px(ratio, w, h, sx, sy) * psf_flip[ky2 * kw + kx2];
                    }
                corr[y * w + x] = acc;
            }

        /* Update estimate */
        for (size_t i = 0; i < n; ++i)
            est[i] = hdr_maxd(est[i] * corr[i], 0.0);
    }

    memcpy(out, est, n * sizeof(double));
    free(psf_flip); free(est); free(conv); free(ratio); free(corr);
}

/* ================================================================== */
/*  Deblurring: Total Variation regularized (split Bregman)            */
/* ================================================================== */

void hala_image_deblur_tv(const double *img, double *out,
                           int w, int h, double lambda, int iterations)
{
    if (!img || !out || w <= 0 || h <= 0) return;
    if (lambda <= 0.0) lambda = 0.1;
    if (iterations <= 0) iterations = 50;
    size_t n = (size_t)w * h;
    double delta = 1e-8;

    double *u = (double *)malloc(n * sizeof(double));
    double *dx = (double *)calloc(n, sizeof(double));
    double *dy = (double *)calloc(n, sizeof(double));
    double *bx = (double *)calloc(n, sizeof(double));
    double *by = (double *)calloc(n, sizeof(double));
    if (!u || !dx || !dy || !bx || !by) {
        free(u); free(dx); free(dy); free(bx); free(by);
        return;
    }
    memcpy(u, img, n * sizeof(double));

    double mu = 1.0 / lambda;

    for (int iter = 0; iter < iterations; ++iter) {
        /* Update u via Gauss-Seidel */
        for (int gs = 0; gs < 5; ++gs) {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    int idx = y * w + x;
                    double neighbors = 0.0;
                    int cnt = 0;
                    if (x > 0)     { neighbors += u[idx - 1]; cnt++; }
                    if (x < w - 1) { neighbors += u[idx + 1]; cnt++; }
                    if (y > 0)     { neighbors += u[idx - w]; cnt++; }
                    if (y < h - 1) { neighbors += u[idx + w]; cnt++; }

                    double div_d = 0.0;
                    if (x > 0) div_d += dx[idx] - dx[idx - 1];
                    else       div_d += dx[idx];
                    if (y > 0) div_d += dy[idx] - dy[idx - w];
                    else       div_d += dy[idx];

                    double div_b = 0.0;
                    if (x > 0) div_b += bx[idx] - bx[idx - 1];
                    else       div_b += bx[idx];
                    if (y > 0) div_b += by[idx] - by[idx - w];
                    else       div_b += by[idx];

                    u[idx] = (img[idx] + mu * (neighbors + div_d - div_b)) /
                             (1.0 + mu * cnt);
                }
        }

        /* Update d (shrinkage) */
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int idx = y * w + x;
                double gx = (x < w - 1) ? u[idx + 1] - u[idx] : 0.0;
                double gy = (y < h - 1) ? u[idx + w] - u[idx] : 0.0;
                double sx = gx + bx[idx];
                double sy = gy + by[idx];
                double mag = sqrt(sx * sx + sy * sy);
                double shrink = hdr_maxd(mag - 1.0 / mu, 0.0) / hdr_maxd(mag, delta);
                dx[idx] = shrink * sx;
                dy[idx] = shrink * sy;
            }

        /* Update Bregman variables */
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int idx = y * w + x;
                double gx = (x < w - 1) ? u[idx + 1] - u[idx] : 0.0;
                double gy = (y < h - 1) ? u[idx + w] - u[idx] : 0.0;
                bx[idx] += gx - dx[idx];
                by[idx] += gy - dy[idx];
            }
    }

    memcpy(out, u, n * sizeof(double));
    free(u); free(dx); free(dy); free(bx); free(by);
}

/* ================================================================== */
/*  Super-resolution: Iterative back-projection (IBP)                  */
/* ================================================================== */

void hala_image_super_resolve_ibp(const double *lr, double *hr,
                                   int lw, int lh, int scale,
                                   int iterations)
{
    if (!lr || !hr || lw <= 0 || lh <= 0 || scale < 1) return;
    if (iterations <= 0) iterations = 20;

    int hw = lw * scale, hh = lh * scale;
    size_t hn = (size_t)hw * hh;
    size_t ln = (size_t)lw * lh;

    /* Initialize HR with bilinear upsampling */
    hdr_bilinear_upsample(lr, lw, lh, hr, hw, hh);

    double *sim_lr = (double *)malloc(ln * sizeof(double));
    double *diff = (double *)malloc(ln * sizeof(double));
    double *bp = (double *)malloc(hn * sizeof(double));
    if (!sim_lr || !diff || !bp) {
        free(sim_lr); free(diff); free(bp);
        return;
    }

    for (int iter = 0; iter < iterations; ++iter) {
        /* Simulate LR: downsample HR */
        for (int y = 0; y < lh; ++y)
            for (int x = 0; x < lw; ++x) {
                double acc = 0.0;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx)
                        acc += hr[(y * scale + dy) * hw + (x * scale + dx)];
                sim_lr[y * lw + x] = acc / (scale * scale);
            }

        /* Compute difference */
        for (size_t i = 0; i < ln; ++i)
            diff[i] = lr[i] - sim_lr[i];

        /* Back-project: upsample difference and add to HR */
        hdr_bilinear_upsample(diff, lw, lh, bp, hw, hh);

        for (size_t i = 0; i < hn; ++i)
            hr[i] += bp[i];
    }

    free(sim_lr); free(diff); free(bp);
}

/* ================================================================== */
/*  Super-resolution: Laplacian pyramid                                */
/* ================================================================== */

void hala_image_super_resolve_laplacian(const double *lr, double *hr,
                                         int lw, int lh, int scale,
                                         int n_levels)
{
    if (!lr || !hr || lw <= 0 || lh <= 0 || scale < 1) return;
    if (n_levels <= 0) n_levels = 4;

    int hw = lw * scale, hh = lh * scale;
    size_t hn = (size_t)hw * hh;

    /* Build Gaussian pyramid of LR image */
    int max_levels = n_levels;
    int *pyr_w = (int *)malloc(max_levels * sizeof(int));
    int *pyr_h = (int *)malloc(max_levels * sizeof(int));
    double **pyr = (double **)malloc(max_levels * sizeof(double *));
    if (!pyr_w || !pyr_h || !pyr) {
        free(pyr_w); free(pyr_h); free(pyr);
        return;
    }

    pyr_w[0] = lw; pyr_h[0] = lh;
    pyr[0] = (double *)malloc((size_t)lw * lh * sizeof(double));
    if (!pyr[0]) { free(pyr_w); free(pyr_h); free(pyr); return; }
    memcpy(pyr[0], lr, (size_t)lw * lh * sizeof(double));

    int actual_levels = 1;
    for (int l = 1; l < max_levels; ++l) {
        int pw = pyr_w[l - 1] / 2;
        int ph = pyr_h[l - 1] / 2;
        if (pw < 2 || ph < 2) break;
        pyr_w[l] = pw; pyr_h[l] = ph;
        pyr[l] = (double *)malloc((size_t)pw * ph * sizeof(double));
        if (!pyr[l]) break;
        hdr_downsample_2x(pyr[l - 1], pyr_w[l - 1], pyr_h[l - 1],
                           pyr[l], &pyr_w[l], &pyr_h[l]);
        actual_levels++;
    }

    /* Reconstruct at HR resolution: upsample coarsest, add Laplacian details */
    int cur_w = pyr_w[actual_levels - 1];
    int cur_h = pyr_h[actual_levels - 1];
    double *current = (double *)malloc((size_t)hw * hh * sizeof(double));
    double *upsampled = (double *)malloc((size_t)hw * hh * sizeof(double));
    double *detail = (double *)malloc((size_t)hw * hh * sizeof(double));
    if (!current || !upsampled || !detail) {
        for (int l = 0; l < actual_levels; ++l) free(pyr[l]);
        free(pyr); free(pyr_w); free(pyr_h);
        free(current); free(upsampled); free(detail);
        return;
    }

    /* Start from coarsest level, upsample to HR */
    hdr_bilinear_upsample(pyr[actual_levels - 1], cur_w, cur_h, current, hw, hh);

    for (int l = actual_levels - 2; l >= 0; --l) {
        /* Upsample current level to HR size */
        hdr_bilinear_upsample(pyr[l], pyr_w[l], pyr_h[l], upsampled, hw, hh);

        /* Upsample next coarser to same size for Laplacian */
        double *coarser_up = (double *)malloc((size_t)pyr_w[l] * pyr_h[l] * sizeof(double));
        if (coarser_up) {
            hdr_bilinear_upsample(pyr[l + 1], pyr_w[l + 1], pyr_h[l + 1],
                                   coarser_up, pyr_w[l], pyr_h[l]);
            /* Laplacian at this level */
            double *lap = (double *)malloc((size_t)pyr_w[l] * pyr_h[l] * sizeof(double));
            if (lap) {
                for (int i = 0; i < pyr_w[l] * pyr_h[l]; ++i)
                    lap[i] = pyr[l][i] - coarser_up[i];
                /* Upsample Laplacian to HR and add */
                hdr_bilinear_upsample(lap, pyr_w[l], pyr_h[l], detail, hw, hh);
                for (size_t i = 0; i < hn; ++i)
                    current[i] += detail[i];
                free(lap);
            }
            free(coarser_up);
        }
    }

    memcpy(hr, current, hn * sizeof(double));

    for (int l = 0; l < actual_levels; ++l) free(pyr[l]);
    free(pyr); free(pyr_w); free(pyr_h);
    free(current); free(upsampled); free(detail);
}

/* ================================================================== */
/*  Exposure fusion (Mertens et al.)                                   */
/* ================================================================== */

void hala_image_exposure_fusion(const double **images, int n_images,
                                 int w, int h, double *fused,
                                 double wc, double ws, double we)
{
    if (!images || !fused || n_images < 1 || w <= 0 || h <= 0) return;
    if (wc <= 0.0) wc = 1.0;
    if (ws <= 0.0) ws = 1.0;
    if (we <= 0.0) we = 1.0;
    size_t n = (size_t)w * h;

    double *weights = (double *)calloc((size_t)n_images * n, sizeof(double));
    double *wsum = (double *)calloc(n, sizeof(double));
    if (!weights || !wsum) { free(weights); free(wsum); return; }

    for (int k = 0; k < n_images; ++k) {
        const double *img = images[k];
        for (size_t i = 0; i < n; ++i) {
            int y = (int)(i / w), x = (int)(i % w);
            double v = img[i];

            /* Contrast weight: Laplacian magnitude */
            double lap = 4.0 * v
                - hdr_px(img, w, h, x - 1, y)
                - hdr_px(img, w, h, x + 1, y)
                - hdr_px(img, w, h, x, y - 1)
                - hdr_px(img, w, h, x, y + 1);
            double contrast = hdr_absd(lap);

            /* Saturation weight (for single channel, use deviation from 0.5) */
            double saturation = hdr_absd(v - 0.5) * 2.0;

            /* Well-exposedness weight: Gaussian around 0.5 */
            double diff = v - 0.5;
            double exposedness = exp(-12.5 * diff * diff);

            double weight = pow(contrast + 1e-10, wc)
                          * pow(saturation + 1e-10, ws)
                          * pow(exposedness + 1e-10, we);

            weights[k * n + i] = weight;
            wsum[i] += weight;
        }
    }

    /* Normalize and blend */
    memset(fused, 0, n * sizeof(double));
    for (int k = 0; k < n_images; ++k) {
        const double *img = images[k];
        for (size_t i = 0; i < n; ++i) {
            double w_norm = (wsum[i] > 1e-15) ? weights[k * n + i] / wsum[i] : 1.0 / n_images;
            fused[i] += w_norm * img[i];
        }
    }

    free(weights); free(wsum);
}

/* ================================================================== */
/*  Histogram-based HDR: Adaptive histogram equalization (CLAHE)       */
/* ================================================================== */

void hala_image_clahe(const double *img, double *out,
                       int w, int h, int tile_w, int tile_h,
                       double clip_limit, int n_bins)
{
    if (!img || !out || w <= 0 || h <= 0) return;
    if (tile_w <= 0) tile_w = 8;
    if (tile_h <= 0) tile_h = 8;
    if (clip_limit <= 0.0) clip_limit = 2.0;
    if (n_bins <= 0) n_bins = 256;
    size_t n = (size_t)w * h;

    /* Number of tiles */
    int nx = (w + tile_w - 1) / tile_w;
    int ny = (h + tile_h - 1) / tile_h;

    /* Find global min/max for binning */
    double gmin = img[0], gmax = img[0];
    for (size_t i = 1; i < n; ++i) {
        if (img[i] < gmin) gmin = img[i];
        if (img[i] > gmax) gmax = img[i];
    }
    double range = gmax - gmin;
    if (range < 1e-15) { memcpy(out, img, n * sizeof(double)); return; }

    /* Compute CDF for each tile */
    int n_tiles = nx * ny;
    double **cdfs = (double **)malloc(n_tiles * sizeof(double *));
    if (!cdfs) return;
    for (int t = 0; t < n_tiles; ++t) {
        cdfs[t] = (double *)calloc(n_bins, sizeof(double));
        if (!cdfs[t]) {
            for (int j = 0; j < t; ++j) free(cdfs[j]);
            free(cdfs); return;
        }
    }

    for (int ty = 0; ty < ny; ++ty)
        for (int tx = 0; tx < nx; ++tx) {
            int t = ty * nx + tx;
            int x0 = tx * tile_w, y0 = ty * tile_h;
            int x1 = (x0 + tile_w < w) ? x0 + tile_w : w;
            int y1 = (y0 + tile_h < h) ? y0 + tile_h : h;
            int tile_pixels = (x1 - x0) * (y1 - y0);

            /* Build histogram */
            double *hist = cdfs[t];
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) {
                    int bin = (int)((img[y * w + x] - gmin) / range * (n_bins - 1));
                    if (bin < 0) bin = 0;
                    if (bin >= n_bins) bin = n_bins - 1;
                    hist[bin] += 1.0;
                }

            /* Clip histogram */
            double clip_val = clip_limit * tile_pixels / n_bins;
            double excess = 0.0;
            for (int b = 0; b < n_bins; ++b) {
                if (hist[b] > clip_val) {
                    excess += hist[b] - clip_val;
                    hist[b] = clip_val;
                }
            }
            double incr = excess / n_bins;
            for (int b = 0; b < n_bins; ++b)
                hist[b] += incr;

            /* Convert to CDF */
            for (int b = 1; b < n_bins; ++b)
                hist[b] += hist[b - 1];
            double total = hist[n_bins - 1];
            if (total > 0.0)
                for (int b = 0; b < n_bins; ++b)
                    hist[b] /= total;
        }

    /* Interpolate CDFs for each pixel */
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int bin = (int)((img[y * w + x] - gmin) / range * (n_bins - 1));
            if (bin < 0) bin = 0;
            if (bin >= n_bins) bin = n_bins - 1;

            /* Find surrounding tiles */
            double ftx = ((double)x + 0.5) / tile_w - 0.5;
            double fty = ((double)y + 0.5) / tile_h - 0.5;
            int tx0 = (int)ftx, ty0 = (int)fty;
            if (tx0 < 0) tx0 = 0; if (tx0 >= nx - 1) tx0 = nx - 1;
            if (ty0 < 0) ty0 = 0; if (ty0 >= ny - 1) ty0 = ny - 1;
            int tx1 = tx0 + 1 < nx ? tx0 + 1 : tx0;
            int ty1 = ty0 + 1 < ny ? ty0 + 1 : ty0;
            double fx = ftx - tx0; if (fx < 0) fx = 0; if (fx > 1) fx = 1;
            double fy = fty - ty0; if (fy < 0) fy = 0; if (fy > 1) fy = 1;

            double v00 = cdfs[ty0 * nx + tx0][bin];
            double v10 = cdfs[ty0 * nx + tx1][bin];
            double v01 = cdfs[ty1 * nx + tx0][bin];
            double v11 = cdfs[ty1 * nx + tx1][bin];

            double val = (1 - fy) * ((1 - fx) * v00 + fx * v10)
                       + fy       * ((1 - fx) * v01 + fx * v11);
            out[y * w + x] = gmin + val * range;
        }

    for (int t = 0; t < n_tiles; ++t) free(cdfs[t]);
    free(cdfs);
}

/* ================================================================== */
/*  Gamma / log / sigmoid tone curves                                  */
/* ================================================================== */

void hala_image_tonecurve_gamma(const double *img, double *out,
                                 int w, int h, double gamma_val)
{
    if (!img || !out || w <= 0 || h <= 0) return;
    if (gamma_val <= 0.0) gamma_val = 2.2;
    double inv_gamma = 1.0 / gamma_val;
    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; ++i)
        out[i] = pow(hdr_clamp01(img[i]), inv_gamma);
}

void hala_image_tonecurve_log(const double *img, double *out,
                               int w, int h, double base)
{
    if (!img || !out || w <= 0 || h <= 0) return;
    if (base <= 1.0) base = 10.0;
    size_t n = (size_t)w * h;
    double log_base = log(base);
    for (size_t i = 0; i < n; ++i) {
        double v = hdr_maxd(img[i], 0.0);
        out[i] = hdr_clamp01(log(1.0 + v * (base - 1.0)) / log_base);
    }
}

void hala_image_tonecurve_sigmoid(const double *img, double *out,
                                   int w, int h, double contrast, double midpoint)
{
    if (!img || !out || w <= 0 || h <= 0) return;
    if (contrast <= 0.0) contrast = 5.0;
    if (midpoint <= 0.0 || midpoint >= 1.0) midpoint = 0.5;
    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; ++i) {
        double x = img[i] - midpoint;
        out[i] = hdr_clamp01(1.0 / (1.0 + exp(-contrast * x)));
    }
}
