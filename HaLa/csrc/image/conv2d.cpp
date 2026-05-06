/**
 * conv2d.cpp - 2D convolution and image filtering
 */
#define HALA_BUILDING
#include "hala_image.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

hala_array_t* hala_conv2d(const hala_array_t* img, const hala_array_t* kernel, const char* mode) {
    if (!img || !kernel || img->ndim != 2 || kernel->ndim != 2) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t kH = kernel->shape[0], kW = kernel->shape[1];
    int64_t pH = kH / 2, pW = kW / 2;

    int64_t oH, oW, offH = 0, offW = 0;
    if (mode && strcmp(mode, "valid") == 0) {
        oH = H - kH + 1; oW = W - kW + 1;
        offH = 0; offW = 0;
    } else if (mode && strcmp(mode, "full") == 0) {
        oH = H + kH - 1; oW = W + kW - 1;
        offH = kH - 1; offW = kW - 1;
    } else { /* "same" (default) */
        oH = H; oW = W;
        offH = pH; offW = pW;
    }

    int64_t shape[] = { oH, oW };
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t i = 0; i < oH; i++) {
        for (int64_t j = 0; j < oW; j++) {
            double sum = 0.0;
            for (int64_t ki = 0; ki < kH; ki++) {
                for (int64_t kj = 0; kj < kW; kj++) {
                    int64_t ii = i - offH + ki;
                    int64_t jj = j - offW + kj;
                    if (ii >= 0 && ii < H && jj >= 0 && jj < W) {
                        int64_t img_idx[] = {ii, jj};
                        int64_t ker_idx[] = {kH - 1 - ki, kW - 1 - kj};
                        double iv = 0, kv = 0;
                        hala_array_get_scalar(img, img_idx, &iv);
                        hala_array_get_scalar(kernel, ker_idx, &kv);
                        sum += iv * kv;
                    }
                }
            }
            int64_t out_idx[] = {i, j};
            hala_array_set_scalar(out, out_idx, &sum);
        }
    }
    return out;
}

hala_array_t* hala_gaussian_blur(const hala_array_t* img, double sigma, int32_t ksize) {
    if (!img || sigma <= 0) return NULL;
    if (ksize <= 0) ksize = (int32_t)(6 * sigma + 1) | 1; /* Ensure odd */
    if (ksize % 2 == 0) ksize++;

    /* Build Gaussian kernel */
    int64_t ks[] = { ksize, ksize };
    hala_array_t* kernel = hala_array_empty(2, ks, HALA_F64);
    if (!kernel) return NULL;

    int32_t half = ksize / 2;
    double sum = 0.0;
    for (int32_t i = 0; i < ksize; i++) {
        for (int32_t j = 0; j < ksize; j++) {
            double x = i - half, y = j - half;
            double v = exp(-(x*x + y*y) / (2.0 * sigma * sigma));
            int64_t idx[] = {i, j};
            hala_array_set_scalar(kernel, idx, &v);
            sum += v;
        }
    }
    /* Normalize */
    for (int32_t i = 0; i < ksize * ksize; i++) {
        double v = hala_array_get_f64(kernel, i) / sum;
        hala_array_set_f64(kernel, i, v);
    }

    hala_array_t* result = hala_conv2d(img, kernel, "same");
    hala_array_decref(kernel);
    return result;
}

hala_array_t* hala_median_filter(const hala_array_t* img, int32_t ksize) {
    if (!img || img->ndim != 2 || ksize <= 0) return NULL;
    if (ksize % 2 == 0) ksize++;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t shape[] = { H, W };
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    int32_t half = ksize / 2;
    std::vector<double> window(ksize * ksize);

    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            int32_t count = 0;
            for (int32_t ki = -half; ki <= half; ki++) {
                for (int32_t kj = -half; kj <= half; kj++) {
                    int64_t ii = i + ki, jj = j + kj;
                    if (ii >= 0 && ii < H && jj >= 0 && jj < W) {
                        int64_t idx[] = {ii, jj};
                        double v;
                        hala_array_get_scalar(img, idx, &v);
                        window[count++] = v;
                    }
                }
            }
            std::sort(window.begin(), window.begin() + count);
            double median = window[count / 2];
            int64_t out_idx[] = {i, j};
            hala_array_set_scalar(out, out_idx, &median);
        }
    }
    return out;
}

hala_array_t* hala_bilateral_filter(const hala_array_t* img, double sigma_s, double sigma_r) {
    /* Simplified bilateral filter */
    if (!img || img->ndim != 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int32_t ksize = (int32_t)(6 * sigma_s + 1) | 1;
    int32_t half = ksize / 2;

    int64_t shape[] = { H, W };
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            int64_t cidx[] = {i, j};
            double center;
            hala_array_get_scalar(img, cidx, &center);

            double wsum = 0.0, vsum = 0.0;
            for (int32_t ki = -half; ki <= half; ki++) {
                for (int32_t kj = -half; kj <= half; kj++) {
                    int64_t ii = i + ki, jj = j + kj;
                    if (ii >= 0 && ii < H && jj >= 0 && jj < W) {
                        int64_t nidx[] = {ii, jj};
                        double val;
                        hala_array_get_scalar(img, nidx, &val);
                        double ds = (ki*ki + kj*kj) / (2.0 * sigma_s * sigma_s);
                        double dr = (val - center) * (val - center) / (2.0 * sigma_r * sigma_r);
                        double w = exp(-ds - dr);
                        wsum += w;
                        vsum += w * val;
                    }
                }
            }
            double result = (wsum > 0) ? vsum / wsum : center;
            hala_array_set_scalar(out, cidx, &result);
        }
    }
    return out;
}

hala_array_t* hala_sobel(const hala_array_t* img, int32_t axis) {
    if (!img || img->ndim != 2) return NULL;
    double kx_data[] = {-1, 0, 1, -2, 0, 2, -1, 0, 1};
    double ky_data[] = {-1, -2, -1, 0, 0, 0, 1, 2, 1};
    int64_t ks[] = {3, 3};
    hala_array_t* kernel = hala_array_from_data(axis == 0 ? ky_data : kx_data, 2, ks, HALA_F64);
    hala_array_t* result = hala_conv2d(img, kernel, "same");
    hala_array_decref(kernel);
    return result;
}

hala_array_t* hala_canny(const hala_array_t* img, double low, double high) {
    if (!img || img->ndim != 2) return NULL;
    /* Simplified Canny: blur -> gradient magnitude -> threshold */
    hala_array_t* blurred = hala_gaussian_blur(img, 1.0, 5);
    if (!blurred) return NULL;

    hala_array_t* gx = hala_sobel(blurred, 1);
    hala_array_t* gy = hala_sobel(blurred, 0);
    hala_array_decref(blurred);
    if (!gx || !gy) { if(gx) hala_array_decref(gx); if(gy) hala_array_decref(gy); return NULL; }

    /* Magnitude */
    hala_array_t* gx2 = hala_mul(gx, gx);
    hala_array_t* gy2 = hala_mul(gy, gy);
    hala_array_decref(gx); hala_array_decref(gy);
    hala_array_t* mag2 = hala_add(gx2, gy2);
    hala_array_decref(gx2); hala_array_decref(gy2);
    hala_array_t* mag = hala_sqrt(mag2);
    hala_array_decref(mag2);

    /* Simple threshold */
    int64_t H = mag->shape[0], W = mag->shape[1];
    int64_t shape[] = {H, W};
    hala_array_t* edges = hala_array_zeros(2, shape, HALA_BOOL);
    if (edges) {
        for (int64_t i = 0; i < mag->size; i++) {
            double v = hala_array_get_f64(mag, i);
            ((uint8_t*)edges->data)[i] = (v >= high) ? 1 : 0;
        }
    }
    hala_array_decref(mag);
    return edges;
}

} /* extern "C" */
