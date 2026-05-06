/**
 * transform.cpp - Geometric image transforms (resize, rotate, affine)
 */
#define HALA_BUILDING
#include "hala_image.h"
#include <cmath>
#include <cstring>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

static double bilinear_sample(const hala_array_t* img, double y, double x) {
    int64_t H = img->shape[0], W = img->shape[1];
    int64_t y0 = (int64_t)floor(y), x0 = (int64_t)floor(x);
    int64_t y1 = y0 + 1, x1 = x0 + 1;
    double fy = y - y0, fx = x - x0;

    auto get = [&](int64_t r, int64_t c) -> double {
        if (r < 0 || r >= H || c < 0 || c >= W) return 0.0;
        return hala_array_get_f64(img, r * W + c);
    };

    return (1-fy)*(1-fx)*get(y0,x0) + (1-fy)*fx*get(y0,x1) +
           fy*(1-fx)*get(y1,x0) + fy*fx*get(y1,x1);
}

hala_array_t* hala_resize(const hala_array_t* img, int64_t new_h, int64_t new_w, const char* interp) {
    if (!img || img->ndim != 2 || new_h <= 0 || new_w <= 0) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];

    int64_t shape[] = {new_h, new_w};
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;

    double sy = (double)H / (double)new_h;
    double sx = (double)W / (double)new_w;

    for (int64_t i = 0; i < new_h; i++) {
        for (int64_t j = 0; j < new_w; j++) {
            double src_y = (i + 0.5) * sy - 0.5;
            double src_x = (j + 0.5) * sx - 0.5;
            double v = bilinear_sample(img, src_y, src_x);
            hala_array_set_f64(out, i * new_w + j, v);
        }
    }
    return out;
}

hala_array_t* hala_rotate(const hala_array_t* img, double angle) {
    if (!img || img->ndim != 2) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];
    double rad = angle * M_PI / 180.0;
    double cosA = cos(rad), sinA = sin(rad);
    double cy = H / 2.0, cx = W / 2.0;

    int64_t shape[] = {H, W};
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            double dy = i - cy, dx = j - cx;
            double src_y = cosA * dy + sinA * dx + cy;
            double src_x = -sinA * dy + cosA * dx + cx;
            hala_array_set_f64(out, i * W + j, bilinear_sample(img, src_y, src_x));
        }
    }
    return out;
}

hala_array_t* hala_affine_transform(const hala_array_t* img, const hala_array_t* M) {
    if (!img || !M || img->ndim != 2 || M->size < 6) return NULL;
    int64_t H = img->shape[0], W = img->shape[1];

    /* M is 2x3 affine matrix */
    double m00 = hala_array_get_f64(M, 0), m01 = hala_array_get_f64(M, 1), m02 = hala_array_get_f64(M, 2);
    double m10 = hala_array_get_f64(M, 3), m11 = hala_array_get_f64(M, 4), m12 = hala_array_get_f64(M, 5);

    int64_t shape[] = {H, W};
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t i = 0; i < H; i++) {
        for (int64_t j = 0; j < W; j++) {
            double src_x = m00 * j + m01 * i + m02;
            double src_y = m10 * j + m11 * i + m12;
            hala_array_set_f64(out, i * W + j, bilinear_sample(img, src_y, src_x));
        }
    }
    return out;
}

} /* extern "C" */
