/**
 * object_detection.cpp - HOG, Haar cascades, and classical object detection
 *
 * Part of HaLa Image/CV/Video subsystem - Advanced Computer Vision
 */
#define HALA_BUILDING
#include "hala_image.h"
#include "hala_filter.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ======================================================================
 *  HOG (Histogram of Oriented Gradients) Feature Descriptor
 * ====================================================================== */

typedef struct {
    int32_t cell_size;
    int32_t block_size;
    int32_t num_bins;
    bool signed_gradients;
} hala_hog_params_t;

hala_array_t* hala_hog_compute(
    const hala_array_t* img,
    const hala_hog_params_t* params)
{
    if (!img || !params || img->ndim != 2) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int32_t cell_size = params->cell_size;
    int32_t block_size = params->block_size;
    int32_t num_bins = params->num_bins;

    // Compute gradients
    hala_array_t* gx = hala_sobel(img, 1);
    hala_array_t* gy = hala_sobel(img, 0);
    if (!gx || !gy) {
        if (gx) hala_array_decref(gx);
        if (gy) hala_array_decref(gy);
        return NULL;
    }

    // Compute gradient magnitude and orientation
    int64_t cells_h = H / cell_size;
    int64_t cells_w = W / cell_size;

    std::vector<std::vector<std::vector<double>>> cell_histograms(
        cells_h, std::vector<std::vector<double>>(cells_w, std::vector<double>(num_bins, 0.0)));

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx[] = {y, x};
            double dx, dy;
            hala_array_get_scalar(gx, idx, &dx);
            hala_array_get_scalar(gy, idx, &dy);

            double magnitude = sqrt(dx * dx + dy * dy);
            double angle = atan2(dy, dx);

            if (!params->signed_gradients) {
                if (angle < 0) angle += M_PI;
                angle = angle * num_bins / M_PI;
            } else {
                angle = (angle + M_PI) * num_bins / (2 * M_PI);
            }

            int64_t cell_y = y / cell_size;
            int64_t cell_x = x / cell_size;

            if (cell_y < cells_h && cell_x < cells_w) {
                int32_t bin = (int32_t)angle % num_bins;
                cell_histograms[cell_y][cell_x][bin] += magnitude;
            }
        }
    }

    hala_array_decref(gx);
    hala_array_decref(gy);

    // Block normalization
    int64_t blocks_h = cells_h - block_size + 1;
    int64_t blocks_w = cells_w - block_size + 1;
    int64_t feature_dim = blocks_h * blocks_w * block_size * block_size * num_bins;

    int64_t hog_shape[] = { feature_dim };
    hala_array_t* hog = hala_array_zeros(1, hog_shape, HALA_F64);
    if (!hog) return NULL;

    int64_t feat_idx = 0;
    for (int64_t by = 0; by < blocks_h; by++) {
        for (int64_t bx = 0; bx < blocks_w; bx++) {
            // Collect block histogram
            std::vector<double> block_hist;
            for (int32_t cy = 0; cy < block_size; cy++) {
                for (int32_t cx = 0; cx < block_size; cx++) {
                    for (int32_t b = 0; b < num_bins; b++) {
                        block_hist.push_back(cell_histograms[by + cy][bx + cx][b]);
                    }
                }
            }

            // L2 normalization
            double norm = 0.0;
            for (double v : block_hist) norm += v * v;
            norm = sqrt(norm + 1e-6);

            for (double v : block_hist) {
                hala_array_set_f64(hog, feat_idx++, v / norm);
            }
        }
    }

    return hog;
}

/* ======================================================================
 *  Haar-like Features
 * ====================================================================== */

typedef enum {
    HALA_HAAR_EDGE_HORIZONTAL,
    HALA_HAAR_EDGE_VERTICAL,
    HALA_HAAR_LINE_HORIZONTAL,
    HALA_HAAR_LINE_VERTICAL,
    HALA_HAAR_DIAGONAL
} hala_haar_type_t;

typedef struct {
    hala_haar_type_t type;
    int32_t x, y, width, height;
} hala_haar_feature_t;

// Compute integral image for fast rectangle sum
hala_array_t* hala_integral_image(const hala_array_t* img) {
    if (!img || img->ndim != 2) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    int64_t shape[] = { H, W };
    hala_array_t* integral = hala_array_zeros(2, shape, HALA_F64);
    if (!integral) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx[] = {y, x};
            double val;
            hala_array_get_scalar(img, idx, &val);

            double sum = val;
            if (y > 0) {
                int64_t top_idx[] = {y - 1, x};
                double top;
                hala_array_get_scalar(integral, top_idx, &top);
                sum += top;
            }
            if (x > 0) {
                int64_t left_idx[] = {y, x - 1};
                double left;
                hala_array_get_scalar(integral, left_idx, &left);
                sum += left;
            }
            if (y > 0 && x > 0) {
                int64_t diag_idx[] = {y - 1, x - 1};
                double diag;
                hala_array_get_scalar(integral, diag_idx, &diag);
                sum -= diag;
            }

            hala_array_set_scalar(integral, idx, &sum);
        }
    }

    return integral;
}

double hala_integral_rect_sum(
    const hala_array_t* integral,
    int32_t x, int32_t y,
    int32_t width, int32_t height)
{
    if (!integral) return 0.0;

    int64_t H = integral->shape[0], W = integral->shape[1];

    int32_t x1 = x - 1, y1 = y - 1;
    int32_t x2 = x + width - 1, y2 = y + height - 1;

    double sum = 0.0;

    if (x2 < W && y2 < H) {
        int64_t idx[] = {y2, x2};
        hala_array_get_scalar(integral, idx, &sum);
    }

    if (x1 >= 0 && y2 < H) {
        int64_t idx[] = {y2, x1};
        double val;
        hala_array_get_scalar(integral, idx, &val);
        sum -= val;
    }

    if (y1 >= 0 && x2 < W) {
        int64_t idx[] = {y1, x2};
        double val;
        hala_array_get_scalar(integral, idx, &val);
        sum -= val;
    }

    if (x1 >= 0 && y1 >= 0) {
        int64_t idx[] = {y1, x1};
        double val;
        hala_array_get_scalar(integral, idx, &val);
        sum += val;
    }

    return sum;
}

double hala_haar_feature_compute(
    const hala_array_t* integral,
    const hala_haar_feature_t* feature)
{
    if (!integral || !feature) return 0.0;

    int32_t x = feature->x, y = feature->y;
    int32_t w = feature->width, h = feature->height;

    switch (feature->type) {
        case HALA_HAAR_EDGE_HORIZONTAL: {
            double top = hala_integral_rect_sum(integral, x, y, w, h/2);
            double bottom = hala_integral_rect_sum(integral, x, y + h/2, w, h/2);
            return bottom - top;
        }
        case HALA_HAAR_EDGE_VERTICAL: {
            double left = hala_integral_rect_sum(integral, x, y, w/2, h);
            double right = hala_integral_rect_sum(integral, x + w/2, y, w/2, h);
            return right - left;
        }
        case HALA_HAAR_LINE_HORIZONTAL: {
            double top = hala_integral_rect_sum(integral, x, y, w, h/3);
            double mid = hala_integral_rect_sum(integral, x, y + h/3, w, h/3);
            double bottom = hala_integral_rect_sum(integral, x, y + 2*h/3, w, h/3);
            return mid - (top + bottom) / 2.0;
        }
        case HALA_HAAR_LINE_VERTICAL: {
            double left = hala_integral_rect_sum(integral, x, y, w/3, h);
            double mid = hala_integral_rect_sum(integral, x + w/3, y, w/3, h);
            double right = hala_integral_rect_sum(integral, x + 2*w/3, y, w/3, h);
            return mid - (left + right) / 2.0;
        }
        case HALA_HAAR_DIAGONAL: {
            double tl = hala_integral_rect_sum(integral, x, y, w/2, h/2);
            double tr = hala_integral_rect_sum(integral, x + w/2, y, w/2, h/2);
            double bl = hala_integral_rect_sum(integral, x, y + h/2, w/2, h/2);
            double br = hala_integral_rect_sum(integral, x + w/2, y + h/2, w/2, h/2);
            return (tl + br) - (tr + bl);
        }
    }

    return 0.0;
}

/* ======================================================================
 *  Sliding Window Detection
 * ====================================================================== */

typedef struct {
    int32_t x, y, width, height;
    double score;
} hala_detection_t;

typedef struct {
    int32_t num_detections;
    hala_detection_t* detections;
} hala_detection_list_t;

hala_detection_list_t* hala_sliding_window_detect(
    const hala_array_t* img,
    int32_t window_width,
    int32_t window_height,
    int32_t stride,
    double (*classifier)(const hala_array_t*, void*),
    void* classifier_data,
    double threshold)
{
    if (!img || !classifier) return NULL;

    int64_t H = img->shape[0], W = img->shape[1];
    std::vector<hala_detection_t> detections;

    for (int64_t y = 0; y <= H - window_height; y += stride) {
        for (int64_t x = 0; x <= W - window_width; x += stride) {
            // Extract window
            int64_t win_shape[] = { window_height, window_width };
            hala_array_t* window = hala_array_zeros(2, win_shape, HALA_F64);
            if (!window) continue;

            for (int32_t wy = 0; wy < window_height; wy++) {
                for (int32_t wx = 0; wx < window_width; wx++) {
                    int64_t img_idx[] = {y + wy, x + wx};
                    int64_t win_idx[] = {wy, wx};
                    double val;
                    hala_array_get_scalar(img, img_idx, &val);
                    hala_array_set_scalar(window, win_idx, &val);
                }
            }

            double score = classifier(window, classifier_data);
            hala_array_decref(window);

            if (score >= threshold) {
                hala_detection_t det;
                det.x = (int32_t)x;
                det.y = (int32_t)y;
                det.width = window_width;
                det.height = window_height;
                det.score = score;
                detections.push_back(det);
            }
        }
    }

    hala_detection_list_t* result = (hala_detection_list_t*)malloc(sizeof(hala_detection_list_t));
    if (!result) return NULL;

    result->num_detections = (int32_t)detections.size();
    result->detections = (hala_detection_t*)malloc(sizeof(hala_detection_t) * detections.size());
    if (!result->detections) {
        free(result);
        return NULL;
    }

    memcpy(result->detections, detections.data(), sizeof(hala_detection_t) * detections.size());
    return result;
}

void hala_detection_list_free(hala_detection_list_t* list) {
    if (list) {
        if (list->detections) free(list->detections);
        free(list);
    }
}

/* ======================================================================
 *  Non-Maximum Suppression
 * ====================================================================== */

double hala_iou(const hala_detection_t* a, const hala_detection_t* b) {
    int32_t x1 = std::max(a->x, b->x);
    int32_t y1 = std::max(a->y, b->y);
    int32_t x2 = std::min(a->x + a->width, b->x + b->width);
    int32_t y2 = std::min(a->y + a->height, b->y + b->height);

    if (x2 <= x1 || y2 <= y1) return 0.0;

    int32_t intersection = (x2 - x1) * (y2 - y1);
    int32_t area_a = a->width * a->height;
    int32_t area_b = b->width * b->height;
    int32_t union_area = area_a + area_b - intersection;

    return (double)intersection / union_area;
}

hala_detection_list_t* hala_nms(
    const hala_detection_list_t* detections,
    double iou_threshold)
{
    if (!detections || detections->num_detections == 0) return NULL;

    std::vector<hala_detection_t> dets(
        detections->detections,
        detections->detections + detections->num_detections);

    // Sort by score (descending)
    std::sort(dets.begin(), dets.end(),
        [](const hala_detection_t& a, const hala_detection_t& b) {
            return a.score > b.score;
        });

    std::vector<bool> suppressed(dets.size(), false);
    std::vector<hala_detection_t> result;

    for (size_t i = 0; i < dets.size(); i++) {
        if (suppressed[i]) continue;

        result.push_back(dets[i]);

        for (size_t j = i + 1; j < dets.size(); j++) {
            if (suppressed[j]) continue;

            double iou = hala_iou(&dets[i], &dets[j]);
            if (iou > iou_threshold) {
                suppressed[j] = true;
            }
        }
    }

    hala_detection_list_t* nms_result = (hala_detection_list_t*)malloc(sizeof(hala_detection_list_t));
    if (!nms_result) return NULL;

    nms_result->num_detections = (int32_t)result.size();
    nms_result->detections = (hala_detection_t*)malloc(sizeof(hala_detection_t) * result.size());
    if (!nms_result->detections) {
        free(nms_result);
        return NULL;
    }

    memcpy(nms_result->detections, result.data(), sizeof(hala_detection_t) * result.size());
    return nms_result;
}

} /* extern "C" */
