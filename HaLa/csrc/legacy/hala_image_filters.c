/**
 * hala_image_filters.c — HaLa C core: Image filter routines
 *
 * Pure C11, self-contained (no OpenCV or other external dependency).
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

static inline double clamp01(double v)
{
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static inline int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/** Read pixel with border clamping. */
static inline double px(const double *img, int w, int h, int x, int y)
{
    x = clampi(x, 0, w - 1);
    y = clampi(y, 0, h - 1);
    return img[y * w + x];
}

/* ------------------------------------------------------------------ */
/*  1. Gaussian filter — separable convolution                         */
/* ------------------------------------------------------------------ */

void hala_image_filter_gaussian(const double *src, double *dst,
                                int w, int h, double sigma)
{
    if (!src || !dst || w <= 0 || h <= 0 || sigma <= 0.0) return;

    int r = (int)ceil(3.0 * sigma);
    int ksize = 2 * r + 1;
    double *kernel = (double *)malloc(ksize * sizeof(double));
    if (!kernel) return;

    /* Build 1D Gaussian kernel */
    double sum = 0.0;
    for (int i = 0; i < ksize; ++i) {
        double d = (double)(i - r);
        kernel[i] = exp(-0.5 * d * d / (sigma * sigma));
        sum += kernel[i];
    }
    for (int i = 0; i < ksize; ++i) kernel[i] /= sum;

    double *tmp = (double *)malloc((size_t)w * h * sizeof(double));
    if (!tmp) { free(kernel); return; }

    /* Horizontal pass */
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -r; k <= r; ++k)
                acc += px(src, w, h, x + k, y) * kernel[k + r];
            tmp[y * w + x] = acc;
        }
    }

    /* Vertical pass */
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -r; k <= r; ++k)
                acc += px(tmp, w, h, x, y + k) * kernel[k + r];
            dst[y * w + x] = acc;
        }
    }

    free(tmp);
    free(kernel);
}

/* ------------------------------------------------------------------ */
/*  2. Median filter — insertion sort for small windows                */
/* ------------------------------------------------------------------ */

void hala_image_filter_median(const double *src, double *dst,
                              int w, int h, int ksize)
{
    if (!src || !dst || w <= 0 || h <= 0) return;
    if (ksize < 1) ksize = 1;
    if (ksize % 2 == 0) ksize += 1;

    int r = ksize / 2;
    int winsz = ksize * ksize;
    double *buf = (double *)malloc(winsz * sizeof(double));
    if (!buf) return;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int cnt = 0;
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx)
                    buf[cnt++] = px(src, w, h, x + dx, y + dy);
            /* Insertion sort */
            for (int i = 1; i < cnt; ++i) {
                double key = buf[i];
                int j = i - 1;
                while (j >= 0 && buf[j] > key) {
                    buf[j + 1] = buf[j];
                    --j;
                }
                buf[j + 1] = key;
            }
            dst[y * w + x] = buf[cnt / 2];
        }
    }

    free(buf);
}

/* ------------------------------------------------------------------ */
/*  3. Bilateral filter                                                */
/* ------------------------------------------------------------------ */

void hala_image_filter_bilateral(const double *src, double *dst,
                                 int w, int h,
                                 double sigma_s, double sigma_r)
{
    if (!src || !dst || w <= 0 || h <= 0) return;
    if (sigma_s <= 0.0) sigma_s = 1.0;
    if (sigma_r <= 0.0) sigma_r = 0.1;

    int r = (int)ceil(3.0 * sigma_s);
    double inv2ss = 1.0 / (2.0 * sigma_s * sigma_s);
    double inv2sr = 1.0 / (2.0 * sigma_r * sigma_r);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double center = src[y * w + x];
            double wsum = 0.0, vsum = 0.0;
            for (int dy = -r; dy <= r; ++dy) {
                for (int dx = -r; dx <= r; ++dx) {
                    double val = px(src, w, h, x + dx, y + dy);
                    double ds2 = (double)(dx * dx + dy * dy);
                    double dr2 = (val - center) * (val - center);
                    double wt = exp(-ds2 * inv2ss - dr2 * inv2sr);
                    wsum += wt;
                    vsum += wt * val;
                }
            }
            dst[y * w + x] = (wsum > 0.0) ? vsum / wsum : center;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  4. Sobel filter — 3x3 operators                                    */
/* ------------------------------------------------------------------ */

void hala_image_filter_sobel(const double *src, double *gx, double *gy,
                             double *mag, int w, int h)
{
    if (!src || w <= 0 || h <= 0) return;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double p00 = px(src, w, h, x-1, y-1);
            double p10 = px(src, w, h, x,   y-1);
            double p20 = px(src, w, h, x+1, y-1);
            double p01 = px(src, w, h, x-1, y);
            double p21 = px(src, w, h, x+1, y);
            double p02 = px(src, w, h, x-1, y+1);
            double p12 = px(src, w, h, x,   y+1);
            double p22 = px(src, w, h, x+1, y+1);

            double sx = -p00 + p20 - 2.0*p01 + 2.0*p21 - p02 + p22;
            double sy = -p00 - 2.0*p10 - p20 + p02 + 2.0*p12 + p22;

            int idx = y * w + x;
            if (gx)  gx[idx]  = sx;
            if (gy)  gy[idx]  = sy;
            if (mag) mag[idx] = sqrt(sx * sx + sy * sy);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  5. Canny edge detector                                             */
/*     Gaussian smooth -> Sobel -> non-max suppression -> hysteresis   */
/* ------------------------------------------------------------------ */

void hala_image_filter_canny(const double *src, uint8_t *dst,
                             int w, int h, double low, double high)
{
    if (!src || !dst || w <= 0 || h <= 0) return;

    size_t n = (size_t)w * h;
    double *smooth = (double *)malloc(n * sizeof(double));
    double *gx     = (double *)malloc(n * sizeof(double));
    double *gy     = (double *)malloc(n * sizeof(double));
    double *mag    = (double *)malloc(n * sizeof(double));
    double *nms    = (double *)calloc(n, sizeof(double));
    if (!smooth || !gx || !gy || !mag || !nms) {
        free(smooth); free(gx); free(gy); free(mag); free(nms);
        return;
    }

    /* Step 1: Gaussian smooth */
    hala_image_filter_gaussian(src, smooth, w, h, 1.4);

    /* Step 2: Sobel gradients */
    hala_image_filter_sobel(smooth, gx, gy, mag, w, h);

    /* Step 3: Non-maximum suppression */
    for (int y = 1; y < h - 1; ++y) {
        for (int x = 1; x < w - 1; ++x) {
            int idx = y * w + x;
            double angle = atan2(gy[idx], gx[idx]);
            if (angle < 0.0) angle += M_PI;

            double m = mag[idx];
            double m1, m2;

            if (angle < M_PI / 8.0 || angle >= 7.0 * M_PI / 8.0) {
                m1 = mag[idx - 1];
                m2 = mag[idx + 1];
            } else if (angle < 3.0 * M_PI / 8.0) {
                m1 = mag[(y-1) * w + (x+1)];
                m2 = mag[(y+1) * w + (x-1)];
            } else if (angle < 5.0 * M_PI / 8.0) {
                m1 = mag[(y-1) * w + x];
                m2 = mag[(y+1) * w + x];
            } else {
                m1 = mag[(y-1) * w + (x-1)];
                m2 = mag[(y+1) * w + (x+1)];
            }

            nms[idx] = (m >= m1 && m >= m2) ? m : 0.0;
        }
    }

    /* Step 4: Hysteresis thresholding */
    memset(dst, 0, n);
    for (int y = 1; y < h - 1; ++y) {
        for (int x = 1; x < w - 1; ++x) {
            int idx = y * w + x;
            if (nms[idx] >= high)     dst[idx] = 255;
            else if (nms[idx] >= low) dst[idx] = 128;
        }
    }

    /* Trace edges: promote weak pixels connected to strong */
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int y = 1; y < h - 1; ++y) {
            for (int x = 1; x < w - 1; ++x) {
                int idx = y * w + x;
                if (dst[idx] != 128) continue;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dst[(y+dy) * w + (x+dx)] == 255) {
                            dst[idx] = 255;
                            changed = 1;
                            goto next_canny;
                        }
                    }
                }
                next_canny:;
            }
        }
    }

    /* Suppress remaining weak pixels */
    for (size_t i = 0; i < n; ++i)
        if (dst[i] != 255) dst[i] = 0;

    free(smooth); free(gx); free(gy); free(mag); free(nms);
}

/* ------------------------------------------------------------------ */
/*  6. Histogram equalization                                          */
/* ------------------------------------------------------------------ */

void hala_image_filter_histogram_eq(const double *src, double *dst,
                                    int w, int h)
{
    if (!src || !dst || w <= 0 || h <= 0) return;

    int nbins = 256;
    int *hist = (int *)calloc(nbins, sizeof(int));
    if (!hist) return;

    size_t n = (size_t)w * h;

    /* Build histogram (map [0,1] -> [0,255]) */
    for (size_t i = 0; i < n; ++i) {
        int bin = (int)(clamp01(src[i]) * 255.0);
        if (bin > 255) bin = 255;
        hist[bin]++;
    }

    /* Compute CDF */
    double *cdf = (double *)malloc(nbins * sizeof(double));
    if (!cdf) { free(hist); return; }

    cdf[0] = (double)hist[0] / (double)n;
    for (int i = 1; i < nbins; ++i)
        cdf[i] = cdf[i - 1] + (double)hist[i] / (double)n;

    /* Find minimum non-zero CDF value */
    double cdf_min = 0.0;
    for (int i = 0; i < nbins; ++i) {
        if (cdf[i] > 0.0) { cdf_min = cdf[i]; break; }
    }

    /* Remap */
    double denom = 1.0 - cdf_min;
    if (denom < 1e-15) denom = 1.0;
    for (size_t i = 0; i < n; ++i) {
        int bin = (int)(clamp01(src[i]) * 255.0);
        if (bin > 255) bin = 255;
        dst[i] = (cdf[bin] - cdf_min) / denom;
    }

    free(hist);
    free(cdf);
}

/* ================================================================
 * 7. CLAHE (Contrast Limited Adaptive Histogram Equalization)
 * ================================================================ */
void hala_image_filter_clahe(const double* src, double* dst, int w, int h,
                              int tile_w, int tile_h, double clip_limit) {
    if (tile_w <= 0) tile_w = 8;
    if (tile_h <= 0) tile_h = 8;
    int nx = (w + tile_w - 1) / tile_w;
    int ny = (h + tile_h - 1) / tile_h;
    int nbins = 256;

    for (int ty = 0; ty < ny; ty++)
        for (int tx = 0; tx < nx; tx++) {
            int x0 = tx * tile_w, y0 = ty * tile_h;
            int x1 = (x0 + tile_w < w) ? x0 + tile_w : w;
            int y1 = (y0 + tile_h < h) ? y0 + tile_h : h;
            int npix = (x1 - x0) * (y1 - y0);
            if (npix == 0) continue;

            int hist[256] = {0};
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    int bin = (int)(src[y*w+x] * 255.0);
                    if (bin < 0) bin = 0; if (bin > 255) bin = 255;
                    hist[bin]++;
                }

            int clip = (int)(clip_limit * npix / nbins);
            if (clip < 1) clip = 1;
            int excess = 0;
            for (int i = 0; i < nbins; i++)
                if (hist[i] > clip) { excess += hist[i] - clip; hist[i] = clip; }
            int inc = excess / nbins;
            for (int i = 0; i < nbins; i++) hist[i] += inc;

            double cdf[256];
            cdf[0] = (double)hist[0] / npix;
            for (int i = 1; i < nbins; i++)
                cdf[i] = cdf[i-1] + (double)hist[i] / npix;

            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    int bin = (int)(src[y*w+x] * 255.0);
                    if (bin < 0) bin = 0; if (bin > 255) bin = 255;
                    dst[y*w+x] = cdf[bin];
                }
        }
}

/* ================================================================
 * 8. Total Variation denoising (ROF model)
 * ================================================================ */
void hala_image_filter_tv_denoise(const double* src, double* dst, int w, int h,
                                   double lambda, int iters) {
    size_t n = (size_t)w * h;
    double* u = (double*)malloc(n * sizeof(double));
    memcpy(u, src, n * sizeof(double));
    double tau = 0.125;

    for (int it = 0; it < iters; it++) {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int idx = y * w + x;
                double dx = (x < w-1) ? u[idx+1] - u[idx] : 0;
                double dy = (y < h-1) ? u[idx+w] - u[idx] : 0;
                double dxx = (x > 0 && x < w-1) ? u[idx+1] - 2*u[idx] + u[idx-1] : 0;
                double dyy = (y > 0 && y < h-1) ? u[idx+w] - 2*u[idx] + u[idx-w] : 0;
                double grad_mag = sqrt(dx*dx + dy*dy + 1e-10);
                double div = (dxx + dyy) / grad_mag;
                u[idx] += tau * (lambda * div + (src[idx] - u[idx]));
            }
    }
    memcpy(dst, u, n * sizeof(double));
    free(u);
}

/* ================================================================
 * 9. Non-local means denoising
 * ================================================================ */
void hala_image_filter_nlmeans(const double* src, double* dst, int w, int h,
                                int patch, int search, double sigma) {
    int pr = patch / 2;
    int sr = search / 2;
    double h2 = sigma * sigma * patch * patch;
    if (h2 < 1e-15) h2 = 1.0;

    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double wsum = 0, vsum = 0;
            for (int sy = -sr; sy <= sr; sy++)
                for (int sx = -sr; sx <= sr; sx++) {
                    double d2 = 0;
                    for (int py = -pr; py <= pr; py++)
                        for (int ppx = -pr; ppx <= pr; ppx++) {
                            double diff = px(src,w,h,x+ppx,y+py) - px(src,w,h,x+sx+ppx,y+sy+py);
                            d2 += diff * diff;
                        }
                    double wt = exp(-d2 / h2);
                    wsum += wt;
                    vsum += wt * px(src, w, h, x + sx, y + sy);
                }
            dst[y * w + x] = vsum / (wsum + 1e-15);
        }
}

/* ================================================================
 * 10. Guided filter
 * ================================================================ */
void hala_image_filter_guided(const double* src, const double* guide, double* dst,
                               int w, int h, int r, double eps) {
    size_t n = (size_t)w * h;
    double* a = (double*)malloc(n * sizeof(double));
    double* b = (double*)malloc(n * sizeof(double));

    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double sI = 0, sp = 0, sIp = 0, sII = 0;
            int cnt = 0;
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++) {
                    double gi = px(guide, w, h, x+dx, y+dy);
                    double pi = px(src, w, h, x+dx, y+dy);
                    sI += gi; sp += pi; sIp += gi * pi; sII += gi * gi;
                    cnt++;
                }
            double mI = sI / cnt, mp = sp / cnt;
            double var_I = sII / cnt - mI * mI;
            double cov_Ip = sIp / cnt - mI * mp;
            int idx = y * w + x;
            a[idx] = cov_Ip / (var_I + eps);
            b[idx] = mp - a[idx] * mI;
        }

    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double sa = 0, sb = 0;
            int cnt = 0;
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++) {
                    int ny2 = y+dy, nx2 = x+dx;
                    if (ny2 < 0) ny2 = 0; if (ny2 >= h) ny2 = h-1;
                    if (nx2 < 0) nx2 = 0; if (nx2 >= w) nx2 = w-1;
                    sa += a[ny2*w+nx2];
                    sb += b[ny2*w+nx2];
                    cnt++;
                }
            dst[y*w+x] = (sa / cnt) * px(guide, w, h, x, y) + sb / cnt;
        }

    free(a); free(b);
}

/* ================================================================
 * 11. Unsharp mask
 * ================================================================ */
void hala_image_filter_unsharp(const double* src, double* dst, int w, int h,
                                double sigma, double amount) {
    size_t n = (size_t)w * h;
    double* blur = (double*)malloc(n * sizeof(double));
    hala_image_filter_gaussian(src, blur, w, h, sigma);
    for (size_t i = 0; i < n; i++)
        dst[i] = src[i] + amount * (src[i] - blur[i]);
    free(blur);
}

/* ================================================================
 * 12. Run tests
 * ================================================================ */
void hala_image_filter_run_tests(void) {
    printf("[image_filters] run_tests: smoke test\n");
    int w = 16, h = 16;
    size_t n = (size_t)w * h;
    double* img = (double*)malloc(n * sizeof(double));
    double* out = (double*)malloc(n * sizeof(double));
    for (size_t i = 0; i < n; i++) img[i] = (double)(i % 256) / 255.0;

    hala_image_filter_gaussian(img, out, w, h, 1.0);
    printf("  gaussian: out[0]=%.4f\n", out[0]);

    hala_image_filter_median(img, out, w, h, 3);
    printf("  median: out[0]=%.4f\n", out[0]);

    hala_image_filter_histogram_eq(img, out, w, h);
    printf("  histeq: out[0]=%.4f\n", out[0]);

    hala_image_filter_unsharp(img, out, w, h, 1.0, 0.5);
    printf("  unsharp: out[0]=%.4f\n", out[0]);

    free(img); free(out);
    printf("[image_filters] run_tests: PASSED\n");
}
