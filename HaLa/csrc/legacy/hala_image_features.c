/**
 * hala_image_features.c — Image feature detection and description
 *
 * Implements: Harris corners, FAST keypoints, HOG descriptors,
 *             LBP texture, Hough line detection, Hu moments.
 *
 * Pure C11, no external dependencies.
 */

#include "hala_algorithms.h"
#include "hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ */
/*  Helpers                                                           */
/* ------------------------------------------------------------------ */

static inline double clamp01(double v)
{
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static inline int idx(int x, int y, int w)
{
    return y * w + x;
}

static double *alloc_buf(int n)
{
    double *p = (double *)calloc((size_t)n, sizeof(double));
    assert(p);
    return p;
}

/* 1-D Gaussian kernel (normalised), caller frees. */
static double *gauss_kernel_1d(int radius, double sigma)
{
    int size = 2 * radius + 1;
    double *k = alloc_buf(size);
    double sum = 0.0;
    for (int i = 0; i < size; i++) {
        double d = (double)(i - radius);
        k[i] = exp(-0.5 * d * d / (sigma * sigma));
        sum += k[i];
    }
    for (int i = 0; i < size; i++) k[i] /= sum;
    return k;
}

/* Separable Gaussian blur (in-place safe: src == dst ok if tmp provided). */
static void gaussian_blur(const double *src, double *dst, int w, int h,
                          double sigma)
{
    int r = (int)ceil(3.0 * sigma);
    if (r < 1) r = 1;
    double *kern = gauss_kernel_1d(r, sigma);
    double *tmp = alloc_buf(w * h);

    /* horizontal pass */
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double s = 0.0;
            for (int k = -r; k <= r; k++) {
                int xx = x + k;
                if (xx < 0) xx = 0;
                else if (xx >= w) xx = w - 1;
                s += src[idx(xx, y, w)] * kern[k + r];
            }
            tmp[idx(x, y, w)] = s;
        }

    /* vertical pass */
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double s = 0.0;
            for (int k = -r; k <= r; k++) {
                int yy = y + k;
                if (yy < 0) yy = 0;
                else if (yy >= h) yy = h - 1;
                s += tmp[idx(x, yy, w)] * kern[k + r];
            }
            dst[idx(x, y, w)] = s;
        }

    free(kern);
    free(tmp);
}

/* ================================================================== */
/*  Harris Corner Detector                                            */
/* ================================================================== */

int hala_image_feature_harris(const double *img, int w, int h,
                              HalaKeypoint *out, int max_pts,
                              double k, double thresh)
{
    int n = w * h;
    double *Ix  = alloc_buf(n);
    double *Iy  = alloc_buf(n);
    double *Ix2 = alloc_buf(n);
    double *Iy2 = alloc_buf(n);
    double *Ixy = alloc_buf(n);
    double *R   = alloc_buf(n);

    /* Sobel gradients */
    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            double gx = -img[idx(x-1, y-1, w)] + img[idx(x+1, y-1, w)]
                      - 2.0 * img[idx(x-1, y, w)] + 2.0 * img[idx(x+1, y, w)]
                      - img[idx(x-1, y+1, w)] + img[idx(x+1, y+1, w)];
            double gy = -img[idx(x-1, y-1, w)] - 2.0 * img[idx(x, y-1, w)]
                      - img[idx(x+1, y-1, w)]
                      + img[idx(x-1, y+1, w)] + 2.0 * img[idx(x, y+1, w)]
                      + img[idx(x+1, y+1, w)];
            Ix[idx(x, y, w)] = gx;
            Iy[idx(x, y, w)] = gy;
        }
    }

    /* Products of gradients */
    for (int i = 0; i < n; i++) {
        Ix2[i] = Ix[i] * Ix[i];
        Iy2[i] = Iy[i] * Iy[i];
        Ixy[i] = Ix[i] * Iy[i];
    }

    /* Gaussian window over structure tensor components */
    double sigma = 1.5;
    double *Ix2_s = alloc_buf(n);
    double *Iy2_s = alloc_buf(n);
    double *Ixy_s = alloc_buf(n);
    gaussian_blur(Ix2, Ix2_s, w, h, sigma);
    gaussian_blur(Iy2, Iy2_s, w, h, sigma);
    gaussian_blur(Ixy, Ixy_s, w, h, sigma);

    /* Harris response: R = det(M) - k * trace(M)^2 */
    for (int i = 0; i < n; i++) {
        double det   = Ix2_s[i] * Iy2_s[i] - Ixy_s[i] * Ixy_s[i];
        double trace = Ix2_s[i] + Iy2_s[i];
        R[i] = det - k * trace * trace;
    }

    /* Non-maximum suppression (3x3) + threshold */
    int count = 0;
    for (int y = 1; y < h - 1 && count < max_pts; y++) {
        for (int x = 1; x < w - 1 && count < max_pts; x++) {
            double val = R[idx(x, y, w)];
            if (val < thresh) continue;
            int is_max = 1;
            for (int dy = -1; dy <= 1 && is_max; dy++) {
                for (int dx = -1; dx <= 1 && is_max; dx++) {
                    if (dx == 0 && dy == 0) continue;
                    if (R[idx(x + dx, y + dy, w)] >= val) is_max = 0;
                }
            }
            if (is_max) {
                out[count].x = x;
                out[count].y = y;
                out[count].response = (float)val;
                out[count].scale = 1.0f;
                out[count].orientation = 0.0f;
                count++;
            }
        }
    }

    free(Ix);  free(Iy);
    free(Ix2); free(Iy2); free(Ixy);
    free(Ix2_s); free(Iy2_s); free(Ixy_s);
    free(R);
    return count;
}

/* ================================================================== */
/*  FAST Corner Detector (FAST-9 variant)                             */
/* ================================================================== */

/* Bresenham circle offsets for radius 3 (16 pixels) */
static const int fast_circle_x[16] = {
     0,  1,  2,  3,  3,  3,  2,  1,
     0, -1, -2, -3, -3, -3, -2, -1
};
static const int fast_circle_y[16] = {
    -3, -3, -2, -1,  0,  1,  2,  3,
     3,  3,  2,  1,  0, -1, -2, -3
};

int hala_image_feature_fast(const double *img, int w, int h,
                            HalaKeypoint *out, int max_pts, double thresh)
{
    int count = 0;
    int N = 9; /* number of contiguous pixels required */

    for (int y = 3; y < h - 3 && count < max_pts; y++) {
        for (int x = 3; x < w - 3 && count < max_pts; x++) {
            double center = img[idx(x, y, w)];
            double hi = center + thresh;
            double lo = center - thresh;

            /* Quick reject: check cardinal pixels 0, 4, 8, 12 */
            int n_bright = 0, n_dark = 0;
            for (int t = 0; t < 16; t += 4) {
                double p = img[idx(x + fast_circle_x[t],
                                   y + fast_circle_y[t], w)];
                if (p > hi) n_bright++;
                else if (p < lo) n_dark++;
            }
            if (n_bright < 3 && n_dark < 3) continue;

            /* Full check: N contiguous brighter or darker */
            int bright[16], dark[16];
            for (int t = 0; t < 16; t++) {
                double p = img[idx(x + fast_circle_x[t],
                                   y + fast_circle_y[t], w)];
                bright[t] = (p > hi) ? 1 : 0;
                dark[t]   = (p < lo) ? 1 : 0;
            }

            int found = 0;

            /* Check for N contiguous bright */
            int run = 0;
            for (int t = 0; t < 16 + N - 1 && !found; t++) {
                if (bright[t % 16]) {
                    run++;
                    if (run >= N) found = 1;
                } else {
                    run = 0;
                }
            }

            /* Check for N contiguous dark */
            if (!found) {
                run = 0;
                for (int t = 0; t < 16 + N - 1 && !found; t++) {
                    if (dark[t % 16]) {
                        run++;
                        if (run >= N) found = 1;
                    } else {
                        run = 0;
                    }
                }
            }

            if (found) {
                /* Response: sum of absolute differences above threshold */
                float resp = 0.0f;
                for (int t = 0; t < 16; t++) {
                    double p = img[idx(x + fast_circle_x[t],
                                       y + fast_circle_y[t], w)];
                    double d = fabs(p - center) - thresh;
                    if (d > 0.0) resp += (float)d;
                }
                out[count].x = x;
                out[count].y = y;
                out[count].response = resp;
                out[count].scale = 1.0f;
                out[count].orientation = 0.0f;
                count++;
            }
        }
    }

    /* Simple NMS: suppress weaker neighbours within radius 3 */
    for (int i = 0; i < count; i++) {
        if (out[i].response < 0.0f) continue;
        for (int j = i + 1; j < count; j++) {
            if (out[j].response < 0.0f) continue;
            int dx = out[i].x - out[j].x;
            int dy = out[i].y - out[j].y;
            if (dx * dx + dy * dy <= 9) {
                if (out[i].response >= out[j].response)
                    out[j].response = -1.0f;
                else {
                    out[i].response = -1.0f;
                    break;
                }
            }
        }
    }

    /* Compact the array, removing suppressed points */
    int final_count = 0;
    for (int i = 0; i < count; i++) {
        if (out[i].response >= 0.0f) {
            if (final_count != i) out[final_count] = out[i];
            final_count++;
        }
    }
    return final_count;
}

/* ================================================================== */
/*  HOG — Histogram of Oriented Gradients                             */
/* ================================================================== */

void hala_image_feature_hog(const double *img, int w, int h,
                            double *desc, int cell_size, int n_bins)
{
    if (cell_size < 1) cell_size = 8;
    if (n_bins < 1) n_bins = 9;

    int cells_x = w / cell_size;
    int cells_y = h / cell_size;
    int desc_len = cells_x * cells_y * n_bins;

    memset(desc, 0, (size_t)desc_len * sizeof(double));

    double bin_width = M_PI / (double)n_bins; /* unsigned gradients [0, pi) */

    for (int cy = 0; cy < cells_y; cy++) {
        for (int cx = 0; cx < cells_x; cx++) {
            double *hist = &desc[(cy * cells_x + cx) * n_bins];

            for (int py = 0; py < cell_size; py++) {
                for (int px = 0; px < cell_size; px++) {
                    int x = cx * cell_size + px;
                    int y = cy * cell_size + py;
                    if (x < 1 || x >= w - 1 || y < 1 || y >= h - 1)
                        continue;

                    double gx = img[idx(x + 1, y, w)] - img[idx(x - 1, y, w)];
                    double gy = img[idx(x, y + 1, w)] - img[idx(x, y - 1, w)];
                    double mag = sqrt(gx * gx + gy * gy);
                    double angle = atan2(gy, gx);

                    /* Map to unsigned orientation [0, pi) */
                    if (angle < 0.0) angle += M_PI;
                    if (angle >= M_PI) angle -= M_PI;

                    /* Bilinear vote into adjacent bins */
                    double bin_f = angle / bin_width;
                    int bin0 = (int)bin_f;
                    double frac = bin_f - (double)bin0;
                    int bin1 = (bin0 + 1) % n_bins;
                    if (bin0 >= n_bins) bin0 = n_bins - 1;

                    hist[bin0] += mag * (1.0 - frac);
                    hist[bin1] += mag * frac;
                }
            }
        }
    }

    /* L2 normalisation per cell (simplified; full HOG uses 2x2 blocks) */
    for (int cy = 0; cy < cells_y; cy++) {
        for (int cx = 0; cx < cells_x; cx++) {
            double *hist = &desc[(cy * cells_x + cx) * n_bins];
            double norm = 0.0;
            for (int b = 0; b < n_bins; b++) norm += hist[b] * hist[b];
            norm = sqrt(norm + 1e-12);
            for (int b = 0; b < n_bins; b++) hist[b] /= norm;
        }
    }
}

/* ================================================================== */
/*  LBP — Local Binary Pattern                                        */
/* ================================================================== */

void hala_image_feature_lbp(const double *img, int w, int h, uint8_t *out)
{
    /* 8-neighbour offsets (clockwise from top-left) */
    static const int dx[8] = { -1,  0,  1,  1,  1,  0, -1, -1 };
    static const int dy[8] = { -1, -1, -1,  0,  1,  1,  1,  0 };

    memset(out, 0, (size_t)(w * h));

    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            double center = img[idx(x, y, w)];
            uint8_t code = 0;
            for (int i = 0; i < 8; i++) {
                double nb = img[idx(x + dx[i], y + dy[i], w)];
                if (nb >= center)
                    code |= (uint8_t)(1 << i);
            }
            out[idx(x, y, w)] = code;
        }
    }
}

/* ================================================================== */
/*  Hough Line Transform                                              */
/* ================================================================== */

void hala_image_feature_hough_lines(const uint8_t *edges, int w, int h,
                                    double *rho_out, double *theta_out,
                                    int *count, int max_lines, int thresh)
{
    /* Accumulator parameters */
    int n_theta = 180;
    double d_theta = M_PI / (double)n_theta;
    double diag = sqrt((double)(w * w + h * h));
    int n_rho = (int)(2.0 * diag) + 1;
    double rho_max = diag;

    int acc_size = n_rho * n_theta;
    int *acc = (int *)calloc((size_t)acc_size, sizeof(int));
    assert(acc);

    /* Precompute sin/cos tables */
    double *cos_t = alloc_buf(n_theta);
    double *sin_t = alloc_buf(n_theta);
    for (int t = 0; t < n_theta; t++) {
        double theta = (double)t * d_theta;
        cos_t[t] = cos(theta);
        sin_t[t] = sin(theta);
    }

    /* Vote: each edge pixel casts votes across all theta */
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (!edges[idx(x, y, w)]) continue;
            for (int t = 0; t < n_theta; t++) {
                double rho = (double)x * cos_t[t] + (double)y * sin_t[t];
                int ri = (int)round(rho + rho_max);
                if (ri >= 0 && ri < n_rho)
                    acc[ri * n_theta + t]++;
            }
        }
    }

    /* Find peaks above threshold with NMS in a local window */
    *count = 0;
    int nms_r = 5;

    for (int ri = 0; ri < n_rho && *count < max_lines; ri++) {
        for (int ti = 0; ti < n_theta && *count < max_lines; ti++) {
            int val = acc[ri * n_theta + ti];
            if (val < thresh) continue;

            /* Check if this is a local maximum */
            int is_peak = 1;
            for (int dr = -nms_r; dr <= nms_r && is_peak; dr++) {
                for (int dt = -nms_r; dt <= nms_r && is_peak; dt++) {
                    if (dr == 0 && dt == 0) continue;
                    int rr = ri + dr;
                    int tt = ti + dt;
                    if (rr < 0 || rr >= n_rho) continue;
                    /* Wrap theta index */
                    if (tt < 0) tt += n_theta;
                    if (tt >= n_theta) tt -= n_theta;
                    if (acc[rr * n_theta + tt] > val)
                        is_peak = 0;
                }
            }

            if (is_peak) {
                rho_out[*count]   = (double)ri - rho_max;
                theta_out[*count] = (double)ti * d_theta;
                (*count)++;
            }
        }
    }

    free(acc);
    free(cos_t);
    free(sin_t);
}

/* ================================================================== */
/*  Hu Moments                                                        */
/* ================================================================== */

void hala_image_feature_hu_moments(const double *img, int w, int h,
                                   double hu[7])
{
    /* Raw moments m00, m10, m01 */
    double m00 = 0.0, m10 = 0.0, m01 = 0.0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double v = img[idx(x, y, w)];
            m00 += v;
            m10 += (double)x * v;
            m01 += (double)y * v;
        }
    }

    if (m00 == 0.0) {
        memset(hu, 0, 7 * sizeof(double));
        return;
    }

    double cx = m10 / m00;
    double cy = m01 / m00;

    /* Central moments up to order 3 */
    double mu20 = 0.0, mu02 = 0.0, mu11 = 0.0;
    double mu30 = 0.0, mu03 = 0.0, mu21 = 0.0, mu12 = 0.0;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double v  = img[idx(x, y, w)];
            double dx = (double)x - cx;
            double dy = (double)y - cy;
            double dx2 = dx * dx;
            double dy2 = dy * dy;

            mu20 += dx2 * v;
            mu02 += dy2 * v;
            mu11 += dx * dy * v;
            mu30 += dx2 * dx * v;
            mu03 += dy2 * dy * v;
            mu21 += dx2 * dy * v;
            mu12 += dx * dy2 * v;
        }
    }

    /* Scale-invariant (normalised) central moments:
     * eta_pq = mu_pq / m00^(1 + (p+q)/2)                             */
    double inv2 = 1.0 / (m00 * m00);           /* for order 2: m00^2  */
    double n20 = mu20 * inv2;
    double n02 = mu02 * inv2;
    double n11 = mu11 * inv2;

    double inv2_5 = 1.0 / pow(m00, 2.5);       /* for order 3: m00^2.5 */
    double n30 = mu30 * inv2_5;
    double n03 = mu03 * inv2_5;
    double n21 = mu21 * inv2_5;
    double n12 = mu12 * inv2_5;

    /* Hu's 7 invariants */
    hu[0] = n20 + n02;

    hu[1] = (n20 - n02) * (n20 - n02)
          + 4.0 * n11 * n11;

    hu[2] = (n30 - 3.0 * n12) * (n30 - 3.0 * n12)
          + (3.0 * n21 - n03) * (3.0 * n21 - n03);

    hu[3] = (n30 + n12) * (n30 + n12)
          + (n21 + n03) * (n21 + n03);

    double a = n30 + n12;
    double b = n21 + n03;
    hu[4] = (n30 - 3.0 * n12) * a * (a * a - 3.0 * b * b)
          + (3.0 * n21 - n03) * b * (3.0 * a * a - b * b);

    hu[5] = (n20 - n02) * (a * a - b * b)
          + 4.0 * n11 * a * b;

    hu[6] = (3.0 * n21 - n03) * a * (a * a - 3.0 * b * b)
          - (n30 - 3.0 * n12) * b * (3.0 * a * a - b * b);
}

/* ================================================================== */
/*  Smoke Tests                                                       */
/* ================================================================== */

static void fill_checkerboard(double *img, int w, int h, int sq)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            img[idx(x, y, w)] = ((x / sq + y / sq) % 2 == 0) ? 1.0 : 0.0;
}

static void fill_circle(double *img, int w, int h)
{
    double ccx = w / 2.0, ccy = h / 2.0;
    double r = (w < h ? w : h) / 4.0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double dx = (double)x - ccx;
            double dy = (double)y - ccy;
            img[idx(x, y, w)] = (dx * dx + dy * dy <= r * r) ? 1.0 : 0.0;
        }
}

void hala_image_feature_run_tests(void)
{
    printf("  [image_features] running smoke tests...\n");

    int W = 64, H = 64;
    int n = W * H;
    double *img = alloc_buf(n);

    /* --- Harris corner detector --- */
    fill_checkerboard(img, W, H, 8);
    HalaKeypoint kps[256];
    int nk = hala_image_feature_harris(img, W, H, kps, 256, 0.04, 1e-6);
    printf("    Harris: detected %d corners on checkerboard\n", nk);
    assert(nk > 0);

    /* --- FAST keypoint detector --- */
    fill_checkerboard(img, W, H, 8);
    int nf = hala_image_feature_fast(img, W, H, kps, 256, 0.3);
    printf("    FAST:   detected %d keypoints on checkerboard\n", nf);
    assert(nf >= 0);

    /* --- HOG descriptor --- */
    fill_checkerboard(img, W, H, 8);
    int cell_size = 8, nbins = 9;
    int cells_x = W / cell_size, cells_y = H / cell_size;
    int desc_len = cells_x * cells_y * nbins;
    double *desc = alloc_buf(desc_len);
    hala_image_feature_hog(img, W, H, desc, cell_size, nbins);
    double hog_sum = 0.0;
    for (int i = 0; i < desc_len; i++) hog_sum += fabs(desc[i]);
    printf("    HOG:    descriptor L1 = %.4f (%d bins)\n", hog_sum, desc_len);
    assert(hog_sum > 0.0);
    free(desc);

    /* --- LBP texture --- */
    fill_checkerboard(img, W, H, 8);
    uint8_t *lbp = (uint8_t *)calloc((size_t)n, 1);
    assert(lbp);
    hala_image_feature_lbp(img, W, H, lbp);
    int nonzero = 0;
    for (int i = 0; i < n; i++) {
        if (lbp[i]) nonzero++;
    }
    printf("    LBP:    %d / %d non-zero codes\n", nonzero, n);
    assert(nonzero > 0);
    free(lbp);

    /* --- Hough line detection --- */
    uint8_t *edges = (uint8_t *)calloc((size_t)n, 1);
    assert(edges);
    /* Draw a horizontal line */
    for (int x = 10; x < W - 10; x++)
        edges[idx(x, H / 2, W)] = 1;
    /* Draw a vertical line */
    for (int y = 10; y < H - 10; y++)
        edges[idx(W / 2, y, W)] = 1;

    double rho_arr[32], theta_arr[32];
    int line_count = 0;
    hala_image_feature_hough_lines(edges, W, H, rho_arr, theta_arr,
                                   &line_count, 32, 15);
    printf("    Hough:  detected %d lines\n", line_count);
    assert(line_count >= 1);
    free(edges);

    /* --- Hu moments --- */
    fill_circle(img, W, H);
    double hu[7];
    hala_image_feature_hu_moments(img, W, H, hu);
    printf("    Hu:     h1=%.6e h2=%.6e h3=%.6e\n", hu[0], hu[1], hu[2]);
    /* For a circle h1 should be positive; h2 ~ 0 due to symmetry */
    assert(hu[0] > 0.0);

    free(img);
    printf("  [image_features] all tests passed.\n");
}
