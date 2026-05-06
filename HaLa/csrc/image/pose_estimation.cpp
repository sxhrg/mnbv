/**
 * pose_estimation.cpp - Human pose estimation and keypoint detection
 *
 * Part of HaLa Image/CV/Video subsystem - Deep Learning Vision
 */
#define HALA_BUILDING
#include "hala_image.h"
#include "hala_filter.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ======================================================================
 *  Pose Keypoint Definitions
 * ====================================================================== */

typedef enum {
    HALA_POSE_NOSE = 0,
    HALA_POSE_NECK = 1,
    HALA_POSE_RIGHT_SHOULDER = 2,
    HALA_POSE_RIGHT_ELBOW = 3,
    HALA_POSE_RIGHT_WRIST = 4,
    HALA_POSE_LEFT_SHOULDER = 5,
    HALA_POSE_LEFT_ELBOW = 6,
    HALA_POSE_LEFT_WRIST = 7,
    HALA_POSE_RIGHT_HIP = 8,
    HALA_POSE_RIGHT_KNEE = 9,
    HALA_POSE_RIGHT_ANKLE = 10,
    HALA_POSE_LEFT_HIP = 11,
    HALA_POSE_LEFT_KNEE = 12,
    HALA_POSE_LEFT_ANKLE = 13,
    HALA_POSE_RIGHT_EYE = 14,
    HALA_POSE_LEFT_EYE = 15,
    HALA_POSE_RIGHT_EAR = 16,
    HALA_POSE_LEFT_EAR = 17,
    HALA_POSE_NUM_KEYPOINTS = 18
} hala_pose_keypoint_type_t;

typedef struct {
    double x, y;
    double confidence;
    hala_pose_keypoint_type_t type;
} hala_pose_keypoint_t;

typedef struct {
    hala_pose_keypoint_t keypoints[HALA_POSE_NUM_KEYPOINTS];
    double overall_confidence;
} hala_pose_t;

typedef struct {
    int32_t num_poses;
    hala_pose_t* poses;
} hala_pose_result_t;

/* ======================================================================
 *  Heatmap-based Keypoint Detection
 * ====================================================================== */

hala_pose_keypoint_t hala_find_keypoint_from_heatmap(
    const hala_array_t* heatmap,
    hala_pose_keypoint_type_t type,
    double threshold)
{
    hala_pose_keypoint_t kp;
    kp.type = type;
    kp.x = kp.y = 0.0;
    kp.confidence = 0.0;

    if (!heatmap || heatmap->ndim != 2) return kp;

    int64_t H = heatmap->shape[0];
    int64_t W = heatmap->shape[1];

    // Find maximum in heatmap
    double max_val = -1e9;
    int64_t max_y = 0, max_x = 0;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t idx[] = {y, x};
            double val;
            hala_array_get_scalar(heatmap, idx, &val);

            if (val > max_val) {
                max_val = val;
                max_y = y;
                max_x = x;
            }
        }
    }

    if (max_val >= threshold) {
        // Sub-pixel refinement using quadratic interpolation
        double dx = 0.0, dy = 0.0;

        if (max_x > 0 && max_x < W - 1) {
            int64_t left_idx[] = {max_y, max_x - 1};
            int64_t right_idx[] = {max_y, max_x + 1};
            double left, right;
            hala_array_get_scalar(heatmap, left_idx, &left);
            hala_array_get_scalar(heatmap, right_idx, &right);
            dx = 0.5 * (right - left) / (2 * max_val - left - right + 1e-6);
        }

        if (max_y > 0 && max_y < H - 1) {
            int64_t top_idx[] = {max_y - 1, max_x};
            int64_t bottom_idx[] = {max_y + 1, max_x};
            double top, bottom;
            hala_array_get_scalar(heatmap, top_idx, &top);
            hala_array_get_scalar(heatmap, bottom_idx, &bottom);
            dy = 0.5 * (bottom - top) / (2 * max_val - top - bottom + 1e-6);
        }

        kp.x = max_x + dx;
        kp.y = max_y + dy;
        kp.confidence = max_val;
    }

    return kp;
}

/* ======================================================================
 *  Part Affinity Fields (PAF) for Limb Association
 * ====================================================================== */

typedef struct {
    int32_t from_keypoint;
    int32_t to_keypoint;
} hala_limb_connection_t;

static const hala_limb_connection_t POSE_SKELETON[] = {
    {HALA_POSE_NECK, HALA_POSE_RIGHT_SHOULDER},
    {HALA_POSE_RIGHT_SHOULDER, HALA_POSE_RIGHT_ELBOW},
    {HALA_POSE_RIGHT_ELBOW, HALA_POSE_RIGHT_WRIST},
    {HALA_POSE_NECK, HALA_POSE_LEFT_SHOULDER},
    {HALA_POSE_LEFT_SHOULDER, HALA_POSE_LEFT_ELBOW},
    {HALA_POSE_LEFT_ELBOW, HALA_POSE_LEFT_WRIST},
    {HALA_POSE_NECK, HALA_POSE_RIGHT_HIP},
    {HALA_POSE_RIGHT_HIP, HALA_POSE_RIGHT_KNEE},
    {HALA_POSE_RIGHT_KNEE, HALA_POSE_RIGHT_ANKLE},
    {HALA_POSE_NECK, HALA_POSE_LEFT_HIP},
    {HALA_POSE_LEFT_HIP, HALA_POSE_LEFT_KNEE},
    {HALA_POSE_LEFT_KNEE, HALA_POSE_LEFT_ANKLE},
    {HALA_POSE_NECK, HALA_POSE_NOSE},
    {HALA_POSE_NOSE, HALA_POSE_RIGHT_EYE},
    {HALA_POSE_NOSE, HALA_POSE_LEFT_EYE},
    {HALA_POSE_RIGHT_EYE, HALA_POSE_RIGHT_EAR},
    {HALA_POSE_LEFT_EYE, HALA_POSE_LEFT_EAR}
};

static const int32_t NUM_LIMBS = sizeof(POSE_SKELETON) / sizeof(hala_limb_connection_t);

double hala_compute_paf_score(
    const hala_array_t* paf_x,
    const hala_array_t* paf_y,
    const hala_pose_keypoint_t* kp1,
    const hala_pose_keypoint_t* kp2,
    int32_t num_samples)
{
    if (!paf_x || !paf_y || !kp1 || !kp2) return 0.0;

    double dx = kp2->x - kp1->x;
    double dy = kp2->y - kp1->y;
    double norm = sqrt(dx * dx + dy * dy);

    if (norm < 1e-6) return 0.0;

    dx /= norm;
    dy /= norm;

    double score = 0.0;
    int32_t valid_samples = 0;

    for (int32_t i = 0; i < num_samples; i++) {
        double t = (double)i / (num_samples - 1);
        double x = kp1->x + t * (kp2->x - kp1->x);
        double y = kp1->y + t * (kp2->y - kp1->y);

        int64_t ix = (int64_t)x;
        int64_t iy = (int64_t)y;

        if (ix >= 0 && ix < paf_x->shape[1] && iy >= 0 && iy < paf_x->shape[0]) {
            int64_t idx[] = {iy, ix};
            double paf_x_val, paf_y_val;
            hala_array_get_scalar(paf_x, idx, &paf_x_val);
            hala_array_get_scalar(paf_y, idx, &paf_y_val);

            score += dx * paf_x_val + dy * paf_y_val;
            valid_samples++;
        }
    }

    return valid_samples > 0 ? score / valid_samples : 0.0;
}

/* ======================================================================
 *  Multi-Person Pose Estimation
 * ====================================================================== */

hala_pose_result_t* hala_detect_poses_from_heatmaps(
    const hala_array_t* heatmaps,
    const hala_array_t* pafs,
    double keypoint_threshold,
    double paf_threshold)
{
    if (!heatmaps || heatmaps->ndim != 3) return NULL;
    // heatmaps: [num_keypoints, height, width]
    // pafs: [2 * num_limbs, height, width]

    int32_t num_keypoints = (int32_t)heatmaps->shape[0];
    int64_t H = heatmaps->shape[1];
    int64_t W = heatmaps->shape[2];

    // Detect all keypoint candidates
    std::vector<std::vector<hala_pose_keypoint_t>> all_keypoints(num_keypoints);

    for (int32_t k = 0; k < num_keypoints; k++) {
        // Extract heatmap for this keypoint
        int64_t hm_shape[] = {H, W};
        hala_array_t* heatmap = hala_array_zeros(2, hm_shape, HALA_F64);
        if (!heatmap) continue;

        for (int64_t y = 0; y < H; y++) {
            for (int64_t x = 0; x < W; x++) {
                int64_t src_idx[] = {k, y, x};
                int64_t dst_idx[] = {y, x};
                double val;
                hala_array_get_scalar(heatmaps, src_idx, &val);
                hala_array_set_scalar(heatmap, dst_idx, &val);
            }
        }

        // Find local maxima (simplified: just find top candidates)
        for (int32_t i = 0; i < 10; i++) { // Max 10 candidates per keypoint
            hala_pose_keypoint_t kp = hala_find_keypoint_from_heatmap(
                heatmap, (hala_pose_keypoint_type_t)k, keypoint_threshold);

            if (kp.confidence > 0) {
                all_keypoints[k].push_back(kp);

                // Suppress this peak
                int64_t y = (int64_t)kp.y;
                int64_t x = (int64_t)kp.x;
                for (int32_t dy = -2; dy <= 2; dy++) {
                    for (int32_t dx = -2; dx <= 2; dx++) {
                        if (y + dy >= 0 && y + dy < H && x + dx >= 0 && x + dx < W) {
                            int64_t idx[] = {y + dy, x + dx};
                            double zero = 0.0;
                            hala_array_set_scalar(heatmap, idx, &zero);
                        }
                    }
                }
            } else {
                break;
            }
        }

        hala_array_decref(heatmap);
    }

    // Simplified: create one pose per detected neck keypoint
    std::vector<hala_pose_t> poses;

    if (!all_keypoints[HALA_POSE_NECK].empty()) {
        for (const auto& neck : all_keypoints[HALA_POSE_NECK]) {
            hala_pose_t pose;
            memset(&pose, 0, sizeof(hala_pose_t));

            pose.keypoints[HALA_POSE_NECK] = neck;

            // Find closest keypoint for each type
            for (int32_t k = 0; k < num_keypoints; k++) {
                if (k == HALA_POSE_NECK) continue;

                double min_dist = 1e9;
                int32_t best_idx = -1;

                for (size_t i = 0; i < all_keypoints[k].size(); i++) {
                    double dx = all_keypoints[k][i].x - neck.x;
                    double dy = all_keypoints[k][i].y - neck.y;
                    double dist = sqrt(dx * dx + dy * dy);

                    if (dist < min_dist) {
                        min_dist = dist;
                        best_idx = (int32_t)i;
                    }
                }

                if (best_idx >= 0 && min_dist < 100.0) { // Distance threshold
                    pose.keypoints[k] = all_keypoints[k][best_idx];
                }
            }

            // Compute overall confidence
            double total_conf = 0.0;
            int32_t valid_kps = 0;
            for (int32_t k = 0; k < num_keypoints; k++) {
                if (pose.keypoints[k].confidence > 0) {
                    total_conf += pose.keypoints[k].confidence;
                    valid_kps++;
                }
            }
            pose.overall_confidence = valid_kps > 0 ? total_conf / valid_kps : 0.0;

            if (pose.overall_confidence > keypoint_threshold) {
                poses.push_back(pose);
            }
        }
    }

    // Create result
    hala_pose_result_t* result = (hala_pose_result_t*)malloc(sizeof(hala_pose_result_t));
    if (!result) return NULL;

    result->num_poses = (int32_t)poses.size();
    result->poses = (hala_pose_t*)malloc(sizeof(hala_pose_t) * poses.size());
    if (!result->poses) {
        free(result);
        return NULL;
    }

    memcpy(result->poses, poses.data(), sizeof(hala_pose_t) * poses.size());
    return result;
}

void hala_pose_result_free(hala_pose_result_t* result) {
    if (result) {
        if (result->poses) free(result->poses);
        free(result);
    }
}

/* ======================================================================
 *  Pose Visualization
 * ====================================================================== */

hala_array_t* hala_draw_pose(
    const hala_array_t* img,
    const hala_pose_t* pose,
    double thickness)
{
    if (!img || !pose || img->ndim != 3) return NULL;

    hala_array_t* result = hala_array_copy(img);
    if (!result) return NULL;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];

    // Draw skeleton connections
    for (int32_t i = 0; i < NUM_LIMBS; i++) {
        const hala_limb_connection_t* limb = &POSE_SKELETON[i];
        const hala_pose_keypoint_t* kp1 = &pose->keypoints[limb->from_keypoint];
        const hala_pose_keypoint_t* kp2 = &pose->keypoints[limb->to_keypoint];

        if (kp1->confidence > 0 && kp2->confidence > 0) {
            // Draw line between keypoints
            int64_t x1 = (int64_t)kp1->x;
            int64_t y1 = (int64_t)kp1->y;
            int64_t x2 = (int64_t)kp2->x;
            int64_t y2 = (int64_t)kp2->y;

            // Bresenham's line algorithm (simplified)
            int64_t dx = abs(x2 - x1);
            int64_t dy = abs(y2 - y1);
            int64_t sx = x1 < x2 ? 1 : -1;
            int64_t sy = y1 < y2 ? 1 : -1;
            int64_t err = dx - dy;

            int64_t x = x1, y = y1;
            while (true) {
                if (x >= 0 && x < W && y >= 0 && y < H) {
                    int64_t idx[] = {y, x, 0};
                    double green = 1.0;
                    hala_array_set_scalar(result, idx, &green);
                }

                if (x == x2 && y == y2) break;

                int64_t e2 = 2 * err;
                if (e2 > -dy) {
                    err -= dy;
                    x += sx;
                }
                if (e2 < dx) {
                    err += dx;
                    y += sy;
                }
            }
        }
    }

    // Draw keypoints
    for (int32_t k = 0; k < HALA_POSE_NUM_KEYPOINTS; k++) {
        const hala_pose_keypoint_t* kp = &pose->keypoints[k];
        if (kp->confidence > 0) {
            int64_t x = (int64_t)kp->x;
            int64_t y = (int64_t)kp->y;

            // Draw circle (simplified: just a few pixels)
            for (int32_t dy = -2; dy <= 2; dy++) {
                for (int32_t dx = -2; dx <= 2; dx++) {
                    if (dx * dx + dy * dy <= 4) {
                        int64_t px = x + dx;
                        int64_t py = y + dy;
                        if (px >= 0 && px < W && py >= 0 && py < H) {
                            int64_t idx[] = {py, px, 0};
                            double red = 1.0;
                            hala_array_set_scalar(result, idx, &red);
                        }
                    }
                }
            }
        }
    }

    return result;
}

/* ======================================================================
 *  Pose Analysis
 * ====================================================================== */

double hala_compute_limb_angle(
    const hala_pose_keypoint_t* kp1,
    const hala_pose_keypoint_t* kp2,
    const hala_pose_keypoint_t* kp3)
{
    if (!kp1 || !kp2 || !kp3) return 0.0;
    if (kp1->confidence == 0 || kp2->confidence == 0 || kp3->confidence == 0)
        return 0.0;

    // Compute angle at kp2
    double v1x = kp1->x - kp2->x;
    double v1y = kp1->y - kp2->y;
    double v2x = kp3->x - kp2->x;
    double v2y = kp3->y - kp2->y;

    double dot = v1x * v2x + v1y * v2y;
    double norm1 = sqrt(v1x * v1x + v1y * v1y);
    double norm2 = sqrt(v2x * v2x + v2y * v2y);

    if (norm1 < 1e-6 || norm2 < 1e-6) return 0.0;

    double cos_angle = dot / (norm1 * norm2);
    cos_angle = std::max(-1.0, std::min(1.0, cos_angle));

    return acos(cos_angle) * 180.0 / M_PI;
}

bool hala_is_pose_standing(const hala_pose_t* pose) {
    if (!pose) return false;

    // Check if person is standing based on keypoint positions
    const hala_pose_keypoint_t* neck = &pose->keypoints[HALA_POSE_NECK];
    const hala_pose_keypoint_t* left_ankle = &pose->keypoints[HALA_POSE_LEFT_ANKLE];
    const hala_pose_keypoint_t* right_ankle = &pose->keypoints[HALA_POSE_RIGHT_ANKLE];

    if (neck->confidence == 0) return false;

    bool has_ankle = left_ankle->confidence > 0 || right_ankle->confidence > 0;
    if (!has_ankle) return false;

    double ankle_y = left_ankle->confidence > 0 ? left_ankle->y : right_ankle->y;

    // Standing if ankles are significantly below neck
    return (ankle_y - neck->y) > 50.0;
}

} /* extern "C" */
