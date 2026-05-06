/**
 * hala_segment.h - Image segmentation, region analysis, and stitching
 *
 * Part of HaLa Image/CV/Video subsystem (Direction 11, Topics 07 & 08).
 *
 * Topic 07: Segmentation & Region Analysis
 * Topic 08: Registration & Stitching
 */
#ifndef HALA_SEGMENT_H
#define HALA_SEGMENT_H

#include "hala_platform.h"
#include "hala_array.h"
#include "hala_filter.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════════
 *  Topic 07 Part 1: Thresholding
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_THRESH_BINARY      = 0,  /* dst = (src > thresh) ? maxval : 0 */
    HALA_THRESH_BINARY_INV  = 1,
    HALA_THRESH_TRUNC       = 2,  /* dst = min(src, thresh) */
    HALA_THRESH_TOZERO      = 3,  /* dst = (src > thresh) ? src : 0 */
    HALA_THRESH_TOZERO_INV  = 4,
    HALA_THRESH_OTSU        = 5,  /* Auto threshold via Otsu's method */
    HALA_THRESH_TRIANGLE    = 6,  /* Auto threshold via triangle method */
    HALA_THRESH_ADAPTIVE_MEAN   = 7,
    HALA_THRESH_ADAPTIVE_GAUSS  = 8
} hala_thresh_type_t;

/** Global thresholding. */
HALA_EXPORT hala_array_t* hala_threshold(
    const hala_array_t* img, double thresh, double maxval, hala_thresh_type_t type);

/** Compute Otsu's optimal threshold value. */
HALA_EXPORT double hala_threshold_otsu(const hala_array_t* img);

/** Compute triangle method threshold. */
HALA_EXPORT double hala_threshold_triangle(const hala_array_t* img);

/** Adaptive thresholding. */
HALA_EXPORT hala_array_t* hala_threshold_adaptive(
    const hala_array_t* img, double maxval, hala_thresh_type_t method,
    int32_t block_size, double C);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 07 Part 2: Connected Components
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t     label;
    int64_t     area;           /* Pixel count */
    double      centroid_x, centroid_y;
    int64_t     bbox_x, bbox_y, bbox_w, bbox_h;
    double      perimeter;
    double      circularity;    /* 4*pi*area / perimeter^2 */
    double      mean_intensity;
    double      min_intensity, max_intensity;
} hala_region_props_t;

/** Connected component labeling (4 or 8 connectivity). */
HALA_EXPORT hala_array_t* hala_connected_components(
    const hala_array_t* binary_img, int32_t connectivity, int32_t* num_labels);

/** Compute region properties for each label. */
HALA_EXPORT hala_region_props_t* hala_region_props(
    const hala_array_t* label_img, const hala_array_t* intensity_img,
    int32_t num_labels, int32_t* out_count);

/** Free region props array. */
HALA_EXPORT void hala_region_props_free(hala_region_props_t* props);

/** Filter regions by area (remove small/large components). */
HALA_EXPORT hala_array_t* hala_filter_by_area(
    const hala_array_t* label_img, int64_t min_area, int64_t max_area);

/** Fill holes in binary image. */
HALA_EXPORT hala_array_t* hala_fill_holes(const hala_array_t* binary_img);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 07 Part 3: Contour Detection
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    double*     points;     /* [N, 2] array of (x, y) */
    int32_t     count;
    bool        is_closed;
    double      area;
    double      perimeter;
    int32_t     parent;     /* Parent contour index (-1 if top-level) */
} hala_contour_t;

typedef struct {
    hala_contour_t* contours;
    int32_t         count;
    int32_t         capacity;
} hala_contour_set_t;

/** Find contours in binary image (Suzuki-Abe algorithm simplified). */
HALA_EXPORT hala_contour_set_t* hala_find_contours(const hala_array_t* binary_img);

/** Compute contour area (shoelace formula). */
HALA_EXPORT double hala_contour_area(const hala_contour_t* contour);

/** Compute contour perimeter. */
HALA_EXPORT double hala_contour_perimeter(const hala_contour_t* contour);

/** Approximate contour with fewer points (Douglas-Peucker). */
HALA_EXPORT hala_contour_t* hala_contour_approx(const hala_contour_t* contour, double epsilon);

/** Compute convex hull of a contour. */
HALA_EXPORT hala_contour_t* hala_convex_hull(const hala_contour_t* contour);

/** Compute minimum bounding rectangle. */
HALA_EXPORT void hala_min_bounding_rect(const hala_contour_t* contour,
    double* cx, double* cy, double* w, double* h, double* angle);

/** Draw contours onto an image. */
HALA_EXPORT hala_array_t* hala_draw_contours(
    const hala_array_t* img, const hala_contour_set_t* contours, double value);

/** Free contour set. */
HALA_EXPORT void hala_contour_set_free(hala_contour_set_t* set);
HALA_EXPORT void hala_contour_free(hala_contour_t* contour);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 07 Part 4: Watershed & Superpixels
 * ══════════════════════════════════════════════════════════════════ */

/** Watershed segmentation (marker-based). */
HALA_EXPORT hala_array_t* hala_watershed(
    const hala_array_t* img, const hala_array_t* markers);

/** SLIC superpixel segmentation. */
HALA_EXPORT hala_array_t* hala_slic_superpixels(
    const hala_array_t* img, int32_t num_superpixels, double compactness, int32_t max_iter);

/** K-means color clustering. */
HALA_EXPORT hala_array_t* hala_kmeans_segment(
    const hala_array_t* img, int32_t k, int32_t max_iter);

/** Mean-shift segmentation. */
HALA_EXPORT hala_array_t* hala_meanshift_segment(
    const hala_array_t* img, double spatial_radius, double color_radius, int32_t max_iter);

/** GrabCut-style foreground extraction (simplified). */
HALA_EXPORT hala_array_t* hala_grabcut(
    const hala_array_t* img, const hala_array_t* mask,
    int64_t rect_x, int64_t rect_y, int64_t rect_w, int64_t rect_h,
    int32_t iterations);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 07 Part 5: Region Statistics & Evaluation
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t     num_segments;
    double      mean_area;
    double      area_variance;
    double      boundary_recall;    /* vs ground truth */
    double      underseg_error;
    double      achievable_accuracy;
} hala_segment_eval_t;

/** Evaluate segmentation quality against ground truth. */
HALA_EXPORT hala_segment_eval_t hala_segment_evaluate(
    const hala_array_t* segmentation, const hala_array_t* ground_truth);

/** Print evaluation report. */
HALA_EXPORT void hala_segment_eval_print(const hala_segment_eval_t* eval);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 08 Part 1: Image Registration
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    double      tx, ty;         /* Translation */
    double      rotation;       /* Rotation angle (radians) */
    double      scale;
    double      matrix[3][3];   /* Full transform matrix */
    double      error;          /* Registration error (RMSE) */
    int32_t     inlier_count;
    int32_t     total_matches;
} hala_registration_result_t;

/** Phase correlation (translation-only registration). */
HALA_EXPORT hala_registration_result_t hala_register_phase_correlation(
    const hala_array_t* ref, const hala_array_t* moving);

/** Feature-based registration (detect + match + RANSAC). */
HALA_EXPORT hala_registration_result_t hala_register_features(
    const hala_array_t* ref, const hala_array_t* moving,
    int32_t max_features, double ransac_threshold, int32_t ransac_iters);

/** Template matching (normalized cross-correlation). */
HALA_EXPORT hala_array_t* hala_template_match_ncc(
    const hala_array_t* img, const hala_array_t* templ);

/** Template matching (sum of squared differences). */
HALA_EXPORT hala_array_t* hala_template_match_ssd(
    const hala_array_t* img, const hala_array_t* templ);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 08 Part 2: Image Stitching & Blending
 * ══════════════════════════════════════════════════════════════════ */

/** Simple image stitching (two images, horizontal). */
HALA_EXPORT hala_array_t* hala_stitch_pair(
    const hala_array_t* left, const hala_array_t* right,
    int32_t max_features, double ransac_threshold);

/** Alpha blending of two images. */
HALA_EXPORT hala_array_t* hala_blend_alpha(
    const hala_array_t* img_a, const hala_array_t* img_b,
    const hala_array_t* mask);

/** Linear blending in overlap region. */
HALA_EXPORT hala_array_t* hala_blend_linear(
    const hala_array_t* img_a, const hala_array_t* img_b,
    const hala_array_t* weight_a, const hala_array_t* weight_b);

/** Multi-band blending (Laplacian pyramid). */
HALA_EXPORT hala_array_t* hala_blend_multiband(
    const hala_array_t* img_a, const hala_array_t* img_b,
    const hala_array_t* mask, int32_t num_levels);

/** Feather blending (distance-based weight). */
HALA_EXPORT hala_array_t* hala_blend_feather(
    const hala_array_t* img_a, const hala_array_t* img_b,
    int32_t feather_width);

/** RANSAC homography estimation with inlier filtering. */
HALA_EXPORT hala_registration_result_t hala_ransac_homography(
    const double* src_pts, const double* dst_pts, int32_t num_points,
    double threshold, int32_t max_iters);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SEGMENT_H */
