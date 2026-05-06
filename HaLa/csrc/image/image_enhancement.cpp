/**
 * image_enhancement.cpp - Image enhancement, super-resolution, denoising
 *
 * Part of HaLa Image/CV/Video subsystem - Advanced Computer Vision
 */
#define HALA_BUILDING
#include "hala_image.h"
#include "hala_filter.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ======================================================================
 *  Histogram Equalization (CLAHE - Contrast Limited Adaptive)
 * ====================================================================== */

hala_array_t* hala_clahe(
    const hala_array_t* img,
    int32_t tile_size,
    double clip_limit)
{
    if (!img || img->ndim != 2) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t tiles_h = (H + tile_size - 1) / tile_size;
    int64_t tiles_w = (W + tile_size - 1) / tile_size;

    int64_t shape[] = { H, W };
    hala_array_t* result = hala_array_zeros(2, shape, HALA_F64);
    if (!result) return NULL;

    // Process each tile
    for (int64_t ty = 0; ty < tiles_h; ty++) {
        for (int64_t tx = 0; tx < tiles_w; tx++) {
            int64_t y_start = ty * tile_size;
            int64_t x_start = tx * tile_size;
            int64_t y_end = std::min(y_start + tile_size, H);
            int64_t x_end = std::min(x_start + tile_size, W);

            // Compute histogram for tile
            const int32_t num_bins = 256;
            std::vector<int32_t> hist(num_bins, 0);
            int32_t num_pixels = 0;

            for (int64_t y = y_start; y < y_end; y++) {
                for (int64_t x = x_start; x < x_end; x++) {
                    int64_t idx[] = {y, x};
                    double val;
                    hala_array_get_scalar(img, idx, &val);
                    int32_t bin = (int32_t)(val * (num_bins - 1));
                    bin = std::max(0, std::min(num_bins - 1, bin));
                    hist[bin]++;
                    num_pixels++;
                }
            }

            // Clip histogram
            int32_t clip_threshold = (int32_t)(clip_limit * num_pixels / num_bins);
            int32_t excess = 0;
            for (int32_t i = 0; i < num_bins; i++) {
                if (hist[i] > clip_threshold) {
                    excess += hist[i] - clip_threshold;
                    hist[i] = clip_threshold;
                }
            }

            // Redistribute excess
            int32_t per_bin = excess / num_bins;
            for (int32_t i = 0; i < num_bins; i++) {
                hist[i] += per_bin;
            }

            // Compute CDF
            std::vector<double> cdf(num_bins);
            cdf[0] = hist[0];
            for (int32_t i = 1; i < num_bins; i++) {
                cdf[i] = cdf[i-1] + hist[i];
            }

            // Normalize CDF
            for (int32_t i = 0; i < num_bins; i++) {
                cdf[i] /= num_pixels;
            }

            // Apply equalization to tile
            for (int64_t y = y_start; y < y_end; y++) {
                for (int64_t x = x_start; x < x_end; x++) {
                    int64_t idx[] = {y, x};
                    double val;
                    hala_array_get_scalar(img, idx, &val);
                    int32_t bin = (int32_t)(val * (num_bins - 1));
                    bin = std::max(0, std::min(num_bins - 1, bin));
                    double new_val = cdf[bin];
                    hala_array_set_scalar(result, idx, &new_val);
                }
            }
        }
    }

    return result;
}

/* ======================================================================
 *  Contrast Enhancement
 * ====================================================================== */

hala_array_t* hala_adjust_contrast(
    const hala_array_t* img,
    double alpha,
    double beta)
{
    if (!img) return NULL;

    int64_t total = img->size;
    hala_array_t* result = hala_array_zeros(img->ndim, img->shape, HALA_F64);
    if (!result) return NULL;

    // new_val = alpha * val + beta
    for (int64_t i = 0; i < total; i++) {
        double val = hala_array_get_f64(img, i);
        double new_val = alpha * val + beta;
        new_val = std::max(0.0, std::min(1.0, new_val));
        hala_array_set_f64(result, i, new_val);
    }

    return result;
}

hala_array_t* hala_gamma_correction(
    const hala_array_t* img,
    double gamma)
{
    if (!img || gamma <= 0.0) return NULL;

    int64_t total = img->size;
    hala_array_t* result = hala_array_zeros(img->ndim, img->shape, HALA_F64);
    if (!result) return NULL;

    double inv_gamma = 1.0 / gamma;
    for (int64_t i = 0; i < total; i++) {
        double val = hala_array_get_f64(img, i);
        double new_val = pow(val, inv_gamma);
        hala_array_set_f64(result, i, new_val);
    }

    return result;
}

/* ======================================================================
 *  Advanced Denoising
 * ====================================================================== */

hala_array_t* hala_bm3d_denoise(
    const hala_array_t* img,
    double sigma,
    int32_t block_size,
    int32_t search_window)
{
    if (!img || img->ndim != 2) return NULL;

    // Simplified BM3D: use non-local means as approximation
    return hala_nlm_denoise(img, search_window, block_size, sigma);
}

hala_array_t* hala_anisotropic_diffusion(
    const hala_array_t* img,
    int32_t iterations,
    double kappa,
    double lambda)
{
    if (!img || img->ndim != 2) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    hala_array_t* current = hala_array_copy(img);
    if (!current) return NULL;

    for (int32_t iter = 0; iter < iterations; iter++) {
        int64_t shape[] = { H, W };
        hala_array_t* next = hala_array_zeros(2, shape, HALA_F64);
        if (!next) {
            hala_array_decref(current);
            return NULL;
        }

        for (int64_t y = 1; y < H - 1; y++) {
            for (int64_t x = 1; x < W - 1; x++) {
                int64_t idx[] = {y, x};
                double center;
                hala_array_get_scalar(current, idx, &center);

                // Compute gradients in 4 directions
                int64_t n_idx[] = {y-1, x};
                int64_t s_idx[] = {y+1, x};
                int64_t e_idx[] = {y, x+1};
                int64_t w_idx[] = {y, x-1};

                double n, s, e, w;
                hala_array_get_scalar(current, n_idx, &n);
                hala_array_get_scalar(current, s_idx, &s);
                hala_array_get_scalar(current, e_idx, &e);
                hala_array_get_scalar(current, w_idx, &w);

                double gN = n - center;
                double gS = s - center;
                double gE = e - center;
                double gW = w - center;

                // Compute conduction coefficients
                double cN = exp(-(gN * gN) / (kappa * kappa));
                double cS = exp(-(gS * gS) / (kappa * kappa));
                double cE = exp(-(gE * gE) / (kappa * kappa));
                double cW = exp(-(gW * gW) / (kappa * kappa));

                // Update
                double new_val = center + lambda * (cN * gN + cS * gS + cE * gE + cW * gW);
                hala_array_set_scalar(next, idx, &new_val);
            }
        }

        hala_array_decref(current);
        current = next;
    }

    return current;
}

/* ======================================================================
 *  Super-Resolution (Bicubic Interpolation)
 * ====================================================================== */

static double cubic_interpolate(double p0, double p1, double p2, double p3, double x) {
    return p1 + 0.5 * x * (p2 - p0 + x * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 +
           x * (3.0 * (p1 - p2) + p3 - p0)));
}

hala_array_t* hala_super_resolution_bicubic(
    const hala_array_t* img,
    int32_t scale_factor)
{
    if (!img || img->ndim != 2 || scale_factor <= 0) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t new_H = H * scale_factor;
    int64_t new_W = W * scale_factor;

    int64_t shape[] = { new_H, new_W };
    hala_array_t* result = hala_array_zeros(2, shape, HALA_F64);
    if (!result) return NULL;

    for (int64_t y = 0; y < new_H; y++) {
        for (int64_t x = 0; x < new_W; x++) {
            double src_y = (double)y / scale_factor;
            double src_x = (double)x / scale_factor;

            int64_t y0 = (int64_t)floor(src_y);
            int64_t x0 = (int64_t)floor(src_x);

            double dy = src_y - y0;
            double dx = src_x - x0;

            // Get 4x4 neighborhood
            double p[4][4];
            for (int32_t j = -1; j <= 2; j++) {
                for (int32_t i = -1; i <= 2; i++) {
                    int64_t yy = std::max(0L, std::min(H - 1, y0 + j));
                    int64_t xx = std::max(0L, std::min(W - 1, x0 + i));
                    int64_t idx[] = {yy, xx};
                    hala_array_get_scalar(img, idx, &p[j+1][i+1]);
                }
            }

            // Bicubic interpolation
            double col[4];
            for (int32_t j = 0; j < 4; j++) {
                col[j] = cubic_interpolate(p[j][0], p[j][1], p[j][2], p[j][3], dx);
            }
            double val = cubic_interpolate(col[0], col[1], col[2], col[3], dy);

            int64_t out_idx[] = {y, x};
            hala_array_set_scalar(result, out_idx, &val);
        }
    }

    return result;
}

/* ======================================================================
 *  Image Inpainting (Telea's algorithm - simplified)
 * ====================================================================== */

hala_array_t* hala_inpaint(
    const hala_array_t* img,
    const hala_array_t* mask,
    int32_t radius)
{
    if (!img || !mask || img->ndim != 2 || mask->ndim != 2) return NULL;
    if (img->shape[0] != mask->shape[0] || img->shape[1] != mask->shape[1])
        return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    hala_array_t* result = hala_array_copy(img);
    if (!result) return NULL;

    // Iterative inpainting
    for (int32_t iter = 0; iter < 10; iter++) {
        for (int64_t y = 0; y < H; y++) {
            for (int64_t x = 0; x < W; x++) {
                int64_t mask_idx[] = {y, x};
                double mask_val;
                hala_array_get_scalar(mask, mask_idx, &mask_val);

                if (mask_val > 0.5) { // Pixel needs inpainting
                    double sum = 0.0;
                    double weight_sum = 0.0;

                    for (int32_t dy = -radius; dy <= radius; dy++) {
                        for (int32_t dx = -radius; dx <= radius; dx++) {
                            if (dx == 0 && dy == 0) continue;

                            int64_t ny = y + dy;
                            int64_t nx = x + dx;

                            if (ny >= 0 && ny < H && nx >= 0 && nx < W) {
                                int64_t neighbor_mask_idx[] = {ny, nx};
                                double neighbor_mask;
                                hala_array_get_scalar(mask, neighbor_mask_idx, &neighbor_mask);

                                if (neighbor_mask < 0.5) { // Valid neighbor
                                    int64_t neighbor_idx[] = {ny, nx};
                                    double neighbor_val;
                                    hala_array_get_scalar(result, neighbor_idx, &neighbor_val);

                                    double dist = sqrt(dx * dx + dy * dy);
                                    double weight = 1.0 / (dist + 1e-6);

                                    sum += weight * neighbor_val;
                                    weight_sum += weight;
                                }
                            }
                        }
                    }

                    if (weight_sum > 0) {
                        int64_t result_idx[] = {y, x};
                        double new_val = sum / weight_sum;
                        hala_array_set_scalar(result, result_idx, &new_val);
                    }
                }
            }
        }
    }

    return result;
}

/* ======================================================================
 *  Retinex Enhancement
 * ====================================================================== */

hala_array_t* hala_retinex_ssr(
    const hala_array_t* img,
    double sigma)
{
    if (!img || img->ndim != 2) return NULL;

    // Single-Scale Retinex: R = log(I) - log(I * G)
    hala_array_t* blurred = hala_gaussian_blur(img, sigma, 0);
    if (!blurred) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t shape[] = { H, W };
    hala_array_t* result = hala_array_zeros(2, shape, HALA_F64);
    if (!result) {
        hala_array_decref(blurred);
        return NULL;
    }

    for (int64_t i = 0; i < H * W; i++) {
        double orig = hala_array_get_f64(img, i);
        double blur = hala_array_get_f64(blurred, i);

        double retinex = log(orig + 1e-6) - log(blur + 1e-6);
        hala_array_set_f64(result, i, retinex);
    }

    hala_array_decref(blurred);
    return result;
}

hala_array_t* hala_retinex_msr(
    const hala_array_t* img,
    const double* sigmas,
    int32_t num_scales)
{
    if (!img || !sigmas || num_scales <= 0) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t shape[] = { H, W };
    hala_array_t* result = hala_array_zeros(2, shape, HALA_F64);
    if (!result) return NULL;

    // Multi-Scale Retinex: average of SSR at different scales
    for (int32_t s = 0; s < num_scales; s++) {
        hala_array_t* ssr = hala_retinex_ssr(img, sigmas[s]);
        if (ssr) {
            for (int64_t i = 0; i < H * W; i++) {
                double val = hala_array_get_f64(result, i);
                double ssr_val = hala_array_get_f64(ssr, i);
                hala_array_set_f64(result, i, val + ssr_val / num_scales);
            }
            hala_array_decref(ssr);
        }
    }

    return result;
}

/* ======================================================================
 *  White Balance
 * ====================================================================== */

hala_array_t* hala_white_balance_gray_world(const hala_array_t* img) {
    if (!img || img->ndim != 3 || img->shape[2] != 3) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];

    // Compute average for each channel
    double avg[3] = {0, 0, 0};
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            for (int32_t c = 0; c < 3; c++) {
                int64_t idx[] = {y, x, c};
                double val;
                hala_array_get_scalar(img, idx, &val);
                avg[c] += val;
            }
        }
    }

    int64_t num_pixels = H * W;
    for (int32_t c = 0; c < 3; c++) {
        avg[c] /= num_pixels;
    }

    double gray = (avg[0] + avg[1] + avg[2]) / 3.0;

    // Apply correction
    hala_array_t* result = hala_array_copy(img);
    if (!result) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            for (int32_t c = 0; c < 3; c++) {
                int64_t idx[] = {y, x, c};
                double val;
                hala_array_get_scalar(img, idx, &val);
                double corrected = val * (gray / (avg[c] + 1e-6));
                corrected = std::max(0.0, std::min(1.0, corrected));
                hala_array_set_scalar(result, idx, &corrected);
            }
        }
    }

    return result;
}

} /* extern "C" */
