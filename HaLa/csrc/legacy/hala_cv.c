/*
 * HaLa Computer Vision - Comprehensive C Implementation
 *
 * Covers: Feature detection, stereo vision, optical flow, tracking,
 *         camera calibration, and object detection.
 *
 * All images are row-major double arrays. Pure C11, no external
 * dependencies beyond math.h / stdlib.h / string.h / stdio.h.
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_CV_MAX(a, b) ((a) > (b) ? (a) : (b))
#define HALA_CV_MIN(a, b) ((a) < (b) ? (a) : (b))
#define HALA_CV_CLAMP(x, lo, hi) HALA_CV_MIN(HALA_CV_MAX((x), (lo)), (hi))
#define HALA_CV_IDX(r, c, cols) ((r) * (cols) + (c))

/* ================================================================
 *  SECTION 1: Low-level helpers
 * ================================================================ */

static void hala_cv__convolve2d(const double *src, int h, int w,
                                const double *kern, int kh, int kw,
                                double *dst)
{
    int ph = kh / 2, pw = kw / 2;
    int padH = h + 2 * ph, padW = w + 2 * pw;
    double *pad = (double *)calloc((size_t)padH * padW, sizeof(double));
    if (!pad) return;
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++)
            pad[(r + ph) * padW + (c + pw)] = src[r * w + c];
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            double s = 0.0;
            for (int ki = 0; ki < kh; ki++)
                for (int kj = 0; kj < kw; kj++)
                    s += kern[ki * kw + kj] * pad[(r + ki) * padW + (c + kj)];
            dst[r * w + c] = s;
        }
    free(pad);
}

static void hala_cv__sobel_x(const double *img, int h, int w, double *out)
{
    double k[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1};
    hala_cv__convolve2d(img, h, w, k, 3, 3, out);
}

static void hala_cv__sobel_y(const double *img, int h, int w, double *out)
{
    double k[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1};
    hala_cv__convolve2d(img, h, w, k, 3, 3, out);
}

static void hala_cv__sobel_x_norm(const double *img, int h, int w, double *out)
{
    double k[9] = {-1.0/8, 0, 1.0/8, -2.0/8, 0, 2.0/8, -1.0/8, 0, 1.0/8};
    hala_cv__convolve2d(img, h, w, k, 3, 3, out);
}

static void hala_cv__sobel_y_norm(const double *img, int h, int w, double *out)
{
    double k[9] = {-1.0/8, -2.0/8, -1.0/8, 0, 0, 0, 1.0/8, 2.0/8, 1.0/8};
    hala_cv__convolve2d(img, h, w, k, 3, 3, out);
}

static void hala_cv__gaussian_filter(const double *img, int h, int w,
                                     double sigma, double *out)
{
    int size = (int)(6.0 * sigma + 1.0);
    if (size % 2 == 0) size++;
    if (size < 1) size = 1;
    int half = size / 2;
    double *k1d = (double *)malloc(size * sizeof(double));
    if (!k1d) return;
    double sum = 0.0;
    for (int i = 0; i < size; i++) {
        double x = (double)(i - half);
        k1d[i] = exp(-x * x / (2.0 * sigma * sigma));
        sum += k1d[i];
    }
    for (int i = 0; i < size; i++) k1d[i] /= sum;
    double *tmp = (double *)calloc((size_t)h * w, sizeof(double));
    if (!tmp) { free(k1d); return; }
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            double s = 0.0;
            for (int ki = 0; ki < size; ki++) {
                int cc = c + ki - half;
                cc = HALA_CV_CLAMP(cc, 0, w - 1);
                s += k1d[ki] * img[r * w + cc];
            }
            tmp[r * w + c] = s;
        }
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            double s = 0.0;
            for (int ki = 0; ki < size; ki++) {
                int rr = r + ki - half;
                rr = HALA_CV_CLAMP(rr, 0, h - 1);
                s += k1d[ki] * tmp[rr * w + c];
            }
            out[r * w + c] = s;
        }
    free(k1d);
    free(tmp);
}

static void hala_cv__resize_bilinear(const double *src, int sh, int sw,
                                     double *dst, int dh, int dw)
{
    for (int r = 0; r < dh; r++) {
        double sr = (sh > 1) ? (double)r * (sh - 1) / (dh - 1 > 0 ? dh - 1 : 1) : 0;
        int r0 = (int)floor(sr), r1 = r0 + 1;
        if (r1 >= sh) r1 = sh - 1;
        double dr = sr - r0;
        for (int c = 0; c < dw; c++) {
            double sc = (sw > 1) ? (double)c * (sw - 1) / (dw - 1 > 0 ? dw - 1 : 1) : 0;
            int c0 = (int)floor(sc), c1 = c0 + 1;
            if (c1 >= sw) c1 = sw - 1;
            double dc = sc - c0;
            dst[r * dw + c] = (1 - dr) * (1 - dc) * src[r0 * sw + c0]
                            + dr       * (1 - dc) * src[r1 * sw + c0]
                            + (1 - dr) * dc       * src[r0 * sw + c1]
                            + dr       * dc       * src[r1 * sw + c1];
        }
    }
}

/* 3x3 matrix helpers */
static void hala_cv__mat3_mul(const double *A, const double *B, double *C)
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            C[i * 3 + j] = 0;
            for (int k = 0; k < 3; k++)
                C[i * 3 + j] += A[i * 3 + k] * B[k * 3 + j];
        }
}

static void hala_cv__mat3_transpose(const double *A, double *At)
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            At[j * 3 + i] = A[i * 3 + j];
}

static double hala_cv__mat3_det(const double *M)
{
    return M[0]*(M[4]*M[8]-M[5]*M[7])
         - M[1]*(M[3]*M[8]-M[5]*M[6])
         + M[2]*(M[3]*M[7]-M[4]*M[6]);
}

static int hala_cv__mat3_inv(const double *M, double *inv)
{
    double d = hala_cv__mat3_det(M);
    if (fabs(d) < 1e-15) return 0;
    double id = 1.0 / d;
    inv[0] =  (M[4]*M[8]-M[5]*M[7]) * id;
    inv[1] = -(M[1]*M[8]-M[2]*M[7]) * id;
    inv[2] =  (M[1]*M[5]-M[2]*M[4]) * id;
    inv[3] = -(M[3]*M[8]-M[5]*M[6]) * id;
    inv[4] =  (M[0]*M[8]-M[2]*M[6]) * id;
    inv[5] = -(M[0]*M[5]-M[2]*M[3]) * id;
    inv[6] =  (M[3]*M[7]-M[4]*M[6]) * id;
    inv[7] = -(M[0]*M[7]-M[1]*M[6]) * id;
    inv[8] =  (M[0]*M[4]-M[1]*M[3]) * id;
    return 1;
}

static void hala_cv__mat3_vec3_mul(const double *M, const double *v, double *out)
{
    for (int i = 0; i < 3; i++) {
        out[i] = 0;
        for (int j = 0; j < 3; j++)
            out[i] += M[i * 3 + j] * v[j];
    }
}

static int hala_cv__solve2x2(const double A[4], const double b[2], double x[2])
{
    double det = A[0] * A[3] - A[1] * A[2];
    if (fabs(det) < 1e-12) return 0;
    x[0] = (A[3] * b[0] - A[1] * b[1]) / det;
    x[1] = (A[0] * b[1] - A[2] * b[0]) / det;
    return 1;
}

/* Minimal SVD for small matrices via Jacobi on A^T*A */
static void hala_cv__svd_small(const double *A, int m, int n,
                               double *U, double *S, double *Vt)
{
    double *AtA = (double *)calloc((size_t)n * n, sizeof(double));
    if (!AtA) return;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            double s = 0;
            for (int k = 0; k < m; k++)
                s += A[k * n + i] * A[k * n + j];
            AtA[i * n + j] = s;
        }
    double *V = (double *)calloc((size_t)n * n, sizeof(double));
    double *D = (double *)calloc(n, sizeof(double));
    if (!V || !D) { free(AtA); free(V); free(D); return; }
    for (int i = 0; i < n; i++) V[i * n + i] = 1.0;
    for (int iter = 0; iter < 200; iter++) {
        double off = 0;
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                off += AtA[i * n + j] * AtA[i * n + j];
        if (off < 1e-24) break;
        for (int p = 0; p < n; p++)
            for (int q = p + 1; q < n; q++) {
                double apq = AtA[p * n + q];
                if (fabs(apq) < 1e-15) continue;
                double tau = (AtA[q * n + q] - AtA[p * n + p]) / (2.0 * apq);
                double t = (tau >= 0 ? 1.0 : -1.0) / (fabs(tau) + sqrt(1.0 + tau * tau));
                double cs = 1.0 / sqrt(1.0 + t * t);
                double sn = t * cs;
                for (int i = 0; i < n; i++) {
                    double aip = AtA[i * n + p], aiq = AtA[i * n + q];
                    AtA[i * n + p] = cs * aip - sn * aiq;
                    AtA[i * n + q] = sn * aip + cs * aiq;
                }
                for (int j = 0; j < n; j++) {
                    double apj = AtA[p * n + j], aqj = AtA[q * n + j];
                    AtA[p * n + j] = cs * apj - sn * aqj;
                    AtA[q * n + j] = sn * apj + cs * aqj;
                }
                for (int i = 0; i < n; i++) {
                    double vip = V[i * n + p], viq = V[i * n + q];
                    V[i * n + p] = cs * vip - sn * viq;
                    V[i * n + q] = sn * vip + cs * viq;
                }
            }
    }
    for (int i = 0; i < n; i++) D[i] = AtA[i * n + i];
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (D[j] > D[i]) {
                double tmp = D[i]; D[i] = D[j]; D[j] = tmp;
                for (int k = 0; k < n; k++) {
                    tmp = V[k * n + i]; V[k * n + i] = V[k * n + j]; V[k * n + j] = tmp;
                }
            }
    for (int i = 0; i < n; i++)
        S[i] = (D[i] > 0) ? sqrt(D[i]) : 0.0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            Vt[i * n + j] = V[j * n + i];
    if (U) {
        memset(U, 0, (size_t)m * n * sizeof(double));
        for (int i = 0; i < m; i++)
            for (int j = 0; j < n; j++) {
                if (S[j] < 1e-15) continue;
                double sv = 0;
                for (int k = 0; k < n; k++)
                    sv += A[i * n + k] * V[k * n + j];
                U[i * n + j] = sv / S[j];
            }
    }
    free(AtA); free(V); free(D);
}

static int hala_cv__solve_linear(double *A, double *b, int n, double *x)
{
    double *aug = (double *)malloc((size_t)n * (n + 1) * sizeof(double));
    if (!aug) return 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) aug[i * (n + 1) + j] = A[i * n + j];
        aug[i * (n + 1) + n] = b[i];
    }
    for (int col = 0; col < n; col++) {
        int pivot = col;
        for (int row = col + 1; row < n; row++)
            if (fabs(aug[row * (n + 1) + col]) > fabs(aug[pivot * (n + 1) + col]))
                pivot = row;
        if (fabs(aug[pivot * (n + 1) + col]) < 1e-15) { free(aug); return 0; }
        if (pivot != col)
            for (int j = 0; j <= n; j++) {
                double tmp = aug[col * (n + 1) + j];
                aug[col * (n + 1) + j] = aug[pivot * (n + 1) + j];
                aug[pivot * (n + 1) + j] = tmp;
            }
        double pv = aug[col * (n + 1) + col];
        for (int j = col; j <= n; j++) aug[col * (n + 1) + j] /= pv;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double f = aug[row * (n + 1) + col];
            for (int j = col; j <= n; j++)
                aug[row * (n + 1) + j] -= f * aug[col * (n + 1) + j];
        }
    }
    for (int i = 0; i < n; i++) x[i] = aug[i * (n + 1) + n];
    free(aug);
    return 1;
}

/* Simple LCG random */
static unsigned int hala_cv__rng_state = 12345;
static void hala_cv__srand(unsigned int seed) { hala_cv__rng_state = seed; }
static unsigned int hala_cv__rand(void)
{
    hala_cv__rng_state = hala_cv__rng_state * 1103515245u + 12345u;
    return (hala_cv__rng_state >> 16) & 0x7FFF;
}
static int hala_cv__rand_range(int lo, int hi)
{
    if (hi <= lo) return lo;
    return lo + (int)(hala_cv__rand() % (unsigned)(hi - lo));
}
static double hala_cv__rand_double(void)
{
    return (double)hala_cv__rand() / 32767.0;
}
static double hala_cv__rand_gauss(void)
{
    double u1 = hala_cv__rand_double() + 1e-10;
    double u2 = hala_cv__rand_double();
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static int hala_cv__popcount(unsigned int x)
{
    int c = 0;
    while (x) { c += x & 1; x >>= 1; }
    return c;
}

/* Fisher-Yates partial shuffle to pick k unique indices from [0, n) */
static void hala_cv__sample_indices(int n, int k, int *out)
{
    int *arr = (int *)malloc(n * sizeof(int));
    if (!arr) return;
    for (int i = 0; i < n; i++) arr[i] = i;
    for (int i = 0; i < k; i++) {
        int j = hala_cv__rand_range(i, n);
        int tmp = arr[i]; arr[i] = arr[j]; arr[j] = tmp;
        out[i] = arr[i];
    }
    free(arr);
}

/* ================================================================
 *  SECTION 2: Feature Detection
 * ================================================================ */

/* --- Harris Corner Detector --- */
int hala_cv_harris_corners(const double *img, int h, int w,
                           double k_param, double threshold, int block_size,
                           int *out_rows, int *out_cols, int max_corners)
{
    size_t n = (size_t)h * w;
    double *Ix = (double *)malloc(n * sizeof(double));
    double *Iy = (double *)malloc(n * sizeof(double));
    double *Ixx = (double *)malloc(n * sizeof(double));
    double *Iyy = (double *)malloc(n * sizeof(double));
    double *Ixy = (double *)malloc(n * sizeof(double));
    double *R = (double *)calloc(n, sizeof(double));
    if (!Ix || !Iy || !Ixx || !Iyy || !Ixy || !R) {
        free(Ix); free(Iy); free(Ixx); free(Iyy); free(Ixy); free(R);
        return 0;
    }
    hala_cv__sobel_x(img, h, w, Ix);
    hala_cv__sobel_y(img, h, w, Iy);
    for (size_t i = 0; i < n; i++) {
        Ixx[i] = Ix[i] * Ix[i];
        Iyy[i] = Iy[i] * Iy[i];
        Ixy[i] = Ix[i] * Iy[i];
    }
    double *gIxx = (double *)malloc(n * sizeof(double));
    double *gIyy = (double *)malloc(n * sizeof(double));
    double *gIxy = (double *)malloc(n * sizeof(double));
    if (!gIxx || !gIyy || !gIxy) {
        free(Ix); free(Iy); free(Ixx); free(Iyy); free(Ixy); free(R);
        free(gIxx); free(gIyy); free(gIxy);
        return 0;
    }
    double sigma = block_size / 6.0;
    if (sigma < 0.5) sigma = 0.5;
    hala_cv__gaussian_filter(Ixx, h, w, sigma, gIxx);
    hala_cv__gaussian_filter(Iyy, h, w, sigma, gIyy);
    hala_cv__gaussian_filter(Ixy, h, w, sigma, gIxy);
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            int idx = r * w + c;
            double a = gIxx[idx], b = gIxy[idx], d = gIyy[idx];
            double det = a * d - b * b;
            double trace = a + d;
            R[idx] = det - k_param * trace * trace;
        }
    /* Non-maximum suppression + threshold */
    int count = 0;
    int half = block_size / 2;
    for (int r = half; r < h - half && count < max_corners; r++)
        for (int c = half; c < w - half && count < max_corners; c++) {
            double val = R[r * w + c];
            if (val < threshold) continue;
            int is_max = 1;
            for (int dr = -half; dr <= half && is_max; dr++)
                for (int dc = -half; dc <= half && is_max; dc++)
                    if ((dr || dc) && R[(r + dr) * w + (c + dc)] >= val)
                        is_max = 0;
            if (is_max) {
                out_rows[count] = r;
                out_cols[count] = c;
                count++;
            }
        }
    free(Ix); free(Iy); free(Ixx); free(Iyy); free(Ixy); free(R);
    free(gIxx); free(gIyy); free(gIxy);
    return count;
}

/* --- Shi-Tomasi (Good Features to Track) --- */
int hala_cv_shi_tomasi(const double *img, int h, int w,
                       double quality_level, int min_distance,
                       int block_size,
                       int *out_rows, int *out_cols, int max_corners)
{
    size_t n = (size_t)h * w;
    double *Ix = (double *)malloc(n * sizeof(double));
    double *Iy = (double *)malloc(n * sizeof(double));
    double *resp = (double *)calloc(n, sizeof(double));
    if (!Ix || !Iy || !resp) { free(Ix); free(Iy); free(resp); return 0; }
    hala_cv__sobel_x(img, h, w, Ix);
    hala_cv__sobel_y(img, h, w, Iy);
    int half = block_size / 2;
    double max_resp = 0;
    for (int r = half; r < h - half; r++)
        for (int c = half; c < w - half; c++) {
            double sxx = 0, syy = 0, sxy = 0;
            for (int dr = -half; dr <= half; dr++)
                for (int dc = -half; dc <= half; dc++) {
                    int idx = (r + dr) * w + (c + dc);
                    sxx += Ix[idx] * Ix[idx];
                    syy += Iy[idx] * Iy[idx];
                    sxy += Ix[idx] * Iy[idx];
                }
            double trace = sxx + syy;
            double det = sxx * syy - sxy * sxy;
            double disc = trace * trace - 4.0 * det;
            double lambda_min = (disc > 0) ? (trace - sqrt(disc)) / 2.0 : trace / 2.0;
            resp[r * w + c] = lambda_min;
            if (lambda_min > max_resp) max_resp = lambda_min;
        }
    double thresh = quality_level * max_resp;
    /* Collect candidates sorted by response (simple selection) */
    int count = 0;
    int *used = (int *)calloc(n, sizeof(int));
    if (!used) { free(Ix); free(Iy); free(resp); return 0; }
    for (int iter = 0; iter < max_corners; iter++) {
        double best = -1;
        int br = -1, bc = -1;
        for (int r = half; r < h - half; r++)
            for (int c = half; c < w - half; c++) {
                if (used[r * w + c]) continue;
                if (resp[r * w + c] > best && resp[r * w + c] >= thresh) {
                    best = resp[r * w + c];
                    br = r; bc = c;
                }
            }
        if (br < 0) break;
        out_rows[count] = br;
        out_cols[count] = bc;
        count++;
        /* suppress neighborhood */
        for (int dr = -min_distance; dr <= min_distance; dr++)
            for (int dc = -min_distance; dc <= min_distance; dc++) {
                int rr = br + dr, cc = bc + dc;
                if (rr >= 0 && rr < h && cc >= 0 && cc < w)
                    used[rr * w + cc] = 1;
            }
    }
    free(Ix); free(Iy); free(resp); free(used);
    return count;
}

/* --- FAST Corner Detector --- */
int hala_cv_fast_corners(const double *img, int h, int w,
                         double threshold, int n_contiguous,
                         int *out_rows, int *out_cols, int max_corners)
{
    /* 16-pixel Bresenham circle offsets */
    static const int circle_r[16] = {-3,-3,-2,-1, 0, 1, 2, 3, 3, 3, 2, 1, 0,-1,-2,-3};
    static const int circle_c[16] = { 0, 1, 2, 3, 3, 3, 2, 1, 0,-1,-2,-3,-3,-3,-2,-1};
    if (n_contiguous < 9) n_contiguous = 9;
    if (n_contiguous > 16) n_contiguous = 16;
    int count = 0;
    for (int r = 3; r < h - 3 && count < max_corners; r++)
        for (int c = 3; c < w - 3 && count < max_corners; c++) {
            double center = img[r * w + c];
            /* Quick test: check pixels 1, 5, 9, 13 */
            int bright = 0, dark = 0;
            for (int t = 0; t < 16; t += 4) {
                double p = img[(r + circle_r[t]) * w + (c + circle_c[t])];
                if (p > center + threshold) bright++;
                else if (p < center - threshold) dark++;
            }
            if (bright < 3 && dark < 3) continue;
            /* Full test */
            int b_count = 0, d_count = 0, b_max = 0, d_max = 0;
            for (int i = 0; i < 32; i++) {
                int idx = i % 16;
                double p = img[(r + circle_r[idx]) * w + (c + circle_c[idx])];
                if (p > center + threshold) {
                    b_count++; d_count = 0;
                    if (b_count > b_max) b_max = b_count;
                } else if (p < center - threshold) {
                    d_count++; b_count = 0;
                    if (d_count > d_max) d_max = d_count;
                } else {
                    b_count = 0; d_count = 0;
                }
            }
            if (b_max >= n_contiguous || d_max >= n_contiguous) {
                out_rows[count] = r;
                out_cols[count] = c;
                count++;
            }
        }
    return count;
}

/* --- Canny Edge Detector --- */
void hala_cv_canny(const double *img, int h, int w,
                   double low_thresh, double high_thresh,
                   double sigma, double *edges)
{
    size_t n = (size_t)h * w;
    double *smooth = (double *)malloc(n * sizeof(double));
    double *Gx = (double *)malloc(n * sizeof(double));
    double *Gy = (double *)malloc(n * sizeof(double));
    double *mag = (double *)calloc(n, sizeof(double));
    double *dir = (double *)calloc(n, sizeof(double));
    double *nms = (double *)calloc(n, sizeof(double));
    if (!smooth || !Gx || !Gy || !mag || !dir || !nms) {
        free(smooth); free(Gx); free(Gy); free(mag); free(dir); free(nms);
        return;
    }
    hala_cv__gaussian_filter(img, h, w, sigma, smooth);
    hala_cv__sobel_x(smooth, h, w, Gx);
    hala_cv__sobel_y(smooth, h, w, Gy);
    for (size_t i = 0; i < n; i++) {
        mag[i] = sqrt(Gx[i] * Gx[i] + Gy[i] * Gy[i]);
        dir[i] = atan2(Gy[i], Gx[i]);
    }
    /* Non-maximum suppression */
    for (int r = 1; r < h - 1; r++)
        for (int c = 1; c < w - 1; c++) {
            double angle = dir[r * w + c] * 180.0 / M_PI;
            if (angle < 0) angle += 180.0;
            double m = mag[r * w + c];
            double n1, n2;
            if ((angle < 22.5) || (angle >= 157.5)) {
                n1 = mag[r * w + c - 1]; n2 = mag[r * w + c + 1];
            } else if (angle < 67.5) {
                n1 = mag[(r - 1) * w + c + 1]; n2 = mag[(r + 1) * w + c - 1];
            } else if (angle < 112.5) {
                n1 = mag[(r - 1) * w + c]; n2 = mag[(r + 1) * w + c];
            } else {
                n1 = mag[(r - 1) * w + c - 1]; n2 = mag[(r + 1) * w + c + 1];
            }
            nms[r * w + c] = (m >= n1 && m >= n2) ? m : 0.0;
        }
    /* Double threshold + hysteresis */
    memset(edges, 0, n * sizeof(double));
    for (size_t i = 0; i < n; i++)
        if (nms[i] >= high_thresh) edges[i] = 1.0;
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int r = 1; r < h - 1; r++)
            for (int c = 1; c < w - 1; c++) {
                if (edges[r * w + c] > 0 || nms[r * w + c] < low_thresh) continue;
                for (int dr = -1; dr <= 1; dr++)
                    for (int dc = -1; dc <= 1; dc++)
                        if (edges[(r + dr) * w + (c + dc)] > 0) {
                            edges[r * w + c] = 1.0;
                            changed = 1;
                        }
            }
    }
    free(smooth); free(Gx); free(Gy); free(mag); free(dir); free(nms);
}

/* --- Hough Line Transform --- */
int hala_cv_hough_lines(const double *edges, int h, int w,
                        double rho_res, double theta_res, int threshold,
                        double *out_rho, double *out_theta, int max_lines)
{
    int n_theta = (int)(M_PI / theta_res) + 1;
    double diag = sqrt((double)(h * h + w * w));
    int n_rho = (int)(2.0 * diag / rho_res) + 1;
    int *accum = (int *)calloc((size_t)n_rho * n_theta, sizeof(int));
    if (!accum) return 0;
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            if (edges[r * w + c] < 0.5) continue;
            for (int ti = 0; ti < n_theta; ti++) {
                double theta = ti * theta_res;
                double rho = c * cos(theta) + r * sin(theta);
                int ri = (int)((rho + diag) / rho_res);
                if (ri >= 0 && ri < n_rho)
                    accum[ri * n_theta + ti]++;
            }
        }
    int count = 0;
    for (int ri = 0; ri < n_rho && count < max_lines; ri++)
        for (int ti = 0; ti < n_theta && count < max_lines; ti++) {
            if (accum[ri * n_theta + ti] < threshold) continue;
            /* local max check */
            int val = accum[ri * n_theta + ti];
            int is_max = 1;
            for (int dr = -1; dr <= 1 && is_max; dr++)
                for (int dt = -1; dt <= 1 && is_max; dt++) {
                    if (!dr && !dt) continue;
                    int rr = ri + dr, tt = ti + dt;
                    if (rr >= 0 && rr < n_rho && tt >= 0 && tt < n_theta)
                        if (accum[rr * n_theta + tt] >= val) is_max = 0;
                }
            if (is_max) {
                out_rho[count] = ri * rho_res - diag;
                out_theta[count] = ti * theta_res;
                count++;
            }
        }
    free(accum);
    return count;
}

/* --- BRIEF Descriptor --- */
void hala_cv_brief_descriptor(const double *img, int h, int w,
                              int r, int c, int patch_size,
                              unsigned int *desc, int desc_bytes)
{
    int half = patch_size / 2;
    memset(desc, 0, desc_bytes * sizeof(unsigned int));
    int bit = 0;
    hala_cv__srand((unsigned)(r * 1000 + c));
    for (int i = 0; i < desc_bytes * 32 && bit < desc_bytes * 32; i++) {
        int r1 = r + hala_cv__rand_range(-half, half + 1);
        int c1 = c + hala_cv__rand_range(-half, half + 1);
        int r2 = r + hala_cv__rand_range(-half, half + 1);
        int c2 = c + hala_cv__rand_range(-half, half + 1);
        r1 = HALA_CV_CLAMP(r1, 0, h - 1);
        c1 = HALA_CV_CLAMP(c1, 0, w - 1);
        r2 = HALA_CV_CLAMP(r2, 0, h - 1);
        c2 = HALA_CV_CLAMP(c2, 0, w - 1);
        if (img[r1 * w + c1] < img[r2 * w + c2])
            desc[bit / 32] |= (1u << (bit % 32));
        bit++;
    }
}

/* --- Hamming distance for binary descriptors --- */
int hala_cv_hamming_distance(const unsigned int *a, const unsigned int *b, int n_words)
{
    int dist = 0;
    for (int i = 0; i < n_words; i++)
        dist += hala_cv__popcount(a[i] ^ b[i]);
    return dist;
}

/* --- Brute-force descriptor matching --- */
int hala_cv_bf_match(const unsigned int *desc1, int n1,
                     const unsigned int *desc2, int n2,
                     int desc_words,
                     int *matches1, int *matches2, int max_matches,
                     double ratio_thresh)
{
    int count = 0;
    for (int i = 0; i < n1 && count < max_matches; i++) {
        int best = -1, best_dist = 999999, second_dist = 999999;
        for (int j = 0; j < n2; j++) {
            int d = hala_cv_hamming_distance(&desc1[i * desc_words],
                                             &desc2[j * desc_words], desc_words);
            if (d < best_dist) {
                second_dist = best_dist;
                best_dist = d;
                best = j;
            } else if (d < second_dist) {
                second_dist = d;
            }
        }
        if (best >= 0 && second_dist > 0 &&
            (double)best_dist / second_dist < ratio_thresh) {
            matches1[count] = i;
            matches2[count] = best;
            count++;
        }
    }
    return count;
}

/* --- RANSAC Homography --- */
static void hala_cv__compute_homography_4pt(const double *src, const double *dst,
                                            double *H)
{
    /* Build 8x9 matrix for DLT */
    double A[72];
    memset(A, 0, sizeof(A));
    for (int i = 0; i < 4; i++) {
        double sx = src[i * 2], sy = src[i * 2 + 1];
        double dx = dst[i * 2], dy = dst[i * 2 + 1];
        int row1 = 2 * i, row2 = 2 * i + 1;
        A[row1 * 9 + 0] = -sx; A[row1 * 9 + 1] = -sy; A[row1 * 9 + 2] = -1;
        A[row1 * 9 + 6] = dx * sx; A[row1 * 9 + 7] = dx * sy; A[row1 * 9 + 8] = dx;
        A[row2 * 9 + 3] = -sx; A[row2 * 9 + 4] = -sy; A[row2 * 9 + 5] = -1;
        A[row2 * 9 + 6] = dy * sx; A[row2 * 9 + 7] = dy * sy; A[row2 * 9 + 8] = dy;
    }
    double S[9], Vt[81];
    hala_cv__svd_small(A, 8, 9, NULL, S, Vt);
    /* Last row of Vt = null space */
    for (int i = 0; i < 9; i++) H[i] = Vt[8 * 9 + i];
    /* Normalize so H[8] = 1 */
    if (fabs(H[8]) > 1e-15)
        for (int i = 0; i < 9; i++) H[i] /= H[8];
}

int hala_cv_ransac_homography(const double *pts1, const double *pts2, int n_pts,
                              double *best_H, int *inlier_mask,
                              int max_iters, double reproj_thresh)
{
    if (n_pts < 4) return 0;
    int best_inliers = 0;
    double H[9];
    int indices[4];
    for (int iter = 0; iter < max_iters; iter++) {
        hala_cv__sample_indices(n_pts, 4, indices);
        double src[8], dst_pts[8];
        for (int i = 0; i < 4; i++) {
            src[i * 2] = pts1[indices[i] * 2];
            src[i * 2 + 1] = pts1[indices[i] * 2 + 1];
            dst_pts[i * 2] = pts2[indices[i] * 2];
            dst_pts[i * 2 + 1] = pts2[indices[i] * 2 + 1];
        }
        hala_cv__compute_homography_4pt(src, dst_pts, H);
        int inliers = 0;
        for (int i = 0; i < n_pts; i++) {
            double x = pts1[i * 2], y = pts1[i * 2 + 1];
            double w_h = H[6] * x + H[7] * y + H[8];
            if (fabs(w_h) < 1e-15) continue;
            double px = (H[0] * x + H[1] * y + H[2]) / w_h;
            double py = (H[3] * x + H[4] * y + H[5]) / w_h;
            double dx = px - pts2[i * 2], dy = py - pts2[i * 2 + 1];
            if (dx * dx + dy * dy < reproj_thresh * reproj_thresh)
                inliers++;
        }
        if (inliers > best_inliers) {
            best_inliers = inliers;
            memcpy(best_H, H, 9 * sizeof(double));
        }
    }
    /* Mark inliers */
    if (inlier_mask) {
        for (int i = 0; i < n_pts; i++) {
            double x = pts1[i * 2], y = pts1[i * 2 + 1];
            double w_h = best_H[6] * x + best_H[7] * y + best_H[8];
            if (fabs(w_h) < 1e-15) { inlier_mask[i] = 0; continue; }
            double px = (best_H[0] * x + best_H[1] * y + best_H[2]) / w_h;
            double py = (best_H[3] * x + best_H[4] * y + best_H[5]) / w_h;
            double dx = px - pts2[i * 2], dy = py - pts2[i * 2 + 1];
            inlier_mask[i] = (dx * dx + dy * dy < reproj_thresh * reproj_thresh) ? 1 : 0;
        }
    }
    return best_inliers;
}

/* ================================================================
 *  SECTION 3: Optical Flow
 * ================================================================ */

/* --- Lucas-Kanade Optical Flow (sparse, single level) --- */
void hala_cv_lk_optical_flow(const double *img1, const double *img2,
                             int h, int w,
                             const double *pts_x, const double *pts_y, int n_pts,
                             double *out_dx, double *out_dy, int *status,
                             int win_size, int max_iters, double epsilon)
{
    int half = win_size / 2;
    double *Ix = (double *)malloc((size_t)h * w * sizeof(double));
    double *Iy = (double *)malloc((size_t)h * w * sizeof(double));
    double *It = (double *)malloc((size_t)h * w * sizeof(double));
    if (!Ix || !Iy || !It) { free(Ix); free(Iy); free(It); return; }
    hala_cv__sobel_x_norm(img1, h, w, Ix);
    hala_cv__sobel_y_norm(img1, h, w, Iy);
    for (int i = 0; i < h * w; i++) It[i] = img2[i] - img1[i];

    for (int p = 0; p < n_pts; p++) {
        int cx = (int)(pts_x[p] + 0.5);
        int cy = (int)(pts_y[p] + 0.5);
        if (cx < half || cx >= w - half || cy < half || cy >= h - half) {
            out_dx[p] = 0; out_dy[p] = 0;
            if (status) status[p] = 0;
            continue;
        }
        double A[4] = {0, 0, 0, 0};
        double b[2] = {0, 0};
        for (int dr = -half; dr <= half; dr++)
            for (int dc = -half; dc <= half; dc++) {
                int idx = (cy + dr) * w + (cx + dc);
                double ix = Ix[idx], iy = Iy[idx], it = It[idx];
                A[0] += ix * ix; A[1] += ix * iy;
                A[2] += ix * iy; A[3] += iy * iy;
                b[0] += -ix * it; b[1] += -iy * it;
            }
        double flow[2];
        if (hala_cv__solve2x2(A, b, flow)) {
            out_dx[p] = flow[0];
            out_dy[p] = flow[1];
            if (status) status[p] = 1;
        } else {
            out_dx[p] = 0; out_dy[p] = 0;
            if (status) status[p] = 0;
        }
    }
    free(Ix); free(Iy); free(It);
}

/* --- Pyramidal Lucas-Kanade --- */
void hala_cv_lk_pyramid(const double *img1, const double *img2,
                        int h, int w, int n_levels,
                        const double *pts_x, const double *pts_y, int n_pts,
                        double *out_dx, double *out_dy, int *status,
                        int win_size, int max_iters, double epsilon)
{
    if (n_levels < 1) n_levels = 1;
    if (n_levels > 6) n_levels = 6;

    /* Build pyramids */
    double **pyr1 = (double **)malloc(n_levels * sizeof(double *));
    double **pyr2 = (double **)malloc(n_levels * sizeof(double *));
    int *pyr_h = (int *)malloc(n_levels * sizeof(int));
    int *pyr_w = (int *)malloc(n_levels * sizeof(int));
    if (!pyr1 || !pyr2 || !pyr_h || !pyr_w) {
        free(pyr1); free(pyr2); free(pyr_h); free(pyr_w); return;
    }
    pyr_h[0] = h; pyr_w[0] = w;
    pyr1[0] = (double *)malloc((size_t)h * w * sizeof(double));
    pyr2[0] = (double *)malloc((size_t)h * w * sizeof(double));
    if (pyr1[0]) memcpy(pyr1[0], img1, (size_t)h * w * sizeof(double));
    if (pyr2[0]) memcpy(pyr2[0], img2, (size_t)h * w * sizeof(double));
    for (int lv = 1; lv < n_levels; lv++) {
        pyr_h[lv] = pyr_h[lv - 1] / 2;
        pyr_w[lv] = pyr_w[lv - 1] / 2;
        if (pyr_h[lv] < 2) pyr_h[lv] = 2;
        if (pyr_w[lv] < 2) pyr_w[lv] = 2;
        pyr1[lv] = (double *)malloc((size_t)pyr_h[lv] * pyr_w[lv] * sizeof(double));
        pyr2[lv] = (double *)malloc((size_t)pyr_h[lv] * pyr_w[lv] * sizeof(double));
        if (pyr1[lv])
            hala_cv__resize_bilinear(pyr1[lv - 1], pyr_h[lv - 1], pyr_w[lv - 1],
                                     pyr1[lv], pyr_h[lv], pyr_w[lv]);
        if (pyr2[lv])
            hala_cv__resize_bilinear(pyr2[lv - 1], pyr_h[lv - 1], pyr_w[lv - 1],
                                     pyr2[lv], pyr_h[lv], pyr_w[lv]);
    }

    /* Initialize flow to zero */
    for (int i = 0; i < n_pts; i++) { out_dx[i] = 0; out_dy[i] = 0; }

    /* Coarse to fine */
    double *tmp_px = (double *)malloc(n_pts * sizeof(double));
    double *tmp_py = (double *)malloc(n_pts * sizeof(double));
    double *tmp_dx = (double *)malloc(n_pts * sizeof(double));
    double *tmp_dy = (double *)malloc(n_pts * sizeof(double));
    int *tmp_st = (int *)malloc(n_pts * sizeof(int));
    if (!tmp_px || !tmp_py || !tmp_dx || !tmp_dy || !tmp_st) goto cleanup;

    for (int lv = n_levels - 1; lv >= 0; lv--) {
        double scale = 1.0;
        for (int i = 0; i < lv; i++) scale *= 0.5;
        for (int i = 0; i < n_pts; i++) {
            tmp_px[i] = pts_x[i] * scale;
            tmp_py[i] = pts_y[i] * scale;
        }
        hala_cv_lk_optical_flow(pyr1[lv], pyr2[lv], pyr_h[lv], pyr_w[lv],
                                tmp_px, tmp_py, n_pts,
                                tmp_dx, tmp_dy, tmp_st,
                                win_size, max_iters, epsilon);
        for (int i = 0; i < n_pts; i++) {
            out_dx[i] = (out_dx[i] + tmp_dx[i]) * (lv > 0 ? 2.0 : 1.0);
            out_dy[i] = (out_dy[i] + tmp_dy[i]) * (lv > 0 ? 2.0 : 1.0);
            if (status && !tmp_st[i]) status[i] = 0;
        }
    }

cleanup:
    for (int lv = 0; lv < n_levels; lv++) {
        free(pyr1[lv]); free(pyr2[lv]);
    }
    free(pyr1); free(pyr2); free(pyr_h); free(pyr_w);
    free(tmp_px); free(tmp_py); free(tmp_dx); free(tmp_dy); free(tmp_st);
}

/* --- Horn-Schunck Dense Optical Flow --- */
void hala_cv_horn_schunck(const double *img1, const double *img2,
                          int h, int w, double alpha, int max_iters,
                          double *flow_u, double *flow_v)
{
    size_t n = (size_t)h * w;
    double *Ix = (double *)malloc(n * sizeof(double));
    double *Iy = (double *)malloc(n * sizeof(double));
    double *It = (double *)malloc(n * sizeof(double));
    if (!Ix || !Iy || !It) { free(Ix); free(Iy); free(It); return; }
    hala_cv__sobel_x_norm(img1, h, w, Ix);
    hala_cv__sobel_y_norm(img1, h, w, Iy);
    for (size_t i = 0; i < n; i++) It[i] = img2[i] - img1[i];
    memset(flow_u, 0, n * sizeof(double));
    memset(flow_v, 0, n * sizeof(double));
    double alpha2 = alpha * alpha;
    for (int iter = 0; iter < max_iters; iter++) {
        for (int r = 1; r < h - 1; r++)
            for (int c = 1; c < w - 1; c++) {
                int idx = r * w + c;
                double u_avg = (flow_u[idx - 1] + flow_u[idx + 1] +
                                flow_u[idx - w] + flow_u[idx + w]) / 4.0;
                double v_avg = (flow_v[idx - 1] + flow_v[idx + 1] +
                                flow_v[idx - w] + flow_v[idx + w]) / 4.0;
                double ix = Ix[idx], iy = Iy[idx], it = It[idx];
                double denom = alpha2 + ix * ix + iy * iy;
                double p = (ix * u_avg + iy * v_avg + it) / denom;
                flow_u[idx] = u_avg - ix * p;
                flow_v[idx] = v_avg - iy * p;
            }
    }
    free(Ix); free(Iy); free(It);
}

/* ================================================================
 *  SECTION 4: Stereo Vision
 * ================================================================ */

/* --- Block Matching Stereo Disparity --- */
void hala_cv_stereo_bm(const double *left, const double *right,
                       int h, int w, int block_size, int max_disparity,
                       double *disparity)
{
    int half = block_size / 2;
    memset(disparity, 0, (size_t)h * w * sizeof(double));
    for (int r = half; r < h - half; r++)
        for (int c = half + max_disparity; c < w - half; c++) {
            double best_cost = DBL_MAX;
            int best_d = 0;
            for (int d = 0; d < max_disparity; d++) {
                double cost = 0;
                for (int dr = -half; dr <= half; dr++)
                    for (int dc = -half; dc <= half; dc++) {
                        double diff = left[(r + dr) * w + (c + dc)]
                                    - right[(r + dr) * w + (c + dc - d)];
                        cost += diff * diff;
                    }
                if (cost < best_cost) {
                    best_cost = cost;
                    best_d = d;
                }
            }
            disparity[r * w + c] = (double)best_d;
        }
}

/* --- Semi-Global Block Matching (simplified 4-path) --- */
void hala_cv_stereo_sgbm(const double *left, const double *right,
                         int h, int w, int block_size, int max_disparity,
                         double P1, double P2, double *disparity)
{
    int half = block_size / 2;
    size_t vol_size = (size_t)h * w * max_disparity;
    double *cost = (double *)malloc(vol_size * sizeof(double));
    double *aggr = (double *)calloc(vol_size, sizeof(double));
    if (!cost || !aggr) { free(cost); free(aggr); return; }

    /* Compute raw matching cost (SAD) */
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++)
            for (int d = 0; d < max_disparity; d++) {
                double sad = 0;
                for (int dr = -half; dr <= half; dr++)
                    for (int dc = -half; dc <= half; dc++) {
                        int rr = HALA_CV_CLAMP(r + dr, 0, h - 1);
                        int cc = HALA_CV_CLAMP(c + dc, 0, w - 1);
                        int cc2 = HALA_CV_CLAMP(c + dc - d, 0, w - 1);
                        sad += fabs(left[rr * w + cc] - right[rr * w + cc2]);
                    }
                cost[(r * w + c) * max_disparity + d] = sad;
            }

    /* Aggregate along 4 directions: left-right, right-left, top-bottom, bottom-top */
    double *Lr = (double *)calloc(max_disparity, sizeof(double));
    double *Lr_prev = (double *)calloc(max_disparity, sizeof(double));
    if (!Lr || !Lr_prev) { free(cost); free(aggr); free(Lr); free(Lr_prev); return; }

    /* Direction: left to right */
    for (int r = 0; r < h; r++) {
        for (int d = 0; d < max_disparity; d++) Lr_prev[d] = cost[(r * w) * max_disparity + d];
        for (int d = 0; d < max_disparity; d++) aggr[(r * w) * max_disparity + d] += Lr_prev[d];
        for (int c = 1; c < w; c++) {
            double min_prev = DBL_MAX;
            for (int d = 0; d < max_disparity; d++)
                if (Lr_prev[d] < min_prev) min_prev = Lr_prev[d];
            for (int d = 0; d < max_disparity; d++) {
                double v0 = Lr_prev[d];
                double v1 = (d > 0) ? Lr_prev[d - 1] + P1 : DBL_MAX;
                double v2 = (d < max_disparity - 1) ? Lr_prev[d + 1] + P1 : DBL_MAX;
                double v3 = min_prev + P2;
                double best = HALA_CV_MIN(HALA_CV_MIN(v0, v1), HALA_CV_MIN(v2, v3));
                Lr[d] = cost[(r * w + c) * max_disparity + d] + best - min_prev;
            }
            for (int d = 0; d < max_disparity; d++) {
                aggr[(r * w + c) * max_disparity + d] += Lr[d];
                Lr_prev[d] = Lr[d];
            }
        }
    }

    /* Direction: right to left */
    for (int r = 0; r < h; r++) {
        for (int d = 0; d < max_disparity; d++) Lr_prev[d] = cost[(r * w + w - 1) * max_disparity + d];
        for (int d = 0; d < max_disparity; d++) aggr[(r * w + w - 1) * max_disparity + d] += Lr_prev[d];
        for (int c = w - 2; c >= 0; c--) {
            double min_prev = DBL_MAX;
            for (int d = 0; d < max_disparity; d++)
                if (Lr_prev[d] < min_prev) min_prev = Lr_prev[d];
            for (int d = 0; d < max_disparity; d++) {
                double v0 = Lr_prev[d];
                double v1 = (d > 0) ? Lr_prev[d - 1] + P1 : DBL_MAX;
                double v2 = (d < max_disparity - 1) ? Lr_prev[d + 1] + P1 : DBL_MAX;
                double v3 = min_prev + P2;
                double best = HALA_CV_MIN(HALA_CV_MIN(v0, v1), HALA_CV_MIN(v2, v3));
                Lr[d] = cost[(r * w + c) * max_disparity + d] + best - min_prev;
            }
            for (int d = 0; d < max_disparity; d++) {
                aggr[(r * w + c) * max_disparity + d] += Lr[d];
                Lr_prev[d] = Lr[d];
            }
        }
    }

    /* Direction: top to bottom */
    for (int c = 0; c < w; c++) {
        for (int d = 0; d < max_disparity; d++) Lr_prev[d] = cost[c * max_disparity + d];
        for (int d = 0; d < max_disparity; d++) aggr[c * max_disparity + d] += Lr_prev[d];
        for (int r = 1; r < h; r++) {
            double min_prev = DBL_MAX;
            for (int d = 0; d < max_disparity; d++)
                if (Lr_prev[d] < min_prev) min_prev = Lr_prev[d];
            for (int d = 0; d < max_disparity; d++) {
                double v0 = Lr_prev[d];
                double v1 = (d > 0) ? Lr_prev[d - 1] + P1 : DBL_MAX;
                double v2 = (d < max_disparity - 1) ? Lr_prev[d + 1] + P1 : DBL_MAX;
                double v3 = min_prev + P2;
                double best = HALA_CV_MIN(HALA_CV_MIN(v0, v1), HALA_CV_MIN(v2, v3));
                Lr[d] = cost[(r * w + c) * max_disparity + d] + best - min_prev;
            }
            for (int d = 0; d < max_disparity; d++) {
                aggr[(r * w + c) * max_disparity + d] += Lr[d];
                Lr_prev[d] = Lr[d];
            }
        }
    }

    /* Direction: bottom to top */
    for (int c = 0; c < w; c++) {
        for (int d = 0; d < max_disparity; d++) Lr_prev[d] = cost[((h - 1) * w + c) * max_disparity + d];
        for (int d = 0; d < max_disparity; d++) aggr[((h - 1) * w + c) * max_disparity + d] += Lr_prev[d];
        for (int r = h - 2; r >= 0; r--) {
            double min_prev = DBL_MAX;
            for (int d = 0; d < max_disparity; d++)
                if (Lr_prev[d] < min_prev) min_prev = Lr_prev[d];
            for (int d = 0; d < max_disparity; d++) {
                double v0 = Lr_prev[d];
                double v1 = (d > 0) ? Lr_prev[d - 1] + P1 : DBL_MAX;
                double v2 = (d < max_disparity - 1) ? Lr_prev[d + 1] + P1 : DBL_MAX;
                double v3 = min_prev + P2;
                double best = HALA_CV_MIN(HALA_CV_MIN(v0, v1), HALA_CV_MIN(v2, v3));
                Lr[d] = cost[(r * w + c) * max_disparity + d] + best - min_prev;
            }
            for (int d = 0; d < max_disparity; d++) {
                aggr[(r * w + c) * max_disparity + d] += Lr[d];
                Lr_prev[d] = Lr[d];
            }
        }
    }

    /* Winner-take-all */
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            double best_cost = DBL_MAX;
            int best_d = 0;
            for (int d = 0; d < max_disparity; d++) {
                double v = aggr[(r * w + c) * max_disparity + d];
                if (v < best_cost) { best_cost = v; best_d = d; }
            }
            disparity[r * w + c] = (double)best_d;
        }

    free(cost); free(aggr); free(Lr); free(Lr_prev);
}

/* --- Disparity to Depth --- */
void hala_cv_disparity_to_depth(const double *disparity, int h, int w,
                                double focal_length, double baseline,
                                double *depth)
{
    for (int i = 0; i < h * w; i++)
        depth[i] = (disparity[i] > 0.5) ? (focal_length * baseline) / disparity[i] : 0.0;
}

/* --- Triangulate Points --- */
void hala_cv_triangulate(const double *P1, const double *P2,
                         const double *pts1, const double *pts2, int n_pts,
                         double *pts3d)
{
    for (int i = 0; i < n_pts; i++) {
        double x1 = pts1[i * 2], y1 = pts1[i * 2 + 1];
        double x2 = pts2[i * 2], y2 = pts2[i * 2 + 1];
        /* Build 4x4 system: A * [X Y Z W]^T = 0 */
        double A[16];
        for (int j = 0; j < 4; j++) {
            A[0 * 4 + j] = x1 * P1[2 * 4 + j] - P1[0 * 4 + j];
            A[1 * 4 + j] = y1 * P1[2 * 4 + j] - P1[1 * 4 + j];
            A[2 * 4 + j] = x2 * P2[2 * 4 + j] - P2[0 * 4 + j];
            A[3 * 4 + j] = y2 * P2[2 * 4 + j] - P2[1 * 4 + j];
        }
        double S[4], Vt[16];
        hala_cv__svd_small(A, 4, 4, NULL, S, Vt);
        double W = Vt[3 * 4 + 3];
        if (fabs(W) > 1e-15) {
            pts3d[i * 3 + 0] = Vt[3 * 4 + 0] / W;
            pts3d[i * 3 + 1] = Vt[3 * 4 + 1] / W;
            pts3d[i * 3 + 2] = Vt[3 * 4 + 2] / W;
        } else {
            pts3d[i * 3 + 0] = pts3d[i * 3 + 1] = pts3d[i * 3 + 2] = 0;
        }
    }
}

/* --- Fundamental Matrix (8-point algorithm) --- */
int hala_cv_fundamental_matrix(const double *pts1, const double *pts2, int n_pts,
                               double *F)
{
    if (n_pts < 8) return 0;
    /* Normalize points */
    double mx1 = 0, my1 = 0, mx2 = 0, my2 = 0;
    for (int i = 0; i < n_pts; i++) {
        mx1 += pts1[i * 2]; my1 += pts1[i * 2 + 1];
        mx2 += pts2[i * 2]; my2 += pts2[i * 2 + 1];
    }
    mx1 /= n_pts; my1 /= n_pts; mx2 /= n_pts; my2 /= n_pts;
    double s1 = 0, s2 = 0;
    for (int i = 0; i < n_pts; i++) {
        double dx1 = pts1[i * 2] - mx1, dy1 = pts1[i * 2 + 1] - my1;
        double dx2 = pts2[i * 2] - mx2, dy2 = pts2[i * 2 + 1] - my2;
        s1 += sqrt(dx1 * dx1 + dy1 * dy1);
        s2 += sqrt(dx2 * dx2 + dy2 * dy2);
    }
    s1 = n_pts * sqrt(2.0) / (s1 + 1e-15);
    s2 = n_pts * sqrt(2.0) / (s2 + 1e-15);
    double T1[9] = {s1, 0, -s1*mx1, 0, s1, -s1*my1, 0, 0, 1};
    double T2[9] = {s2, 0, -s2*mx2, 0, s2, -s2*my2, 0, 0, 1};

    /* Build A matrix (n x 9) */
    int m = n_pts;
    double *A = (double *)malloc((size_t)m * 9 * sizeof(double));
    if (!A) return 0;
    for (int i = 0; i < m; i++) {
        double x1 = s1 * (pts1[i * 2] - mx1);
        double y1 = s1 * (pts1[i * 2 + 1] - my1);
        double x2 = s2 * (pts2[i * 2] - mx2);
        double y2 = s2 * (pts2[i * 2 + 1] - my2);
        A[i * 9 + 0] = x2 * x1; A[i * 9 + 1] = x2 * y1; A[i * 9 + 2] = x2;
        A[i * 9 + 3] = y2 * x1; A[i * 9 + 4] = y2 * y1; A[i * 9 + 5] = y2;
        A[i * 9 + 6] = x1;      A[i * 9 + 7] = y1;      A[i * 9 + 8] = 1;
    }
    double S[9], Vt[81];
    hala_cv__svd_small(A, m, 9, NULL, S, Vt);
    free(A);

    /* F_norm = last row of Vt reshaped to 3x3 */
    double Fn[9];
    for (int i = 0; i < 9; i++) Fn[i] = Vt[8 * 9 + i];

    /* Enforce rank-2 constraint: SVD of Fn, zero smallest singular value */
    double Uf[9], Sf[3], Vft[9];
    hala_cv__svd_small(Fn, 3, 3, Uf, Sf, Vft);
    Sf[2] = 0;
    /* Reconstruct: Fn = Uf * diag(Sf) * Vft */
    double diag_s[9] = {Sf[0],0,0, 0,Sf[1],0, 0,0,0};
    double tmp[9], tmp2[9];
    hala_cv__mat3_mul(Uf, diag_s, tmp);
    hala_cv__mat3_mul(tmp, Vft, Fn);

    /* Denormalize: F = T2^T * Fn * T1 */
    double T2t[9];
    hala_cv__mat3_transpose(T2, T2t);
    hala_cv__mat3_mul(T2t, Fn, tmp);
    hala_cv__mat3_mul(tmp, T1, F);

    /* Normalize so ||F|| = 1 */
    double norm = 0;
    for (int i = 0; i < 9; i++) norm += F[i] * F[i];
    norm = sqrt(norm);
    if (norm > 1e-15)
        for (int i = 0; i < 9; i++) F[i] /= norm;
    return 1;
}

/* --- Essential Matrix from F and K --- */
void hala_cv_essential_from_f(const double *F, const double *K, double *E)
{
    double Kt[9], tmp[9];
    hala_cv__mat3_transpose(K, Kt);
    hala_cv__mat3_mul(Kt, F, tmp);
    hala_cv__mat3_mul(tmp, K, E);
}

/* ================================================================
 *  SECTION 5: Object Tracking
 * ================================================================ */

/* --- Mean Shift Tracking --- */
void hala_cv_mean_shift(const double *img, int h, int w,
                        int *x, int *y, int *bw, int *bh,
                        int max_iters, double epsilon)
{
    for (int iter = 0; iter < max_iters; iter++) {
        double sum_w = 0, sum_x = 0, sum_y = 0;
        int x0 = *x, y0 = *y, hw = *bw / 2, hh = *bh / 2;
        for (int r = y0 - hh; r <= y0 + hh; r++)
            for (int c = x0 - hw; c <= x0 + hw; c++) {
                if (r < 0 || r >= h || c < 0 || c >= w) continue;
                double weight = img[r * w + c];
                sum_w += weight;
                sum_x += c * weight;
                sum_y += r * weight;
            }
        if (sum_w < 1e-10) break;
        int nx = (int)(sum_x / sum_w + 0.5);
        int ny = (int)(sum_y / sum_w + 0.5);
        double dx = (double)(nx - *x), dy = (double)(ny - *y);
        *x = nx; *y = ny;
        if (dx * dx + dy * dy < epsilon * epsilon) break;
    }
}

/* --- CamShift Tracking --- */
void hala_cv_cam_shift(const double *img, int h, int w,
                       int *x, int *y, int *bw, int *bh,
                       double *angle, int max_iters, double epsilon)
{
    for (int iter = 0; iter < max_iters; iter++) {
        double m00 = 0, m10 = 0, m01 = 0, m20 = 0, m02 = 0, m11 = 0;
        int x0 = *x, y0 = *y, hw = *bw / 2, hh = *bh / 2;
        for (int r = y0 - hh; r <= y0 + hh; r++)
            for (int c = x0 - hw; c <= x0 + hw; c++) {
                if (r < 0 || r >= h || c < 0 || c >= w) continue;
                double val = img[r * w + c];
                m00 += val;
                m10 += c * val;
                m01 += r * val;
                m20 += c * c * val;
                m02 += r * r * val;
                m11 += c * r * val;
            }
        if (m00 < 1e-10) break;
        int nx = (int)(m10 / m00 + 0.5);
        int ny = (int)(m01 / m00 + 0.5);
        double dx = (double)(nx - *x), dy = (double)(ny - *y);
        *x = nx; *y = ny;
        double a = m20 / m00 - (m10 / m00) * (m10 / m00);
        double b = 2.0 * (m11 / m00 - (m10 / m00) * (m01 / m00));
        double c_m = m02 / m00 - (m01 / m00) * (m01 / m00);
        double s = sqrt(m00);
        *bw = (int)(s * 1.2 + 0.5);
        *bh = (int)(s * 1.2 + 0.5);
        if (*bw < 4) *bw = 4;
        if (*bh < 4) *bh = 4;
        if (angle) *angle = 0.5 * atan2(b, a - c_m) * 180.0 / M_PI;
        if (dx * dx + dy * dy < epsilon * epsilon) break;
    }
}

/* --- Kalman Filter (2D position + velocity) --- */
typedef struct {
    double x[4];     /* state: [px, py, vx, vy] */
    double P[16];    /* 4x4 covariance */
    double Q[16];    /* process noise */
    double R[4];     /* 2x2 measurement noise */
} HalaCvKalman2D;

void hala_cv_kalman2d_init(HalaCvKalman2D *kf,
                           double px, double py, double vx, double vy,
                           double process_noise, double meas_noise)
{
    memset(kf, 0, sizeof(*kf));
    kf->x[0] = px; kf->x[1] = py; kf->x[2] = vx; kf->x[3] = vy;
    for (int i = 0; i < 4; i++) kf->P[i * 4 + i] = 1.0;
    for (int i = 0; i < 4; i++) kf->Q[i * 4 + i] = process_noise;
    kf->R[0] = meas_noise; kf->R[3] = meas_noise;
}

void hala_cv_kalman2d_predict(HalaCvKalman2D *kf, double dt)
{
    double F[16] = {1,0,dt,0, 0,1,0,dt, 0,0,1,0, 0,0,0,1};
    double new_x[4] = {0};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            new_x[i] += F[i * 4 + j] * kf->x[j];
    memcpy(kf->x, new_x, sizeof(new_x));
    double FP[16] = {0}, FPFT[16] = {0};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++)
                FP[i * 4 + j] += F[i * 4 + k] * kf->P[k * 4 + j];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++)
                FPFT[i * 4 + j] += FP[i * 4 + k] * F[j * 4 + k];
    for (int i = 0; i < 16; i++) kf->P[i] = FPFT[i] + kf->Q[i];
}

void hala_cv_kalman2d_update(HalaCvKalman2D *kf, double mx, double my)
{
    double y[2] = {mx - kf->x[0], my - kf->x[1]};
    double S[4] = {kf->P[0] + kf->R[0], kf->P[1],
                   kf->P[4], kf->P[5] + kf->R[3]};
    double det = S[0] * S[3] - S[1] * S[2];
    if (fabs(det) < 1e-15) return;
    double Si[4] = {S[3]/det, -S[1]/det, -S[2]/det, S[0]/det};
    double PHt[8];
    for (int i = 0; i < 4; i++) {
        PHt[i * 2 + 0] = kf->P[i * 4 + 0];
        PHt[i * 2 + 1] = kf->P[i * 4 + 1];
    }
    double K[8] = {0};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 2; j++)
            for (int k = 0; k < 2; k++)
                K[i * 2 + j] += PHt[i * 2 + k] * Si[k * 2 + j];
    for (int i = 0; i < 4; i++)
        kf->x[i] += K[i * 2 + 0] * y[0] + K[i * 2 + 1] * y[1];
    double KH[16] = {0};
    for (int i = 0; i < 4; i++) {
        KH[i * 4 + 0] = K[i * 2 + 0];
        KH[i * 4 + 1] = K[i * 2 + 1];
    }
    double newP[16];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            double ij = (i == j) ? 1.0 : 0.0;
            double s = 0;
            for (int k = 0; k < 4; k++)
                s += (ij - KH[i * 4 + k]) * kf->P[k * 4 + j];
            newP[i * 4 + j] = s;
        }
    memcpy(kf->P, newP, sizeof(newP));
}

/* --- Particle Filter (2D) --- */
typedef struct {
    double *particles_x;
    double *particles_y;
    double *weights;
    int n_particles;
} HalaCvParticleFilter2D;

void hala_cv_pf2d_init(HalaCvParticleFilter2D *pf, int n_particles,
                       double cx, double cy, double spread)
{
    pf->n_particles = n_particles;
    pf->particles_x = (double *)malloc(n_particles * sizeof(double));
    pf->particles_y = (double *)malloc(n_particles * sizeof(double));
    pf->weights = (double *)malloc(n_particles * sizeof(double));
    if (!pf->particles_x || !pf->particles_y || !pf->weights) return;
    for (int i = 0; i < n_particles; i++) {
        pf->particles_x[i] = cx + hala_cv__rand_gauss() * spread;
        pf->particles_y[i] = cy + hala_cv__rand_gauss() * spread;
        pf->weights[i] = 1.0 / n_particles;
    }
}

void hala_cv_pf2d_predict(HalaCvParticleFilter2D *pf, double noise_std)
{
    for (int i = 0; i < pf->n_particles; i++) {
        pf->particles_x[i] += hala_cv__rand_gauss() * noise_std;
        pf->particles_y[i] += hala_cv__rand_gauss() * noise_std;
    }
}

void hala_cv_pf2d_update(HalaCvParticleFilter2D *pf,
                         double meas_x, double meas_y, double meas_std)
{
    double sum = 0;
    for (int i = 0; i < pf->n_particles; i++) {
        double dx = pf->particles_x[i] - meas_x;
        double dy = pf->particles_y[i] - meas_y;
        double dist2 = dx * dx + dy * dy;
        pf->weights[i] = exp(-dist2 / (2.0 * meas_std * meas_std));
        sum += pf->weights[i];
    }
    if (sum > 1e-15)
        for (int i = 0; i < pf->n_particles; i++) pf->weights[i] /= sum;
}

void hala_cv_pf2d_resample(HalaCvParticleFilter2D *pf)
{
    int n = pf->n_particles;
    double *cum = (double *)malloc(n * sizeof(double));
    double *nx = (double *)malloc(n * sizeof(double));
    double *ny = (double *)malloc(n * sizeof(double));
    if (!cum || !nx || !ny) { free(cum); free(nx); free(ny); return; }
    cum[0] = pf->weights[0];
    for (int i = 1; i < n; i++) cum[i] = cum[i - 1] + pf->weights[i];
    for (int i = 0; i < n; i++) {
        double r = hala_cv__rand_double();
        int lo = 0, hi = n - 1;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (cum[mid] < r) lo = mid + 1; else hi = mid;
        }
        nx[i] = pf->particles_x[lo];
        ny[i] = pf->particles_y[lo];
    }
    memcpy(pf->particles_x, nx, n * sizeof(double));
    memcpy(pf->particles_y, ny, n * sizeof(double));
    for (int i = 0; i < n; i++) pf->weights[i] = 1.0 / n;
    free(cum); free(nx); free(ny);
}

void hala_cv_pf2d_estimate(const HalaCvParticleFilter2D *pf,
                           double *est_x, double *est_y)
{
    double sx = 0, sy = 0;
    for (int i = 0; i < pf->n_particles; i++) {
        sx += pf->weights[i] * pf->particles_x[i];
        sy += pf->weights[i] * pf->particles_y[i];
    }
    *est_x = sx; *est_y = sy;
}

void hala_cv_pf2d_free(HalaCvParticleFilter2D *pf)
{
    free(pf->particles_x); free(pf->particles_y); free(pf->weights);
    pf->particles_x = pf->particles_y = pf->weights = NULL;
}

/* ================================================================
 *  SECTION 6: Camera Calibration
 * ================================================================ */

/* --- Estimate Homography (DLT, >= 4 point pairs) --- */
int hala_cv_estimate_homography(const double *src, const double *dst, int n,
                                double *H)
{
    if (n < 4) return 0;
    int m = 2 * n;
    double *A = (double *)calloc((size_t)m * 9, sizeof(double));
    if (!A) return 0;
    for (int i = 0; i < n; i++) {
        double sx = src[i * 2], sy = src[i * 2 + 1];
        double dx = dst[i * 2], dy = dst[i * 2 + 1];
        int r1 = 2 * i, r2 = 2 * i + 1;
        A[r1 * 9 + 0] = -sx; A[r1 * 9 + 1] = -sy; A[r1 * 9 + 2] = -1;
        A[r1 * 9 + 6] = dx * sx; A[r1 * 9 + 7] = dx * sy; A[r1 * 9 + 8] = dx;
        A[r2 * 9 + 3] = -sx; A[r2 * 9 + 4] = -sy; A[r2 * 9 + 5] = -1;
        A[r2 * 9 + 6] = dy * sx; A[r2 * 9 + 7] = dy * sy; A[r2 * 9 + 8] = dy;
    }
    double S[9], Vt[81];
    hala_cv__svd_small(A, m, 9, NULL, S, Vt);
    free(A);
    for (int i = 0; i < 9; i++) H[i] = Vt[8 * 9 + i];
    if (fabs(H[8]) > 1e-15)
        for (int i = 0; i < 9; i++) H[i] /= H[8];
    return 1;
}

/* --- Zhang's Camera Calibration (simplified) ---
 * Given n_views homographies (each 3x3), estimate intrinsic matrix K.
 * Uses the constraints from Zhang's method on the image of the absolute conic.
 */
int hala_cv_calibrate_zhang(const double *homographies, int n_views, double *K)
{
    if (n_views < 3) return 0;
    /* Build V matrix: each homography gives 2 equations on B = K^-T * K^-1 */
    /* B is symmetric 3x3 with 6 unknowns: b = [B11 B12 B22 B13 B23 B33] */
    int m = 2 * n_views;
    double *V = (double *)calloc((size_t)m * 6, sizeof(double));
    if (!V) return 0;

    for (int v = 0; v < n_views; v++) {
        const double *H = &homographies[v * 9];
        /* v_ij = [h1i*h1j, h1i*h2j+h2i*h1j, h2i*h2j, h3i*h1j+h1i*h3j, h3i*h2j+h2i*h3j, h3i*h3j] */
        double h1[3] = {H[0], H[3], H[6]};
        double h2[3] = {H[1], H[4], H[7]};

        double v12[6], v11[6], v22[6];
        v12[0] = h1[0]*h2[0];
        v12[1] = h1[0]*h2[1] + h1[1]*h2[0];
        v12[2] = h1[1]*h2[1];
        v12[3] = h1[2]*h2[0] + h1[0]*h2[2];
        v12[4] = h1[2]*h2[1] + h1[1]*h2[2];
        v12[5] = h1[2]*h2[2];

        v11[0] = h1[0]*h1[0];
        v11[1] = h1[0]*h1[1] + h1[1]*h1[0];
        v11[2] = h1[1]*h1[1];
        v11[3] = h1[2]*h1[0] + h1[0]*h1[2];
        v11[4] = h1[2]*h1[1] + h1[1]*h1[2];
        v11[5] = h1[2]*h1[2];

        v22[0] = h2[0]*h2[0];
        v22[1] = h2[0]*h2[1] + h2[1]*h2[0];
        v22[2] = h2[1]*h2[1];
        v22[3] = h2[2]*h2[0] + h2[0]*h2[2];
        v22[4] = h2[2]*h2[1] + h2[1]*h2[2];
        v22[5] = h2[2]*h2[2];

        for (int j = 0; j < 6; j++) {
            V[(2 * v) * 6 + j] = v12[j];
            V[(2 * v + 1) * 6 + j] = v11[j] - v22[j];
        }
    }

    double Sv[6], Vtv[36];
    hala_cv__svd_small(V, m, 6, NULL, Sv, Vtv);
    free(V);

    /* b = last row of Vt */
    double b[6];
    for (int i = 0; i < 6; i++) b[i] = Vtv[5 * 6 + i];

    /* B = [b0 b1 b3; b1 b2 b4; b3 b4 b5] */
    /* Extract intrinsics from B via Cholesky-like decomposition */
    double B11 = b[0], B12 = b[1], B22 = b[2];
    double B13 = b[3], B23 = b[4], B33 = b[5];

    double v0 = (B12 * B13 - B11 * B23) / (B11 * B22 - B12 * B12);
    double lambda = B33 - (B13 * B13 + v0 * (B12 * B13 - B11 * B23)) / B11;
    if (lambda < 0 || B11 < 1e-15) {
        /* Fallback: identity */
        memset(K, 0, 9 * sizeof(double));
        K[0] = K[4] = K[8] = 1.0;
        return 0;
    }
    double alpha = sqrt(lambda / B11);
    double beta = sqrt(lambda * B11 / (B11 * B22 - B12 * B12));
    double gamma = -B12 * alpha * alpha * beta / lambda;
    double u0 = gamma * v0 / beta - B13 * alpha * alpha / lambda;

    memset(K, 0, 9 * sizeof(double));
    K[0] = alpha; K[1] = gamma; K[2] = u0;
    K[4] = beta;  K[5] = v0;
    K[8] = 1.0;
    return 1;
}

/* --- Undistort Point (radial distortion k1, k2) --- */
void hala_cv_undistort_point(double x, double y,
                             double cx, double cy,
                             double fx, double fy,
                             double k1, double k2,
                             double *ux, double *uy)
{
    double xn = (x - cx) / fx;
    double yn = (y - cy) / fy;
    double r2 = xn * xn + yn * yn;
    double radial = 1.0 + k1 * r2 + k2 * r2 * r2;
    *ux = fx * xn * radial + cx;
    *uy = fy * yn * radial + cy;
}

/* --- Undistort Image --- */
void hala_cv_undistort_image(const double *src, int h, int w,
                             double cx, double cy, double fx, double fy,
                             double k1, double k2, double *dst)
{
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            double xn = ((double)c - cx) / fx;
            double yn = ((double)r - cy) / fy;
            double r2 = xn * xn + yn * yn;
            double radial = 1.0 + k1 * r2 + k2 * r2 * r2;
            double src_x = fx * xn * radial + cx;
            double src_y = fy * yn * radial + cy;
            int sx = (int)floor(src_x), sy = (int)floor(src_y);
            if (sx < 0 || sx >= w - 1 || sy < 0 || sy >= h - 1) {
                dst[r * w + c] = 0;
                continue;
            }
            double dx = src_x - sx, dy = src_y - sy;
            dst[r * w + c] = (1 - dy) * (1 - dx) * src[sy * w + sx]
                           + (1 - dy) * dx       * src[sy * w + sx + 1]
                           + dy       * (1 - dx) * src[(sy + 1) * w + sx]
                           + dy       * dx       * src[(sy + 1) * w + sx + 1];
        }
}

/* --- Warp Perspective --- */
void hala_cv_warp_perspective(const double *src, int sh, int sw,
                              const double *H, double *dst, int dh, int dw)
{
    double Hinv[9];
    if (!hala_cv__mat3_inv(H, Hinv)) return;
    for (int r = 0; r < dh; r++)
        for (int c = 0; c < dw; c++) {
            double v[3] = {(double)c, (double)r, 1.0};
            double sv[3];
            hala_cv__mat3_vec3_mul(Hinv, v, sv);
            if (fabs(sv[2]) < 1e-15) { dst[r * dw + c] = 0; continue; }
            double sx = sv[0] / sv[2], sy = sv[1] / sv[2];
            int ix = (int)floor(sx), iy = (int)floor(sy);
            if (ix < 0 || ix >= sw - 1 || iy < 0 || iy >= sh - 1) {
                dst[r * dw + c] = 0; continue;
            }
            double dx = sx - ix, dy = sy - iy;
            dst[r * dw + c] = (1 - dy) * (1 - dx) * src[iy * sw + ix]
                            + (1 - dy) * dx       * src[iy * sw + ix + 1]
                            + dy       * (1 - dx) * src[(iy + 1) * sw + ix]
                            + dy       * dx       * src[(iy + 1) * sw + ix + 1];
        }
}

/* ================================================================
 *  SECTION 7: Object Detection
 * ================================================================ */

/* --- HOG Feature Extraction (simplified) --- */
void hala_cv_hog_features(const double *img, int h, int w,
                          int cell_size, int n_bins,
                          double *features, int *feat_len)
{
    int cells_y = h / cell_size;
    int cells_x = w / cell_size;
    int total = cells_y * cells_x * n_bins;
    if (feat_len) *feat_len = total;
    memset(features, 0, total * sizeof(double));

    size_t n = (size_t)h * w;
    double *Gx = (double *)malloc(n * sizeof(double));
    double *Gy = (double *)malloc(n * sizeof(double));
    if (!Gx || !Gy) { free(Gx); free(Gy); return; }
    hala_cv__sobel_x_norm(img, h, w, Gx);
    hala_cv__sobel_y_norm(img, h, w, Gy);

    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            int cy_idx = r / cell_size;
            int cx_idx = c / cell_size;
            if (cy_idx >= cells_y || cx_idx >= cells_x) continue;
            double gx = Gx[r * w + c], gy = Gy[r * w + c];
            double mag = sqrt(gx * gx + gy * gy);
            double angle = atan2(gy, gx) * 180.0 / M_PI;
            if (angle < 0) angle += 180.0;
            int bin = (int)(angle / (180.0 / n_bins));
            if (bin >= n_bins) bin = n_bins - 1;
            features[(cy_idx * cells_x + cx_idx) * n_bins + bin] += mag;
        }

    /* L2 normalize per block (2x2 cells) */
    for (int by = 0; by < cells_y - 1; by++)
        for (int bx = 0; bx < cells_x - 1; bx++) {
            double norm = 0;
            for (int dy = 0; dy < 2; dy++)
                for (int dx = 0; dx < 2; dx++)
                    for (int b = 0; b < n_bins; b++) {
                        double v = features[((by + dy) * cells_x + (bx + dx)) * n_bins + b];
                        norm += v * v;
                    }
            norm = sqrt(norm + 1e-6);
            for (int dy = 0; dy < 2; dy++)
                for (int dx = 0; dx < 2; dx++)
                    for (int b = 0; b < n_bins; b++)
                        features[((by + dy) * cells_x + (bx + dx)) * n_bins + b] /= norm;
        }
    free(Gx); free(Gy);
}

/* --- Sliding Window Detector --- */
int hala_cv_sliding_window(const double *img, int h, int w,
                           int win_h, int win_w, int stride,
                           const double *weights, int n_weights,
                           double bias, double threshold,
                           int *det_x, int *det_y, double *det_scores,
                           int max_detections)
{
    int cell_size = 8;
    int n_bins = 9;
    int cells_y = win_h / cell_size;
    int cells_x = win_w / cell_size;
    int feat_len = cells_y * cells_x * n_bins;
    if (feat_len != n_weights) return 0;

    double *patch = (double *)malloc((size_t)win_h * win_w * sizeof(double));
    double *feats = (double *)malloc(feat_len * sizeof(double));
    if (!patch || !feats) { free(patch); free(feats); return 0; }

    int count = 0;
    for (int r = 0; r <= h - win_h && count < max_detections; r += stride)
        for (int c = 0; c <= w - win_w && count < max_detections; c += stride) {
            for (int pr = 0; pr < win_h; pr++)
                for (int pc = 0; pc < win_w; pc++)
                    patch[pr * win_w + pc] = img[(r + pr) * w + (c + pc)];
            int fl;
            hala_cv_hog_features(patch, win_h, win_w, cell_size, n_bins, feats, &fl);
            double score = bias;
            for (int i = 0; i < feat_len; i++)
                score += weights[i] * feats[i];
            if (score > threshold) {
                det_x[count] = c;
                det_y[count] = r;
                det_scores[count] = score;
                count++;
            }
        }
    free(patch); free(feats);
    return count;
}

/* --- Non-Maximum Suppression (NMS) --- */
int hala_cv_nms(const int *boxes_x, const int *boxes_y,
                const int *boxes_w, const int *boxes_h,
                const double *scores, int n_boxes,
                double iou_threshold,
                int *keep, int max_keep)
{
    int *order = (int *)malloc(n_boxes * sizeof(int));
    int *suppressed = (int *)calloc(n_boxes, sizeof(int));
    if (!order || !suppressed) { free(order); free(suppressed); return 0; }

    for (int i = 0; i < n_boxes; i++) order[i] = i;
    /* Sort by score descending (simple selection sort) */
    for (int i = 0; i < n_boxes - 1; i++) {
        int best = i;
        for (int j = i + 1; j < n_boxes; j++)
            if (scores[order[j]] > scores[order[best]]) best = j;
        if (best != i) { int tmp = order[i]; order[i] = order[best]; order[best] = tmp; }
    }

    int count = 0;
    for (int i = 0; i < n_boxes && count < max_keep; i++) {
        int idx = order[i];
        if (suppressed[idx]) continue;
        keep[count++] = idx;
        int x1 = boxes_x[idx], y1 = boxes_y[idx];
        int w1 = boxes_w[idx], h1 = boxes_h[idx];
        for (int j = i + 1; j < n_boxes; j++) {
            int jdx = order[j];
            if (suppressed[jdx]) continue;
            int x2 = boxes_x[jdx], y2 = boxes_y[jdx];
            int w2 = boxes_w[jdx], h2 = boxes_h[jdx];
            int ix1 = HALA_CV_MAX(x1, x2);
            int iy1 = HALA_CV_MAX(y1, y2);
            int ix2 = HALA_CV_MIN(x1 + w1, x2 + w2);
            int iy2 = HALA_CV_MIN(y1 + h1, y2 + h2);
            int iw = HALA_CV_MAX(0, ix2 - ix1);
            int ih = HALA_CV_MAX(0, iy2 - iy1);
            double inter = (double)(iw * ih);
            double area1 = (double)(w1 * h1);
            double area2 = (double)(w2 * h2);
            double iou = inter / (area1 + area2 - inter + 1e-10);
            if (iou > iou_threshold) suppressed[jdx] = 1;
        }
    }
    free(order); free(suppressed);
    return count;
}

/* --- Image Pyramid for Multi-Scale Detection --- */
void hala_cv_image_pyramid(const double *img, int h, int w,
                           double scale_factor, int n_levels,
                           double **out_levels, int *out_h, int *out_w)
{
    out_h[0] = h; out_w[0] = w;
    out_levels[0] = (double *)malloc((size_t)h * w * sizeof(double));
    if (out_levels[0]) memcpy(out_levels[0], img, (size_t)h * w * sizeof(double));
    for (int lv = 1; lv < n_levels; lv++) {
        out_h[lv] = (int)(out_h[lv - 1] * scale_factor);
        out_w[lv] = (int)(out_w[lv - 1] * scale_factor);
        if (out_h[lv] < 2) out_h[lv] = 2;
        if (out_w[lv] < 2) out_w[lv] = 2;
        out_levels[lv] = (double *)malloc((size_t)out_h[lv] * out_w[lv] * sizeof(double));
        if (out_levels[lv] && out_levels[lv - 1])
            hala_cv__resize_bilinear(out_levels[lv - 1], out_h[lv - 1], out_w[lv - 1],
                                     out_levels[lv], out_h[lv], out_w[lv]);
    }
}

/* --- Template Matching (NCC) --- */
void hala_cv_template_match_ncc(const double *img, int ih, int iw,
                                const double *tmpl, int th, int tw,
                                double *result)
{
    int rh = ih - th + 1, rw = iw - tw + 1;
    if (rh <= 0 || rw <= 0) return;
    /* Template mean and norm */
    double t_mean = 0;
    int t_n = th * tw;
    for (int i = 0; i < t_n; i++) t_mean += tmpl[i];
    t_mean /= t_n;
    double t_norm = 0;
    for (int i = 0; i < t_n; i++) {
        double d = tmpl[i] - t_mean;
        t_norm += d * d;
    }
    t_norm = sqrt(t_norm + 1e-10);

    for (int r = 0; r < rh; r++)
        for (int c = 0; c < rw; c++) {
            double i_mean = 0;
            for (int tr = 0; tr < th; tr++)
                for (int tc = 0; tc < tw; tc++)
                    i_mean += img[(r + tr) * iw + (c + tc)];
            i_mean /= t_n;
            double numer = 0, i_norm = 0;
            for (int tr = 0; tr < th; tr++)
                for (int tc = 0; tc < tw; tc++) {
                    double id = img[(r + tr) * iw + (c + tc)] - i_mean;
                    double td = tmpl[tr * tw + tc] - t_mean;
                    numer += id * td;
                    i_norm += id * id;
                }
            i_norm = sqrt(i_norm + 1e-10);
            result[r * rw + c] = numer / (i_norm * t_norm);
        }
}

/* ================================================================
 *  SECTION 8: Tests
 * ================================================================ */

static int hala_cv__test_pass = 0;
static int hala_cv__test_fail = 0;

static void hala_cv__check(int cond, const char *name)
{
    if (cond) {
        hala_cv__test_pass++;
    } else {
        hala_cv__test_fail++;
        printf("  FAIL: %s\n", name);
    }
}

static void hala_cv__test_helpers(void)
{
    printf("[cv] Testing helpers...\n");
    /* Convolve identity */
    double img4[4] = {1, 2, 3, 4};
    double kern1[1] = {1.0};
    double out4[4] = {0};
    hala_cv__convolve2d(img4, 2, 2, kern1, 1, 1, out4);
    hala_cv__check(fabs(out4[0] - 1.0) < 1e-10 && fabs(out4[3] - 4.0) < 1e-10,
                   "convolve2d identity kernel");

    /* 3x3 matrix inverse */
    double M[9] = {1,2,3, 0,1,4, 5,6,0};
    double Minv[9];
    int ok = hala_cv__mat3_inv(M, Minv);
    hala_cv__check(ok, "mat3_inv non-singular");
    double I[9];
    hala_cv__mat3_mul(M, Minv, I);
    double off = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            off += fabs(I[i * 3 + j] - (i == j ? 1.0 : 0.0));
    hala_cv__check(off < 1e-10, "mat3 M*M^-1 = I");

    /* Solve 2x2 */
    double A2[4] = {2, 1, 1, 3};
    double b2[2] = {5, 7};
    double x2[2];
    ok = hala_cv__solve2x2(A2, b2, x2);
    hala_cv__check(ok && fabs(x2[0] - 1.6) < 1e-10 && fabs(x2[1] - 1.8) < 1e-10,
                   "solve2x2");

    /* Gaussian filter preserves DC */
    double flat[16];
    for (int i = 0; i < 16; i++) flat[i] = 5.0;
    double gout[16];
    hala_cv__gaussian_filter(flat, 4, 4, 1.0, gout);
    double max_err = 0;
    for (int i = 0; i < 16; i++)
        if (fabs(gout[i] - 5.0) > max_err) max_err = fabs(gout[i] - 5.0);
    hala_cv__check(max_err < 0.5, "gaussian_filter preserves DC");

    /* Bilinear resize */
    double src4[4] = {0, 10, 10, 20};
    double dst4[4];
    hala_cv__resize_bilinear(src4, 2, 2, dst4, 2, 2);
    hala_cv__check(fabs(dst4[0]) < 1e-10 && fabs(dst4[3] - 20.0) < 1e-10,
                   "resize_bilinear identity size");
}

static void hala_cv__test_harris(void)
{
    printf("[cv] Testing Harris corners...\n");
    /* Create a simple image with a corner-like pattern */
    int h = 32, w = 32;
    double *img = (double *)calloc(h * w, sizeof(double));
    if (!img) return;
    /* L-shaped corner at (16,16) */
    for (int r = 0; r < 16; r++)
        for (int c = 16; c < 32; c++)
            img[r * w + c] = 255.0;
    for (int r = 16; r < 32; r++)
        for (int c = 0; c < 32; c++)
            img[r * w + c] = 255.0;
    int rows[100], cols[100];
    int n = hala_cv_harris_corners(img, h, w, 0.04, 1e6, 3, rows, cols, 100);
    hala_cv__check(n >= 0, "harris_corners runs without crash");
    free(img);
}

static void hala_cv__test_fast(void)
{
    printf("[cv] Testing FAST corners...\n");
    int h = 32, w = 32;
    double *img = (double *)calloc(h * w, sizeof(double));
    if (!img) return;
    /* Bright spot */
    img[16 * w + 16] = 200.0;
    for (int dr = -3; dr <= 3; dr++)
        for (int dc = -3; dc <= 3; dc++)
            if (abs(dr) + abs(dc) <= 3)
                img[(16 + dr) * w + (16 + dc)] = 200.0;
    int rows[100], cols[100];
    int n = hala_cv_fast_corners(img, h, w, 50.0, 9, rows, cols, 100);
    hala_cv__check(n >= 0, "fast_corners runs without crash");
    free(img);
}

static void hala_cv__test_canny(void)
{
    printf("[cv] Testing Canny edge detection...\n");
    int h = 32, w = 32;
    double *img = (double *)calloc(h * w, sizeof(double));
    double *edges = (double *)calloc(h * w, sizeof(double));
    if (!img || !edges) { free(img); free(edges); return; }
    /* Vertical edge */
    for (int r = 0; r < h; r++)
        for (int c = 16; c < w; c++)
            img[r * w + c] = 255.0;
    hala_cv_canny(img, h, w, 50.0, 150.0, 1.0, edges);
    /* Check that some edges were detected */
    int edge_count = 0;
    for (int i = 0; i < h * w; i++)
        if (edges[i] > 0.5) edge_count++;
    hala_cv__check(edge_count > 0, "canny detects edges");
    free(img); free(edges);
}

static void hala_cv__test_optical_flow(void)
{
    printf("[cv] Testing Lucas-Kanade optical flow...\n");
    int h = 32, w = 32;
    double *img1 = (double *)calloc(h * w, sizeof(double));
    double *img2 = (double *)calloc(h * w, sizeof(double));
    if (!img1 || !img2) { free(img1); free(img2); return; }
    /* Bright square in img1 at (10,10), shifted right by 2 in img2 */
    for (int r = 8; r < 14; r++)
        for (int c = 8; c < 14; c++)
            img1[r * w + c] = 200.0;
    for (int r = 8; r < 14; r++)
        for (int c = 10; c < 16; c++)
            img2[r * w + c] = 200.0;
    double px[1] = {11.0}, py[1] = {11.0};
    double dx[1], dy[1];
    int st[1];
    hala_cv_lk_optical_flow(img1, img2, h, w, px, py, 1, dx, dy, st, 7, 10, 0.01);
    hala_cv__check(st[0] == 1, "lk_optical_flow converges");
    /* Flow should be roughly positive in x direction */
    hala_cv__check(dx[0] > 0.5, "lk_optical_flow detects rightward motion");
    free(img1); free(img2);
}

static void hala_cv__test_stereo(void)
{
    printf("[cv] Testing stereo block matching...\n");
    int h = 16, w = 32;
    double *left = (double *)calloc(h * w, sizeof(double));
    double *right = (double *)calloc(h * w, sizeof(double));
    double *disp = (double *)calloc(h * w, sizeof(double));
    if (!left || !right || !disp) { free(left); free(right); free(disp); return; }
    /* Object at disparity 3 */
    for (int r = 4; r < 12; r++) {
        for (int c = 15; c < 25; c++) left[r * w + c] = 200.0;
        for (int c = 12; c < 22; c++) right[r * w + c] = 200.0;
    }
    hala_cv_stereo_bm(left, right, h, w, 3, 10, disp);
    /* Center of object should have disparity ~3 */
    double d_center = disp[8 * w + 20];
    hala_cv__check(fabs(d_center - 3.0) < 2.0, "stereo_bm disparity estimate");
    free(left); free(right); free(disp);
}

static void hala_cv__test_tracking(void)
{
    printf("[cv] Testing mean shift tracking...\n");
    int h = 32, w = 32;
    double *img = (double *)calloc(h * w, sizeof(double));
    if (!img) return;
    /* Bright blob at (20, 20) */
    for (int r = 17; r < 24; r++)
        for (int c = 17; c < 24; c++)
            img[r * w + c] = 200.0;
    int x = 16, y = 16, bw = 10, bh = 10;
    hala_cv_mean_shift(img, h, w, &x, &y, &bw, &bh, 20, 0.5);
    /* Should converge toward (20, 20) */
    hala_cv__check(abs(x - 20) <= 2 && abs(y - 20) <= 2,
                   "mean_shift converges to blob center");
    free(img);
}

static void hala_cv__test_kalman(void)
{
    printf("[cv] Testing Kalman filter...\n");
    HalaCvKalman2D kf;
    hala_cv_kalman2d_init(&kf, 0, 0, 1, 1, 0.01, 1.0);
    /* Simulate constant velocity motion */
    for (int i = 0; i < 20; i++) {
        hala_cv_kalman2d_predict(&kf, 1.0);
        hala_cv_kalman2d_update(&kf, (double)(i + 1), (double)(i + 1));
    }
    /* State should be near (20, 20) with velocity ~1 */
    hala_cv__check(fabs(kf.x[0] - 20.0) < 2.0, "kalman position x");
    hala_cv__check(fabs(kf.x[1] - 20.0) < 2.0, "kalman position y");
    hala_cv__check(fabs(kf.x[2] - 1.0) < 0.5, "kalman velocity x");
}

static void hala_cv__test_calibration(void)
{
    printf("[cv] Testing homography estimation...\n");
    /* Identity mapping */
    double src[8] = {0,0, 10,0, 10,10, 0,10};
    double dst[8] = {0,0, 10,0, 10,10, 0,10};
    double H[9];
    int ok = hala_cv_estimate_homography(src, dst, 4, H);
    hala_cv__check(ok, "estimate_homography succeeds");
    /* H should be close to identity */
    double off = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            off += fabs(H[i * 3 + j] - (i == j ? 1.0 : 0.0));
    hala_cv__check(off < 0.1, "homography identity mapping");
}

static void hala_cv__test_undistort(void)
{
    printf("[cv] Testing undistort point...\n");
    /* With zero distortion, undistorted = original */
    double ux, uy;
    hala_cv_undistort_point(320, 240, 320, 240, 500, 500, 0, 0, &ux, &uy);
    hala_cv__check(fabs(ux - 320.0) < 1e-10 && fabs(uy - 240.0) < 1e-10,
                   "undistort_point zero distortion at center");
}

static void hala_cv__test_hog(void)
{
    printf("[cv] Testing HOG features...\n");
    int h = 16, w = 16;
    double *img = (double *)malloc(h * w * sizeof(double));
    if (!img) return;
    for (int i = 0; i < h * w; i++) img[i] = (double)(i % 256);
    int feat_len = 0;
    int cells_y = h / 8, cells_x = w / 8;
    int expected = cells_y * cells_x * 9;
    double *feats = (double *)calloc(expected, sizeof(double));
    if (!feats) { free(img); return; }
    hala_cv_hog_features(img, h, w, 8, 9, feats, &feat_len);
    hala_cv__check(feat_len == expected, "hog_features correct length");
    /* At least some bins should be non-zero */
    double sum = 0;
    for (int i = 0; i < feat_len; i++) sum += fabs(feats[i]);
    hala_cv__check(sum > 0, "hog_features non-zero output");
    free(img); free(feats);
}

static void hala_cv__test_nms(void)
{
    printf("[cv] Testing NMS...\n");
    int bx[3] = {0, 2, 50};
    int by[3] = {0, 2, 50};
    int bw[3] = {10, 10, 10};
    int bh[3] = {10, 10, 10};
    double sc[3] = {0.9, 0.8, 0.7};
    int keep[3];
    int n = hala_cv_nms(bx, by, bw, bh, sc, 3, 0.5, keep, 3);
    /* First two boxes overlap heavily, third is separate */
    hala_cv__check(n == 2, "nms keeps 2 boxes");
    hala_cv__check(keep[0] == 0, "nms keeps highest score first");
}

static void hala_cv__test_template_match(void)
{
    printf("[cv] Testing template matching...\n");
    int h = 16, w = 16;
    double *img = (double *)calloc(h * w, sizeof(double));
    if (!img) return;
    /* Place a 4x4 bright patch at (6,6) */
    for (int r = 6; r < 10; r++)
        for (int c = 6; c < 10; c++)
            img[r * w + c] = 200.0;
    double tmpl[16];
    for (int i = 0; i < 16; i++) tmpl[i] = 200.0;
    int rh = h - 4 + 1, rw = w - 4 + 1;
    double *result = (double *)calloc(rh * rw, sizeof(double));
    if (!result) { free(img); return; }
    hala_cv_template_match_ncc(img, h, w, tmpl, 4, 4, result);
    /* Best match should be at (6,6) */
    double best = -2;
    int br = -1, bc = -1;
    for (int r = 0; r < rh; r++)
        for (int c = 0; c < rw; c++)
            if (result[r * rw + c] > best) {
                best = result[r * rw + c];
                br = r; bc = c;
            }
    hala_cv__check(br == 6 && bc == 6, "template_match finds correct location");
    hala_cv__check(best > 0.99, "template_match NCC score near 1.0");
    free(img); free(result);
}

void hala_cv_run_tests(void)
{
    printf("=== HaLa CV Tests ===\n");
    hala_cv__test_pass = 0;
    hala_cv__test_fail = 0;

    hala_cv__test_helpers();
    hala_cv__test_harris();
    hala_cv__test_fast();
    hala_cv__test_canny();
    hala_cv__test_optical_flow();
    hala_cv__test_stereo();
    hala_cv__test_tracking();
    hala_cv__test_kalman();
    hala_cv__test_calibration();
    hala_cv__test_undistort();
    hala_cv__test_hog();
    hala_cv__test_nms();
    hala_cv__test_template_match();

    printf("=== CV Results: %d passed, %d failed ===\n",
           hala_cv__test_pass, hala_cv__test_fail);
}
