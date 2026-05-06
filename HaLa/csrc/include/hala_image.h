/**
 * hala_image.h - Image processing library
 *
 * Umbrella header for the HaLa image/CV/video subsystem.
 */
#ifndef HALA_IMAGE_H
#define HALA_IMAGE_H

#include "hala_ops.h"
#include "hala_pixel.h"
#include "hala_image_io.h"
#include "hala_geom.h"
#include "hala_filter.h"
#include "hala_segment.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Convolution / Filtering ────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_conv2d(const hala_array_t* img, const hala_array_t* kernel, const char* mode);
HALA_EXPORT hala_array_t* hala_gaussian_blur(const hala_array_t* img, double sigma, int32_t ksize);
HALA_EXPORT hala_array_t* hala_median_filter(const hala_array_t* img, int32_t ksize);
HALA_EXPORT hala_array_t* hala_bilateral_filter(const hala_array_t* img, double sigma_s, double sigma_r);

/* ── Edge detection ─────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_sobel(const hala_array_t* img, int32_t axis);
HALA_EXPORT hala_array_t* hala_canny(const hala_array_t* img, double low, double high);

/* ── Morphology ─────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_erode(const hala_array_t* img, const hala_array_t* kernel);
HALA_EXPORT hala_array_t* hala_dilate(const hala_array_t* img, const hala_array_t* kernel);
HALA_EXPORT hala_array_t* hala_morph_open(const hala_array_t* img, const hala_array_t* kernel);
HALA_EXPORT hala_array_t* hala_morph_close(const hala_array_t* img, const hala_array_t* kernel);

/* ── Geometric transforms ───────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_resize(const hala_array_t* img, int64_t new_h, int64_t new_w, const char* interp);
HALA_EXPORT hala_array_t* hala_rotate(const hala_array_t* img, double angle);
HALA_EXPORT hala_array_t* hala_affine_transform(const hala_array_t* img, const hala_array_t* M);

/* ── Histogram ──────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_histogram(const hala_array_t* img, int32_t bins);
HALA_EXPORT hala_array_t* hala_equalize_hist(const hala_array_t* img);

#ifdef __cplusplus
}
#endif

#endif /* HALA_IMAGE_H */
