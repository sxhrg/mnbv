/**
 * filter_conv_morph.c - Convolution, morphology, denoising, and filter comparison
 *
 * Part of HaLa Image/CV/Video subsystem (Topic 05).
 */
#define HALA_BUILDING
#include "hala_filter.h"
#include "hala_image.h"
#include "../include/hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* helper: clamp index for border handling */
static int64_t clamp_idx(int64_t v, int64_t lo, int64_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* ======================================================================
 *  A. Kernel Configuration Table
 * ====================================================================== */

static const hala_kernel_config_t s_kernel_config[14] = {
    { HALA_KERN_CUSTOM,    "custom",    false, false, 3 },
    { HALA_KERN_GAUSSIAN,  "gaussian",  true,  true,  5 },
    { HALA_KERN_BOX,       "box",       true,  true,  3 },
    { HALA_KERN_SOBEL_X,   "sobel_x",   true,  false, 3 },
    { HALA_KERN_SOBEL_Y,   "sobel_y",   true,  false, 3 },
    { HALA_KERN_SCHARR_X,  "scharr_x",  true,  false, 3 },
    { HALA_KERN_SCHARR_Y,  "scharr_y",  true,  false, 3 },
    { HALA_KERN_PREWITT_X, "prewitt_x", true,  false, 3 },
    { HALA_KERN_PREWITT_Y, "prewitt_y", true,  false, 3 },
    { HALA_KERN_LAPLACIAN, "laplacian", false, true,  3 },
    { HALA_KERN_LOG,       "log",       false, true,  5 },
    { HALA_KERN_DOG,       "dog",       false, true,  5 },
    { HALA_KERN_GABOR,     "gabor",     false, false, 5 },
    { HALA_KERN_UNSHARP,   "unsharp",   true,  true,  5 },
};

const hala_kernel_config_t* hala_kernel_get_config(hala_kernel_type_t type) {
    if ((int)type < 0 || (int)type >= HALA_KERN_COUNT) return NULL;
    return &s_kernel_config[type];
}


/* ======================================================================
 *  B. Kernel Creation Functions
 * ====================================================================== */

hala_array_t* hala_kernel_gaussian(int32_t size, double sigma) {
    if (size <= 0) return NULL;
    if (size % 2 == 0) size++;
    if (sigma <= 0.0) sigma = 0.3 * ((size - 1) * 0.5 - 1.0) + 0.8;

    int64_t shape[] = { size, size };
    hala_array_t* k = hala_array_empty(2, shape, HALA_F64);
    if (!k) return NULL;

    int32_t half = size / 2;
    double sum = 0.0;
    for (int32_t i = 0; i < size; i++) {
        for (int32_t j = 0; j < size; j++) {
            double x = (double)(i - half);
            double y = (double)(j - half);
            double v = exp(-(x * x + y * y) / (2.0 * sigma * sigma));
            hala_array_set_f64(k, (int64_t)i * size + j, v);
            sum += v;
        }
    }
    if (sum > 0.0) {
        for (int64_t i = 0; i < (int64_t)size * size; i++)
            hala_array_set_f64(k, i, hala_array_get_f64(k, i) / sum);
    }
    return k;
}

hala_array_t* hala_kernel_gaussian_1d(int32_t size, double sigma) {
    if (size <= 0) return NULL;
    if (size % 2 == 0) size++;
    if (sigma <= 0.0) sigma = 0.3 * ((size - 1) * 0.5 - 1.0) + 0.8;

    int64_t shape[] = { size };
    hala_array_t* k = hala_array_empty(1, shape, HALA_F64);
    if (!k) return NULL;

    int32_t half = size / 2;
    double sum = 0.0;
    for (int32_t i = 0; i < size; i++) {
        double x = (double)(i - half);
        double v = exp(-(x * x) / (2.0 * sigma * sigma));
        hala_array_set_f64(k, i, v);
        sum += v;
    }
    if (sum > 0.0) {
        for (int32_t i = 0; i < size; i++)
            hala_array_set_f64(k, i, hala_array_get_f64(k, i) / sum);
    }
    return k;
}

hala_array_t* hala_kernel_gabor(int32_t size, double sigma, double theta,
                                double lambda, double gamma, double psi) {
    if (size <= 0) return NULL;
    if (size % 2 == 0) size++;

    int64_t shape[] = { size, size };
    hala_array_t* k = hala_array_empty(2, shape, HALA_F64);
    if (!k) return NULL;

    int32_t half = size / 2;
    double cos_t = cos(theta), sin_t = sin(theta);
    double sigma2 = sigma * sigma;
    double gamma2 = gamma * gamma;

    for (int32_t i = 0; i < size; i++) {
        for (int32_t j = 0; j < size; j++) {
            double x = (double)(j - half);
            double y = (double)(i - half);
            double xp =  x * cos_t + y * sin_t;
            double yp = -x * sin_t + y * cos_t;
            double env = exp(-(xp * xp + gamma2 * yp * yp) / (2.0 * sigma2));
            double wave = cos(2.0 * M_PI * xp / lambda + psi);
            hala_array_set_f64(k, (int64_t)i * size + j, env * wave);
        }
    }
    return k;
}

hala_array_t* hala_kernel_log(int32_t size, double sigma) {
    if (size <= 0) return NULL;
    if (size % 2 == 0) size++;
    if (sigma <= 0.0) sigma = 1.0;

    int64_t shape[] = { size, size };
    hala_array_t* k = hala_array_empty(2, shape, HALA_F64);
    if (!k) return NULL;

    int32_t half = size / 2;
    double sigma2 = sigma * sigma;
    double sigma4 = sigma2 * sigma2;
    double sum = 0.0;

    for (int32_t i = 0; i < size; i++) {
        for (int32_t j = 0; j < size; j++) {
            double x = (double)(i - half);
            double y = (double)(j - half);
            double r2 = x * x + y * y;
            double v = -(1.0 / (M_PI * sigma4)) *
                       (1.0 - r2 / (2.0 * sigma2)) *
                       exp(-r2 / (2.0 * sigma2));
            hala_array_set_f64(k, (int64_t)i * size + j, v);
            sum += v;
        }
    }
    /* Zero-mean normalization */
    double mean = sum / ((double)size * size);
    for (int64_t i = 0; i < (int64_t)size * size; i++)
        hala_array_set_f64(k, i, hala_array_get_f64(k, i) - mean);
    return k;
}

hala_array_t* hala_kernel_create(hala_kernel_type_t type, int32_t size, double param) {
    if (size <= 0) size = s_kernel_config[(int)type < HALA_KERN_COUNT ? (int)type : 0].default_size;
    if (size % 2 == 0) size++;

    switch (type) {
    case HALA_KERN_GAUSSIAN:
        return hala_kernel_gaussian(size, param > 0 ? param : 1.0);
    case HALA_KERN_BOX: {
        int64_t sh[] = { size, size };
        hala_array_t* k = hala_array_empty(2, sh, HALA_F64);
        if (!k) return NULL;
        double val = 1.0 / ((double)size * size);
        for (int64_t i = 0; i < (int64_t)size * size; i++)
            hala_array_set_f64(k, i, val);
        return k;
    }
    case HALA_KERN_SOBEL_X: {
        double d[] = {-1,0,1, -2,0,2, -1,0,1};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_SOBEL_Y: {
        double d[] = {-1,-2,-1, 0,0,0, 1,2,1};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_SCHARR_X: {
        double d[] = {-3,0,3, -10,0,10, -3,0,3};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_SCHARR_Y: {
        double d[] = {-3,-10,-3, 0,0,0, 3,10,3};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_PREWITT_X: {
        double d[] = {-1,0,1, -1,0,1, -1,0,1};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_PREWITT_Y: {
        double d[] = {-1,-1,-1, 0,0,0, 1,1,1};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_LAPLACIAN: {
        double d[] = {0,1,0, 1,-4,1, 0,1,0};
        int64_t s[] = {3,3};
        return hala_array_from_data(d, 2, s, HALA_F64);
    }
    case HALA_KERN_LOG:
        return hala_kernel_log(size, param > 0 ? param : 1.0);
    case HALA_KERN_DOG: {
        double s1 = param > 0 ? param : 1.0;
        double s2 = s1 * 1.6;
        hala_array_t* g1 = hala_kernel_gaussian(size, s1);
        hala_array_t* g2 = hala_kernel_gaussian(size, s2);
        if (!g1 || !g2) {
            if (g1) hala_array_decref(g1);
            if (g2) hala_array_decref(g2);
            return NULL;
        }
        int64_t n = (int64_t)size * size;
        int64_t sh[] = { size, size };
        hala_array_t* k = hala_array_empty(2, sh, HALA_F64);
        if (k) {
            for (int64_t i = 0; i < n; i++)
                hala_array_set_f64(k, i,
                    hala_array_get_f64(g1, i) - hala_array_get_f64(g2, i));
        }
        hala_array_decref(g1);
        hala_array_decref(g2);
        return k;
    }
    case HALA_KERN_GABOR:
        return hala_kernel_gabor(size, param > 0 ? param : 1.0, 0, 4.0, 0.5, 0);
    case HALA_KERN_UNSHARP: {
        hala_array_t* g = hala_kernel_gaussian(size, param > 0 ? param : 1.0);
        if (!g) return NULL;
        int64_t n = (int64_t)size * size;
        int32_t center = (size / 2) * size + (size / 2);
        for (int64_t i = 0; i < n; i++)
            hala_array_set_f64(g, i, -hala_array_get_f64(g, i));
        hala_array_set_f64(g, center, hala_array_get_f64(g, center) + 2.0);
        return g;
    }
    default:
        return NULL;
    }
}


/* ======================================================================
 *  C. Convolution Object
 * ====================================================================== */

hala_conv_obj_t* hala_conv_obj_create(hala_array_t* kernel, int32_t border_mode) {
    if (!kernel) return NULL;
    hala_conv_obj_t* obj = (hala_conv_obj_t*)hala_calloc(1, sizeof(hala_conv_obj_t));
    if (!obj) return NULL;
    hala_array_incref(kernel);
    obj->kernel = kernel;
    obj->kernel_h = NULL;
    obj->kernel_v = NULL;
    obj->type = HALA_KERN_CUSTOM;
    obj->is_separable = false;
    obj->border_mode = border_mode;
    return obj;
}

hala_conv_obj_t* hala_conv_obj_create_separable(hala_array_t* kernel_h,
                                                 hala_array_t* kernel_v,
                                                 int32_t border_mode) {
    if (!kernel_h || !kernel_v) return NULL;
    hala_conv_obj_t* obj = (hala_conv_obj_t*)hala_calloc(1, sizeof(hala_conv_obj_t));
    if (!obj) return NULL;
    hala_array_incref(kernel_h);
    hala_array_incref(kernel_v);
    obj->kernel = NULL;
    obj->kernel_h = kernel_h;
    obj->kernel_v = kernel_v;
    obj->type = HALA_KERN_CUSTOM;
    obj->is_separable = true;
    obj->border_mode = border_mode;
    return obj;
}

hala_array_t* hala_conv_obj_apply(const hala_conv_obj_t* conv, const hala_array_t* img) {
    if (!conv || !img) return NULL;
    if (conv->is_separable && conv->kernel_h && conv->kernel_v) {
        return hala_conv2d_separable(img, conv->kernel_h, conv->kernel_v);
    }
    if (conv->kernel) {
        return hala_conv2d(img, conv->kernel, "same");
    }
    return NULL;
}

void hala_conv_obj_free(hala_conv_obj_t* conv) {
    if (!conv) return;
    if (conv->kernel)   hala_array_decref(conv->kernel);
    if (conv->kernel_h) hala_array_decref(conv->kernel_h);
    if (conv->kernel_v) hala_array_decref(conv->kernel_v);
    hala_free(conv);
}

/* ======================================================================
 *  D. Separable 2D Convolution [H,W] or [H,W,C]
 * ====================================================================== */

hala_array_t* hala_conv2d_separable(const hala_array_t* img,
                                     const hala_array_t* kh,
                                     const hala_array_t* kv) {
    if (!img || !kh || !kv) return NULL;
    if (kh->ndim != 1 || kv->ndim != 1) return NULL;
    if (img->ndim != 2 && img->ndim != 3) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t C = (img->ndim == 3) ? img->shape[2] : 1;
    int64_t kw = kh->shape[0];
    int64_t kh_len = kv->shape[0];
    int64_t hw = kw / 2;
    int64_t hh = kh_len / 2;

    /* Allocate temp and output */
    int64_t shape3[] = { H, W, C };
    int64_t shape2[] = { H, W };
    hala_array_t* tmp = hala_array_zeros(img->ndim, img->ndim == 3 ? shape3 : shape2, HALA_F64);
    hala_array_t* out = hala_array_zeros(img->ndim, img->ndim == 3 ? shape3 : shape2, HALA_F64);
    if (!tmp || !out) {
        if (tmp) hala_array_decref(tmp);
        if (out) hala_array_decref(out);
        return NULL;
    }

    /* Pass 1: horizontal convolution */
    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            for (int64_t c = 0; c < C; c++) {
                double sum = 0.0;
                for (int64_t m = 0; m < kw; m++) {
                    int64_t jj = j + m - hw;
                    jj = clamp_idx(jj, 0, W - 1);
                    int64_t src_idx = (i * W + jj) * C + c;
                    double kval = hala_array_get_f64(kh, m);
                    sum += hala_array_get_f64(img, src_idx) * kval;
                }
                int64_t dst_idx = (i * W + j) * C + c;
                hala_array_set_f64(tmp, dst_idx, sum);
            }
        }
    }

    /* Pass 2: vertical convolution */
    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            for (int64_t c = 0; c < C; c++) {
                double sum = 0.0;
                for (int64_t m = 0; m < kh_len; m++) {
                    int64_t ii = i + m - hh;
                    ii = clamp_idx(ii, 0, H - 1);
                    int64_t src_idx = (ii * W + j) * C + c;
                    double kval = hala_array_get_f64(kv, m);
                    sum += hala_array_get_f64(tmp, src_idx) * kval;
                }
                int64_t dst_idx = (i * W + j) * C + c;
                hala_array_set_f64(out, dst_idx, sum);
            }
        }
    }

    hala_array_decref(tmp);
    return out;
}


/* ======================================================================
 *  E. Box Blur, Gaussian Blur (sigma), Unsharp Mask
 * ====================================================================== */

hala_array_t* hala_box_blur(const hala_array_t* img, int32_t ksize) {
    if (!img || ksize <= 0) return NULL;
    if (ksize % 2 == 0) ksize++;

    /* Create uniform 1D kernel */
    int64_t ks[] = { ksize };
    hala_array_t* k1d = hala_array_empty(1, ks, HALA_F64);
    if (!k1d) return NULL;
    double val = 1.0 / (double)ksize;
    for (int32_t i = 0; i < ksize; i++)
        hala_array_set_f64(k1d, i, val);

    hala_array_t* result = hala_conv2d_separable(img, k1d, k1d);
    hala_array_decref(k1d);
    return result;
}

hala_array_t* hala_gaussian_blur_sigma(const hala_array_t* img, double sigma) {
    if (!img || sigma <= 0.0) return NULL;
    int32_t ksize = (int32_t)(6.0 * sigma + 1.0) | 1;
    if (ksize < 3) ksize = 3;

    hala_array_t* k1d = hala_kernel_gaussian_1d(ksize, sigma);
    if (!k1d) return NULL;

    hala_array_t* result = hala_conv2d_separable(img, k1d, k1d);
    hala_array_decref(k1d);
    return result;
}

hala_array_t* hala_unsharp_mask(const hala_array_t* img, double sigma,
                                double amount, double threshold) {
    if (!img || sigma <= 0.0) return NULL;
    if (img->ndim != 2 && img->ndim != 3) return NULL;

    hala_array_t* blurred = hala_gaussian_blur_sigma(img, sigma);
    if (!blurred) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t C = (img->ndim == 3) ? img->shape[2] : 1;
    int64_t total = H * W * C;

    int64_t shape3[] = { H, W, C };
    int64_t shape2[] = { H, W };
    hala_array_t* out = hala_array_empty(img->ndim,
                                          img->ndim == 3 ? shape3 : shape2,
                                          HALA_F64);
    if (!out) {
        hala_array_decref(blurred);
        return NULL;
    }

    for (int64_t i = 0; i < total; i++) {
        double orig = hala_array_get_f64(img, i);
        double blur = hala_array_get_f64(blurred, i);
        double diff = orig - blur;
        double result;
        if (fabs(diff) >= threshold) {
            result = orig + amount * diff;
        } else {
            result = orig;
        }
        hala_array_set_f64(out, i, result);
    }

    hala_array_decref(blurred);
    return out;
}

/* ======================================================================
 *  F. Non-Local Means Denoising
 * ====================================================================== */

hala_array_t* hala_nlm_denoise(const hala_array_t* img, int32_t search_window,
                                int32_t patch_size, double h) {
    if (!img || h <= 0.0) return NULL;
    if (img->ndim != 2 && img->ndim != 3) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t C = (img->ndim == 3) ? img->shape[2] : 1;
    int32_t sw = search_window / 2;
    int32_t pw = patch_size / 2;
    double h2 = h * h;

    int64_t shape3[] = { H, W, C };
    int64_t shape2[] = { H, W };
    hala_array_t* out = hala_array_zeros(img->ndim,
                                          img->ndim == 3 ? shape3 : shape2,
                                          HALA_F64);
    if (!out) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            double wsum = 0.0;
            double* csum = (double*)hala_calloc((size_t)C, sizeof(double));
            if (!csum) { hala_array_decref(out); return NULL; }

            for (int64_t sy = HALA_MAX(0, y - sw); sy <= HALA_MIN(H - 1, y + sw); sy++) {
                for (int64_t sx = HALA_MAX(0, x - sw); sx <= HALA_MIN(W - 1, x + sw); sx++) {
                    /* Compute patch distance */
                    double dist2 = 0.0;
                    int32_t count = 0;
                    for (int32_t py = -pw; py <= pw; py++) {
                        for (int32_t px = -pw; px <= pw; px++) {
                            int64_t y1 = clamp_idx(y + py, 0, H - 1);
                            int64_t x1 = clamp_idx(x + px, 0, W - 1);
                            int64_t y2 = clamp_idx(sy + py, 0, H - 1);
                            int64_t x2 = clamp_idx(sx + px, 0, W - 1);
                            for (int64_t c = 0; c < C; c++) {
                                double v1 = hala_array_get_f64(img, (y1 * W + x1) * C + c);
                                double v2 = hala_array_get_f64(img, (y2 * W + x2) * C + c);
                                double d = v1 - v2;
                                dist2 += d * d;
                            }
                            count++;
                        }
                    }
                    if (count > 0) dist2 /= (double)(count * C);

                    double w = exp(-dist2 / h2);
                    wsum += w;
                    for (int64_t c = 0; c < C; c++) {
                        csum[c] += w * hala_array_get_f64(img, (sy * W + sx) * C + c);
                    }
                }
            }

            if (wsum > 0.0) {
                for (int64_t c = 0; c < C; c++) {
                    hala_array_set_f64(out, (y * W + x) * C + c, csum[c] / wsum);
                }
            }
            hala_free(csum);
        }
    }
    return out;
}


/* ======================================================================
 *  G. Wiener Filter (simplified spatial-domain regularized inverse)
 * ====================================================================== */

hala_array_t* hala_wiener_filter(const hala_array_t* img, const hala_array_t* psf,
                                  double noise_var) {
    if (!img || !psf) return NULL;
    if (img->ndim != 2 && img->ndim != 3) return NULL;
    if (psf->ndim != 2) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t C = (img->ndim == 3) ? img->shape[2] : 1;
    int64_t kH = psf->shape[0];
    int64_t kW = psf->shape[1];
    int64_t pH = kH / 2;
    int64_t pW = kW / 2;

    /* Compute PSF energy (sum of squares) */
    double psf_energy = 0.0;
    for (int64_t i = 0; i < kH * kW; i++) {
        double v = hala_array_get_f64(psf, i);
        psf_energy += v * v;
    }

    /* Regularization parameter: noise_var / signal_var approximation */
    double signal_var = 0.0;
    int64_t total = H * W * C;
    double mean = 0.0;
    for (int64_t i = 0; i < total; i++)
        mean += hala_array_get_f64(img, i);
    mean /= (double)total;
    for (int64_t i = 0; i < total; i++) {
        double d = hala_array_get_f64(img, i) - mean;
        signal_var += d * d;
    }
    signal_var /= (double)total;
    if (signal_var < 1e-12) signal_var = 1e-12;

    double reg = noise_var / signal_var;
    if (reg < 1e-6) reg = 1e-6;

    /* Spatial-domain regularized inverse:
     * For each pixel, apply correlation with PSF and scale by
     * 1 / (psf_energy + reg) as a simplified Wiener approach. */
    double scale = 1.0 / (psf_energy + reg);

    int64_t shape3[] = { H, W, C };
    int64_t shape2[] = { H, W };
    hala_array_t* out = hala_array_zeros(img->ndim,
                                          img->ndim == 3 ? shape3 : shape2,
                                          HALA_F64);
    if (!out) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            for (int64_t c = 0; c < C; c++) {
                double sum = 0.0;
                for (int64_t ki = 0; ki < kH; ki++) {
                    for (int64_t kj = 0; kj < kW; kj++) {
                        int64_t ii = y + ki - pH;
                        int64_t jj = x + kj - pW;
                        ii = clamp_idx(ii, 0, H - 1);
                        jj = clamp_idx(jj, 0, W - 1);
                        double pv = hala_array_get_f64(psf, ki * kW + kj);
                        double iv = hala_array_get_f64(img, (ii * W + jj) * C + c);
                        sum += pv * iv;
                    }
                }
                hala_array_set_f64(out, (y * W + x) * C + c, sum * scale);
            }
        }
    }
    return out;
}

/* ======================================================================
 *  H. Morphological Structuring Element
 * ====================================================================== */

hala_array_t* hala_morph_element(hala_morph_shape_t shape, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) return NULL;
    if (width % 2 == 0) width++;
    if (height % 2 == 0) height++;

    int64_t sh[] = { height, width };
    hala_array_t* elem = hala_array_zeros(2, sh, HALA_F64);
    if (!elem) return NULL;

    int32_t cx = width / 2;
    int32_t cy = height / 2;

    switch (shape) {
    case HALA_MORPH_RECT:
        for (int32_t i = 0; i < height; i++)
            for (int32_t j = 0; j < width; j++)
                hala_array_set_f64(elem, (int64_t)i * width + j, 1.0);
        break;

    case HALA_MORPH_CROSS:
        for (int32_t i = 0; i < height; i++)
            hala_array_set_f64(elem, (int64_t)i * width + cx, 1.0);
        for (int32_t j = 0; j < width; j++)
            hala_array_set_f64(elem, (int64_t)cy * width + j, 1.0);
        break;

    case HALA_MORPH_ELLIPSE: {
        double rx = (double)cx;
        double ry = (double)cy;
        if (rx < 1.0) rx = 1.0;
        if (ry < 1.0) ry = 1.0;
        for (int32_t i = 0; i < height; i++) {
            for (int32_t j = 0; j < width; j++) {
                double dx = (double)(j - cx) / rx;
                double dy = (double)(i - cy) / ry;
                if (dx * dx + dy * dy <= 1.0)
                    hala_array_set_f64(elem, (int64_t)i * width + j, 1.0);
            }
        }
        break;
    }

    case HALA_MORPH_DIAMOND:
        for (int32_t i = 0; i < height; i++) {
            for (int32_t j = 0; j < width; j++) {
                int32_t dist = abs(j - cx) + abs(i - cy);
                if (dist <= cx)
                    hala_array_set_f64(elem, (int64_t)i * width + j, 1.0);
            }
        }
        break;

    default:
        hala_array_decref(elem);
        return NULL;
    }
    return elem;
}


/* ======================================================================
 *  I. Morphological Gradient, Top-hat, Black-hat, Hit-or-Miss
 * ====================================================================== */

hala_array_t* hala_morph_gradient(const hala_array_t* img, const hala_array_t* kernel) {
    if (!img || !kernel) return NULL;
    hala_array_t* dil = hala_dilate(img, kernel);
    hala_array_t* ero = hala_erode(img, kernel);
    if (!dil || !ero) {
        if (dil) hala_array_decref(dil);
        if (ero) hala_array_decref(ero);
        return NULL;
    }
    int64_t n = dil->size;
    int64_t shape[] = { dil->shape[0], dil->shape[1] };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) {
        hala_array_decref(dil);
        hala_array_decref(ero);
        return NULL;
    }
    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(out, i,
            hala_array_get_f64(dil, i) - hala_array_get_f64(ero, i));
    hala_array_decref(dil);
    hala_array_decref(ero);
    return out;
}

hala_array_t* hala_morph_tophat(const hala_array_t* img, const hala_array_t* kernel) {
    if (!img || !kernel) return NULL;
    hala_array_t* opened = hala_morph_open(img, kernel);
    if (!opened) return NULL;
    int64_t n = img->size;
    int64_t shape[] = { img->shape[0], img->shape[1] };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) {
        hala_array_decref(opened);
        return NULL;
    }
    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(out, i,
            hala_array_get_f64(img, i) - hala_array_get_f64(opened, i));
    hala_array_decref(opened);
    return out;
}

hala_array_t* hala_morph_blackhat(const hala_array_t* img, const hala_array_t* kernel) {
    if (!img || !kernel) return NULL;
    hala_array_t* closed = hala_morph_close(img, kernel);
    if (!closed) return NULL;
    int64_t n = img->size;
    int64_t shape[] = { img->shape[0], img->shape[1] };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) {
        hala_array_decref(closed);
        return NULL;
    }
    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(out, i,
            hala_array_get_f64(closed, i) - hala_array_get_f64(img, i));
    hala_array_decref(closed);
    return out;
}

hala_array_t* hala_morph_hitmiss(const hala_array_t* img,
                                  const hala_array_t* kernel1,
                                  const hala_array_t* kernel2) {
    if (!img || !kernel1 || !kernel2) return NULL;
    if (img->ndim != 2) return NULL;

    /* Hit-or-miss: erode(img, k1) AND erode(complement(img), k2) */
    hala_array_t* ero1 = hala_erode(img, kernel1);
    if (!ero1) return NULL;

    /* Create complement */
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t shape[] = { H, W };
    hala_array_t* comp = hala_array_empty(2, shape, HALA_F64);
    if (!comp) {
        hala_array_decref(ero1);
        return NULL;
    }

    /* Find max value for complement computation */
    double maxval = 0.0;
    for (int64_t i = 0; i < H * W; i++) {
        double v = hala_array_get_f64(img, i);
        if (v > maxval) maxval = v;
    }
    if (maxval < 1.0) maxval = 1.0;

    for (int64_t i = 0; i < H * W; i++)
        hala_array_set_f64(comp, i, maxval - hala_array_get_f64(img, i));

    hala_array_t* ero2 = hala_erode(comp, kernel2);
    hala_array_decref(comp);
    if (!ero2) {
        hala_array_decref(ero1);
        return NULL;
    }

    /* Intersection: min of ero1 and ero2 */
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) {
        hala_array_decref(ero1);
        hala_array_decref(ero2);
        return NULL;
    }
    for (int64_t i = 0; i < H * W; i++) {
        double v1 = hala_array_get_f64(ero1, i);
        double v2 = hala_array_get_f64(ero2, i);
        hala_array_set_f64(out, i, v1 < v2 ? v1 : v2);
    }
    hala_array_decref(ero1);
    hala_array_decref(ero2);
    return out;
}

/* ======================================================================
 *  J. Iterative Erosion / Dilation
 * ====================================================================== */

hala_array_t* hala_erode_n(const hala_array_t* img, const hala_array_t* kernel,
                            int32_t iterations) {
    if (!img || !kernel || iterations <= 0) return NULL;
    hala_array_t* cur = hala_array_copy(img);
    if (!cur) return NULL;
    for (int32_t it = 0; it < iterations; it++) {
        hala_array_t* next = hala_erode(cur, kernel);
        hala_array_decref(cur);
        if (!next) return NULL;
        cur = next;
    }
    return cur;
}

hala_array_t* hala_dilate_n(const hala_array_t* img, const hala_array_t* kernel,
                             int32_t iterations) {
    if (!img || !kernel || iterations <= 0) return NULL;
    hala_array_t* cur = hala_array_copy(img);
    if (!cur) return NULL;
    for (int32_t it = 0; it < iterations; it++) {
        hala_array_t* next = hala_dilate(cur, kernel);
        hala_array_decref(cur);
        if (!next) return NULL;
        cur = next;
    }
    return cur;
}


/* ======================================================================
 *  K. Morphological Reconstruction (geodesic dilation until convergence)
 * ====================================================================== */

hala_array_t* hala_morph_reconstruct(const hala_array_t* marker,
                                      const hala_array_t* mask) {
    if (!marker || !mask) return NULL;
    if (marker->ndim != 2 || mask->ndim != 2) return NULL;
    if (marker->shape[0] != mask->shape[0] ||
        marker->shape[1] != mask->shape[1]) return NULL;

    int64_t H = marker->shape[0];
    int64_t W = marker->shape[1];
    int64_t shape[] = { H, W };

    /* Create 3x3 rect structuring element for geodesic dilation */
    int64_t kshape[] = { 3, 3 };
    hala_array_t* se = hala_array_empty(2, kshape, HALA_F64);
    if (!se) return NULL;
    for (int64_t i = 0; i < 9; i++)
        hala_array_set_f64(se, i, 1.0);

    /* cur = copy of marker */
    hala_array_t* cur = hala_array_copy(marker);
    if (!cur) { hala_array_decref(se); return NULL; }

    /* Iterative geodesic dilation: dilate(cur, se) then min with mask */
    int32_t max_iter = (int32_t)(H + W) * 2;
    for (int32_t it = 0; it < max_iter; it++) {
        hala_array_t* dilated = hala_dilate(cur, se);
        if (!dilated) {
            hala_array_decref(cur);
            hala_array_decref(se);
            return NULL;
        }

        /* Clamp to mask and check convergence */
        bool changed = false;
        for (int64_t i = 0; i < H * W; i++) {
            double dv = hala_array_get_f64(dilated, i);
            double mv = hala_array_get_f64(mask, i);
            double nv = dv < mv ? dv : mv;  /* min(dilated, mask) */
            double ov = hala_array_get_f64(cur, i);
            if (fabs(nv - ov) > 1e-12) changed = true;
            hala_array_set_f64(dilated, i, nv);
        }

        hala_array_decref(cur);
        cur = dilated;

        if (!changed) break;
    }

    hala_array_decref(se);
    return cur;
}

/* ======================================================================
 *  L. Distance Transform (Chamfer 3-4, two-pass)
 * ====================================================================== */

hala_array_t* hala_distance_transform(const hala_array_t* binary_img) {
    if (!binary_img || binary_img->ndim != 2) return NULL;

    int64_t H = binary_img->shape[0];
    int64_t W = binary_img->shape[1];
    int64_t shape[] = { H, W };

    hala_array_t* dist = hala_array_empty(2, shape, HALA_F64);
    if (!dist) return NULL;

    /* Chamfer 3-4 weights: orthogonal=3, diagonal=4 */
    double INF = (double)(H + W) * 4.0;

    /* Initialize: 0 for foreground (nonzero), INF for background (zero) */
    for (int64_t i = 0; i < H * W; i++) {
        double v = hala_array_get_f64(binary_img, i);
        hala_array_set_f64(dist, i, (v > 0.0) ? 0.0 : INF);
    }

    /* Forward pass (top-left to bottom-right) */
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            double cur = hala_array_get_f64(dist, y * W + x);
            if (cur == 0.0) continue;

            /* Check neighbors: up, left, up-left, up-right */
            if (y > 0) {
                double v = hala_array_get_f64(dist, (y - 1) * W + x) + 3.0;
                if (v < cur) cur = v;
            }
            if (x > 0) {
                double v = hala_array_get_f64(dist, y * W + (x - 1)) + 3.0;
                if (v < cur) cur = v;
            }
            if (y > 0 && x > 0) {
                double v = hala_array_get_f64(dist, (y - 1) * W + (x - 1)) + 4.0;
                if (v < cur) cur = v;
            }
            if (y > 0 && x < W - 1) {
                double v = hala_array_get_f64(dist, (y - 1) * W + (x + 1)) + 4.0;
                if (v < cur) cur = v;
            }
            hala_array_set_f64(dist, y * W + x, cur);
        }
    }

    /* Backward pass (bottom-right to top-left) */
    for (int64_t y = H - 1; y >= 0; y--) {
        for (int64_t x = W - 1; x >= 0; x--) {
            double cur = hala_array_get_f64(dist, y * W + x);
            if (cur == 0.0) continue;

            if (y < H - 1) {
                double v = hala_array_get_f64(dist, (y + 1) * W + x) + 3.0;
                if (v < cur) cur = v;
            }
            if (x < W - 1) {
                double v = hala_array_get_f64(dist, y * W + (x + 1)) + 3.0;
                if (v < cur) cur = v;
            }
            if (y < H - 1 && x < W - 1) {
                double v = hala_array_get_f64(dist, (y + 1) * W + (x + 1)) + 4.0;
                if (v < cur) cur = v;
            }
            if (y < H - 1 && x > 0) {
                double v = hala_array_get_f64(dist, (y + 1) * W + (x - 1)) + 4.0;
                if (v < cur) cur = v;
            }
            hala_array_set_f64(dist, y * W + x, cur);
        }
    }

    /* Normalize: divide by 3 to approximate Euclidean distance */
    for (int64_t i = 0; i < H * W; i++) {
        double v = hala_array_get_f64(dist, i);
        hala_array_set_f64(dist, i, v / 3.0);
    }

    return dist;
}


/* ======================================================================
 *  M. Skeletonize (Zhang-Suen thinning algorithm)
 * ====================================================================== */

hala_array_t* hala_skeletonize(const hala_array_t* binary_img) {
    if (!binary_img || binary_img->ndim != 2) return NULL;

    int64_t H = binary_img->shape[0];
    int64_t W = binary_img->shape[1];
    int64_t shape[] = { H, W };

    /* Work on a uint8 grid: 1=foreground, 0=background */
    uint8_t* grid = (uint8_t*)hala_calloc((size_t)(H * W), sizeof(uint8_t));
    uint8_t* mark = (uint8_t*)hala_calloc((size_t)(H * W), sizeof(uint8_t));
    if (!grid || !mark) {
        hala_free(grid); hala_free(mark);
        return NULL;
    }

    for (int64_t i = 0; i < H * W; i++)
        grid[i] = (hala_array_get_f64(binary_img, i) > 0.0) ? 1 : 0;

    /* Zhang-Suen: two sub-iterations per pass */
    bool changed = true;
    while (changed) {
        changed = false;

        /* Sub-iteration 1 */
        memset(mark, 0, (size_t)(H * W));
        for (int64_t y = 1; y < H - 1; y++) {
            for (int64_t x = 1; x < W - 1; x++) {
                if (!grid[y * W + x]) continue;
                /* P2..P9 neighbors (clockwise from top) */
                int p2 = grid[(y-1)*W + x];
                int p3 = grid[(y-1)*W + (x+1)];
                int p4 = grid[y*W + (x+1)];
                int p5 = grid[(y+1)*W + (x+1)];
                int p6 = grid[(y+1)*W + x];
                int p7 = grid[(y+1)*W + (x-1)];
                int p8 = grid[y*W + (x-1)];
                int p9 = grid[(y-1)*W + (x-1)];

                int B = p2+p3+p4+p5+p6+p7+p8+p9;
                if (B < 2 || B > 6) continue;

                /* Count 0->1 transitions in order P2,P3,...,P9,P2 */
                int A = 0;
                if (!p2 && p3) A++;
                if (!p3 && p4) A++;
                if (!p4 && p5) A++;
                if (!p5 && p6) A++;
                if (!p6 && p7) A++;
                if (!p7 && p8) A++;
                if (!p8 && p9) A++;
                if (!p9 && p2) A++;
                if (A != 1) continue;

                /* Conditions for sub-iteration 1 */
                if (p2 * p4 * p6) continue;
                if (p4 * p6 * p8) continue;

                mark[y * W + x] = 1;
            }
        }
        for (int64_t i = 0; i < H * W; i++) {
            if (mark[i]) { grid[i] = 0; changed = true; }
        }

        /* Sub-iteration 2 */
        memset(mark, 0, (size_t)(H * W));
        for (int64_t y = 1; y < H - 1; y++) {
            for (int64_t x = 1; x < W - 1; x++) {
                if (!grid[y * W + x]) continue;
                int p2 = grid[(y-1)*W + x];
                int p3 = grid[(y-1)*W + (x+1)];
                int p4 = grid[y*W + (x+1)];
                int p5 = grid[(y+1)*W + (x+1)];
                int p6 = grid[(y+1)*W + x];
                int p7 = grid[(y+1)*W + (x-1)];
                int p8 = grid[y*W + (x-1)];
                int p9 = grid[(y-1)*W + (x-1)];

                int B = p2+p3+p4+p5+p6+p7+p8+p9;
                if (B < 2 || B > 6) continue;

                int A = 0;
                if (!p2 && p3) A++;
                if (!p3 && p4) A++;
                if (!p4 && p5) A++;
                if (!p5 && p6) A++;
                if (!p6 && p7) A++;
                if (!p7 && p8) A++;
                if (!p8 && p9) A++;
                if (!p9 && p2) A++;
                if (A != 1) continue;

                /* Conditions for sub-iteration 2 */
                if (p2 * p4 * p8) continue;
                if (p2 * p6 * p8) continue;

                mark[y * W + x] = 1;
            }
        }
        for (int64_t i = 0; i < H * W; i++) {
            if (mark[i]) { grid[i] = 0; changed = true; }
        }
    }

    /* Convert back to hala_array_t */
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (out) {
        for (int64_t i = 0; i < H * W; i++)
            hala_array_set_f64(out, i, (double)grid[i]);
    }

    hala_free(grid);
    hala_free(mark);
    return out;
}


/* ======================================================================
 *  N. Filter Compare (PSNR / SSIM / max_diff / mean_diff)
 * ====================================================================== */

hala_filter_compare_t hala_filter_compare(const hala_array_t* a, const hala_array_t* b) {
    hala_filter_compare_t cmp;
    memset(&cmp, 0, sizeof(cmp));

    if (!a || !b) return cmp;
    if (a->ndim != b->ndim) return cmp;
    for (int32_t d = 0; d < a->ndim; d++) {
        if (a->shape[d] != b->shape[d]) return cmp;
    }

    int64_t total = a->size;
    cmp.num_pixels = total;

    double max_diff = 0.0;
    double sum_diff = 0.0;
    double mse = 0.0;

    /* For SSIM computation */
    double mean_a = 0.0, mean_b = 0.0;
    for (int64_t i = 0; i < total; i++) {
        mean_a += hala_array_get_f64(a, i);
        mean_b += hala_array_get_f64(b, i);
    }
    mean_a /= (double)total;
    mean_b /= (double)total;

    double var_a = 0.0, var_b = 0.0, cov_ab = 0.0;

    for (int64_t i = 0; i < total; i++) {
        double va = hala_array_get_f64(a, i);
        double vb = hala_array_get_f64(b, i);
        double diff = fabs(va - vb);

        if (diff > max_diff) max_diff = diff;
        sum_diff += diff;
        mse += (va - vb) * (va - vb);

        double da = va - mean_a;
        double db = vb - mean_b;
        var_a += da * da;
        var_b += db * db;
        cov_ab += da * db;
    }

    cmp.max_diff = max_diff;
    cmp.mean_diff = sum_diff / (double)total;

    /* PSNR */
    mse /= (double)total;
    if (mse < 1e-15) {
        cmp.psnr = 999.0;  /* Essentially identical */
    } else {
        /* Determine peak value from data */
        double peak = 0.0;
        for (int64_t i = 0; i < total; i++) {
            double va = fabs(hala_array_get_f64(a, i));
            double vb = fabs(hala_array_get_f64(b, i));
            if (va > peak) peak = va;
            if (vb > peak) peak = vb;
        }
        if (peak < 1.0) peak = 1.0;
        cmp.psnr = 10.0 * log10((peak * peak) / mse);
    }

    /* SSIM: (2*mu_a*mu_b + C1)(2*sigma_ab + C2) /
     *       ((mu_a^2 + mu_b^2 + C1)(sigma_a^2 + sigma_b^2 + C2)) */
    var_a /= (double)total;
    var_b /= (double)total;
    cov_ab /= (double)total;

    /* Stability constants */
    double L = 0.0;
    for (int64_t i = 0; i < total; i++) {
        double va = fabs(hala_array_get_f64(a, i));
        double vb = fabs(hala_array_get_f64(b, i));
        if (va > L) L = va;
        if (vb > L) L = vb;
    }
    if (L < 1.0) L = 1.0;

    double C1 = (0.01 * L) * (0.01 * L);
    double C2 = (0.03 * L) * (0.03 * L);

    double num = (2.0 * mean_a * mean_b + C1) * (2.0 * cov_ab + C2);
    double den = (mean_a * mean_a + mean_b * mean_b + C1) * (var_a + var_b + C2);

    if (den > 1e-15) {
        cmp.ssim = num / den;
    } else {
        cmp.ssim = 1.0;
    }

    return cmp;
}

void hala_filter_compare_print(const hala_filter_compare_t* cmp) {
    if (!cmp) return;
    printf("=== Filter Comparison ===\n");
    printf("  Pixels:    %lld\n", (long long)cmp->num_pixels);
    printf("  PSNR:      %.4f dB\n", cmp->psnr);
    printf("  SSIM:      %.6f\n", cmp->ssim);
    printf("  Max diff:  %.6f\n", cmp->max_diff);
    printf("  Mean diff: %.6f\n", cmp->mean_diff);
    printf("=========================\n");
}
