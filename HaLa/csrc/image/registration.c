/**
 * registration.c - Template matching, registration, RANSAC, stitching and blending
 *
 * Part of HaLa Image/CV/Video subsystem (Direction 11, Topic 08).
 */
#define HALA_BUILDING
#include "hala_segment.h"
#include "hala_geom.h"
#include "hala_image.h"
#include "hala_fft.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <float.h>

/* ======================================================================
 *  Helper: safe pixel access (2D grayscale F64)
 * ====================================================================== */
static double px_get(const hala_array_t* img, int64_t r, int64_t c)
{
    int64_t H = img->shape[0], W = img->shape[1];
    if (r < 0 || r >= H || c < 0 || c >= W) return 0.0;
    return hala_array_get_f64(img, r * W + c);
}

static void px_set(hala_array_t* img, int64_t r, int64_t c, double v)
{
    int64_t W = img->shape[1];
    hala_array_set_f64(img, r * W + c, v);
}

static uint32_t s_ransac_next_u32(uint32_t* state)
{
    *state = (*state * 1664525u) + 1013904223u;
    return *state;
}

static int s_project_homography(const double M[3][3], double x, double y,
                                double* out_x, double* out_y)
{
    double w = M[2][0] * x + M[2][1] * y + M[2][2];
    if (fabs(w) < 1e-12) return 0;
    *out_x = (M[0][0] * x + M[0][1] * y + M[0][2]) / w;
    *out_y = (M[1][0] * x + M[1][1] * y + M[1][2]) / w;
    return 1;
}

static int32_t s_collect_homography_inliers(const hala_geom_transform_t* t,
                                            const double* src_pts,
                                            const double* dst_pts,
                                            int32_t num_points,
                                            double threshold_sq,
                                            uint8_t* inlier_mask,
                                            double* sum_sq_error)
{
    int32_t count = 0;
    double total_error = 0.0;

    for (int32_t i = 0; i < num_points; i++) {
        double proj_x = 0.0;
        double proj_y = 0.0;
        double dx;
        double dy;
        double err_sq;
        int is_inlier;

        if (!s_project_homography(t->matrix, src_pts[2 * i], src_pts[2 * i + 1], &proj_x, &proj_y)) {
            if (inlier_mask) inlier_mask[i] = 0;
            continue;
        }

        dx = proj_x - dst_pts[2 * i];
        dy = proj_y - dst_pts[2 * i + 1];
        err_sq = dx * dx + dy * dy;
        is_inlier = err_sq <= threshold_sq;

        if (inlier_mask) inlier_mask[i] = (uint8_t)is_inlier;
        if (!is_inlier) continue;

        count++;
        total_error += err_sq;
    }

    if (sum_sq_error) *sum_sq_error = total_error;
    return count;
}

static hala_registration_result_t s_registration_result_from_transform(
    const hala_geom_transform_t* t, int32_t inlier_count, int32_t total_matches, double rmse)
{
    hala_registration_result_t res;
    memset(&res, 0, sizeof(res));
    res.matrix[0][0] = 1.0;
    res.matrix[1][1] = 1.0;
    res.matrix[2][2] = 1.0;
    res.scale = 1.0;
    res.total_matches = total_matches;
    res.inlier_count = inlier_count;
    res.error = rmse;

    if (!t) return res;

    memcpy(res.matrix, t->matrix, sizeof(res.matrix));
    res.tx = res.matrix[0][2];
    res.ty = res.matrix[1][2];
    res.scale = sqrt(res.matrix[0][0] * res.matrix[0][0] +
                     res.matrix[1][0] * res.matrix[1][0]);
    if (res.scale > 1e-15) {
        res.rotation = atan2(res.matrix[1][0], res.matrix[0][0]);
    }
    return res;
}

static void s_get_image_dims(const hala_array_t* img, int64_t* H, int64_t* W, int64_t* C)
{
    *H = img->shape[0];
    *W = img->shape[1];
    *C = (img->ndim == 2) ? 1 : img->shape[2];
}

static int s_images_compatible(const hala_array_t* a, const hala_array_t* b)
{
    int64_t Ha, Wa, Ca;
    int64_t Hb, Wb, Cb;

    if (!a || !b) return 0;
    if ((a->ndim != 2 && a->ndim != 3) || (b->ndim != 2 && b->ndim != 3)) return 0;

    s_get_image_dims(a, &Ha, &Wa, &Ca);
    s_get_image_dims(b, &Hb, &Wb, &Cb);
    return (Ha == Hb) && (Wa == Wb) && (Ca == Cb);
}

static hala_array_t* s_make_image_output(int64_t H, int64_t W, int64_t C, int32_t src_ndim)
{
    if (src_ndim == 2) {
        int64_t shape[2] = { H, W };
        return hala_array_zeros(2, shape, HALA_F64);
    }

    {
        int64_t shape[3] = { H, W, C };
        return hala_array_zeros(3, shape, HALA_F64);
    }
}

static int64_t s_image_flat_index(const hala_array_t* img, int64_t y, int64_t x, int64_t ch)
{
    int64_t W = img->shape[1];
    if (img->ndim == 2) return y * W + x;
    return (y * W + x) * img->shape[2] + ch;
}

static double s_image_get(const hala_array_t* img, int64_t y, int64_t x, int64_t ch)
{
    return hala_array_get_f64(img, s_image_flat_index(img, y, x, ch));
}

static void s_image_set(hala_array_t* img, int64_t y, int64_t x, int64_t ch, double value)
{
    hala_array_set_f64(img, s_image_flat_index(img, y, x, ch), value);
}

static double s_mask_get(const hala_array_t* mask, int64_t y, int64_t x, int64_t ch)
{
    int64_t H, W, C;
    if (!mask) return 0.0;
    if (mask->ndim != 2 && mask->ndim != 3) return 0.0;

    s_get_image_dims(mask, &H, &W, &C);
    if (y < 0 || y >= H || x < 0 || x >= W) return 0.0;

    if (mask->ndim == 2 || C <= 1) {
        return hala_array_get_f64(mask, y * W + x);
    }

    if (ch < 0) ch = 0;
    if (ch >= C) ch = C - 1;
    return hala_array_get_f64(mask, (y * W + x) * C + ch);
}

static double s_clamp01(double x)
{
    if (x < 0.0) return 0.0;
    if (x > 1.0) return 1.0;
    return x;
}

static hala_array_t* s_to_gray_image(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t y, x;
    hala_array_t* out;

    if (!img || (img->ndim != 2 && img->ndim != 3)) return NULL;
    if (img->ndim == 2) return hala_array_copy(img);

    s_get_image_dims(img, &H, &W, &C);
    out = s_make_image_output(H, W, 1, 2);
    if (!out) return NULL;

    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            double gray;
            if (C >= 3) {
                gray = 0.299 * s_image_get(img, y, x, 0) +
                       0.587 * s_image_get(img, y, x, 1) +
                       0.114 * s_image_get(img, y, x, 2);
            } else {
                gray = s_image_get(img, y, x, 0);
            }
            hala_array_set_f64(out, y * W + x, gray);
        }
    }
    return out;
}

static hala_array_t* s_make_support_mask(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t y, x, ch;
    hala_array_t* mask;

    if (!img || (img->ndim != 2 && img->ndim != 3)) return NULL;

    s_get_image_dims(img, &H, &W, &C);
    {
        int64_t shape[2] = { H, W };
        mask = hala_array_zeros(2, shape, HALA_F64);
    }
    if (!mask) return NULL;

    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            double present = 0.0;
            for (ch = 0; ch < C; ch++) {
                if (fabs(s_image_get(img, y, x, ch)) > 1e-12) {
                    present = 1.0;
                    break;
                }
            }
            hala_array_set_f64(mask, y * W + x, present);
        }
    }

    return mask;
}

static hala_array_t* s_prepare_phase_correlation_image(
    const hala_array_t* img,
    int64_t H,
    int64_t W)
{
    hala_array_t* gray = NULL;
    hala_array_t* out = NULL;
    int64_t y;
    int64_t x;

    if (!img || H <= 0 || W <= 0) return NULL;

    gray = s_to_gray_image(img);
    if (!gray) return NULL;

    if (gray->ndim == 2 && gray->shape[0] == H && gray->shape[1] == W) {
        return gray;
    }

    {
        int64_t shape[2] = { H, W };
        out = hala_array_zeros(2, shape, HALA_F64);
    }
    if (!out) {
        hala_array_decref(gray);
        return NULL;
    }

    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            hala_array_set_f64(out, y * W + x, hala_array_get_f64(gray, y * gray->shape[1] + x));
        }
    }

    hala_array_decref(gray);
    return out;
}

static int s_mask_layout_compatible(
    const hala_array_t* mask,
    int64_t H, int64_t W, int64_t C,
    int32_t image_ndim)
{
    if (!mask) return 0;
    if (mask->ndim != 2 && mask->ndim != 3) return 0;
    if (mask->shape[0] != H || mask->shape[1] != W) return 0;
    if (mask->ndim == 2) return 1;
    if (mask->shape[2] <= 0) return 0;
    if (image_ndim == 2 || C <= 1) return 1;
    return mask->shape[2] == 1 || mask->shape[2] == C;
}

static int s_mask_matches_image(const hala_array_t* mask, const hala_array_t* img)
{
    int64_t H, W, C;

    if (!img) return 0;
    if (img->ndim != 2 && img->ndim != 3) return 0;

    s_get_image_dims(img, &H, &W, &C);
    return s_mask_layout_compatible(mask, H, W, C, img->ndim);
}

static hala_array_t* s_expand_mask_for_image(
    const hala_array_t* mask,
    int64_t H, int64_t W, int64_t C,
    int32_t image_ndim)
{
    int64_t y, x, ch;
    hala_array_t* out;

    if (!s_mask_layout_compatible(mask, H, W, C, image_ndim)) return NULL;

    out = s_make_image_output(H, W, C, image_ndim);
    if (!out) return NULL;

    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            if (image_ndim == 2) {
                hala_array_set_f64(out, y * W + x, s_mask_get(mask, y, x, 0));
                continue;
            }
            for (ch = 0; ch < C; ch++) {
                s_image_set(out, y, x, ch, s_mask_get(mask, y, x, ch));
            }
        }
    }

    return out;
}

static hala_array_t* s_pyr_down_average(const hala_array_t* img)
{
    int64_t H, W, C;
    int64_t out_h, out_w;
    int64_t y, x, ch;
    hala_array_t* out;

    if (!img || (img->ndim != 2 && img->ndim != 3)) return NULL;

    s_get_image_dims(img, &H, &W, &C);
    out_h = (H + 1) / 2;
    out_w = (W + 1) / 2;

    out = s_make_image_output(out_h, out_w, C, img->ndim);
    if (!out) return NULL;

    for (y = 0; y < out_h; y++) {
        int64_t y0 = y * 2;
        int64_t y1 = HALA_MIN(y0 + 1, H - 1);
        for (x = 0; x < out_w; x++) {
            int64_t x0 = x * 2;
            int64_t x1 = HALA_MIN(x0 + 1, W - 1);
            for (ch = 0; ch < C; ch++) {
                double value =
                    0.25 * (
                        s_image_get(img, y0, x0, ch) +
                        s_image_get(img, y1, x0, ch) +
                        s_image_get(img, y0, x1, ch) +
                        s_image_get(img, y1, x1, ch)
                    );
                s_image_set(out, y, x, ch, value);
            }
        }
    }

    return out;
}

static hala_array_t* s_pyr_up_repeat_to_size(
    const hala_array_t* img,
    int64_t target_h,
    int64_t target_w)
{
    int64_t H, W, C;
    int64_t y, x, ch;
    hala_array_t* out;

    if (!img || target_h <= 0 || target_w <= 0) return NULL;
    if (img->ndim != 2 && img->ndim != 3) return NULL;

    s_get_image_dims(img, &H, &W, &C);
    out = s_make_image_output(target_h, target_w, C, img->ndim);
    if (!out) return NULL;

    for (y = 0; y < target_h; y++) {
        int64_t src_y = y / 2;
        if (src_y >= H) src_y = H - 1;
        for (x = 0; x < target_w; x++) {
            int64_t src_x = x / 2;
            if (src_x >= W) src_x = W - 1;
            for (ch = 0; ch < C; ch++) {
                s_image_set(out, y, x, ch, s_image_get(img, src_y, src_x, ch));
            }
        }
    }

    return out;
}

static hala_status_t s_build_laplacian_pyramid(
    const hala_array_t* img,
    int32_t num_levels,
    hala_array_t** levels)
{
    hala_array_t** gauss = NULL;
    hala_status_t status = HALA_ERR_ALLOC;
    int32_t level;

    if (!img || !levels || num_levels < 1) return HALA_ERR_INVALID_ARG;

    gauss = (hala_array_t**)hala_calloc((size_t)num_levels, sizeof(hala_array_t*));
    if (!gauss) return HALA_ERR_ALLOC;

    gauss[0] = hala_array_copy(img);
    if (!gauss[0]) goto cleanup;

    for (level = 1; level < num_levels; level++) {
        gauss[level] = s_pyr_down_average(gauss[level - 1]);
        if (!gauss[level]) goto cleanup;
    }

    for (level = 0; level < num_levels - 1; level++) {
        hala_array_t* expanded = s_pyr_up_repeat_to_size(
            gauss[level + 1],
            gauss[level]->shape[0],
            gauss[level]->shape[1]);
        int64_t idx;
        int64_t level_C = (gauss[level]->ndim == 2) ? 1 : gauss[level]->shape[2];

        if (!expanded) goto cleanup;

        levels[level] = s_make_image_output(
            gauss[level]->shape[0],
            gauss[level]->shape[1],
            level_C,
            gauss[level]->ndim);
        if (!levels[level]) {
            hala_array_decref(expanded);
            goto cleanup;
        }

        for (idx = 0; idx < gauss[level]->size; idx++) {
            hala_array_set_f64(
                levels[level],
                idx,
                hala_array_get_f64(gauss[level], idx) - hala_array_get_f64(expanded, idx));
        }

        hala_array_decref(expanded);
    }

    levels[num_levels - 1] = hala_array_copy(gauss[num_levels - 1]);
    if (!levels[num_levels - 1]) goto cleanup;

    status = HALA_OK;

cleanup:
    if (status != HALA_OK) {
        for (level = 0; level < num_levels; level++) {
            if (levels[level]) {
                hala_array_decref(levels[level]);
                levels[level] = NULL;
            }
        }
    }
    if (gauss) {
        for (level = 0; level < num_levels; level++) {
            if (gauss[level]) hala_array_decref(gauss[level]);
        }
        hala_free(gauss);
    }
    return status;
}

static hala_array_t* s_reconstruct_laplacian_pyramid(hala_array_t** levels, int32_t num_levels)
{
    hala_array_t* current;
    int32_t level;

    if (!levels || num_levels < 1 || !levels[num_levels - 1]) return NULL;

    current = hala_array_copy(levels[num_levels - 1]);
    if (!current) return NULL;

    for (level = num_levels - 2; level >= 0; level--) {
        hala_array_t* expanded;
        hala_array_t* sum;
        int64_t idx;
        int64_t level_C;

        if (!levels[level]) {
            hala_array_decref(current);
            return NULL;
        }

        expanded = s_pyr_up_repeat_to_size(current, levels[level]->shape[0], levels[level]->shape[1]);
        hala_array_decref(current);
        if (!expanded) return NULL;

        level_C = (levels[level]->ndim == 2) ? 1 : levels[level]->shape[2];
        sum = s_make_image_output(
            levels[level]->shape[0],
            levels[level]->shape[1],
            level_C,
            levels[level]->ndim);
        if (!sum) {
            hala_array_decref(expanded);
            return NULL;
        }

        for (idx = 0; idx < levels[level]->size; idx++) {
            hala_array_set_f64(
                sum,
                idx,
                hala_array_get_f64(expanded, idx) + hala_array_get_f64(levels[level], idx));
        }

        hala_array_decref(expanded);
        current = sum;
    }

    return current;
}

static void s_release_levels(hala_array_t** levels, int32_t num_levels)
{
    int32_t i;
    if (!levels) return;
    for (i = 0; i < num_levels; i++) {
        if (levels[i]) {
            hala_array_decref(levels[i]);
            levels[i] = NULL;
        }
    }
}

static int32_t s_limit_pyramid_levels(int64_t H, int64_t W, int32_t requested)
{
    int32_t levels = 1;
    int64_t cur_h = H;
    int64_t cur_w = W;

    if (requested < 1) requested = 1;

    while (levels < requested && cur_h > 1 && cur_w > 1) {
        cur_h = (cur_h + 1) / 2;
        cur_w = (cur_w + 1) / 2;
        levels++;
    }
    return levels;
}

static hala_array_t* s_blend_feather_with_masks(
    const hala_array_t* img_a,
    const hala_array_t* img_b,
    const hala_array_t* mask_a,
    const hala_array_t* mask_b,
    int32_t feather_width)
{
    const double eps = 1e-8;
    int64_t H, W, C;
    int64_t y, x, ch;
    hala_array_t* out;

    if (!s_images_compatible(img_a, img_b)) return NULL;
    if (!mask_a || !mask_b || mask_a->ndim != 2 || mask_b->ndim != 2) return NULL;
    if (mask_a->shape[0] != img_a->shape[0] || mask_a->shape[1] != img_a->shape[1]) return NULL;
    if (mask_b->shape[0] != img_a->shape[0] || mask_b->shape[1] != img_a->shape[1]) return NULL;

    if (feather_width <= 0) feather_width = 1;

    s_get_image_dims(img_a, &H, &W, &C);
    out = s_make_image_output(H, W, C, img_a->ndim);
    if (!out) return NULL;

    for (y = 0; y < H; y++) {
        int64_t overlap_start = -1;
        int64_t overlap_end = -1;
        double seam = 0.0;
        int64_t transition_start = -1;
        int64_t transition_end = -1;

        for (x = 0; x < W; x++) {
            double ma = s_mask_get(mask_a, y, x, 0);
            double mb = s_mask_get(mask_b, y, x, 0);
            if (ma > eps && mb > eps) {
                if (overlap_start < 0) overlap_start = x;
                overlap_end = x;
            }
        }

        if (overlap_start >= 0) {
            int64_t half_band = HALA_MAX((int32_t)1, feather_width / 2);
            seam = 0.5 * (double)(overlap_start + overlap_end);
            transition_start = (int64_t)floor(seam) - half_band;
            transition_end = (int64_t)floor(seam) + half_band;
            if (transition_start < overlap_start) transition_start = overlap_start;
            if (transition_end > overlap_end) transition_end = overlap_end;
        }

        for (x = 0; x < W; x++) {
            double ma = s_mask_get(mask_a, y, x, 0);
            double mb = s_mask_get(mask_b, y, x, 0);
            double wa = 0.0;
            double wb = 0.0;
            double denom;

            if (ma > eps && mb > eps) {
                double ramp_b;
                if (overlap_start < 0) {
                    ramp_b = 0.5;
                } else if (transition_end <= transition_start) {
                    ramp_b = (x >= overlap_end) ? 1.0 : 0.0;
                } else if (x <= transition_start) {
                    ramp_b = 0.0;
                } else if (x >= transition_end) {
                    ramp_b = 1.0;
                } else {
                    ramp_b = (double)(x - transition_start) /
                             (double)(transition_end - transition_start);
                }
                wa = ma * (1.0 - ramp_b);
                wb = mb * ramp_b;
            } else if (ma > eps) {
                wa = ma;
            } else if (mb > eps) {
                wb = mb;
            }

            denom = wa + wb;
            if (denom <= eps) continue;

            for (ch = 0; ch < C; ch++) {
                double va = s_image_get(img_a, y, x, ch);
                double vb = s_image_get(img_b, y, x, ch);
                s_image_set(out, y, x, ch, (wa * va + wb * vb) / denom);
            }
        }
    }

    return out;
}

/* ======================================================================
 *  A1. Template Matching - NCC (Normalized Cross-Correlation)
 * ====================================================================== */

HALA_EXPORT hala_array_t* hala_template_match_ncc(
    const hala_array_t* img, const hala_array_t* templ)
{
    if (!img || !templ) return NULL;
    if (img->ndim != 2 || templ->ndim != 2) return NULL;
    int64_t H  = img->shape[0],   W  = img->shape[1];
    int64_t tH = templ->shape[0], tW = templ->shape[1];
    int64_t rH = H - tH + 1,     rW = W - tW + 1;
    if (rH <= 0 || rW <= 0) return NULL;

    int64_t shape[2] = { rH, rW };
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    int64_t tN = tH * tW;
    double t_sum = 0.0;
    for (int64_t i = 0; i < tN; i++)
        t_sum += hala_array_get_f64(templ, i);
    double t_mean = t_sum / tN;

    double t_energy = 0.0;
    for (int64_t i = 0; i < tN; i++) {
        double d = hala_array_get_f64(templ, i) - t_mean;
        t_energy += d * d;
    }
    double t_std = sqrt(t_energy);
    if (t_std < 1e-15) t_std = 1e-15;

    for (int64_t r = 0; r < rH; r++) {
        for (int64_t c = 0; c < rW; c++) {
            double p_sum = 0.0;
            for (int64_t tr = 0; tr < tH; tr++)
                for (int64_t tc = 0; tc < tW; tc++)
                    p_sum += px_get(img, r + tr, c + tc);
            double p_mean = p_sum / tN;
            double cc = 0.0, p_energy = 0.0;
            for (int64_t tr = 0; tr < tH; tr++) {
                for (int64_t tc = 0; tc < tW; tc++) {
                    double pv = px_get(img, r + tr, c + tc) - p_mean;
                    double tv = hala_array_get_f64(templ, tr * tW + tc) - t_mean;
                    cc += pv * tv;
                    p_energy += pv * pv;
                }
            }
            double p_std = sqrt(p_energy);
            double ncc = (p_std < 1e-15) ? 0.0 : cc / (p_std * t_std);
            px_set(out, r, c, ncc);
        }
    }
    return out;
}

/* ======================================================================
 *  A2. Template Matching - SSD (Sum of Squared Differences)
 * ====================================================================== */

HALA_EXPORT hala_array_t* hala_template_match_ssd(
    const hala_array_t* img, const hala_array_t* templ)
{
    if (!img || !templ) return NULL;
    if (img->ndim != 2 || templ->ndim != 2) return NULL;
    int64_t H  = img->shape[0],   W  = img->shape[1];
    int64_t tH = templ->shape[0], tW = templ->shape[1];
    int64_t rH = H - tH + 1,     rW = W - tW + 1;
    if (rH <= 0 || rW <= 0) return NULL;

    int64_t shape[2] = { rH, rW };
    hala_array_t* out = hala_array_zeros(2, shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t r = 0; r < rH; r++) {
        for (int64_t c = 0; c < rW; c++) {
            double ssd = 0.0;
            for (int64_t tr = 0; tr < tH; tr++)
                for (int64_t tc = 0; tc < tW; tc++) {
                    double d = px_get(img, r+tr, c+tc) -
                               hala_array_get_f64(templ, tr*tW+tc);
                    ssd += d * d;
                }
            px_set(out, r, c, ssd);
        }
    }
    return out;
}

/* ======================================================================
 *  B1. Phase Correlation Registration (FFT cross-power spectrum)
 * ====================================================================== */

HALA_EXPORT hala_registration_result_t hala_register_phase_correlation(
    const hala_array_t* ref, const hala_array_t* moving)
{
    hala_registration_result_t res;
    hala_array_t* ref_work = NULL;
    hala_array_t* mov_work = NULL;
    hala_array_t* ref_fft = NULL;
    hala_array_t* mov_fft = NULL;
    hala_array_t* cross_power = NULL;
    hala_array_t* correlation = NULL;
    int64_t H;
    int64_t W;
    int64_t peak_index = 0;
    double best_mag_sq = -1.0;
    int64_t dy = 0;
    int64_t dx = 0;

    memset(&res, 0, sizeof(res));
    res.matrix[0][0] = 1; res.matrix[1][1] = 1; res.matrix[2][2] = 1;
    res.scale = 1.0;
    res.error = INFINITY;
    if (!ref || !moving) return res;

    H = HALA_MIN(ref->shape[0], moving->shape[0]);
    W = HALA_MIN(ref->shape[1], moving->shape[1]);
    if (H <= 0 || W <= 0) return res;

    ref_work = s_prepare_phase_correlation_image(ref, H, W);
    mov_work = s_prepare_phase_correlation_image(moving, H, W);
    if (!ref_work || !mov_work) goto cleanup;

    ref_fft = hala_fft2(ref_work);
    mov_fft = hala_fft2(mov_work);
    if (!ref_fft || !mov_fft) goto cleanup;
    if (ref_fft->dtype != HALA_C128 || mov_fft->dtype != HALA_C128) goto cleanup;

    {
        int64_t shape[2] = { H, W };
        cross_power = hala_array_empty(2, shape, HALA_C128);
    }
    if (!cross_power) goto cleanup;

    {
        const hala_complex128_t* ref_data = (const hala_complex128_t*)ref_fft->data;
        const hala_complex128_t* mov_data = (const hala_complex128_t*)mov_fft->data;
        hala_complex128_t* cross_data = (hala_complex128_t*)cross_power->data;
        int64_t total = H * W;
        int64_t i;

        for (i = 0; i < total; i++) {
            double real = mov_data[i].real * ref_data[i].real +
                          mov_data[i].imag * ref_data[i].imag;
            double imag = mov_data[i].imag * ref_data[i].real -
                          mov_data[i].real * ref_data[i].imag;
            double mag = sqrt(real * real + imag * imag);

            if (mag > 1e-12) {
                cross_data[i].real = real / mag;
                cross_data[i].imag = imag / mag;
            } else {
                cross_data[i].real = 0.0;
                cross_data[i].imag = 0.0;
            }
        }
    }

    correlation = hala_ifft2(cross_power);
    if (!correlation || correlation->dtype != HALA_C128) goto cleanup;

    {
        const hala_complex128_t* corr_data = (const hala_complex128_t*)correlation->data;
        int64_t total = H * W;
        int64_t i;

        for (i = 0; i < total; i++) {
            double mag_sq = corr_data[i].real * corr_data[i].real +
                            corr_data[i].imag * corr_data[i].imag;
            if (mag_sq > best_mag_sq) {
                best_mag_sq = mag_sq;
                peak_index = i;
            }
        }
    }

    dy = peak_index / W;
    dx = peak_index % W;
    if (dy > H / 2) dy -= H;
    if (dx > W / 2) dx -= W;

    {
        int64_t y0_ref = HALA_MAX((int64_t)0, -dy);
        int64_t y1_ref = HALA_MIN(H, H - dy);
        int64_t x0_ref = HALA_MAX((int64_t)0, -dx);
        int64_t x1_ref = HALA_MIN(W, W - dx);
        int64_t y0_mov = y0_ref + dy;
        int64_t x0_mov = x0_ref + dx;

        if (y1_ref > y0_ref && x1_ref > x0_ref) {
            double ref_sum = 0.0;
            double mov_sum = 0.0;
            double ref_energy = 0.0;
            double mov_energy = 0.0;
            double cross = 0.0;
            double score = 0.0;
            double ref_mean;
            double mov_mean;
            double denom;
            int64_t count = (y1_ref - y0_ref) * (x1_ref - x0_ref);
            int64_t y;
            int64_t x;

            for (y = 0; y < (y1_ref - y0_ref); y++) {
                int64_t ref_row = y0_ref + y;
                int64_t mov_row = y0_mov + y;
                for (x = 0; x < (x1_ref - x0_ref); x++) {
                    int64_t ref_col = x0_ref + x;
                    int64_t mov_col = x0_mov + x;
                    ref_sum += hala_array_get_f64(ref_work, ref_row * W + ref_col);
                    mov_sum += hala_array_get_f64(mov_work, mov_row * W + mov_col);
                }
            }

            ref_mean = ref_sum / (double)count;
            mov_mean = mov_sum / (double)count;

            for (y = 0; y < (y1_ref - y0_ref); y++) {
                int64_t ref_row = y0_ref + y;
                int64_t mov_row = y0_mov + y;
                for (x = 0; x < (x1_ref - x0_ref); x++) {
                    int64_t ref_col = x0_ref + x;
                    int64_t mov_col = x0_mov + x;
                    double rv = hala_array_get_f64(ref_work, ref_row * W + ref_col) - ref_mean;
                    double mv = hala_array_get_f64(mov_work, mov_row * W + mov_col) - mov_mean;
                    ref_energy += rv * rv;
                    mov_energy += mv * mv;
                    cross += rv * mv;
                }
            }

            denom = sqrt(ref_energy) * sqrt(mov_energy);
            if (denom > 1e-12) {
                score = cross / denom;
                if (score > 1.0) score = 1.0;
                if (score < -1.0) score = -1.0;
            }
            res.error = 1.0 - score;
        }
    }

    res.tx = (double)dx;
    res.ty = (double)dy;
    res.matrix[0][2] = res.tx;
    res.matrix[1][2] = res.ty;
    res.inlier_count = 1; res.total_matches = 1;

cleanup:
    if (correlation) hala_array_decref(correlation);
    if (cross_power) hala_array_decref(cross_power);
    if (mov_fft) hala_array_decref(mov_fft);
    if (ref_fft) hala_array_decref(ref_fft);
    if (mov_work) hala_array_decref(mov_work);
    if (ref_work) hala_array_decref(ref_work);
    return res;
}

HALA_EXPORT hala_registration_result_t hala_ransac_homography(
    const double* src_pts, const double* dst_pts, int32_t num_points,
    double threshold, int32_t max_iters)
{
    hala_registration_result_t best_result;
    hala_geom_transform_t best_transform;
    uint8_t* best_mask = NULL;
    uint8_t* work_mask = NULL;
    double* inlier_src = NULL;
    double* inlier_dst = NULL;
    int32_t sample_idx[4];
    int32_t best_inliers = 0;
    double best_error = DBL_MAX;
    double threshold_sq;
    uint32_t rng_state;

    best_transform = hala_geom_identity();
    best_result = s_registration_result_from_transform(&best_transform, 0, num_points, DBL_MAX);

    if (!src_pts || !dst_pts || num_points < 4) return best_result;

    if (threshold <= 0.0) threshold = 3.0;
    if (max_iters <= 0) max_iters = HALA_MAX(64, num_points * 8);
    threshold_sq = threshold * threshold;
    rng_state = (uint32_t)(num_points * 2654435761u) ^ 0x9E3779B9u;

    best_mask = (uint8_t*)hala_calloc((size_t)num_points, sizeof(uint8_t));
    work_mask = (uint8_t*)hala_calloc((size_t)num_points, sizeof(uint8_t));
    if (!best_mask || !work_mask) goto cleanup;

    for (int32_t iter = 0; iter < max_iters; iter++) {
        double sample_src[8];
        double sample_dst[8];
        hala_geom_transform_t candidate;
        double sum_sq_error = 0.0;
        int32_t inliers;

        for (int32_t i = 0; i < 4; i++) {
            int unique = 0;
            while (!unique) {
                sample_idx[i] = (int32_t)(s_ransac_next_u32(&rng_state) % (uint32_t)num_points);
                unique = 1;
                for (int32_t j = 0; j < i; j++) {
                    if (sample_idx[i] == sample_idx[j]) {
                        unique = 0;
                        break;
                    }
                }
            }
            sample_src[2 * i] = src_pts[2 * sample_idx[i]];
            sample_src[2 * i + 1] = src_pts[2 * sample_idx[i] + 1];
            sample_dst[2 * i] = dst_pts[2 * sample_idx[i]];
            sample_dst[2 * i + 1] = dst_pts[2 * sample_idx[i] + 1];
        }

        candidate = hala_geom_estimate_homography(sample_src, sample_dst, 4);
        inliers = s_collect_homography_inliers(&candidate, src_pts, dst_pts, num_points,
                                               threshold_sq, work_mask, &sum_sq_error);
        if (inliers < 4) continue;

        if (inliers > best_inliers ||
            (inliers == best_inliers && sum_sq_error < best_error)) {
            best_inliers = inliers;
            best_error = sum_sq_error;
            best_transform = candidate;
            memcpy(best_mask, work_mask, (size_t)num_points * sizeof(uint8_t));
        }
    }

    if (best_inliers >= 4) {
        int32_t cursor = 0;
        double refined_error = 0.0;
        int32_t refined_inliers;
        hala_geom_transform_t refined;

        inlier_src = (double*)hala_alloc((size_t)best_inliers * 2 * sizeof(double));
        inlier_dst = (double*)hala_alloc((size_t)best_inliers * 2 * sizeof(double));
        if (!inlier_src || !inlier_dst) goto cleanup;

        for (int32_t i = 0; i < num_points; i++) {
            if (!best_mask[i]) continue;
            inlier_src[2 * cursor] = src_pts[2 * i];
            inlier_src[2 * cursor + 1] = src_pts[2 * i + 1];
            inlier_dst[2 * cursor] = dst_pts[2 * i];
            inlier_dst[2 * cursor + 1] = dst_pts[2 * i + 1];
            cursor++;
        }

        refined = hala_geom_estimate_homography(inlier_src, inlier_dst, best_inliers);
        refined_inliers = s_collect_homography_inliers(&refined, src_pts, dst_pts, num_points,
                                                       threshold_sq, NULL, &refined_error);
        if (refined_inliers >= best_inliers) {
            best_transform = refined;
            best_inliers = refined_inliers;
            best_error = refined_error;
        }
    }

    if (best_inliers >= 4) {
        best_result = s_registration_result_from_transform(
            &best_transform,
            best_inliers,
            num_points,
            sqrt(best_error / (double)best_inliers)
        );
    }

cleanup:
    hala_free(inlier_dst);
    hala_free(inlier_src);
    hala_free(work_mask);
    hala_free(best_mask);
    return best_result;
}

/* ======================================================================
 *  B2. Feature-based Registration
 * ====================================================================== */

HALA_EXPORT hala_registration_result_t hala_register_features(
    const hala_array_t* ref, const hala_array_t* moving,
    int32_t max_features, double ransac_threshold, int32_t ransac_iters)
{
    hala_registration_result_t res;
    memset(&res, 0, sizeof(res));
    res.matrix[0][0] = 1; res.matrix[1][1] = 1; res.matrix[2][2] = 1;
    res.scale = 1.0;
    if (!ref || !moving) return res;

    hala_keypoint_archive_t* kp_r = hala_harris_corners(ref, 0.04, 1e-5, 3, 1.5);
    hala_keypoint_archive_t* kp_m = hala_harris_corners(moving, 0.04, 1e-5, 3, 1.5);
    if (!kp_r || !kp_m) {
        if (kp_r) hala_keypoint_archive_free(kp_r);
        if (kp_m) hala_keypoint_archive_free(kp_m);
        return res;
    }
    if (max_features > 0) {
        hala_keypoint_archive_sort(kp_r);
        hala_keypoint_archive_retain_top(kp_r, max_features);
        hala_keypoint_archive_sort(kp_m);
        hala_keypoint_archive_retain_top(kp_m, max_features);
    }

    hala_descriptor_set_t* d_r = hala_brief_descriptors(ref, kp_r, 31, 256);
    hala_descriptor_set_t* d_m = hala_brief_descriptors(moving, kp_m, 31, 256);
    if (!d_r || !d_m) {
        if (d_r) hala_descriptor_set_free(d_r);
        if (d_m) hala_descriptor_set_free(d_m);
        hala_keypoint_archive_free(kp_r);
        hala_keypoint_archive_free(kp_m);
        return res;
    }

    hala_match_set_t* mt = hala_match_bruteforce(d_r, d_m);
    if (!mt || mt->count < 4) {
        if (mt) hala_match_set_free(mt);
        hala_descriptor_set_free(d_r); hala_descriptor_set_free(d_m);
        hala_keypoint_archive_free(kp_r); hala_keypoint_archive_free(kp_m);
        return res;
    }

    int32_t nm = mt->count;
    double* sp = (double*)hala_alloc(nm * 2 * sizeof(double));
    double* dp = (double*)hala_alloc(nm * 2 * sizeof(double));
    if (!sp || !dp) {
        hala_free(sp); hala_free(dp);
        hala_match_set_free(mt);
        hala_descriptor_set_free(d_r); hala_descriptor_set_free(d_m);
        hala_keypoint_archive_free(kp_r); hala_keypoint_archive_free(kp_m);
        return res;
    }
    for (int32_t i = 0; i < nm; i++) {
        int32_t qi = mt->matches[i].query_idx;
        int32_t ti = mt->matches[i].train_idx;
        sp[2*i] = kp_r->points[qi].x; sp[2*i+1] = kp_r->points[qi].y;
        dp[2*i] = kp_m->points[ti].x; dp[2*i+1] = kp_m->points[ti].y;
    }

    res = hala_ransac_homography(sp, dp, nm, ransac_threshold, ransac_iters);
    res.total_matches = nm;
    res.tx = res.matrix[0][2]; res.ty = res.matrix[1][2];
    res.scale = sqrt(res.matrix[0][0]*res.matrix[0][0] + res.matrix[1][0]*res.matrix[1][0]);
    if (res.scale > 1e-15) res.rotation = atan2(res.matrix[1][0], res.matrix[0][0]);

    hala_free(sp); hala_free(dp);
    hala_match_set_free(mt);
    hala_descriptor_set_free(d_r); hala_descriptor_set_free(d_m);
    hala_keypoint_archive_free(kp_r); hala_keypoint_archive_free(kp_m);
    return res;
}

/* ======================================================================
 *  C1. Alpha / weighted blending
 * ====================================================================== */

HALA_EXPORT hala_array_t* hala_blend_alpha(
    const hala_array_t* img_a, const hala_array_t* img_b,
    const hala_array_t* mask)
{
    int64_t H, W, C;
    int64_t y, x, ch;
    hala_array_t* out;

    if (!s_images_compatible(img_a, img_b)) return NULL;
    if (!s_mask_matches_image(mask, img_a)) return NULL;

    s_get_image_dims(img_a, &H, &W, &C);
    out = s_make_image_output(H, W, C, img_a->ndim);
    if (!out) return NULL;

    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            for (ch = 0; ch < C; ch++) {
                double alpha = s_clamp01(s_mask_get(mask, y, x, ch));
                double va = s_image_get(img_a, y, x, ch);
                double vb = s_image_get(img_b, y, x, ch);
                s_image_set(out, y, x, ch, alpha * va + (1.0 - alpha) * vb);
            }
        }
    }

    return out;
}

HALA_EXPORT hala_array_t* hala_blend_linear(
    const hala_array_t* img_a, const hala_array_t* img_b,
    const hala_array_t* weight_a, const hala_array_t* weight_b)
{
    int64_t H, W, C;
    int64_t y, x, ch;
    hala_array_t* out;

    if (!s_images_compatible(img_a, img_b)) return NULL;
    if (!s_mask_matches_image(weight_a, img_a) || !s_mask_matches_image(weight_b, img_a)) return NULL;

    s_get_image_dims(img_a, &H, &W, &C);
    out = s_make_image_output(H, W, C, img_a->ndim);
    if (!out) return NULL;

    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            for (ch = 0; ch < C; ch++) {
                double wa = HALA_MAX(0.0, s_mask_get(weight_a, y, x, ch));
                double wb = HALA_MAX(0.0, s_mask_get(weight_b, y, x, ch));
                double denom = wa + wb;
                double va = s_image_get(img_a, y, x, ch);
                double vb = s_image_get(img_b, y, x, ch);

                if (denom > 1e-12) {
                    s_image_set(out, y, x, ch, (wa * va + wb * vb) / denom);
                } else {
                    s_image_set(out, y, x, ch, 0.5 * (va + vb));
                }
            }
        }
    }

    return out;
}

/* ======================================================================
 *  C2. Multi-band and feather blending
 * ====================================================================== */

HALA_EXPORT hala_array_t* hala_blend_multiband(
    const hala_array_t* img_a, const hala_array_t* img_b,
    const hala_array_t* mask, int32_t num_levels)
{
    int64_t H, W, C;
    int32_t levels_count;
    hala_array_t* out = NULL;
    hala_array_t* mask_img = NULL;
    hala_array_t** lap_a = NULL;
    hala_array_t** lap_b = NULL;
    hala_array_t** mask_levels = NULL;
    hala_array_t** blend_levels = NULL;

    if (!s_images_compatible(img_a, img_b)) return NULL;
    if (!s_mask_matches_image(mask, img_a)) return NULL;

    s_get_image_dims(img_a, &H, &W, &C);
    levels_count = s_limit_pyramid_levels(H, W, num_levels);
    if (levels_count <= 1) {
        return hala_blend_alpha(img_a, img_b, mask);
    }

    mask_img = s_expand_mask_for_image(mask, H, W, C, img_a->ndim);
    if (!mask_img) goto cleanup;

    lap_a = (hala_array_t**)hala_calloc((size_t)levels_count, sizeof(hala_array_t*));
    lap_b = (hala_array_t**)hala_calloc((size_t)levels_count, sizeof(hala_array_t*));
    mask_levels = (hala_array_t**)hala_calloc((size_t)levels_count, sizeof(hala_array_t*));
    blend_levels = (hala_array_t**)hala_calloc((size_t)levels_count, sizeof(hala_array_t*));
    if (!lap_a || !lap_b || !mask_levels || !blend_levels) goto cleanup;

    if (s_build_laplacian_pyramid(img_a, levels_count, lap_a) != HALA_OK) goto cleanup;
    if (s_build_laplacian_pyramid(img_b, levels_count, lap_b) != HALA_OK) goto cleanup;

    mask_levels[0] = hala_array_copy(mask_img);
    if (!mask_levels[0]) goto cleanup;
    {
        int32_t level;
        for (level = 1; level < levels_count; level++) {
            mask_levels[level] = s_pyr_down_average(mask_levels[level - 1]);
            if (!mask_levels[level]) goto cleanup;
        }
    }

    {
        int32_t level;
        for (level = 0; level < levels_count; level++) {
            int64_t level_H, level_W, level_C;
            int64_t idx, total;

            s_get_image_dims(lap_a[level], &level_H, &level_W, &level_C);
            blend_levels[level] = s_make_image_output(level_H, level_W, level_C, lap_a[level]->ndim);
            if (!blend_levels[level]) goto cleanup;

            total = lap_a[level]->size;
            for (idx = 0; idx < total; idx++) {
                double alpha = s_clamp01(hala_array_get_f64(mask_levels[level], idx));
                double va = hala_array_get_f64(lap_a[level], idx);
                double vb = hala_array_get_f64(lap_b[level], idx);
                hala_array_set_f64(blend_levels[level], idx, alpha * va + (1.0 - alpha) * vb);
            }
        }
    }

    out = s_reconstruct_laplacian_pyramid(blend_levels, levels_count);

cleanup:
    if (mask_img) hala_array_decref(mask_img);
    s_release_levels(lap_a, levels_count);
    s_release_levels(lap_b, levels_count);
    s_release_levels(mask_levels, levels_count);
    s_release_levels(blend_levels, levels_count);
    hala_free(lap_a);
    hala_free(lap_b);
    hala_free(mask_levels);
    hala_free(blend_levels);
    return out;
}

HALA_EXPORT hala_array_t* hala_blend_feather(
    const hala_array_t* img_a, const hala_array_t* img_b,
    int32_t feather_width)
{
    hala_array_t* mask_a = NULL;
    hala_array_t* mask_b = NULL;
    hala_array_t* out = NULL;

    if (!s_images_compatible(img_a, img_b)) return NULL;

    mask_a = s_make_support_mask(img_a);
    mask_b = s_make_support_mask(img_b);
    if (!mask_a || !mask_b) goto cleanup;

    out = s_blend_feather_with_masks(img_a, img_b, mask_a, mask_b, feather_width);

cleanup:
    if (mask_a) hala_array_decref(mask_a);
    if (mask_b) hala_array_decref(mask_b);
    return out;
}

/* ======================================================================
 *  C3. Pair stitching
 * ====================================================================== */

HALA_EXPORT hala_array_t* hala_stitch_pair(
    const hala_array_t* left, const hala_array_t* right,
    int32_t max_features, double ransac_threshold)
{
    int64_t Hl, Wl, Cl;
    int64_t Hr, Wr, Cr;
    double min_x, min_y, max_x, max_y;
    double origin_x, origin_y;
    int64_t dst_w, dst_h;
    int corner_idx;
    hala_registration_result_t reg;
    hala_geom_transform_t offset;
    hala_geom_transform_t right_t;
    hala_geom_transform_t right_canvas_t;
    hala_array_t* left_gray = NULL;
    hala_array_t* right_gray = NULL;
    hala_array_t* left_canvas = NULL;
    hala_array_t* right_canvas = NULL;
    hala_array_t* left_mask_src = NULL;
    hala_array_t* right_mask_src = NULL;
    hala_array_t* left_mask_canvas = NULL;
    hala_array_t* right_mask_canvas = NULL;
    hala_array_t* out = NULL;
    double matrix9[9];
    double src_corners[8];

    if (!left || !right) return NULL;
    if ((left->ndim != 2 && left->ndim != 3) || (right->ndim != 2 && right->ndim != 3)) return NULL;

    s_get_image_dims(left, &Hl, &Wl, &Cl);
    s_get_image_dims(right, &Hr, &Wr, &Cr);
    if (Cl != Cr) return NULL;

    left_gray = s_to_gray_image(left);
    right_gray = s_to_gray_image(right);
    if (!left_gray || !right_gray) goto cleanup;

    reg = hala_register_features(right_gray, left_gray, max_features, ransac_threshold, 512);
    if (reg.inlier_count < 4 || !isfinite(reg.error) || reg.error > 8.0) {
        reg = hala_register_phase_correlation(right_gray, left_gray);
    }

    src_corners[0] = 0.0;          src_corners[1] = 0.0;
    src_corners[2] = (double)(Wr - 1); src_corners[3] = 0.0;
    src_corners[4] = (double)(Wr - 1); src_corners[5] = (double)(Hr - 1);
    src_corners[6] = 0.0;          src_corners[7] = (double)(Hr - 1);

    min_x = 0.0;
    min_y = 0.0;
    max_x = (double)(Wl - 1);
    max_y = (double)(Hl - 1);

    for (corner_idx = 0; corner_idx < 4; corner_idx++) {
        double proj_x;
        double proj_y;
        if (!s_project_homography(reg.matrix,
                                  src_corners[2 * corner_idx],
                                  src_corners[2 * corner_idx + 1],
                                  &proj_x, &proj_y)) {
            proj_x = src_corners[2 * corner_idx] + reg.tx;
            proj_y = src_corners[2 * corner_idx + 1] + reg.ty;
        }
        if (proj_x < min_x) min_x = proj_x;
        if (proj_y < min_y) min_y = proj_y;
        if (proj_x > max_x) max_x = proj_x;
        if (proj_y > max_y) max_y = proj_y;
    }

    origin_x = floor(min_x);
    origin_y = floor(min_y);
    dst_w = (int64_t)(ceil(max_x) - origin_x + 1.0);
    dst_h = (int64_t)(ceil(max_y) - origin_y + 1.0);
    if (dst_w <= 0 || dst_h <= 0) goto cleanup;

    offset = hala_geom_translate(-origin_x, -origin_y);
    offset.interp = HALA_INTERP_BILINEAR;
    offset.border = HALA_BORDER_ZERO;

    matrix9[0] = reg.matrix[0][0]; matrix9[1] = reg.matrix[0][1]; matrix9[2] = reg.matrix[0][2];
    matrix9[3] = reg.matrix[1][0]; matrix9[4] = reg.matrix[1][1]; matrix9[5] = reg.matrix[1][2];
    matrix9[6] = reg.matrix[2][0]; matrix9[7] = reg.matrix[2][1]; matrix9[8] = reg.matrix[2][2];
    right_t = hala_geom_perspective(matrix9);
    right_t.interp = HALA_INTERP_BILINEAR;
    right_t.border = HALA_BORDER_ZERO;
    right_canvas_t = hala_geom_compose(&right_t, &offset);
    right_canvas_t.interp = HALA_INTERP_BILINEAR;
    right_canvas_t.border = HALA_BORDER_ZERO;

    left_canvas = hala_image_transform(left, &offset, dst_w, dst_h);
    right_canvas = hala_image_transform(right, &right_canvas_t, dst_w, dst_h);
    if (!left_canvas || !right_canvas) goto cleanup;

    {
        int64_t mask_shape_left[2] = { Hl, Wl };
        int64_t mask_shape_right[2] = { Hr, Wr };
        hala_geom_transform_t mask_offset = offset;
        hala_geom_transform_t mask_right_t = right_canvas_t;

        mask_offset.interp = HALA_INTERP_BILINEAR;
        mask_right_t.interp = HALA_INTERP_BILINEAR;

        left_mask_src = hala_array_ones(2, mask_shape_left, HALA_F64);
        right_mask_src = hala_array_ones(2, mask_shape_right, HALA_F64);
        if (!left_mask_src || !right_mask_src) goto cleanup;

        left_mask_canvas = hala_image_transform(left_mask_src, &mask_offset, dst_w, dst_h);
        right_mask_canvas = hala_image_transform(right_mask_src, &mask_right_t, dst_w, dst_h);
        if (!left_mask_canvas || !right_mask_canvas) goto cleanup;
    }

    out = s_blend_feather_with_masks(left_canvas, right_canvas, left_mask_canvas, right_mask_canvas, 48);

cleanup:
    if (left_gray) hala_array_decref(left_gray);
    if (right_gray) hala_array_decref(right_gray);
    if (left_canvas) hala_array_decref(left_canvas);
    if (right_canvas) hala_array_decref(right_canvas);
    if (left_mask_src) hala_array_decref(left_mask_src);
    if (right_mask_src) hala_array_decref(right_mask_src);
    if (left_mask_canvas) hala_array_decref(left_mask_canvas);
    if (right_mask_canvas) hala_array_decref(right_mask_canvas);
    return out;
}
