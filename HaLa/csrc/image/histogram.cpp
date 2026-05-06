/**
 * histogram.cpp - Histogram operations
 */
#define HALA_BUILDING
#include "hala_image.h"
#include <cmath>
#include <vector>

extern "C" {

hala_array_t* hala_histogram(const hala_array_t* img, int32_t bins) {
    if (!img || bins <= 0) return NULL;

    double vmin = hala_array_get_f64(img, 0), vmax = vmin;
    for (int64_t i = 1; i < img->size; i++) {
        double v = hala_array_get_f64(img, i);
        if (v < vmin) vmin = v;
        if (v > vmax) vmax = v;
    }

    double range = vmax - vmin;
    if (range < 1e-30) range = 1.0;

    int64_t shape[] = { bins };
    hala_array_t* hist = hala_array_zeros(1, shape, HALA_F64);
    if (!hist) return NULL;

    for (int64_t i = 0; i < img->size; i++) {
        double v = hala_array_get_f64(img, i);
        int32_t bin = (int32_t)((v - vmin) / range * (bins - 1));
        if (bin < 0) bin = 0;
        if (bin >= bins) bin = bins - 1;
        double cur = hala_array_get_f64(hist, bin);
        hala_array_set_f64(hist, bin, cur + 1.0);
    }
    return hist;
}

hala_array_t* hala_equalize_hist(const hala_array_t* img) {
    if (!img) return NULL;

    /* Compute histogram (256 bins, assume 0-255 range) */
    int32_t bins = 256;
    std::vector<double> hist(bins, 0.0);

    double vmin = hala_array_get_f64(img, 0), vmax = vmin;
    for (int64_t i = 0; i < img->size; i++) {
        double v = hala_array_get_f64(img, i);
        if (v < vmin) vmin = v;
        if (v > vmax) vmax = v;
    }
    double range = vmax - vmin;
    if (range < 1e-30) return hala_array_copy(img);

    for (int64_t i = 0; i < img->size; i++) {
        double v = hala_array_get_f64(img, i);
        int32_t bin = (int32_t)((v - vmin) / range * (bins - 1));
        if (bin < 0) bin = 0;
        if (bin >= bins) bin = bins - 1;
        hist[bin]++;
    }

    /* CDF */
    std::vector<double> cdf(bins);
    cdf[0] = hist[0];
    for (int32_t i = 1; i < bins; i++) cdf[i] = cdf[i-1] + hist[i];

    double cdf_min = 0;
    for (int32_t i = 0; i < bins; i++) {
        if (cdf[i] > 0) { cdf_min = cdf[i]; break; }
    }
    double total = (double)img->size;

    /* Equalize */
    hala_array_t* out = hala_array_empty(img->ndim, img->shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t i = 0; i < img->size; i++) {
        double v = hala_array_get_f64(img, i);
        int32_t bin = (int32_t)((v - vmin) / range * (bins - 1));
        if (bin < 0) bin = 0;
        if (bin >= bins) bin = bins - 1;
        double eq = (cdf[bin] - cdf_min) / (total - cdf_min) * (vmax - vmin) + vmin;
        hala_array_set_f64(out, i, eq);
    }
    return out;
}

} /* extern "C" */
