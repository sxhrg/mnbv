/**
 * hala_image_transforms.c -- HaLa C core: Image transform routines
 *
 * Pure C11, self-contained (no external dependencies).
 * All image buffers are row-major, contiguous double arrays.
 * Grayscale images: w*h elements.  RGB images: 3*w*h interleaved (R,G,B per pixel).
 *
 * Copyright (c) HaLa Project
 */

#include "hala_algorithms.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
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

static inline int clamp_i(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/** Bilinear sample from a grayscale image at fractional (x, y). */
static double sample_bilinear(const double *img, int w, int h,
                              double x, double y)
{
    int x0 = (int)floor(x), y0 = (int)floor(y);
    int x1 = x0 + 1, y1 = y0 + 1;
    double fx = x - x0, fy = y - y0;

    x0 = clamp_i(x0, 0, w - 1);
    x1 = clamp_i(x1, 0, w - 1);
    y0 = clamp_i(y0, 0, h - 1);
    y1 = clamp_i(y1, 0, h - 1);

    double v00 = img[y0 * w + x0];
    double v10 = img[y0 * w + x1];
    double v01 = img[y1 * w + x0];
    double v11 = img[y1 * w + x1];

    return (1 - fx) * (1 - fy) * v00 + fx * (1 - fy) * v10 +
           (1 - fx) * fy * v01 + fx * fy * v11;
}

/** Cubic interpolation kernel with a = -0.5 (Catmull-Rom). */
static double cubic_weight(double t)
{
    double at = fabs(t);
    if (at <= 1.0)
        return (1.5 * at - 2.5) * at * at + 1.0;
    if (at < 2.0)
        return ((-0.5 * at + 2.5) * at - 4.0) * at + 2.0;
    return 0.0;
}

/** Bicubic sample from a grayscale image at fractional (x, y). */
static double sample_bicubic(const double *img, int w, int h,
                             double x, double y)
{
    int ix = (int)floor(x), iy = (int)floor(y);
    double fx = x - ix, fy = y - iy;
    double val = 0.0;

    for (int j = -1; j <= 2; ++j) {
        double wy = cubic_weight(fy - j);
        int yy = clamp_i(iy + j, 0, h - 1);
        for (int i = -1; i <= 2; ++i) {
            double wx = cubic_weight(fx - i);
            int xx = clamp_i(ix + i, 0, w - 1);
            val += img[yy * w + xx] * wx * wy;
        }
    }
    return val;
}

/* ------------------------------------------------------------------ */
/*  1. Bilinear resize                                                 */
/* ------------------------------------------------------------------ */

void hala_image_transform_resize_bilinear(const double *src, double *dst,
                                          int sw, int sh, int dw, int dh)
{
    if (!src || !dst || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;

    double sx = (double)sw / dw;
    double sy = (double)sh / dh;

    for (int dy = 0; dy < dh; ++dy) {
        double src_y = (dy + 0.5) * sy - 0.5;
        for (int dx = 0; dx < dw; ++dx) {
            double src_x = (dx + 0.5) * sx - 0.5;
            dst[dy * dw + dx] = sample_bilinear(src, sw, sh, src_x, src_y);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  2. Bicubic resize                                                  */
/* ------------------------------------------------------------------ */

void hala_image_transform_resize_bicubic(const double *src, double *dst,
                                         int sw, int sh, int dw, int dh)
{
    if (!src || !dst || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;

    double sx = (double)sw / dw;
    double sy = (double)sh / dh;

    for (int dy = 0; dy < dh; ++dy) {
        double src_y = (dy + 0.5) * sy - 0.5;
        for (int dx = 0; dx < dw; ++dx) {
            double src_x = (dx + 0.5) * sx - 0.5;
            dst[dy * dw + dx] = sample_bicubic(src, sw, sh, src_x, src_y);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  3. Rotation (inverse mapping with bilinear interpolation)          */
/* ------------------------------------------------------------------ */

void hala_image_transform_rotate(const double *src, double *dst,
                                 int w, int h, double angle)
{
    if (!src || !dst || w <= 0 || h <= 0) return;

    double cx = w * 0.5, cy = h * 0.5;
    double cos_a = cos(-angle);  /* inverse rotation */
    double sin_a = sin(-angle);

    for (int dy = 0; dy < h; ++dy) {
        for (int dx = 0; dx < w; ++dx) {
            double rx = dx - cx;
            double ry = dy - cy;
            double sx = cos_a * rx - sin_a * ry + cx;
            double sy = sin_a * rx + cos_a * ry + cy;

            if (sx >= -0.5 && sx <= w - 0.5 && sy >= -0.5 && sy <= h - 0.5)
                dst[dy * w + dx] = sample_bilinear(src, w, h, sx, sy);
            else
                dst[dy * w + dx] = 0.0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  4. Affine transform (2x3 matrix, inverse mapping)                  */
/*     M = [a b tx; c d ty]  maps dst coords to src coords             */
/* ------------------------------------------------------------------ */

void hala_image_transform_affine(const double *src, double *dst,
                                 int sw, int sh, int dw, int dh,
                                 const double M[6])
{
    if (!src || !dst || !M || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;

    for (int dy = 0; dy < dh; ++dy) {
        for (int dx = 0; dx < dw; ++dx) {
            double sx = M[0] * dx + M[1] * dy + M[2];
            double sy = M[3] * dx + M[4] * dy + M[5];

            if (sx >= -0.5 && sx <= sw - 0.5 && sy >= -0.5 && sy <= sh - 0.5)
                dst[dy * dw + dx] = sample_bilinear(src, sw, sh, sx, sy);
            else
                dst[dy * dw + dx] = 0.0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  5. Perspective transform (3x3 homography, inverse mapping)         */
/*     H maps dst coords to src coords in homogeneous coordinates      */
/* ------------------------------------------------------------------ */

void hala_image_transform_perspective(const double *src, double *dst,
                                      int sw, int sh, int dw, int dh,
                                      const double H[9])
{
    if (!src || !dst || !H || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;

    for (int dy = 0; dy < dh; ++dy) {
        for (int dx = 0; dx < dw; ++dx) {
            double hw = H[6] * dx + H[7] * dy + H[8];
            if (fabs(hw) < 1e-12) {
                dst[dy * dw + dx] = 0.0;
                continue;
            }
            double sx = (H[0] * dx + H[1] * dy + H[2]) / hw;
            double sy = (H[3] * dx + H[4] * dy + H[5]) / hw;

            if (sx >= -0.5 && sx <= sw - 0.5 && sy >= -0.5 && sy <= sh - 0.5)
                dst[dy * dw + dx] = sample_bilinear(src, sw, sh, sx, sy);
            else
                dst[dy * dw + dx] = 0.0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  6. Euclidean Distance Transform (two-pass EDT)                     */
/*     Saito-Toriwaki style: column pass then row pass with sqrt       */
/* ------------------------------------------------------------------ */

void hala_image_transform_distance(const uint8_t *binary, double *dist,
                                   int w, int h)
{
    if (!binary || !dist || w <= 0 || h <= 0) return;

    int n = w * h;
    double *buf = (double *)malloc((size_t)n * sizeof(double));
    if (!buf) return;

    double INF = (double)(w + h) * (w + h);

    /* Pass 1: column-wise 1D distance */
    for (int x = 0; x < w; ++x) {
        /* Forward */
        buf[0 * w + x] = binary[0 * w + x] ? 0.0 : INF;
        for (int y = 1; y < h; ++y) {
            if (binary[y * w + x])
                buf[y * w + x] = 0.0;
            else
                buf[y * w + x] = buf[(y - 1) * w + x] + 1.0;
        }
        /* Backward */
        for (int y = h - 2; y >= 0; --y) {
            double v = buf[(y + 1) * w + x] + 1.0;
            if (v < buf[y * w + x])
                buf[y * w + x] = v;
        }
        /* Square the column distances */
        for (int y = 0; y < h; ++y)
            buf[y * w + x] *= buf[y * w + x];
    }

    /* Pass 2: row-wise squared Euclidean distance */
    double *row = (double *)malloc((size_t)w * sizeof(double));
    if (!row) { free(buf); return; }

    for (int y = 0; y < h; ++y) {
        memcpy(row, &buf[y * w], (size_t)w * sizeof(double));
        for (int x = 0; x < w; ++x) {
            double best = row[x];
            /* Search left */
            for (int k = x - 1; k >= 0; --k) {
                double dd = (double)(x - k) * (x - k);
                if (dd >= best) break;
                double d = dd + row[k];
                if (d < best) best = d;
            }
            /* Search right */
            for (int k = x + 1; k < w; ++k) {
                double dd = (double)(k - x) * (k - x);
                if (dd >= best) break;
                double d = dd + row[k];
                if (d < best) best = d;
            }
            dist[y * w + x] = sqrt(best);
        }
    }

    free(row);
    free(buf);
}

/* ------------------------------------------------------------------ */
/*  7. Integral image (summed-area table)                              */
/* ------------------------------------------------------------------ */

void hala_image_transform_integral(const double *src, double *dst,
                                   int w, int h)
{
    if (!src || !dst || w <= 0 || h <= 0) return;

    /* First element */
    dst[0] = src[0];

    /* First row */
    for (int x = 1; x < w; ++x)
        dst[x] = dst[x - 1] + src[x];

    /* First column */
    for (int y = 1; y < h; ++y)
        dst[y * w] = dst[(y - 1) * w] + src[y * w];

    /* Remaining elements */
    for (int y = 1; y < h; ++y) {
        for (int x = 1; x < w; ++x) {
            dst[y * w + x] = src[y * w + x]
                            + dst[(y - 1) * w + x]
                            + dst[y * w + (x - 1)]
                            - dst[(y - 1) * w + (x - 1)];
        }
    }
}

/* ------------------------------------------------------------------ */
/*  8. RGB to Grayscale (ITU-R BT.601 luma)                            */
/*     Input: interleaved RGB (3*w*h), Output: grayscale (w*h)         */
/* ------------------------------------------------------------------ */

void hala_image_transform_rgb2gray(const double *rgb, double *gray,
                                   int w, int h)
{
    if (!rgb || !gray || w <= 0 || h <= 0) return;

    int n = w * h;
    for (int i = 0; i < n; ++i) {
        double r = rgb[3 * i + 0];
        double g = rgb[3 * i + 1];
        double b = rgb[3 * i + 2];
        gray[i] = 0.299 * r + 0.587 * g + 0.114 * b;
    }
}

/* ------------------------------------------------------------------ */
/*  9. RGB to HSV                                                      */
/*     Input/output: interleaved 3*w*h. RGB in [0,1].                  */
/*     Output: H in [0,360), S in [0,1], V in [0,1].                  */
/* ------------------------------------------------------------------ */

void hala_image_transform_rgb2hsv(const double *rgb, double *hsv,
                                  int w, int h)
{
    if (!rgb || !hsv || w <= 0 || h <= 0) return;

    int n = w * h;
    for (int i = 0; i < n; ++i) {
        double r = rgb[3 * i + 0];
        double g = rgb[3 * i + 1];
        double b = rgb[3 * i + 2];

        double cmax = r > g ? (r > b ? r : b) : (g > b ? g : b);
        double cmin = r < g ? (r < b ? r : b) : (g < b ? g : b);
        double delta = cmax - cmin;

        /* Hue */
        double hue;
        if (delta < 1e-12) {
            hue = 0.0;
        } else if (cmax == r) {
            hue = 60.0 * fmod((g - b) / delta, 6.0);
            if (hue < 0.0) hue += 360.0;
        } else if (cmax == g) {
            hue = 60.0 * ((b - r) / delta + 2.0);
        } else {
            hue = 60.0 * ((r - g) / delta + 4.0);
        }

        /* Saturation */
        double sat = (cmax < 1e-12) ? 0.0 : delta / cmax;

        /* Value */
        double val = cmax;

        hsv[3 * i + 0] = hue;
        hsv[3 * i + 1] = sat;
        hsv[3 * i + 2] = val;
    }
}

/* ------------------------------------------------------------------ */
/*  10. RGB to CIE Lab (D65 illuminant)                                */
/*      Input sRGB [0,1] -> linearize -> XYZ -> Lab                    */
/* ------------------------------------------------------------------ */

/** Lab transfer function f(t). */
static double lab_f(double t)
{
    const double d = 6.0 / 29.0;
    if (t > d * d * d)
        return cbrt(t);
    else
        return t / (3.0 * d * d) + 4.0 / 29.0;
}

/** sRGB gamma linearization. */
static double srgb_to_linear(double c)
{
    return (c <= 0.04045) ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

void hala_image_transform_rgb2lab(const double *rgb, double *lab,
                                  int w, int h)
{
    if (!rgb || !lab || w <= 0 || h <= 0) return;

    /* D65 reference white */
    const double Xn = 0.95047, Yn = 1.00000, Zn = 1.08883;

    int n = w * h;
    for (int i = 0; i < n; ++i) {
        /* sRGB to linear RGB */
        double rl = srgb_to_linear(rgb[3 * i + 0]);
        double gl = srgb_to_linear(rgb[3 * i + 1]);
        double bl = srgb_to_linear(rgb[3 * i + 2]);

        /* Linear RGB to XYZ (sRGB/D65 matrix) */
        double X = 0.4124564 * rl + 0.3575761 * gl + 0.1804375 * bl;
        double Y = 0.2126729 * rl + 0.7151522 * gl + 0.0721750 * bl;
        double Z = 0.0193339 * rl + 0.1191920 * gl + 0.9503041 * bl;

        /* XYZ to Lab */
        double fx = lab_f(X / Xn);
        double fy = lab_f(Y / Yn);
        double fz = lab_f(Z / Zn);

        lab[3 * i + 0] = 116.0 * fy - 16.0;       /* L* */
        lab[3 * i + 1] = 500.0 * (fx - fy);        /* a* */
        lab[3 * i + 2] = 200.0 * (fy - fz);        /* b* */
    }
}

/* ------------------------------------------------------------------ */
/*  11. Smoke tests                                                    */
/* ------------------------------------------------------------------ */

static int g_test_pass = 0;
static int g_test_fail = 0;

static void check(int cond, const char *msg)
{
    if (cond) {
        g_test_pass++;
    } else {
        g_test_fail++;
        fprintf(stderr, "  FAIL: %s\n", msg);
    }
}

void hala_image_transform_run_tests(void)
{
    g_test_pass = 0;
    g_test_fail = 0;
    fprintf(stderr, "[hala_image_transforms] running tests...\n");

    /* --- Bilinear resize: 2x2 -> 4x4 --- */
    {
        double src[4] = {0, 1, 2, 3};
        double dst[16];
        hala_image_transform_resize_bilinear(src, dst, 2, 2, 4, 4);
        check(fabs(dst[0] - 0.0) < 0.5, "bilinear resize top-left ~0");
        check(fabs(dst[3] - 1.0) < 0.5, "bilinear resize top-right ~1");
        check(fabs(dst[15] - 3.0) < 0.5, "bilinear resize bot-right ~3");
    }

    /* --- Bicubic resize: 2x2 -> 4x4 --- */
    {
        double src[4] = {0, 1, 2, 3};
        double dst[16];
        hala_image_transform_resize_bicubic(src, dst, 2, 2, 4, 4);
        check(fabs(dst[0] - 0.0) < 0.6, "bicubic resize top-left ~0");
        check(fabs(dst[15] - 3.0) < 0.6, "bicubic resize bot-right ~3");
    }

    /* --- Rotate 0 degrees (identity) --- */
    {
        double src[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
        double dst[9];
        hala_image_transform_rotate(src, dst, 3, 3, 0.0);
        check(fabs(dst[4] - 5.0) < 1e-6, "rotate 0 center pixel = 5");
    }

    /* --- Rotate 2*pi (full circle, identity) --- */
    {
        double src[4] = {1, 2, 3, 4};
        double dst[4];
        hala_image_transform_rotate(src, dst, 2, 2, 2.0 * M_PI);
        check(fabs(dst[0] - 1.0) < 0.2, "rotate 2pi top-left ~1");
        check(fabs(dst[3] - 4.0) < 0.2, "rotate 2pi bot-right ~4");
    }

    /* --- Affine identity --- */
    {
        double src[4] = {1, 2, 3, 4};
        double dst[4];
        double M[6] = {1, 0, 0, 0, 1, 0};
        hala_image_transform_affine(src, dst, 2, 2, 2, 2, M);
        check(fabs(dst[0] - 1.0) < 1e-9, "affine identity [0]=1");
        check(fabs(dst[3] - 4.0) < 1e-9, "affine identity [3]=4");
    }

    /* --- Perspective identity --- */
    {
        double src[4] = {10, 20, 30, 40};
        double dst[4];
        double H[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
        hala_image_transform_perspective(src, dst, 2, 2, 2, 2, H);
        check(fabs(dst[0] - 10.0) < 1e-9, "perspective identity [0]=10");
        check(fabs(dst[3] - 40.0) < 1e-9, "perspective identity [3]=40");
    }

    /* --- Distance transform: single foreground pixel at center --- */
    {
        uint8_t bin[25];
        memset(bin, 0, 25);
        bin[2 * 5 + 2] = 1;
        double dist[25];
        hala_image_transform_distance(bin, dist, 5, 5);
        check(fabs(dist[2 * 5 + 2]) < 1e-9, "distance center = 0");
        check(fabs(dist[2 * 5 + 3] - 1.0) < 1e-9, "distance neighbor = 1");
        check(fabs(dist[3 * 5 + 3] - sqrt(2.0)) < 0.15,
              "distance diagonal ~ sqrt(2)");
    }

    /* --- Integral image: 3x2 --- */
    {
        double src[6] = {1, 2, 3, 4, 5, 6};
        double dst[6];
        hala_image_transform_integral(src, dst, 3, 2);
        check(fabs(dst[0] - 1.0) < 1e-9, "integral [0,0]=1");
        check(fabs(dst[1] - 3.0) < 1e-9, "integral [0,1]=3");
        check(fabs(dst[2] - 6.0) < 1e-9, "integral [0,2]=6");
        check(fabs(dst[3] - 5.0) < 1e-9, "integral [1,0]=5");
        check(fabs(dst[5] - 21.0) < 1e-9, "integral [1,2]=21");
    }

    /* --- RGB to Gray --- */
    {
        double rgb_w[3] = {1.0, 1.0, 1.0};
        double gray;
        hala_image_transform_rgb2gray(rgb_w, &gray, 1, 1);
        check(fabs(gray - 1.0) < 1e-9, "rgb2gray white = 1.0");
    }
    {
        double rgb_r[3] = {1.0, 0.0, 0.0};
        double gray;
        hala_image_transform_rgb2gray(rgb_r, &gray, 1, 1);
        check(fabs(gray - 0.299) < 1e-9, "rgb2gray red = 0.299");
    }

    /* --- RGB to HSV --- */
    {
        double rgb_r[3] = {1.0, 0.0, 0.0};
        double hsv[3];
        hala_image_transform_rgb2hsv(rgb_r, hsv, 1, 1);
        check(fabs(hsv[0]) < 1e-6, "rgb2hsv red H=0");
        check(fabs(hsv[1] - 1.0) < 1e-6, "rgb2hsv red S=1");
        check(fabs(hsv[2] - 1.0) < 1e-6, "rgb2hsv red V=1");
    }
    {
        double rgb_g[3] = {0.0, 1.0, 0.0};
        double hsv[3];
        hala_image_transform_rgb2hsv(rgb_g, hsv, 1, 1);
        check(fabs(hsv[0] - 120.0) < 1e-6, "rgb2hsv green H=120");
    }
    {
        double rgb_b[3] = {0.0, 0.0, 1.0};
        double hsv[3];
        hala_image_transform_rgb2hsv(rgb_b, hsv, 1, 1);
        check(fabs(hsv[0] - 240.0) < 1e-6, "rgb2hsv blue H=240");
    }

    /* --- RGB to Lab --- */
    {
        double rgb_w[3] = {1.0, 1.0, 1.0};
        double lab[3];
        hala_image_transform_rgb2lab(rgb_w, lab, 1, 1);
        check(fabs(lab[0] - 100.0) < 0.5, "rgb2lab white L~100");
        check(fabs(lab[1]) < 1.0, "rgb2lab white a~0");
        check(fabs(lab[2]) < 1.0, "rgb2lab white b~0");
    }
    {
        double rgb_k[3] = {0.0, 0.0, 0.0};
        double lab[3];
        hala_image_transform_rgb2lab(rgb_k, lab, 1, 1);
        check(fabs(lab[0]) < 1.0, "rgb2lab black L~0");
    }

    /* --- Resize preserves constant image --- */
    {
        double src[9] = {5, 5, 5, 5, 5, 5, 5, 5, 5};
        double dst[4];
        hala_image_transform_resize_bilinear(src, dst, 3, 3, 2, 2);
        check(fabs(dst[0] - 5.0) < 0.01, "bilinear const preserved");
        hala_image_transform_resize_bicubic(src, dst, 3, 3, 2, 2);
        check(fabs(dst[0] - 5.0) < 0.01, "bicubic const preserved");
    }

    /* --- Affine translation --- */
    {
        double src[9] = {0, 0, 0, 0, 0, 0, 0, 0, 7};
        double dst[9];
        memset(dst, 0, sizeof(dst));
        double M[6] = {1, 0, 1, 0, 1, 1}; /* shift by (1,1) */
        hala_image_transform_affine(src, dst, 3, 3, 3, 3, M);
        check(fabs(dst[0] - 7.0) < 1e-6, "affine translate (1,1)");
    }

    fprintf(stderr, "[hala_image_transforms] %d passed, %d failed\n",
            g_test_pass, g_test_fail);
}
