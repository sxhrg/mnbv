/**
 * morphology.cpp - Morphological operations
 */
#define HALA_BUILDING
#include "hala_image.h"
#include <cmath>
#include <cfloat>

extern "C" {

hala_array_t* hala_erode(const hala_array_t* img, const hala_array_t* kernel) {
    if (!img || !kernel || img->ndim != 2 || kernel->ndim != 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t kH = kernel->shape[0], kW = kernel->shape[1];
    int64_t pH = kH/2, pW = kW/2;

    int64_t shape[] = {H, W};
    hala_array_t* out = hala_array_empty(2, shape, img->dtype);
    if (!out) return NULL;

    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            double minv = DBL_MAX;
            for (int64_t ki = 0; ki < kH; ki++) {
                for (int64_t kj = 0; kj < kW; kj++) {
                    if (hala_array_get_f64(kernel, ki*kW+kj) > 0) {
                        int64_t ii = i + ki - pH, jj = j + kj - pW;
                        if (ii >= 0 && ii < H && jj >= 0 && jj < W) {
                            double v = hala_array_get_f64(img, ii*W+jj);
                            if (v < minv) minv = v;
                        }
                    }
                }
            }
            hala_array_set_f64(out, i*W+j, minv == DBL_MAX ? 0 : minv);
        }
    }
    return out;
}

hala_array_t* hala_dilate(const hala_array_t* img, const hala_array_t* kernel) {
    if (!img || !kernel || img->ndim != 2 || kernel->ndim != 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t kH = kernel->shape[0], kW = kernel->shape[1];
    int64_t pH = kH/2, pW = kW/2;

    int64_t shape[] = {H, W};
    hala_array_t* out = hala_array_empty(2, shape, img->dtype);
    if (!out) return NULL;

    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            double maxv = -DBL_MAX;
            for (int64_t ki = 0; ki < kH; ki++) {
                for (int64_t kj = 0; kj < kW; kj++) {
                    if (hala_array_get_f64(kernel, ki*kW+kj) > 0) {
                        int64_t ii = i + ki - pH, jj = j + kj - pW;
                        if (ii >= 0 && ii < H && jj >= 0 && jj < W) {
                            double v = hala_array_get_f64(img, ii*W+jj);
                            if (v > maxv) maxv = v;
                        }
                    }
                }
            }
            hala_array_set_f64(out, i*W+j, maxv == -DBL_MAX ? 0 : maxv);
        }
    }
    return out;
}

hala_array_t* hala_morph_open(const hala_array_t* img, const hala_array_t* kernel) {
    hala_array_t* eroded = hala_erode(img, kernel);
    if (!eroded) return NULL;
    hala_array_t* result = hala_dilate(eroded, kernel);
    hala_array_decref(eroded);
    return result;
}

hala_array_t* hala_morph_close(const hala_array_t* img, const hala_array_t* kernel) {
    hala_array_t* dilated = hala_dilate(img, kernel);
    if (!dilated) return NULL;
    hala_array_t* result = hala_erode(dilated, kernel);
    hala_array_decref(dilated);
    return result;
}

} /* extern "C" */
