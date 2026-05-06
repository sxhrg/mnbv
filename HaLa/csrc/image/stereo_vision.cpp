/**
 * stereo_vision.cpp - Stereo matching, depth estimation, 3D reconstruction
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
#include <limits>

extern "C" {

/* ======================================================================
 *  Block Matching Stereo
 * ====================================================================== */

hala_array_t* hala_stereo_block_matching(
    const hala_array_t* left,
    const hala_array_t* right,
    int32_t block_size,
    int32_t max_disparity)
{
    if (!left || !right) return NULL;
    if (left->ndim != 2 || right->ndim != 2) return NULL;
    if (left->shape[0] != right->shape[0] || left->shape[1] != right->shape[1])
        return NULL;

    int64_t H = left->shape[0], W = left->shape[1];
    int64_t disp_shape[] = { H, W };
    hala_array_t* disparity = hala_array_zeros(2, disp_shape, HALA_F64);
    if (!disparity) return NULL;

    int32_t half = block_size / 2;

    for (int64_t y = half; y < H - half; y++) {
        for (int64_t x = half; x < W - half; x++) {
            double min_sad = std::numeric_limits<double>::max();
            int32_t best_d = 0;

            // Search along epipolar line (horizontal)
            for (int32_t d = 0; d < max_disparity && x - d >= half; d++) {
                double sad = 0.0;

                // Compute SAD (Sum of Absolute Differences)
                for (int32_t dy = -half; dy <= half; dy++) {
                    for (int32_t dx = -half; dx <= half; dx++) {
                        int64_t left_idx[] = {y + dy, x + dx};
                        int64_t right_idx[] = {y + dy, x + dx - d};

                        double left_val, right_val;
                        hala_array_get_scalar(left, left_idx, &left_val);
                        hala_array_get_scalar(right, right_idx, &right_val);

                        sad += fabs(left_val - right_val);
                    }
                }

                if (sad < min_sad) {
                    min_sad = sad;
                    best_d = d;
                }
            }

            int64_t disp_idx[] = {y, x};
            double d_val = (double)best_d;
            hala_array_set_scalar(disparity, disp_idx, &d_val);
        }
    }

    return disparity;
}

/* ======================================================================
 *  Semi-Global Block Matching (SGM)
 * ====================================================================== */

hala_array_t* hala_stereo_sgm(
    const hala_array_t* left,
    const hala_array_t* right,
    int32_t max_disparity,
    double p1,
    double p2)
{
    if (!left || !right) return NULL;
    if (left->ndim != 2 || right->ndim != 2) return NULL;

    int64_t H = left->shape[0], W = left->shape[1];
    int64_t disp_shape[] = { H, W };
    hala_array_t* disparity = hala_array_zeros(2, disp_shape, HALA_F64);
    if (!disparity) return NULL;

    // Simplified SGM: compute matching cost volume
    std::vector<std::vector<std::vector<double>>> cost(H,
        std::vector<std::vector<double>>(W, std::vector<double>(max_disparity, 0.0)));

    // Compute pixel-wise matching cost (Census transform or SAD)
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t left_idx[] = {y, x};
            double left_val;
            hala_array_get_scalar(left, left_idx, &left_val);

            for (int32_t d = 0; d < max_disparity && x - d >= 0; d++) {
                int64_t right_idx[] = {y, x - d};
                double right_val;
                hala_array_get_scalar(right, right_idx, &right_val);

                cost[y][x][d] = fabs(left_val - right_val);
            }
        }
    }

    // Cost aggregation (simplified - only horizontal path)
    std::vector<std::vector<std::vector<double>>> aggregated = cost;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 1; x < W; x++) {
            for (int32_t d = 0; d < max_disparity; d++) {
                double min_prev = std::numeric_limits<double>::max();

                for (int32_t dp = 0; dp < max_disparity; dp++) {
                    double penalty = 0.0;
                    if (dp == d) penalty = 0.0;
                    else if (abs(dp - d) == 1) penalty = p1;
                    else penalty = p2;

                    min_prev = std::min(min_prev, aggregated[y][x-1][dp] + penalty);
                }

                aggregated[y][x][d] = cost[y][x][d] + min_prev;
            }
        }
    }

    // Winner-takes-all disparity selection
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int32_t best_d = 0;
            double min_cost = aggregated[y][x][0];

            for (int32_t d = 1; d < max_disparity; d++) {
                if (aggregated[y][x][d] < min_cost) {
                    min_cost = aggregated[y][x][d];
                    best_d = d;
                }
            }

            int64_t disp_idx[] = {y, x};
            double d_val = (double)best_d;
            hala_array_set_scalar(disparity, disp_idx, &d_val);
        }
    }

    return disparity;
}

/* ======================================================================
 *  Depth from Disparity
 * ====================================================================== */

hala_array_t* hala_disparity_to_depth(
    const hala_array_t* disparity,
    double focal_length,
    double baseline)
{
    if (!disparity || disparity->ndim != 2) return NULL;
    if (focal_length <= 0.0 || baseline <= 0.0) return NULL;

    int64_t H = disparity->shape[0], W = disparity->shape[1];
    int64_t depth_shape[] = { H, W };
    hala_array_t* depth = hala_array_zeros(2, depth_shape, HALA_F64);
    if (!depth) return NULL;

    // Depth = (focal_length * baseline) / disparity
    for (int64_t i = 0; i < H * W; i++) {
        double d = hala_array_get_f64(disparity, i);
        double z = (d > 0.1) ? (focal_length * baseline / d) : 0.0;
        hala_array_set_f64(depth, i, z);
    }

    return depth;
}

/* ======================================================================
 *  3D Point Cloud Reconstruction
 * ====================================================================== */

hala_array_t* hala_reconstruct_3d(
    const hala_array_t* disparity,
    double focal_length,
    double baseline,
    double cx,
    double cy)
{
    if (!disparity || disparity->ndim != 2) return NULL;

    int64_t H = disparity->shape[0], W = disparity->shape[1];
    int64_t points_shape[] = { H * W, 3 };
    hala_array_t* points = hala_array_zeros(2, points_shape, HALA_F64);
    if (!points) return NULL;

    int64_t idx = 0;
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t disp_idx[] = {y, x};
            double d;
            hala_array_get_scalar(disparity, disp_idx, &d);

            if (d > 0.1) {
                double Z = (focal_length * baseline) / d;
                double X = (x - cx) * Z / focal_length;
                double Y = (y - cy) * Z / focal_length;

                int64_t pt_idx[] = {idx, 0};
                hala_array_set_scalar(points, pt_idx, &X);
                pt_idx[1] = 1;
                hala_array_set_scalar(points, pt_idx, &Y);
                pt_idx[1] = 2;
                hala_array_set_scalar(points, pt_idx, &Z);
            }
            idx++;
        }
    }

    return points;
}

/* ======================================================================
 *  Disparity Refinement
 * ====================================================================== */

hala_array_t* hala_disparity_refine(
    const hala_array_t* disparity,
    const hala_array_t* left_img,
    int32_t filter_size)
{
    if (!disparity || !left_img) return NULL;

    // Apply median filter to remove outliers
    hala_array_t* refined = hala_median_filter(disparity, filter_size);
    if (!refined) return NULL;

    // Apply bilateral filter to preserve edges
    hala_array_t* final = hala_bilateral_filter(refined, 5.0, 10.0);
    hala_array_decref(refined);

    return final;
}

/* ======================================================================
 *  Stereo Calibration Support
 * ====================================================================== */

typedef struct {
    double focal_length;
    double baseline;
    double cx, cy;
    double k1, k2, p1, p2; // Distortion coefficients
} hala_stereo_params_t;

hala_stereo_params_t* hala_stereo_params_create(
    double focal_length,
    double baseline,
    double cx,
    double cy)
{
    hala_stereo_params_t* params = (hala_stereo_params_t*)malloc(sizeof(hala_stereo_params_t));
    if (!params) return NULL;

    params->focal_length = focal_length;
    params->baseline = baseline;
    params->cx = cx;
    params->cy = cy;
    params->k1 = params->k2 = params->p1 = params->p2 = 0.0;

    return params;
}

void hala_stereo_params_free(hala_stereo_params_t* params) {
    if (params) free(params);
}

} /* extern "C" */
