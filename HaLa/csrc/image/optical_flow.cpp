/**
 * optical_flow.cpp - Optical flow estimation (Lucas-Kanade, Farneback)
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
 *  Lucas-Kanade Optical Flow
 * ====================================================================== */

hala_status_t hala_optical_flow_lk(
    const hala_array_t* img1,
    const hala_array_t* img2,
    const hala_array_t* points,
    hala_array_t** flow_out,
    int32_t window_size)
{
    if (!img1 || !img2 || !points || !flow_out) return HALA_ERR_NULL_PTR;
    if (img1->ndim != 2 || img2->ndim != 2) return HALA_ERR_SHAPE;
    if (img1->shape[0] != img2->shape[0] || img1->shape[1] != img2->shape[1])
        return HALA_ERR_SHAPE;

    int64_t H = img1->shape[0], W = img1->shape[1];
    int32_t half = window_size / 2;

    // Compute spatial gradients
    hala_array_t* Ix = hala_sobel(img1, 1);
    hala_array_t* Iy = hala_sobel(img1, 0);
    if (!Ix || !Iy) {
        if (Ix) hala_array_decref(Ix);
        if (Iy) hala_array_decref(Iy);
        return HALA_ERR_ALLOC;
    }

    // Compute temporal gradient
    hala_array_t* It = hala_sub(img2, img1);
    if (!It) {
        hala_array_decref(Ix);
        hala_array_decref(Iy);
        return HALA_ERR_ALLOC;
    }

    int64_t num_points = points->shape[0];
    int64_t flow_shape[] = { num_points, 2 };
    hala_array_t* flow = hala_array_zeros(2, flow_shape, HALA_F64);
    if (!flow) {
        hala_array_decref(Ix);
        hala_array_decref(Iy);
        hala_array_decref(It);
        return HALA_ERR_ALLOC;
    }

    // For each point, solve Lucas-Kanade equation
    for (int64_t p = 0; p < num_points; p++) {
        int64_t pt_idx[] = {p, 0};
        double px, py;
        hala_array_get_scalar(points, pt_idx, &px);
        pt_idx[1] = 1;
        hala_array_get_scalar(points, pt_idx, &py);

        int64_t cx = (int64_t)px;
        int64_t cy = (int64_t)py;

        if (cx < half || cx >= W - half || cy < half || cy >= H - half) {
            continue; // Skip points near border
        }

        // Build system: A^T A [u; v] = A^T b
        double AtA[4] = {0, 0, 0, 0}; // [Ixx, Ixy; Ixy, Iyy]
        double Atb[2] = {0, 0};       // [-Ixt; -Iyt]

        for (int32_t dy = -half; dy <= half; dy++) {
            for (int32_t dx = -half; dx <= half; dx++) {
                int64_t idx[] = {cy + dy, cx + dx};
                double ix, iy, it;
                hala_array_get_scalar(Ix, idx, &ix);
                hala_array_get_scalar(Iy, idx, &iy);
                hala_array_get_scalar(It, idx, &it);

                AtA[0] += ix * ix;
                AtA[1] += ix * iy;
                AtA[3] += iy * iy;
                Atb[0] -= ix * it;
                Atb[1] -= iy * it;
            }
        }
        AtA[2] = AtA[1]; // Symmetric

        // Solve 2x2 system using Cramer's rule
        double det = AtA[0] * AtA[3] - AtA[1] * AtA[2];
        if (fabs(det) > 1e-6) {
            double u = (AtA[3] * Atb[0] - AtA[1] * Atb[1]) / det;
            double v = (AtA[0] * Atb[1] - AtA[2] * Atb[0]) / det;

            int64_t flow_idx[] = {p, 0};
            hala_array_set_scalar(flow, flow_idx, &u);
            flow_idx[1] = 1;
            hala_array_set_scalar(flow, flow_idx, &v);
        }
    }

    hala_array_decref(Ix);
    hala_array_decref(Iy);
    hala_array_decref(It);

    *flow_out = flow;
    return HALA_OK;
}

/* ======================================================================
 *  Dense Optical Flow (Farneback-style)
 * ====================================================================== */

hala_array_t* hala_optical_flow_farneback(
    const hala_array_t* img1,
    const hala_array_t* img2,
    double pyr_scale,
    int32_t levels,
    int32_t winsize,
    int32_t iterations)
{
    if (!img1 || !img2) return NULL;
    if (img1->ndim != 2 || img2->ndim != 2) return NULL;
    if (img1->shape[0] != img2->shape[0] || img1->shape[1] != img2->shape[1])
        return NULL;

    int64_t H = img1->shape[0], W = img1->shape[1];
    int64_t flow_shape[] = { H, W, 2 };
    hala_array_t* flow = hala_array_zeros(3, flow_shape, HALA_F64);
    if (!flow) return NULL;

    // Simplified dense flow: compute gradient-based flow at each pixel
    hala_array_t* Ix = hala_sobel(img1, 1);
    hala_array_t* Iy = hala_sobel(img1, 0);
    hala_array_t* It = hala_sub(img2, img1);

    if (!Ix || !Iy || !It) {
        if (Ix) hala_array_decref(Ix);
        if (Iy) hala_array_decref(Iy);
        if (It) hala_array_decref(It);
        hala_array_decref(flow);
        return NULL;
    }

    int32_t half = winsize / 2;

    for (int64_t y = half; y < H - half; y++) {
        for (int64_t x = half; x < W - half; x++) {
            double AtA[4] = {0, 0, 0, 0};
            double Atb[2] = {0, 0};

            for (int32_t dy = -half; dy <= half; dy++) {
                for (int32_t dx = -half; dx <= half; dx++) {
                    int64_t idx[] = {y + dy, x + dx};
                    double ix, iy, it;
                    hala_array_get_scalar(Ix, idx, &ix);
                    hala_array_get_scalar(Iy, idx, &iy);
                    hala_array_get_scalar(It, idx, &it);

                    AtA[0] += ix * ix;
                    AtA[1] += ix * iy;
                    AtA[3] += iy * iy;
                    Atb[0] -= ix * it;
                    Atb[1] -= iy * it;
                }
            }
            AtA[2] = AtA[1];

            double det = AtA[0] * AtA[3] - AtA[1] * AtA[2];
            if (fabs(det) > 1e-6) {
                double u = (AtA[3] * Atb[0] - AtA[1] * Atb[1]) / det;
                double v = (AtA[0] * Atb[1] - AtA[2] * Atb[0]) / det;

                int64_t flow_idx[] = {y, x, 0};
                hala_array_set_scalar(flow, flow_idx, &u);
                flow_idx[2] = 1;
                hala_array_set_scalar(flow, flow_idx, &v);
            }
        }
    }

    hala_array_decref(Ix);
    hala_array_decref(Iy);
    hala_array_decref(It);

    return flow;
}

/* ======================================================================
 *  Flow Visualization
 * ====================================================================== */

hala_array_t* hala_optical_flow_visualize(const hala_array_t* flow) {
    if (!flow || flow->ndim != 3 || flow->shape[2] != 2) return NULL;

    int64_t H = flow->shape[0], W = flow->shape[1];
    int64_t vis_shape[] = { H, W, 3 };
    hala_array_t* vis = hala_array_zeros(3, vis_shape, HALA_F64);
    if (!vis) return NULL;

    // Convert flow to HSV color (hue = direction, value = magnitude)
    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx[] = {y, x, 0};
            double u, v;
            hala_array_get_scalar(flow, idx, &u);
            idx[2] = 1;
            hala_array_get_scalar(flow, idx, &v);

            double mag = sqrt(u * u + v * v);
            double angle = atan2(v, u);

            // HSV: H = angle, S = 1, V = normalized magnitude
            double hue = (angle + M_PI) / (2 * M_PI); // [0, 1]
            double sat = 1.0;
            double val = fmin(mag / 10.0, 1.0); // Normalize magnitude

            // Simple HSV to RGB conversion
            double r, g, b;
            int h_i = (int)(hue * 6);
            double f = hue * 6 - h_i;
            double p = val * (1 - sat);
            double q = val * (1 - f * sat);
            double t = val * (1 - (1 - f) * sat);

            switch (h_i % 6) {
                case 0: r = val; g = t; b = p; break;
                case 1: r = q; g = val; b = p; break;
                case 2: r = p; g = val; b = t; break;
                case 3: r = p; g = q; b = val; break;
                case 4: r = t; g = p; b = val; break;
                case 5: r = val; g = p; b = q; break;
                default: r = g = b = 0;
            }

            int64_t vis_idx[] = {y, x, 0};
            hala_array_set_scalar(vis, vis_idx, &r);
            vis_idx[2] = 1;
            hala_array_set_scalar(vis, vis_idx, &g);
            vis_idx[2] = 2;
            hala_array_set_scalar(vis, vis_idx, &b);
        }
    }

    return vis;
}

} /* extern "C" */
