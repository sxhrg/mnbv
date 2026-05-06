/**
 * feature_detect.c - Edge detection, corner detection, descriptors, matching
 *
 * Part of HaLa Image/CV/Video subsystem (Topic 06).
 */
#define HALA_BUILDING
#include "hala_filter.h"
#include "hala_image.h"
#include "../include/hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ======================================================================
 *  A. Edge Detection
 * ====================================================================== */

hala_array_t* hala_scharr(const hala_array_t* img, int32_t axis) {
    if (!img) return NULL;
    hala_array_t* kernel = NULL;
    if (axis == 0) {
        double d[] = {-3,0,3, -10,0,10, -3,0,3};
        int64_t s[] = {3,3};
        kernel = hala_array_from_data(d, 2, s, HALA_F64);
    } else {
        double d[] = {-3,-10,-3, 0,0,0, 3,10,3};
        int64_t s[] = {3,3};
        kernel = hala_array_from_data(d, 2, s, HALA_F64);
    }
    if (!kernel) return NULL;
    hala_array_t* result = hala_conv2d(img, kernel, "same");
    hala_array_decref(kernel);
    return result;
}

hala_array_t* hala_prewitt(const hala_array_t* img, int32_t axis) {
    if (!img) return NULL;
    hala_array_t* kernel = NULL;
    if (axis == 0) {
        double d[] = {-1,0,1, -1,0,1, -1,0,1};
        int64_t s[] = {3,3};
        kernel = hala_array_from_data(d, 2, s, HALA_F64);
    } else {
        double d[] = {-1,-1,-1, 0,0,0, 1,1,1};
        int64_t s[] = {3,3};
        kernel = hala_array_from_data(d, 2, s, HALA_F64);
    }
    if (!kernel) return NULL;
    hala_array_t* result = hala_conv2d(img, kernel, "same");
    hala_array_decref(kernel);
    return result;
}

hala_array_t* hala_laplacian(const hala_array_t* img) {
    if (!img) return NULL;
    double d[] = {0,1,0, 1,-4,1, 0,1,0};
    int64_t s[] = {3,3};
    hala_array_t* kernel = hala_array_from_data(d, 2, s, HALA_F64);
    if (!kernel) return NULL;
    hala_array_t* result = hala_conv2d(img, kernel, "same");
    hala_array_decref(kernel);
    return result;
}

hala_array_t* hala_log_edge(const hala_array_t* img, double sigma) {
    if (!img || sigma <= 0.0) return NULL;
    hala_array_t* blurred = hala_gaussian_blur(img, sigma, 0);
    if (!blurred) return NULL;
    hala_array_t* result = hala_laplacian(blurred);
    hala_array_decref(blurred);
    return result;
}

hala_status_t hala_gradient_mag_dir(
    const hala_array_t* img,
    hala_array_t** magnitude,
    hala_array_t** direction)
{
    if (!img || !magnitude || !direction) return HALA_ERR_NULL_PTR;
    if (img->ndim != 2) return HALA_ERR_SHAPE;

    hala_array_t* gx = hala_sobel(img, 0);
    hala_array_t* gy = hala_sobel(img, 1);
    if (!gx || !gy) {
        if (gx) hala_array_decref(gx);
        if (gy) hala_array_decref(gy);
        return HALA_ERR_ALLOC;
    }

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t total = H * W;
    int64_t shape[] = { H, W };

    hala_array_t* mag = hala_array_empty(2, shape, HALA_F64);
    hala_array_t* dir = hala_array_empty(2, shape, HALA_F64);
    if (!mag || !dir) {
        if (mag) hala_array_decref(mag);
        if (dir) hala_array_decref(dir);
        hala_array_decref(gx);
        hala_array_decref(gy);
        return HALA_ERR_ALLOC;
    }

    for (int64_t i = 0; i < total; i++) {
        double vx = hala_array_get_f64(gx, i);
        double vy = hala_array_get_f64(gy, i);
        hala_array_set_f64(mag, i, sqrt(vx * vx + vy * vy));
        hala_array_set_f64(dir, i, atan2(vy, vx));
    }

    hala_array_decref(gx);
    hala_array_decref(gy);
    *magnitude = mag;
    *direction = dir;
    return HALA_OK;
}

hala_array_t* hala_zero_crossings(const hala_array_t* img, double threshold) {
    if (!img || img->ndim != 2) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t shape[] = { H, W };

    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            double c = hala_array_get_f64(img, y * W + x);
            bool crossing = false;

            if (x < W - 1) {
                double r = hala_array_get_f64(img, y * W + (x + 1));
                if ((c > 0 && r < 0) || (c < 0 && r > 0)) {
                    if (fabs(c - r) > threshold) crossing = true;
                }
            }
            if (y < H - 1) {
                double b = hala_array_get_f64(img, (y + 1) * W + x);
                if ((c > 0 && b < 0) || (c < 0 && b > 0)) {
                    if (fabs(c - b) > threshold) crossing = true;
                }
            }

            if (crossing)
                hala_array_set_f64(out, y * W + x, 255.0);
        }
    }
    return out;
}

hala_array_t* hala_canny_full(const hala_array_t* img, double sigma,
                               double low_thresh, double high_thresh) {
    if (!img || img->ndim != 2) return NULL;
    if (sigma <= 0.0) sigma = 1.0;
    if (low_thresh > high_thresh) {
        double tmp = low_thresh;
        low_thresh = high_thresh;
        high_thresh = tmp;
    }

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t n = H * W;
    int64_t shape[] = { H, W };

    /* Step 1: Gaussian blur */
    hala_array_t* blurred = hala_gaussian_blur(img, sigma, 0);
    if (!blurred) return NULL;

    /* Step 2: Sobel gradient magnitude + direction */
    hala_array_t* gx = hala_sobel(blurred, 0);
    hala_array_t* gy = hala_sobel(blurred, 1);
    hala_array_decref(blurred);
    if (!gx || !gy) {
        if (gx) hala_array_decref(gx);
        if (gy) hala_array_decref(gy);
        return NULL;
    }

    double* mag = (double*)hala_calloc((size_t)n, sizeof(double));
    double* dir = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!mag || !dir) {
        hala_free(mag); hala_free(dir);
        hala_array_decref(gx);
        hala_array_decref(gy);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        double vx = hala_array_get_f64(gx, i);
        double vy = hala_array_get_f64(gy, i);
        mag[i] = sqrt(vx * vx + vy * vy);
        dir[i] = atan2(vy, vx);
    }
    hala_array_decref(gx);
    hala_array_decref(gy);

    /* Step 3: Non-maximum suppression */
    double* nms = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!nms) { hala_free(mag); hala_free(dir); return NULL; }

    for (int64_t y = 1; y < H - 1; y++) {
        for (int64_t x = 1; x < W - 1; x++) {
            int64_t idx = y * W + x;
            double angle = dir[idx];
            if (angle < 0) angle += M_PI;

            double m = mag[idx];
            double n1, n2;

            if (angle < M_PI / 8.0 || angle >= 7.0 * M_PI / 8.0) {
                n1 = mag[y * W + (x - 1)];
                n2 = mag[y * W + (x + 1)];
            } else if (angle < 3.0 * M_PI / 8.0) {
                n1 = mag[(y - 1) * W + (x + 1)];
                n2 = mag[(y + 1) * W + (x - 1)];
            } else if (angle < 5.0 * M_PI / 8.0) {
                n1 = mag[(y - 1) * W + x];
                n2 = mag[(y + 1) * W + x];
            } else {
                n1 = mag[(y - 1) * W + (x - 1)];
                n2 = mag[(y + 1) * W + (x + 1)];
            }

            if (m >= n1 && m >= n2)
                nms[idx] = m;
        }
    }
    hala_free(mag);
    hala_free(dir);

    /* Step 4: Double threshold */
    uint8_t* edge = (uint8_t*)hala_calloc((size_t)n, sizeof(uint8_t));
    if (!edge) { hala_free(nms); return NULL; }

    for (int64_t i = 0; i < n; i++) {
        if (nms[i] >= high_thresh)
            edge[i] = 255;
        else if (nms[i] >= low_thresh)
            edge[i] = 128;
    }
    hala_free(nms);

    /* Step 5: Hysteresis - iterative scan */
    bool changed = true;
    while (changed) {
        changed = false;
        for (int64_t y = 1; y < H - 1; y++) {
            for (int64_t x = 1; x < W - 1; x++) {
                int64_t idx = y * W + x;
                if (edge[idx] != 128) continue;
                bool has_strong = false;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        if (dy == 0 && dx == 0) continue;
                        if (edge[(y + dy) * W + (x + dx)] == 255) {
                            has_strong = true;
                            break;
                        }
                    }
                    if (has_strong) break;
                }
                if (has_strong) {
                    edge[idx] = 255;
                    changed = true;
                }
            }
        }
    }

    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (out) {
        for (int64_t i = 0; i < n; i++) {
            if (edge[i] == 255)
                hala_array_set_f64(out, i, 255.0);
        }
    }
    hala_free(edge);
    return out;
}


/* ======================================================================
 *  B. Keypoint Archive
 * ====================================================================== */

hala_keypoint_archive_t* hala_keypoint_archive_create(int32_t initial_capacity) {
    if (initial_capacity <= 0) initial_capacity = 64;
    hala_keypoint_archive_t* archive =
        (hala_keypoint_archive_t*)hala_calloc(1, sizeof(hala_keypoint_archive_t));
    if (!archive) return NULL;
    archive->points =
        (hala_keypoint_t*)hala_alloc((size_t)initial_capacity * sizeof(hala_keypoint_t));
    if (!archive->points) {
        hala_free(archive);
        return NULL;
    }
    archive->count = 0;
    archive->capacity = initial_capacity;
    return archive;
}

hala_status_t hala_keypoint_archive_add(hala_keypoint_archive_t* archive,
                                         const hala_keypoint_t* kp) {
    if (!archive || !kp) return HALA_ERR_NULL_PTR;
    if (archive->count >= archive->capacity) {
        int32_t new_cap = archive->capacity * 2;
        hala_keypoint_t* tmp =
            (hala_keypoint_t*)hala_realloc(archive->points,
                                       (size_t)new_cap * sizeof(hala_keypoint_t));
        if (!tmp) return HALA_ERR_ALLOC;
        archive->points = tmp;
        archive->capacity = new_cap;
    }
    archive->points[archive->count++] = *kp;
    return HALA_OK;
}

static int kp_cmp_response_desc(const void* a, const void* b) {
    const hala_keypoint_t* ka = (const hala_keypoint_t*)a;
    const hala_keypoint_t* kb = (const hala_keypoint_t*)b;
    if (kb->response > ka->response) return 1;
    if (kb->response < ka->response) return -1;
    return 0;
}

void hala_keypoint_archive_sort(hala_keypoint_archive_t* archive) {
    if (!archive || archive->count <= 1) return;
    qsort(archive->points, (size_t)archive->count,
          sizeof(hala_keypoint_t), kp_cmp_response_desc);
}

void hala_keypoint_archive_retain_top(hala_keypoint_archive_t* archive, int32_t n) {
    if (!archive || n <= 0) return;
    hala_keypoint_archive_sort(archive);
    if (archive->count > n)
        archive->count = n;
}

void hala_keypoint_archive_nms(hala_keypoint_archive_t* archive, double radius) {
    if (!archive || archive->count <= 1 || radius <= 0.0) return;
    hala_keypoint_archive_sort(archive);

    double r2 = radius * radius;
    bool* suppressed = (bool*)hala_calloc((size_t)archive->count, sizeof(bool));
    if (!suppressed) return;

    for (int32_t i = 0; i < archive->count; i++) {
        if (suppressed[i]) continue;
        for (int32_t j = i + 1; j < archive->count; j++) {
            if (suppressed[j]) continue;
            double dx = archive->points[i].x - archive->points[j].x;
            double dy = archive->points[i].y - archive->points[j].y;
            if (dx * dx + dy * dy < r2)
                suppressed[j] = true;
        }
    }

    int32_t write = 0;
    for (int32_t i = 0; i < archive->count; i++) {
        if (!suppressed[i])
            archive->points[write++] = archive->points[i];
    }
    archive->count = write;
    hala_free(suppressed);
}

void hala_keypoint_archive_free(hala_keypoint_archive_t* archive) {
    if (!archive) return;
    hala_free(archive->points);
    hala_free(archive);
}


/* ======================================================================
 *  C. Corner Detection
 * ====================================================================== */

hala_array_t* hala_harris_response(
    const hala_array_t* img,
    double k,
    int32_t block_size,
    double sigma)
{
    if (!img || img->ndim != 2) return NULL;
    if (k <= 0.0) k = 0.04;
    if (block_size <= 0) block_size = 3;
    if (sigma <= 0.0) sigma = 1.0;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t n = H * W;
    int64_t shape[] = { H, W };

    hala_array_t* Ix = hala_sobel(img, 0);
    hala_array_t* Iy = hala_sobel(img, 1);
    if (!Ix || !Iy) {
        if (Ix) hala_array_decref(Ix);
        if (Iy) hala_array_decref(Iy);
        return NULL;
    }

    hala_array_t* Ix2 = hala_array_empty(2, shape, HALA_F64);
    hala_array_t* Iy2 = hala_array_empty(2, shape, HALA_F64);
    hala_array_t* Ixy = hala_array_empty(2, shape, HALA_F64);
    if (!Ix2 || !Iy2 || !Ixy) {
        if (Ix2) hala_array_decref(Ix2);
        if (Iy2) hala_array_decref(Iy2);
        if (Ixy) hala_array_decref(Ixy);
        hala_array_decref(Ix);
        hala_array_decref(Iy);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        double vx = hala_array_get_f64(Ix, i);
        double vy = hala_array_get_f64(Iy, i);
        hala_array_set_f64(Ix2, i, vx * vx);
        hala_array_set_f64(Iy2, i, vy * vy);
        hala_array_set_f64(Ixy, i, vx * vy);
    }
    hala_array_decref(Ix);
    hala_array_decref(Iy);

    hala_array_t* sIx2 = hala_gaussian_blur(Ix2, sigma, 0);
    hala_array_t* sIy2 = hala_gaussian_blur(Iy2, sigma, 0);
    hala_array_t* sIxy = hala_gaussian_blur(Ixy, sigma, 0);
    hala_array_decref(Ix2);
    hala_array_decref(Iy2);
    hala_array_decref(Ixy);
    if (!sIx2 || !sIy2 || !sIxy) {
        if (sIx2) hala_array_decref(sIx2);
        if (sIy2) hala_array_decref(sIy2);
        if (sIxy) hala_array_decref(sIxy);
        return NULL;
    }

    hala_array_t* R = hala_array_empty(2, shape, HALA_F64);
    if (!R) {
        hala_array_decref(sIx2);
        hala_array_decref(sIy2);
        hala_array_decref(sIxy);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        double a = hala_array_get_f64(sIx2, i);
        double b = hala_array_get_f64(sIy2, i);
        double c = hala_array_get_f64(sIxy, i);
        double det = a * b - c * c;
        double trace = a + b;
        hala_array_set_f64(R, i, det - k * trace * trace);
    }

    hala_array_decref(sIx2);
    hala_array_decref(sIy2);
    hala_array_decref(sIxy);
    return R;
}

hala_keypoint_archive_t* hala_harris_corners(
    const hala_array_t* img,
    double k,
    double threshold,
    int32_t block_size,
    double sigma)
{
    if (!img || img->ndim != 2) return NULL;

    hala_array_t* R = hala_harris_response(img, k, block_size, sigma);
    if (!R) return NULL;

    int64_t H = R->shape[0];
    int64_t W = R->shape[1];

    hala_keypoint_archive_t* archive = hala_keypoint_archive_create(256);
    if (!archive) {
        hala_array_decref(R);
        return NULL;
    }

    for (int64_t y = 1; y < H - 1; y++) {
        for (int64_t x = 1; x < W - 1; x++) {
            double val = hala_array_get_f64(R, y * W + x);
            if (val <= threshold) continue;

            bool is_max = true;
            for (int dy = -1; dy <= 1 && is_max; dy++) {
                for (int dx = -1; dx <= 1 && is_max; dx++) {
                    if (dy == 0 && dx == 0) continue;
                    if (hala_array_get_f64(R, (y + dy) * W + (x + dx)) >= val)
                        is_max = false;
                }
            }

            if (is_max) {
                hala_keypoint_t kp;
                memset(&kp, 0, sizeof(kp));
                kp.x = (double)x;
                kp.y = (double)y;
                kp.response = val;
                kp.scale = 1.0;
                hala_keypoint_archive_add(archive, &kp);
            }
        }
    }

    hala_array_decref(R);
    return archive;
}

hala_keypoint_archive_t* hala_shi_tomasi(
    const hala_array_t* img,
    int32_t max_corners,
    double quality_level,
    double min_distance,
    int32_t block_size)
{
    if (!img || img->ndim != 2) return NULL;
    if (max_corners <= 0) max_corners = 100;
    if (quality_level <= 0.0) quality_level = 0.01;
    if (block_size <= 0) block_size = 3;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t n = H * W;
    int64_t shape[] = { H, W };
    double sigma = (double)block_size / 3.0;
    if (sigma < 0.5) sigma = 0.5;

    hala_array_t* Ix = hala_sobel(img, 0);
    hala_array_t* Iy = hala_sobel(img, 1);
    if (!Ix || !Iy) {
        if (Ix) hala_array_decref(Ix);
        if (Iy) hala_array_decref(Iy);
        return NULL;
    }

    hala_array_t* Ix2 = hala_array_empty(2, shape, HALA_F64);
    hala_array_t* Iy2 = hala_array_empty(2, shape, HALA_F64);
    hala_array_t* Ixy = hala_array_empty(2, shape, HALA_F64);
    if (!Ix2 || !Iy2 || !Ixy) {
        if (Ix2) hala_array_decref(Ix2);
        if (Iy2) hala_array_decref(Iy2);
        if (Ixy) hala_array_decref(Ixy);
        hala_array_decref(Ix);
        hala_array_decref(Iy);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        double vx = hala_array_get_f64(Ix, i);
        double vy = hala_array_get_f64(Iy, i);
        hala_array_set_f64(Ix2, i, vx * vx);
        hala_array_set_f64(Iy2, i, vy * vy);
        hala_array_set_f64(Ixy, i, vx * vy);
    }
    hala_array_decref(Ix);
    hala_array_decref(Iy);

    hala_array_t* sIx2 = hala_gaussian_blur(Ix2, sigma, 0);
    hala_array_t* sIy2 = hala_gaussian_blur(Iy2, sigma, 0);
    hala_array_t* sIxy = hala_gaussian_blur(Ixy, sigma, 0);
    hala_array_decref(Ix2);
    hala_array_decref(Iy2);
    hala_array_decref(Ixy);
    if (!sIx2 || !sIy2 || !sIxy) {
        if (sIx2) hala_array_decref(sIx2);
        if (sIy2) hala_array_decref(sIy2);
        if (sIxy) hala_array_decref(sIxy);
        return NULL;
    }

    /* Min eigenvalue map: lambda_min = 0.5*(a+b - sqrt((a-b)^2 + 4*c^2)) */
    hala_array_t* eig_map = hala_array_empty(2, shape, HALA_F64);
    if (!eig_map) {
        hala_array_decref(sIx2);
        hala_array_decref(sIy2);
        hala_array_decref(sIxy);
        return NULL;
    }

    double global_max = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double a = hala_array_get_f64(sIx2, i);
        double b = hala_array_get_f64(sIy2, i);
        double c = hala_array_get_f64(sIxy, i);
        double disc = sqrt((a - b) * (a - b) + 4.0 * c * c);
        double lambda_min = 0.5 * (a + b - disc);
        if (lambda_min < 0.0) lambda_min = 0.0;
        hala_array_set_f64(eig_map, i, lambda_min);
        if (lambda_min > global_max) global_max = lambda_min;
    }
    hala_array_decref(sIx2);
    hala_array_decref(sIy2);
    hala_array_decref(sIxy);

    double thresh = global_max * quality_level;

    hala_keypoint_archive_t* archive = hala_keypoint_archive_create(max_corners * 2);
    if (!archive) {
        hala_array_decref(eig_map);
        return NULL;
    }

    for (int64_t y = 1; y < H - 1; y++) {
        for (int64_t x = 1; x < W - 1; x++) {
            double val = hala_array_get_f64(eig_map, y * W + x);
            if (val <= thresh) continue;

            bool is_max = true;
            for (int dy = -1; dy <= 1 && is_max; dy++) {
                for (int dx = -1; dx <= 1 && is_max; dx++) {
                    if (dy == 0 && dx == 0) continue;
                    if (hala_array_get_f64(eig_map, (y + dy) * W + (x + dx)) >= val)
                        is_max = false;
                }
            }
            if (is_max) {
                hala_keypoint_t kp;
                memset(&kp, 0, sizeof(kp));
                kp.x = (double)x;
                kp.y = (double)y;
                kp.response = val;
                kp.scale = 1.0;
                hala_keypoint_archive_add(archive, &kp);
            }
        }
    }
    hala_array_decref(eig_map);

    /* Greedy selection with min_distance */
    hala_keypoint_archive_sort(archive);

    if (min_distance > 0.0) {
        double md2 = min_distance * min_distance;
        bool* keep = (bool*)hala_calloc((size_t)archive->count, sizeof(bool));
        if (keep) {
            int32_t kept = 0;
            for (int32_t i = 0; i < archive->count && kept < max_corners; i++) {
                bool too_close = false;
                for (int32_t j = 0; j < i; j++) {
                    if (!keep[j]) continue;
                    double ddx = archive->points[i].x - archive->points[j].x;
                    double ddy = archive->points[i].y - archive->points[j].y;
                    if (ddx * ddx + ddy * ddy < md2) {
                        too_close = true;
                        break;
                    }
                }
                if (!too_close) {
                    keep[i] = true;
                    kept++;
                }
            }
            int32_t wr = 0;
            for (int32_t i = 0; i < archive->count; i++) {
                if (keep[i])
                    archive->points[wr++] = archive->points[i];
            }
            archive->count = wr;
            hala_free(keep);
        }
    } else {
        if (archive->count > max_corners)
            archive->count = max_corners;
    }

    return archive;
}

hala_keypoint_archive_t* hala_fast_corners(
    const hala_array_t* img,
    int32_t threshold,
    bool nonmax_suppression)
{
    if (!img || img->ndim != 2) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];

    /* Bresenham circle of radius 3: 16 pixel offsets */
    static const int circle_dy[16] = {-3,-3,-2,-1, 0, 1, 2, 3, 3, 3, 2, 1, 0,-1,-2,-3};
    static const int circle_dx[16] = { 0, 1, 2, 3, 3, 3, 2, 1, 0,-1,-2,-3,-3,-3,-2,-1};

    int32_t* scores = (int32_t*)hala_calloc((size_t)(H * W), sizeof(int32_t));
    if (!scores) return NULL;

    hala_keypoint_archive_t* archive = hala_keypoint_archive_create(512);
    if (!archive) { hala_free(scores); return NULL; }

    for (int64_t y = 3; y < H - 3; y++) {
        for (int64_t x = 3; x < W - 3; x++) {
            double center = hala_array_get_f64(img, y * W + x);
            double hi = center + threshold;
            double lo = center - threshold;

            /* Quick reject: check pixels 0, 4, 8, 12 (N, E, S, W) */
            double p0  = hala_array_get_f64(img, (y + circle_dy[0])  * W + (x + circle_dx[0]));
            double p4  = hala_array_get_f64(img, (y + circle_dy[4])  * W + (x + circle_dx[4]));
            double p8  = hala_array_get_f64(img, (y + circle_dy[8])  * W + (x + circle_dx[8]));
            double p12 = hala_array_get_f64(img, (y + circle_dy[12]) * W + (x + circle_dx[12]));

            int n_bright = (p0 > hi) + (p4 > hi) + (p8 > hi) + (p12 > hi);
            int n_dark   = (p0 < lo) + (p4 < lo) + (p8 < lo) + (p12 < lo);

            if (n_bright < 3 && n_dark < 3) continue;

            /* Full check: need 9 contiguous pixels brighter or darker */
            int bright[16], dark[16];
            for (int k = 0; k < 16; k++) {
                double pv = hala_array_get_f64(img,
                    (y + circle_dy[k]) * W + (x + circle_dx[k]));
                bright[k] = (pv > hi) ? 1 : 0;
                dark[k]   = (pv < lo) ? 1 : 0;
            }

            bool is_corner = false;
            int score = 0;

            /* Check for 9 contiguous bright */
            int max_run_b = 0, run_b = 0;
            for (int k = 0; k < 32; k++) {
                if (bright[k % 16]) {
                    run_b++;
                    if (run_b > max_run_b) max_run_b = run_b;
                } else {
                    run_b = 0;
                }
            }
            if (max_run_b >= 9) {
                is_corner = true;
                for (int k = 0; k < 16; k++) {
                    if (bright[k]) {
                        double pv = hala_array_get_f64(img,
                            (y + circle_dy[k]) * W + (x + circle_dx[k]));
                        score += (int)fabs(pv - center);
                    }
                }
            }

            if (!is_corner) {
                int max_run_d = 0, run_d = 0;
                for (int k = 0; k < 32; k++) {
                    if (dark[k % 16]) {
                        run_d++;
                        if (run_d > max_run_d) max_run_d = run_d;
                    } else {
                        run_d = 0;
                    }
                }
                if (max_run_d >= 9) {
                    is_corner = true;
                    for (int k = 0; k < 16; k++) {
                        if (dark[k]) {
                            double pv = hala_array_get_f64(img,
                                (y + circle_dy[k]) * W + (x + circle_dx[k]));
                            score += (int)fabs(pv - center);
                        }
                    }
                }
            }

            if (is_corner) {
                scores[y * W + x] = score;
                if (!nonmax_suppression) {
                    hala_keypoint_t kp;
                    memset(&kp, 0, sizeof(kp));
                    kp.x = (double)x;
                    kp.y = (double)y;
                    kp.response = (double)score;
                    kp.scale = 1.0;
                    hala_keypoint_archive_add(archive, &kp);
                }
            }
        }
    }

    /* Non-maximum suppression on 3x3 neighborhood */
    if (nonmax_suppression) {
        for (int64_t y = 4; y < H - 4; y++) {
            for (int64_t x = 4; x < W - 4; x++) {
                int32_t s = scores[y * W + x];
                if (s == 0) continue;
                bool is_max = true;
                for (int dy = -1; dy <= 1 && is_max; dy++) {
                    for (int dx = -1; dx <= 1 && is_max; dx++) {
                        if (dy == 0 && dx == 0) continue;
                        if (scores[(y + dy) * W + (x + dx)] >= s)
                            is_max = false;
                    }
                }
                if (is_max) {
                    hala_keypoint_t kp;
                    memset(&kp, 0, sizeof(kp));
                    kp.x = (double)x;
                    kp.y = (double)y;
                    kp.response = (double)s;
                    kp.scale = 1.0;
                    hala_keypoint_archive_add(archive, &kp);
                }
            }
        }
    }

    hala_free(scores);
    return archive;
}


/* ======================================================================
 *  D. Feature Descriptors
 * ====================================================================== */

void hala_descriptor_set_free(hala_descriptor_set_t* desc) {
    if (!desc) return;
    hala_free(desc->data);
    hala_free(desc);
}

/* Simple deterministic pseudo-random for BRIEF sampling pattern */
static uint32_t brief_hash(uint32_t x) {
    x = ((x >> 16) ^ x) * 0x45d9f3b;
    x = ((x >> 16) ^ x) * 0x45d9f3b;
    x = (x >> 16) ^ x;
    return x;
}

hala_descriptor_set_t* hala_brief_descriptors(
    const hala_array_t* img,
    const hala_keypoint_archive_t* keypoints,
    int32_t patch_size,
    int32_t descriptor_bits)
{
    if (!img || !keypoints || img->ndim != 2) return NULL;
    if (patch_size <= 0) patch_size = 31;
    if (descriptor_bits <= 0) descriptor_bits = 256;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int32_t half = patch_size / 2;
    int32_t num_floats = (descriptor_bits + 31) / 32;  /* pack bits into float-sized chunks */
    int32_t dim = num_floats;

    hala_descriptor_set_t* desc =
        (hala_descriptor_set_t*)hala_calloc(1, sizeof(hala_descriptor_set_t));
    if (!desc) return NULL;

    desc->count = keypoints->count;
    desc->dim = dim;
    desc->data = (float*)hala_calloc((size_t)desc->count * dim, sizeof(float));
    if (!desc->data) {
        hala_free(desc);
        return NULL;
    }

    /* Gaussian blur for noise reduction */
    hala_array_t* blurred = hala_gaussian_blur(img, 2.0, 0);
    if (!blurred) {
        hala_free(desc->data);
        hala_free(desc);
        return NULL;
    }

    for (int32_t ki = 0; ki < keypoints->count; ki++) {
        int64_t cx = (int64_t)keypoints->points[ki].x;
        int64_t cy = (int64_t)keypoints->points[ki].y;

        /* Skip keypoints too close to border */
        if (cx - half < 0 || cx + half >= W ||
            cy - half < 0 || cy + half >= H) {
            continue;
        }

        uint32_t* bits = (uint32_t*)(desc->data + (size_t)ki * dim);

        for (int32_t b = 0; b < descriptor_bits; b++) {
            /* Deterministic sampling pattern from hash */
            uint32_t h1 = brief_hash((uint32_t)(b * 2 + 1));
            uint32_t h2 = brief_hash((uint32_t)(b * 2 + 2));
            int32_t dx1 = (int32_t)(h1 % (uint32_t)patch_size) - half;
            int32_t dy1 = (int32_t)((h1 >> 16) % (uint32_t)patch_size) - half;
            int32_t dx2 = (int32_t)(h2 % (uint32_t)patch_size) - half;
            int32_t dy2 = (int32_t)((h2 >> 16) % (uint32_t)patch_size) - half;

            double v1 = hala_array_get_f64(blurred, (cy + dy1) * W + (cx + dx1));
            double v2 = hala_array_get_f64(blurred, (cy + dy2) * W + (cx + dx2));

            if (v1 < v2)
                bits[b / 32] |= (1u << (b % 32));
        }
    }

    hala_array_decref(blurred);
    return desc;
}

hala_descriptor_set_t* hala_hog_descriptors(
    const hala_array_t* img,
    const hala_keypoint_archive_t* keypoints,
    int32_t cell_size,
    int32_t num_bins)
{
    if (!img || !keypoints || img->ndim != 2) return NULL;
    if (cell_size <= 0) cell_size = 8;
    if (num_bins <= 0) num_bins = 9;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];

    /* Compute gradients */
    hala_array_t* gx = hala_sobel(img, 0);
    hala_array_t* gy = hala_sobel(img, 1);
    if (!gx || !gy) {
        if (gx) hala_array_decref(gx);
        if (gy) hala_array_decref(gy);
        return NULL;
    }

    /* Descriptor: 2x2 cells around keypoint, each cell has num_bins */
    int32_t dim = 4 * num_bins;
    int32_t patch_half = cell_size;  /* 2 cells = 2*cell_size, half = cell_size */

    hala_descriptor_set_t* desc =
        (hala_descriptor_set_t*)hala_calloc(1, sizeof(hala_descriptor_set_t));
    if (!desc) {
        hala_array_decref(gx);
        hala_array_decref(gy);
        return NULL;
    }

    desc->count = keypoints->count;
    desc->dim = dim;
    desc->data = (float*)hala_calloc((size_t)desc->count * dim, sizeof(float));
    if (!desc->data) {
        hala_free(desc);
        hala_array_decref(gx);
        hala_array_decref(gy);
        return NULL;
    }

    double bin_width = M_PI / (double)num_bins;

    for (int32_t ki = 0; ki < keypoints->count; ki++) {
        int64_t cx = (int64_t)keypoints->points[ki].x;
        int64_t cy = (int64_t)keypoints->points[ki].y;

        if (cx - patch_half < 0 || cx + patch_half >= W ||
            cy - patch_half < 0 || cy + patch_half >= H) {
            continue;
        }

        float* d = desc->data + (size_t)ki * dim;

        /* 2x2 grid of cells */
        for (int ci = 0; ci < 2; ci++) {
            for (int cj = 0; cj < 2; cj++) {
                int64_t cell_y0 = cy + (ci - 1) * cell_size;
                int64_t cell_x0 = cx + (cj - 1) * cell_size;
                int cell_idx = ci * 2 + cj;

                for (int64_t py = cell_y0; py < cell_y0 + cell_size; py++) {
                    for (int64_t px = cell_x0; px < cell_x0 + cell_size; px++) {
                        if (py < 0 || py >= H || px < 0 || px >= W) continue;
                        double vx = hala_array_get_f64(gx, py * W + px);
                        double vy = hala_array_get_f64(gy, py * W + px);
                        double magnitude = sqrt(vx * vx + vy * vy);
                        double angle = atan2(vy, vx);
                        if (angle < 0) angle += M_PI;  /* unsigned gradient [0, PI) */

                        int bin = (int)(angle / bin_width);
                        if (bin >= num_bins) bin = num_bins - 1;
                        d[cell_idx * num_bins + bin] += (float)magnitude;
                    }
                }
            }
        }

        /* L2 normalize */
        float norm = 0.0f;
        for (int32_t j = 0; j < dim; j++)
            norm += d[j] * d[j];
        norm = sqrtf(norm);
        if (norm > 1e-6f) {
            for (int32_t j = 0; j < dim; j++)
                d[j] /= norm;
        }
    }

    hala_array_decref(gx);
    hala_array_decref(gy);
    return desc;
}


/* ======================================================================
 *  E. Feature Matching
 * ====================================================================== */

void hala_match_set_free(hala_match_set_t* matches) {
    if (!matches) return;
    hala_free(matches->matches);
    hala_free(matches);
}

static float desc_l2_dist(const float* a, const float* b, int32_t dim) {
    float sum = 0.0f;
    for (int32_t i = 0; i < dim; i++) {
        float d = a[i] - b[i];
        sum += d * d;
    }
    return sqrtf(sum);
}

hala_match_set_t* hala_match_bruteforce(
    const hala_descriptor_set_t* query,
    const hala_descriptor_set_t* train)
{
    if (!query || !train) return NULL;
    if (query->dim != train->dim) return NULL;
    if (query->count == 0 || train->count == 0) return NULL;

    int32_t dim = query->dim;

    hala_match_set_t* ms = (hala_match_set_t*)hala_calloc(1, sizeof(hala_match_set_t));
    if (!ms) return NULL;

    ms->matches = (hala_match_t*)hala_alloc((size_t)query->count * sizeof(hala_match_t));
    if (!ms->matches) {
        hala_free(ms);
        return NULL;
    }
    ms->count = query->count;
    ms->capacity = query->count;

    for (int32_t qi = 0; qi < query->count; qi++) {
        const float* qd = query->data + (size_t)qi * dim;
        float best_dist = FLT_MAX;
        int32_t best_idx = 0;

        for (int32_t ti = 0; ti < train->count; ti++) {
            const float* td = train->data + (size_t)ti * dim;
            float d = desc_l2_dist(qd, td, dim);
            if (d < best_dist) {
                best_dist = d;
                best_idx = ti;
            }
        }

        ms->matches[qi].query_idx = qi;
        ms->matches[qi].train_idx = best_idx;
        ms->matches[qi].distance = best_dist;
    }

    return ms;
}

hala_match_set_t* hala_match_ratio_test(
    const hala_descriptor_set_t* query,
    const hala_descriptor_set_t* train,
    float ratio_threshold)
{
    if (!query || !train) return NULL;
    if (query->dim != train->dim) return NULL;
    if (query->count == 0 || train->count < 2) return NULL;
    if (ratio_threshold <= 0.0f) ratio_threshold = 0.75f;

    int32_t dim = query->dim;

    hala_match_set_t* ms = (hala_match_set_t*)hala_calloc(1, sizeof(hala_match_set_t));
    if (!ms) return NULL;

    ms->matches = (hala_match_t*)hala_alloc((size_t)query->count * sizeof(hala_match_t));
    if (!ms->matches) {
        hala_free(ms);
        return NULL;
    }
    ms->count = 0;
    ms->capacity = query->count;

    for (int32_t qi = 0; qi < query->count; qi++) {
        const float* qd = query->data + (size_t)qi * dim;
        float best1 = FLT_MAX, best2 = FLT_MAX;
        int32_t best_idx = 0;

        for (int32_t ti = 0; ti < train->count; ti++) {
            const float* td = train->data + (size_t)ti * dim;
            float d = desc_l2_dist(qd, td, dim);
            if (d < best1) {
                best2 = best1;
                best1 = d;
                best_idx = ti;
            } else if (d < best2) {
                best2 = d;
            }
        }

        /* Lowe ratio test */
        if (best2 > 1e-12f && (best1 / best2) < ratio_threshold) {
            ms->matches[ms->count].query_idx = qi;
            ms->matches[ms->count].train_idx = best_idx;
            ms->matches[ms->count].distance = best1;
            ms->count++;
        }
    }

    return ms;
}


/* ======================================================================
 *  F. Feature Stability
 * ====================================================================== */

hala_feature_stability_t hala_feature_stability_compute(
    const hala_keypoint_archive_t* kp1,
    const hala_keypoint_archive_t* kp2,
    const hala_match_set_t* matches,
    double position_tolerance)
{
    hala_feature_stability_t report;
    memset(&report, 0, sizeof(report));
    report.detector_name = "unknown";

    if (!kp1 || !kp2) return report;
    if (position_tolerance <= 0.0) position_tolerance = 3.0;

    report.total_keypoints = kp1->count + kp2->count;

    /* Compute mean response across both sets */
    double sum_resp = 0.0;
    for (int32_t i = 0; i < kp1->count; i++)
        sum_resp += fabs(kp1->points[i].response);
    for (int32_t i = 0; i < kp2->count; i++)
        sum_resp += fabs(kp2->points[i].response);
    if (report.total_keypoints > 0)
        report.mean_response = sum_resp / (double)report.total_keypoints;

    if (!matches || matches->count == 0) return report;

    /* Count repeatable keypoints and localization error */
    double tol2 = position_tolerance * position_tolerance;
    int32_t repeatable = 0;
    double loc_error_sum = 0.0;
    int32_t correct_matches = 0;

    for (int32_t i = 0; i < matches->count; i++) {
        int32_t qi = matches->matches[i].query_idx;
        int32_t ti = matches->matches[i].train_idx;

        if (qi < 0 || qi >= kp1->count) continue;
        if (ti < 0 || ti >= kp2->count) continue;

        double dx = kp1->points[qi].x - kp2->points[ti].x;
        double dy = kp1->points[qi].y - kp2->points[ti].y;
        double dist2 = dx * dx + dy * dy;

        if (dist2 <= tol2) {
            repeatable++;
            loc_error_sum += sqrt(dist2);
            correct_matches++;
        }
    }

    report.repeatable_keypoints = repeatable;
    int32_t min_kp = kp1->count < kp2->count ? kp1->count : kp2->count;
    if (min_kp > 0)
        report.repeatability = (double)repeatable / (double)min_kp;

    if (repeatable > 0)
        report.mean_localization_error = loc_error_sum / (double)repeatable;

    if (matches->count > 0)
        report.matching_score = (double)correct_matches / (double)matches->count;

    return report;
}

void hala_feature_stability_print(const hala_feature_stability_t* report) {
    if (!report) return;
    printf("=== Feature Stability Report ===\n");
    printf("  Detector:          %s\n", report->detector_name ? report->detector_name : "unknown");
    printf("  Total keypoints:   %d\n", report->total_keypoints);
    printf("  Repeatable:        %d\n", report->repeatable_keypoints);
    printf("  Repeatability:     %.4f\n", report->repeatability);
    printf("  Mean loc error:    %.4f px\n", report->mean_localization_error);
    printf("  Mean response:     %.4f\n", report->mean_response);
    printf("  Matching score:    %.4f\n", report->matching_score);
    printf("================================\n");
}


/* ======================================================================
 *  G. Detection Configuration
 * ====================================================================== */

hala_detect_config_t hala_detect_config_default(const char* detector_name) {
    hala_detect_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.detector_name = detector_name;
    cfg.nonmax_suppression = true;

    if (!detector_name) {
        cfg.detector_name = "harris";
        cfg.threshold = 1e6;
        cfg.max_features = 500;
        cfg.min_distance = 10.0;
        cfg.block_size = 3;
        cfg.sigma = 1.0;
        cfg.num_octaves = 1;
        cfg.num_scales_per_octave = 1;
        return cfg;
    }

    if (strcmp(detector_name, "harris") == 0) {
        cfg.threshold = 1e6;
        cfg.max_features = 500;
        cfg.min_distance = 10.0;
        cfg.block_size = 3;
        cfg.sigma = 1.0;
        cfg.num_octaves = 1;
        cfg.num_scales_per_octave = 1;
    } else if (strcmp(detector_name, "shi_tomasi") == 0 ||
               strcmp(detector_name, "gftt") == 0) {
        cfg.threshold = 0.01;
        cfg.max_features = 100;
        cfg.min_distance = 10.0;
        cfg.block_size = 3;
        cfg.sigma = 1.0;
        cfg.num_octaves = 1;
        cfg.num_scales_per_octave = 1;
    } else if (strcmp(detector_name, "fast") == 0) {
        cfg.threshold = 20.0;
        cfg.max_features = 1000;
        cfg.min_distance = 5.0;
        cfg.block_size = 0;
        cfg.sigma = 0.0;
        cfg.num_octaves = 1;
        cfg.num_scales_per_octave = 1;
    } else if (strcmp(detector_name, "canny") == 0) {
        cfg.threshold = 100.0;
        cfg.max_features = 0;
        cfg.min_distance = 0.0;
        cfg.block_size = 3;
        cfg.sigma = 1.4;
        cfg.num_octaves = 1;
        cfg.num_scales_per_octave = 1;
    } else if (strcmp(detector_name, "scharr") == 0 ||
               strcmp(detector_name, "prewitt") == 0 ||
               strcmp(detector_name, "laplacian") == 0) {
        cfg.threshold = 50.0;
        cfg.max_features = 0;
        cfg.min_distance = 0.0;
        cfg.block_size = 3;
        cfg.sigma = 1.0;
        cfg.num_octaves = 1;
        cfg.num_scales_per_octave = 1;
    } else {
        /* Generic defaults */
        cfg.threshold = 100.0;
        cfg.max_features = 500;
        cfg.min_distance = 10.0;
        cfg.block_size = 3;
        cfg.sigma = 1.0;
        cfg.num_octaves = 4;
        cfg.num_scales_per_octave = 3;
    }

    return cfg;
}
