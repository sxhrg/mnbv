/**
 * geom_image_ops.c - Geometric image operations for HaLa
 *
 * Implements resize, rotate, flip, crop, pad, perspective warp,
 * undistort, pyramids, and quality metrics.
 */
#define HALA_BUILDING
#include "hala_geom.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ==================================================================
 *  Static Helpers
 * ================================================================== */

static void get_img_dims(const hala_array_t* img,
                         int64_t* H, int64_t* W, int64_t* C)
{
    *H = img->shape[0];
    *W = img->shape[1];
    if (img->ndim == 2) {
        *C = 1;
    } else {
        *C = img->shape[2];
    }
}

static double get_px(const hala_array_t* img,
                     int64_t y, int64_t x, int64_t ch,
                     int64_t W, int64_t C)
{
    int64_t flat = (y * W + x) * C + ch;
    return hala_array_get_f64(img, flat);
}

static void set_px(hala_array_t* out,
                   int64_t y, int64_t x, int64_t ch,
                   int64_t W, int64_t C, double val)
{
    int64_t flat = (y * W + x) * C + ch;
    hala_array_set_f64(out, flat, val);
}

static double sample_pixel(const hala_array_t* img,
                           double y, double x, int64_t ch,
                           int64_t H, int64_t W, int64_t C,
                           hala_interp_method_t interp,
                           hala_border_mode_t border)
{
    if (interp == HALA_INTERP_NEAREST) {
        int64_t iy = (int64_t)floor(y + 0.5);
        int64_t ix = (int64_t)floor(x + 0.5);
        iy = hala_border_index(iy, H, border);
        ix = hala_border_index(ix, W, border);
        if (iy < 0 || ix < 0) return 0.0;
        return get_px(img, iy, ix, ch, W, C);
    }

    if (interp == HALA_INTERP_BILINEAR) {
        int64_t y0 = (int64_t)floor(y);
        int64_t x0 = (int64_t)floor(x);
        double fy = y - (double)y0;
        double fx = x - (double)x0;
        double sum = 0.0;
        int dy, dx;
        for (dy = 0; dy <= 1; dy++) {
            double wy = (dy == 0) ? (1.0 - fy) : fy;
            int64_t iy = hala_border_index(y0 + dy, H, border);
            if (iy < 0) continue;
            for (dx = 0; dx <= 1; dx++) {
                double wx = (dx == 0) ? (1.0 - fx) : fx;
                int64_t ix = hala_border_index(x0 + dx, W, border);
                if (ix < 0) continue;
                sum += wy * wx * get_px(img, iy, ix, ch, W, C);
            }
        }
        return sum;
    }

    /* Generic kernel-based: BICUBIC, LANCZOS2, LANCZOS3 */
    {
        int radius;
        int64_t y0, x0;
        double sum = 0.0, wsum = 0.0;
        int dy, dx;

        switch (interp) {
            case HALA_INTERP_BICUBIC:  radius = 2; break;
            case HALA_INTERP_LANCZOS2: radius = 2; break;
            case HALA_INTERP_LANCZOS3: radius = 3; break;
            default:                   radius = 2; break;
        }

        y0 = (int64_t)floor(y);
        x0 = (int64_t)floor(x);

        for (dy = -(radius - 1); dy <= radius; dy++) {
            double wy = hala_interp_kernel(interp, y - (double)(y0 + dy));
            int64_t iy = hala_border_index(y0 + dy, H, border);
            if (iy < 0) continue;
            for (dx = -(radius - 1); dx <= radius; dx++) {
                double wx = hala_interp_kernel(interp, x - (double)(x0 + dx));
                int64_t ix = hala_border_index(x0 + dx, W, border);
                if (ix < 0) continue;
                {
                    double w = wy * wx;
                    sum += w * get_px(img, iy, ix, ch, W, C);
                    wsum += w;
                }
            }
        }

        if (wsum > 1e-12) sum /= wsum;
        return sum;
    }
}

static hala_array_t* make_output(int64_t H, int64_t W, int64_t C, int32_t src_ndim)
{
    if (src_ndim == 2) {
        int64_t shape[2] = { H, W };
        return hala_array_zeros(2, shape, HALA_F64);
    } else {
        int64_t shape[3] = { H, W, C };
        return hala_array_zeros(3, shape, HALA_F64);
    }
}


/* ==================================================================
 *  A. hala_image_transform
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_transform(
    const hala_array_t* img,
    const hala_geom_transform_t* t,
    int64_t dst_w, int64_t dst_h)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img || !t) return NULL;

    get_img_dims(img, &H, &W, &C);

    out = make_output(dst_h, dst_w, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < dst_h; i++) {
        for (j = 0; j < dst_w; j++) {
            double src_x, src_y;
            hala_geom_map_inverse(t, (double)j, (double)i, &src_x, &src_y);
            for (c = 0; c < C; c++) {
                double val = sample_pixel(img, src_y, src_x, c,
                                          H, W, C, t->interp, t->border);
                set_px(out, i, j, c, dst_w, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  B. hala_image_resize
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_resize(
    const hala_array_t* img,
    int64_t new_w, int64_t new_h,
    hala_interp_method_t interp)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img || new_w <= 0 || new_h <= 0) return NULL;

    get_img_dims(img, &H, &W, &C);

    out = make_output(new_h, new_w, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < new_h; i++) {
        double src_y = ((double)i + 0.5) * (double)H / (double)new_h - 0.5;
        for (j = 0; j < new_w; j++) {
            double src_x = ((double)j + 0.5) * (double)W / (double)new_w - 0.5;
            for (c = 0; c < C; c++) {
                double val = sample_pixel(img, src_y, src_x, c,
                                          H, W, C, interp, HALA_BORDER_CLAMP);
                set_px(out, i, j, c, new_w, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  C. hala_image_resize_scale
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_resize_scale(
    const hala_array_t* img,
    double scale_x, double scale_y,
    hala_interp_method_t interp)
{
    int64_t H, W, C;
    int64_t new_w, new_h;

    if (!img || scale_x <= 0.0 || scale_y <= 0.0) return NULL;

    get_img_dims(img, &H, &W, &C);

    new_w = (int64_t)floor((double)W * scale_x + 0.5);
    new_h = (int64_t)floor((double)H * scale_y + 0.5);
    if (new_w < 1) new_w = 1;
    if (new_h < 1) new_h = 1;

    return hala_image_resize(img, new_w, new_h, interp);
}

/* ==================================================================
 *  D. hala_image_rotate_full
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_rotate_full(
    const hala_array_t* img,
    double angle_deg,
    hala_interp_method_t interp,
    hala_border_mode_t border)
{
    int64_t H, W, C;
    double cx_src, cy_src;
    double rad, cosA, sinA;
    double corners_x[4], corners_y[4];
    double min_x, max_x, min_y, max_y;
    int64_t dst_w, dst_h;
    double cx_dst, cy_dst;
    hala_geom_transform_t t1, r, t2, tmp, fwd;
    int k;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    cx_src = (double)(W - 1) / 2.0;
    cy_src = (double)(H - 1) / 2.0;

    rad = angle_deg * M_PI / 180.0;
    cosA = cos(rad);
    sinA = sin(rad);

    corners_x[0] = 0;            corners_y[0] = 0;
    corners_x[1] = (double)(W-1); corners_y[1] = 0;
    corners_x[2] = (double)(W-1); corners_y[2] = (double)(H-1);
    corners_x[3] = 0;            corners_y[3] = (double)(H-1);

    min_x = DBL_MAX;  max_x = -DBL_MAX;
    min_y = DBL_MAX;  max_y = -DBL_MAX;

    for (k = 0; k < 4; k++) {
        double dx = corners_x[k] - cx_src;
        double dy = corners_y[k] - cy_src;
        double rx = cosA * dx - sinA * dy;
        double ry = sinA * dx + cosA * dy;
        if (rx < min_x) min_x = rx;
        if (rx > max_x) max_x = rx;
        if (ry < min_y) min_y = ry;
        if (ry > max_y) max_y = ry;
    }

    dst_w = (int64_t)ceil(max_x - min_x) + 1;
    dst_h = (int64_t)ceil(max_y - min_y) + 1;

    cx_dst = (double)(dst_w - 1) / 2.0;
    cy_dst = (double)(dst_h - 1) / 2.0;

    t1  = hala_geom_translate(-cx_src, -cy_src);
    r   = hala_geom_rotate_deg(angle_deg);
    t2  = hala_geom_translate(cx_dst, cy_dst);
    tmp = hala_geom_compose(&t1, &r);
    fwd = hala_geom_compose(&tmp, &t2);
    fwd.interp = interp;
    fwd.border = border;

    return hala_image_transform(img, &fwd, dst_w, dst_h);
}

/* ==================================================================
 *  E. hala_image_flip_h
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_flip_h(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    out = make_output(H, W, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(img, i, W - 1 - j, c, W, C);
                set_px(out, i, j, c, W, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  F. hala_image_flip_v
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_flip_v(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    out = make_output(H, W, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(img, H - 1 - i, j, c, W, C);
                set_px(out, i, j, c, W, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  G. hala_image_transpose
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_transpose(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    out = make_output(W, H, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(img, i, j, c, W, C);
                set_px(out, j, i, c, H, C, val);
            }
        }
    }
    return out;
}


/* ==================================================================
 *  H. hala_image_crop
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_crop(
    const hala_array_t* img,
    int64_t x, int64_t y,
    int64_t w, int64_t h)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img || w <= 0 || h <= 0) return NULL;

    get_img_dims(img, &H, &W, &C);

    /* Clamp to valid region */
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return NULL;

    out = make_output(h, w, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < h; i++) {
        for (j = 0; j < w; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(img, y + i, x + j, c, W, C);
                set_px(out, i, j, c, w, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  I. hala_image_pad
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_pad(
    const hala_array_t* img,
    int64_t top, int64_t bottom,
    int64_t left, int64_t right,
    hala_border_mode_t mode,
    double value)
{
    int64_t H, W, C;
    int64_t new_h, new_w;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    new_h = H + top + bottom;
    new_w = W + left + right;
    if (new_h <= 0 || new_w <= 0) return NULL;

    out = make_output(new_h, new_w, C, img->ndim);
    if (!out) return NULL;

    /* Copy original image to center */
    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(img, i, j, c, W, C);
                set_px(out, i + top, j + left, c, new_w, C, val);
            }
        }
    }

    /* Fill border pixels */
    for (i = 0; i < new_h; i++) {
        for (j = 0; j < new_w; j++) {
            int64_t sy = i - top;
            int64_t sx = j - left;

            /* Skip pixels in the original image region */
            if (sy >= 0 && sy < H && sx >= 0 && sx < W) continue;

            for (c = 0; c < C; c++) {
                double val;
                if (mode == HALA_BORDER_CONSTANT || mode == HALA_BORDER_ZERO) {
                    val = (mode == HALA_BORDER_CONSTANT) ? value : 0.0;
                } else {
                    int64_t by = hala_border_index(sy, H, mode);
                    int64_t bx = hala_border_index(sx, W, mode);
                    if (by < 0 || bx < 0) {
                        val = 0.0;
                    } else {
                        val = get_px(img, by, bx, c, W, C);
                    }
                }
                set_px(out, i, j, c, new_w, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  J. hala_image_perspective_warp
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_perspective_warp(
    const hala_array_t* img,
    const double src_pts[8],
    const double dst_pts[8],
    int64_t dst_w, int64_t dst_h,
    hala_interp_method_t interp)
{
    hala_geom_transform_t t;

    if (!img || !src_pts || !dst_pts || dst_w <= 0 || dst_h <= 0) return NULL;

    t = hala_geom_estimate_homography(src_pts, dst_pts, 4);
    t.interp = interp;
    t.border = HALA_BORDER_ZERO;

    return hala_image_transform(img, &t, dst_w, dst_h);
}

/* ==================================================================
 *  K. hala_image_undistort
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_undistort(
    const hala_array_t* img,
    double k1, double k2, double k3,
    double p1, double p2,
    double fx, double fy,
    double cx, double cy)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* out;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    out = make_output(H, W, C, img->ndim);
    if (!out) return NULL;

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            double xn = ((double)j - cx) / fx;
            double yn = ((double)i - cy) / fy;

            double r2 = xn * xn + yn * yn;
            double r4 = r2 * r2;
            double r6 = r4 * r2;

            double radial = 1.0 + k1 * r2 + k2 * r4 + k3 * r6;

            double xd = xn * radial + 2.0 * p1 * xn * yn + p2 * (r2 + 2.0 * xn * xn);
            double yd = yn * radial + p1 * (r2 + 2.0 * yn * yn) + 2.0 * p2 * xn * yn;

            double src_x = xd * fx + cx;
            double src_y = yd * fy + cy;

            for (c = 0; c < C; c++) {
                double val = sample_pixel(img, src_y, src_x, c,
                                          H, W, C, HALA_INTERP_BILINEAR,
                                          HALA_BORDER_ZERO);
                set_px(out, i, j, c, W, C, val);
            }
        }
    }
    return out;
}

/* ==================================================================
 *  L. Pyramids
 * ================================================================== */

/* 5x5 Gaussian kernel row: [1, 4, 6, 4, 1] / 16 */
static const double gauss5[5] = { 1.0/16.0, 4.0/16.0, 6.0/16.0, 4.0/16.0, 1.0/16.0 };

/**
 * Separable 5x5 Gaussian convolution (internal helper).
 * Returns a new array of the same size as img.
 */
static hala_array_t* gauss5x5_convolve(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t i, j, c, k;
    hala_array_t* tmp;
    hala_array_t* out;

    get_img_dims(img, &H, &W, &C);

    /* Horizontal pass -> tmp */
    tmp = make_output(H, W, C, img->ndim);
    if (!tmp) return NULL;

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double sum = 0.0;
                for (k = -2; k <= 2; k++) {
                    int64_t jj = j + k;
                    if (jj < 0) jj = -jj;
                    if (jj >= W) jj = 2 * W - 2 - jj;
                    if (jj < 0) jj = 0;
                    if (jj >= W) jj = W - 1;
                    sum += gauss5[k + 2] * get_px(img, i, jj, c, W, C);
                }
                set_px(tmp, i, j, c, W, C, sum);
            }
        }
    }

    /* Vertical pass -> out */
    out = make_output(H, W, C, img->ndim);
    if (!out) { hala_array_decref(tmp); return NULL; }

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double sum = 0.0;
                for (k = -2; k <= 2; k++) {
                    int64_t ii = i + k;
                    if (ii < 0) ii = -ii;
                    if (ii >= H) ii = 2 * H - 2 - ii;
                    if (ii < 0) ii = 0;
                    if (ii >= H) ii = H - 1;
                    sum += gauss5[k + 2] * get_px(tmp, ii, j, c, W, C);
                }
                set_px(out, i, j, c, W, C, sum);
            }
        }
    }

    hala_array_decref(tmp);
    return out;
}

HALA_EXPORT hala_array_t* hala_image_pyr_down(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t new_h, new_w;
    int64_t i, j, c;
    hala_array_t* blurred;
    hala_array_t* out;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    /* Gaussian blur */
    blurred = gauss5x5_convolve(img);
    if (!blurred) return NULL;

    /* Subsample: take even rows and columns */
    new_h = (H + 1) / 2;
    new_w = (W + 1) / 2;

    out = make_output(new_h, new_w, C, img->ndim);
    if (!out) { hala_array_decref(blurred); return NULL; }

    for (i = 0; i < new_h; i++) {
        for (j = 0; j < new_w; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(blurred, i * 2, j * 2, c, W, C);
                set_px(out, i, j, c, new_w, C, val);
            }
        }
    }

    hala_array_decref(blurred);
    return out;
}

HALA_EXPORT hala_array_t* hala_image_pyr_up(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t new_h, new_w;
    int64_t i, j, c;
    hala_array_t* upsampled;
    hala_array_t* out;
    int64_t total, idx;

    if (!img) return NULL;

    get_img_dims(img, &H, &W, &C);

    new_h = H * 2;
    new_w = W * 2;

    /* Create upsampled image: even positions get original values, odd get 0 */
    upsampled = make_output(new_h, new_w, C, img->ndim);
    if (!upsampled) return NULL;

    for (i = 0; i < H; i++) {
        for (j = 0; j < W; j++) {
            for (c = 0; c < C; c++) {
                double val = get_px(img, i, j, c, W, C);
                set_px(upsampled, i * 2, j * 2, c, new_w, C, val);
            }
        }
    }

    /* Convolve with Gaussian and multiply by 4 */
    out = gauss5x5_convolve(upsampled);
    hala_array_decref(upsampled);
    if (!out) return NULL;

    total = new_h * new_w * C;
    for (idx = 0; idx < total; idx++) {
        double val = hala_array_get_f64(out, idx);
        hala_array_set_f64(out, idx, val * 4.0);
    }

    return out;
}

HALA_EXPORT hala_status_t hala_image_gaussian_pyramid(
    const hala_array_t* img,
    int32_t num_levels,
    hala_array_t** levels)
{
    int32_t i;

    if (!img || !levels || num_levels < 1) return HALA_ERR_INVALID_ARG;

    levels[0] = hala_array_copy(img);
    if (!levels[0]) return HALA_ERR_ALLOC;

    for (i = 1; i < num_levels; i++) {
        levels[i] = hala_image_pyr_down(levels[i - 1]);
        if (!levels[i]) {
            int32_t k;
            for (k = 0; k < i; k++) {
                hala_array_decref(levels[k]);
                levels[k] = NULL;
            }
            return HALA_ERR_ALLOC;
        }
    }
    return HALA_OK;
}

/**
 * Helper: subtract two same-sized images pixel by pixel.
 * Returns a new array = a - b.
 */
static hala_array_t* image_subtract(const hala_array_t* a, const hala_array_t* b)
{
    int64_t Ha, Wa, Ca;
    int64_t total, idx;
    hala_array_t* out;

    get_img_dims(a, &Ha, &Wa, &Ca);

    out = make_output(Ha, Wa, Ca, a->ndim);
    if (!out) return NULL;

    total = Ha * Wa * Ca;
    for (idx = 0; idx < total; idx++) {
        double va = hala_array_get_f64(a, idx);
        double vb = hala_array_get_f64(b, idx);
        hala_array_set_f64(out, idx, va - vb);
    }
    return out;
}

/**
 * Helper: add two same-sized images pixel by pixel.
 * Returns a new array = a + b.
 */
static hala_array_t* image_add(const hala_array_t* a, const hala_array_t* b)
{
    int64_t Ha, Wa, Ca;
    int64_t total, idx;
    hala_array_t* out;

    get_img_dims(a, &Ha, &Wa, &Ca);

    out = make_output(Ha, Wa, Ca, a->ndim);
    if (!out) return NULL;

    total = Ha * Wa * Ca;
    for (idx = 0; idx < total; idx++) {
        double va = hala_array_get_f64(a, idx);
        double vb = hala_array_get_f64(b, idx);
        hala_array_set_f64(out, idx, va + vb);
    }
    return out;
}

/**
 * Helper: resize pyr_up result to match target dimensions.
 * pyr_up produces exactly 2x, but the target level may have odd dimensions.
 */
static hala_array_t* pyr_up_to_size(const hala_array_t* img, int64_t target_h, int64_t target_w)
{
    int64_t H, W, C;
    int64_t i, j, c;
    hala_array_t* up = hala_image_pyr_up(img);
    if (!up) return NULL;

    get_img_dims(up, &H, &W, &C);

    if (H == target_h && W == target_w) {
        return up;
    }

    /* Crop or pad to match target */
    {
        hala_array_t* resized = make_output(target_h, target_w, C, up->ndim);
        if (!resized) { hala_array_decref(up); return NULL; }

        for (i = 0; i < target_h; i++) {
            for (j = 0; j < target_w; j++) {
                for (c = 0; c < C; c++) {
                    double val = 0.0;
                    if (i < H && j < W) {
                        val = get_px(up, i, j, c, W, C);
                    }
                    set_px(resized, i, j, c, target_w, C, val);
                }
            }
        }
        hala_array_decref(up);
        return resized;
    }
}

HALA_EXPORT hala_status_t hala_image_laplacian_pyramid(
    const hala_array_t* img,
    int32_t num_levels,
    hala_array_t** levels)
{
    hala_array_t** gauss;
    int32_t i;
    hala_status_t st;

    if (!img || !levels || num_levels < 1) return HALA_ERR_INVALID_ARG;

    /* Build Gaussian pyramid first */
    gauss = (hala_array_t**)hala_calloc((size_t)num_levels, sizeof(hala_array_t*));
    if (!gauss) return HALA_ERR_ALLOC;

    st = hala_image_gaussian_pyramid(img, num_levels, gauss);
    if (st != HALA_OK) {
        hala_free(gauss);
        return st;
    }

    /* Laplacian levels: L[i] = G[i] - pyr_up(G[i+1]) */
    for (i = 0; i < num_levels - 1; i++) {
        int64_t Hg, Wg, Cg;
        hala_array_t* expanded;

        get_img_dims(gauss[i], &Hg, &Wg, &Cg);
        expanded = pyr_up_to_size(gauss[i + 1], Hg, Wg);

        if (!expanded) {
            int32_t k;
            for (k = 0; k < num_levels; k++) {
                if (gauss[k]) hala_array_decref(gauss[k]);
            }
            for (k = 0; k < i; k++) {
                if (levels[k]) hala_array_decref(levels[k]);
                levels[k] = NULL;
            }
            hala_free(gauss);
            return HALA_ERR_ALLOC;
        }

        levels[i] = image_subtract(gauss[i], expanded);
        hala_array_decref(expanded);

        if (!levels[i]) {
            int32_t k;
            for (k = 0; k < num_levels; k++) {
                if (gauss[k]) hala_array_decref(gauss[k]);
            }
            for (k = 0; k < i; k++) {
                if (levels[k]) hala_array_decref(levels[k]);
                levels[k] = NULL;
            }
            hala_free(gauss);
            return HALA_ERR_ALLOC;
        }
    }

    /* Last level is the low-frequency residual */
    levels[num_levels - 1] = hala_array_copy(gauss[num_levels - 1]);

    /* Free Gaussian pyramid */
    for (i = 0; i < num_levels; i++) {
        hala_array_decref(gauss[i]);
    }
    hala_free(gauss);

    if (!levels[num_levels - 1]) return HALA_ERR_ALLOC;

    return HALA_OK;
}

HALA_EXPORT hala_array_t* hala_image_laplacian_reconstruct(
    hala_array_t** levels,
    int32_t num_levels)
{
    hala_array_t* current;
    int32_t i;

    if (!levels || num_levels < 1) return NULL;

    current = hala_array_copy(levels[num_levels - 1]);
    if (!current) return NULL;

    for (i = num_levels - 2; i >= 0; i--) {
        int64_t Hl, Wl, Cl;
        hala_array_t* expanded;
        hala_array_t* sum;

        get_img_dims(levels[i], &Hl, &Wl, &Cl);
        expanded = pyr_up_to_size(current, Hl, Wl);
        hala_array_decref(current);

        if (!expanded) return NULL;

        sum = image_add(expanded, levels[i]);
        hala_array_decref(expanded);

        if (!sum) return NULL;

        current = sum;
    }

    return current;
}

/* ==================================================================
 *  M. Quality Report
 * ================================================================== */

HALA_EXPORT hala_resample_quality_report_t hala_resample_quality_compute(
    const hala_array_t* reference,
    const hala_array_t* resampled,
    hala_interp_method_t method,
    double scale_x, double scale_y)
{
    hala_resample_quality_report_t report;
    int64_t Hr, Wr, Cr;
    int64_t Hs, Ws, Cs;
    int64_t total, idx;
    double mse, sum_err, max_err;
    double mean_ref, mean_res, var_ref, var_res, covar;
    double C1, C2;

    memset(&report, 0, sizeof(report));
    report.method = method;
    report.scale_x = scale_x;
    report.scale_y = scale_y;

    if (!reference || !resampled) return report;

    get_img_dims(reference, &Hr, &Wr, &Cr);
    get_img_dims(resampled, &Hs, &Ws, &Cs);

    report.src_pixels = Hr * Wr;
    report.dst_pixels = Hs * Ws;

    /* Both images must be the same size for comparison */
    if (Hr != Hs || Wr != Ws || Cr != Cs) return report;

    total = Hr * Wr * Cr;
    if (total == 0) return report;

    /* Compute MSE, max_error, mean_error */
    mse = 0.0;
    sum_err = 0.0;
    max_err = 0.0;

    for (idx = 0; idx < total; idx++) {
        double vr = hala_array_get_f64(reference, idx);
        double vs = hala_array_get_f64(resampled, idx);
        double diff = fabs(vr - vs);
        double diff2 = diff * diff;

        mse += diff2;
        sum_err += diff;
        if (diff > max_err) max_err = diff;
    }

    mse /= (double)total;
    report.mean_error = sum_err / (double)total;
    report.max_error = max_err;

    /* PSNR (assuming value range [0, 1]) */
    if (mse > 1e-15) {
        report.psnr = 10.0 * log10(1.0 / mse);
    } else {
        report.psnr = 999.0; /* Essentially infinite / perfect */
    }

    /* Simplified SSIM: compute over entire image */
    mean_ref = 0.0;
    mean_res = 0.0;
    for (idx = 0; idx < total; idx++) {
        mean_ref += hala_array_get_f64(reference, idx);
        mean_res += hala_array_get_f64(resampled, idx);
    }
    mean_ref /= (double)total;
    mean_res /= (double)total;

    var_ref = 0.0;
    var_res = 0.0;
    covar = 0.0;
    for (idx = 0; idx < total; idx++) {
        double dr = hala_array_get_f64(reference, idx) - mean_ref;
        double ds = hala_array_get_f64(resampled, idx) - mean_res;
        var_ref += dr * dr;
        var_res += ds * ds;
        covar += dr * ds;
    }
    var_ref /= (double)total;
    var_res /= (double)total;
    covar /= (double)total;

    /* SSIM constants for L=1 (value range [0,1]) */
    C1 = (0.01) * (0.01);  /* (K1*L)^2 */
    C2 = (0.03) * (0.03);  /* (K2*L)^2 */

    {
        double num = (2.0 * mean_ref * mean_res + C1) * (2.0 * covar + C2);
        double den = (mean_ref * mean_ref + mean_res * mean_res + C1) *
                     (var_ref + var_res + C2);
        if (den > 1e-15) {
            report.ssim = num / den;
        } else {
            report.ssim = 1.0;
        }
    }

    return report;
}

HALA_EXPORT void hala_resample_quality_print(const hala_resample_quality_report_t* report)
{
    if (!report) return;

    printf("=== Resample Quality Report ===\n");
    printf("  Method:     %d\n", (int)report->method);
    printf("  Scale:      %.4f x %.4f\n", report->scale_x, report->scale_y);
    printf("  Src pixels: %lld\n", (long long)report->src_pixels);
    printf("  Dst pixels: %lld\n", (long long)report->dst_pixels);
    printf("  PSNR:       %.2f dB\n", report->psnr);
    printf("  SSIM:       %.6f\n", report->ssim);
    printf("  Max error:  %.6f\n", report->max_error);
    printf("  Mean error: %.6f\n", report->mean_error);
    printf("===============================\n");
}

/* ==================================================================
 *  N. Video Helper Operators
 * ================================================================== */

static int s_hala_video_dims(const hala_array_t* frames,
                             int64_t* T, int64_t* H, int64_t* W, int64_t* C)
{
    if (!frames || !T || !H || !W || !C) return 0;
    if (frames->ndim != 3 && frames->ndim != 4) return 0;

    *T = frames->shape[0];
    *H = frames->shape[1];
    *W = frames->shape[2];
    *C = (frames->ndim == 4) ? frames->shape[3] : 1;

    return (*T > 0 && *H > 0 && *W > 0 && *C > 0);
}

static int s_hala_frame_dims(const hala_array_t* frame,
                             int64_t* H, int64_t* W, int64_t* C)
{
    if (!frame || !H || !W || !C) return 0;
    if (frame->ndim != 2 && frame->ndim != 3) return 0;

    *H = frame->shape[0];
    *W = frame->shape[1];
    *C = (frame->ndim == 3) ? frame->shape[2] : 1;

    return (*H > 0 && *W > 0 && *C > 0);
}

static int s_hala_same_shape(const hala_array_t* a, const hala_array_t* b)
{
    int32_t axis;

    if (!a || !b) return 0;
    if (a->ndim != b->ndim) return 0;

    for (axis = 0; axis < a->ndim; axis++) {
        if (a->shape[axis] != b->shape[axis]) return 0;
    }
    return 1;
}

static int s_hala_double_compare(const void* lhs, const void* rhs)
{
    double a = *(const double*)lhs;
    double b = *(const double*)rhs;
    return (a > b) - (a < b);
}

static int s_hala_video_gray_buffer(const hala_array_t* frames,
                                    double** out_gray,
                                    int64_t* out_T,
                                    int64_t* out_H,
                                    int64_t* out_W)
{
    double* gray = NULL;
    int64_t T, H, W, C;
    int64_t plane;
    int64_t total_gray;
    int64_t t, y, x;

    if (!out_gray || !out_T || !out_H || !out_W) return 0;
    if (!s_hala_video_dims(frames, &T, &H, &W, &C)) return 0;

    plane = H * W;
    total_gray = T * plane;
    if (plane <= 0 || total_gray <= 0) return 0;
    if ((size_t)total_gray > (SIZE_MAX / sizeof(double))) return 0;

    gray = (double*)hala_alloc((size_t)total_gray * sizeof(double));
    if (!gray) return 0;

    if (frames->ndim == 3) {
        for (t = 0; t < total_gray; t++) {
            gray[t] = hala_array_get_f64(frames, t);
        }
    } else {
        for (t = 0; t < T; t++) {
            int64_t frame_base = t * H * W * C;
            int64_t gray_base = t * plane;
            for (y = 0; y < H; y++) {
                int64_t row_base = (y * W) * C;
                int64_t gray_row = y * W;
                for (x = 0; x < W; x++) {
                    int64_t pix_base = frame_base + row_base + x * C;
                    double value;

                    if (C == 1) {
                        value = hala_array_get_f64(frames, pix_base);
                    } else if (C >= 3) {
                        double r = hala_array_get_f64(frames, pix_base);
                        double g = hala_array_get_f64(frames, pix_base + 1);
                        double b = hala_array_get_f64(frames, pix_base + 2);
                        value = 0.299 * r + 0.587 * g + 0.114 * b;
                    } else {
                        int64_t ch;
                        value = 0.0;
                        for (ch = 0; ch < C; ch++) {
                            value += hala_array_get_f64(frames, pix_base + ch);
                        }
                        value /= (double)C;
                    }

                    gray[gray_base + gray_row + x] = value;
                }
            }
        }
    }

    *out_gray = gray;
    *out_T = T;
    *out_H = H;
    *out_W = W;
    return 1;
}

HALA_EXPORT hala_array_t* hala_video_frame_interpolation(
    const hala_array_t* frame_a,
    const hala_array_t* frame_b,
    double alpha)
{
    hala_array_t* out = NULL;
    double* out_data;
    double beta;
    int64_t H, W, C;
    int64_t idx;

    if (!frame_a || !frame_b) return NULL;
    if (!s_hala_same_shape(frame_a, frame_b)) return NULL;
    if (!s_hala_frame_dims(frame_a, &H, &W, &C)) return NULL;

    if (alpha < 0.0) alpha = 0.0;
    if (alpha > 1.0) alpha = 1.0;
    beta = 1.0 - alpha;

    out = hala_array_empty(frame_a->ndim, frame_a->shape, HALA_F64);
    if (!out) return NULL;

    out_data = (double*)out->data;
    for (idx = 0; idx < frame_a->size; idx++) {
        out_data[idx] = beta * hala_array_get_f64(frame_a, idx)
                      + alpha * hala_array_get_f64(frame_b, idx);
    }

    return out;
}

HALA_EXPORT hala_array_t* hala_video_temporal_median(const hala_array_t* frames)
{
    hala_array_t* out = NULL;
    double* out_data;
    double* scratch = NULL;
    int64_t T, H, W, C;
    int64_t plane;
    int64_t pos;
    int64_t shape[3];
    int32_t out_ndim;

    if (!s_hala_video_dims(frames, &T, &H, &W, &C)) return NULL;
    if ((size_t)T > (SIZE_MAX / sizeof(double))) return NULL;

    plane = H * W * C;
    if (plane <= 0) return NULL;

    scratch = (double*)hala_alloc((size_t)T * sizeof(double));
    if (!scratch) return NULL;

    out_ndim = (frames->ndim == 3) ? 2 : 3;
    shape[0] = H;
    shape[1] = W;
    shape[2] = C;

    out = hala_array_empty(out_ndim, shape, HALA_F64);
    if (!out) {
        hala_free(scratch);
        return NULL;
    }

    out_data = (double*)out->data;
    for (pos = 0; pos < plane; pos++) {
        int64_t t;
        for (t = 0; t < T; t++) {
            scratch[t] = hala_array_get_f64(frames, t * plane + pos);
        }

        qsort(scratch, (size_t)T, sizeof(double), s_hala_double_compare);
        if ((T & 1) != 0) {
            out_data[pos] = scratch[T / 2];
        } else {
            out_data[pos] = 0.5 * (scratch[T / 2 - 1] + scratch[T / 2]);
        }
    }

    hala_free(scratch);
    return out;
}

HALA_EXPORT hala_array_t* hala_video_motion_energy(const hala_array_t* frames)
{
    hala_array_t* out = NULL;
    double* gray = NULL;
    double* accum = NULL;
    uint8_t* out_data;
    double max_value = 0.0;
    int64_t T, H, W;
    int64_t plane;
    int64_t idx;
    int64_t t;
    int64_t shape[2];

    if (!s_hala_video_gray_buffer(frames, &gray, &T, &H, &W)) return NULL;

    plane = H * W;
    if ((size_t)plane > (SIZE_MAX / sizeof(double))) {
        hala_free(gray);
        return NULL;
    }

    accum = (double*)hala_calloc((size_t)plane, sizeof(double));
    if (!accum) {
        hala_free(gray);
        return NULL;
    }

    for (t = 1; t < T; t++) {
        int64_t prev_base = (t - 1) * plane;
        int64_t curr_base = t * plane;
        for (idx = 0; idx < plane; idx++) {
            double diff = gray[curr_base + idx] - gray[prev_base + idx];
            if (diff < 0.0) diff = -diff;
            accum[idx] += diff;
        }
    }

    for (idx = 0; idx < plane; idx++) {
        if (accum[idx] > max_value) max_value = accum[idx];
    }

    shape[0] = H;
    shape[1] = W;
    out = hala_array_empty(2, shape, HALA_U8);
    if (!out) {
        hala_free(accum);
        hala_free(gray);
        return NULL;
    }

    out_data = (uint8_t*)out->data;
    if (max_value > 0.0) {
        double scale = 255.0 / max_value;
        for (idx = 0; idx < plane; idx++) {
            double scaled = accum[idx] * scale;
            if (scaled > 255.0) scaled = 255.0;
            out_data[idx] = (uint8_t)scaled;
        }
    } else {
        memset(out_data, 0, (size_t)plane * sizeof(uint8_t));
    }

    hala_free(accum);
    hala_free(gray);
    return out;
}

HALA_EXPORT hala_array_t* hala_video_summary_keyframes(
    const hala_array_t* frames,
    int32_t n_keyframes)
{
    hala_array_t* out = NULL;
    double* gray = NULL;
    double* mean_frame = NULL;
    int32_t* out_data;
    int64_t T, H, W;
    int64_t plane;
    int64_t out_shape[1];
    int32_t seg;
    double segment_size;

    if (n_keyframes <= 0) return NULL;
    if (!s_hala_video_gray_buffer(frames, &gray, &T, &H, &W)) return NULL;

    if (n_keyframes > T) n_keyframes = (int32_t)T;
    plane = H * W;
    if (plane <= 0) {
        hala_free(gray);
        return NULL;
    }
    if ((size_t)plane > (SIZE_MAX / sizeof(double))) {
        hala_free(gray);
        return NULL;
    }

    mean_frame = (double*)hala_alloc((size_t)plane * sizeof(double));
    if (!mean_frame) {
        hala_free(gray);
        return NULL;
    }

    out_shape[0] = n_keyframes;
    out = hala_array_empty(1, out_shape, HALA_I32);
    if (!out) {
        hala_free(mean_frame);
        hala_free(gray);
        return NULL;
    }

    out_data = (int32_t*)out->data;
    segment_size = (double)T / (double)n_keyframes;

    for (seg = 0; seg < n_keyframes; seg++) {
        int64_t start = (int64_t)((double)seg * segment_size);
        int64_t end = (int64_t)((double)(seg + 1) * segment_size);
        int64_t best_idx = start;
        double best_dist = DBL_MAX;
        int64_t frame_count;
        int64_t idx2;
        int64_t t;

        if (start < 0) start = 0;
        if (end > T) end = T;
        if (end <= start) {
            out_data[seg] = (int32_t)start;
            continue;
        }

        memset(mean_frame, 0, (size_t)plane * sizeof(double));
        frame_count = end - start;

        for (t = start; t < end; t++) {
            int64_t base = t * plane;
            for (idx2 = 0; idx2 < plane; idx2++) {
                mean_frame[idx2] += gray[base + idx2];
            }
        }

        for (idx2 = 0; idx2 < plane; idx2++) {
            mean_frame[idx2] /= (double)frame_count;
        }

        for (t = start; t < end; t++) {
            int64_t base = t * plane;
            double dist = 0.0;
            for (idx2 = 0; idx2 < plane; idx2++) {
                double delta = gray[base + idx2] - mean_frame[idx2];
                dist += delta * delta;
            }
            if (dist < best_dist) {
                best_dist = dist;
                best_idx = t;
            }
        }

        out_data[seg] = (int32_t)best_idx;
    }

    hala_free(mean_frame);
    hala_free(gray);
    return out;
}
