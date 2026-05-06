/**
 * hala_geom.h - Geometric transforms, interpolation, and resampling
 *
 * Part of HaLa Image/CV/Video subsystem (Direction 11, Topics 03 & 04).
 *
 * Topic 03 frozen objects:
 *   1. Geometric transform object (hala_geom_transform_t)
 *   2. Coordinate mapping table (hala_coord_map_t)
 *   3. Sampling trace record (hala_sampling_trace_t)
 *   4. Error report (hala_geom_error_report_t)
 *
 * Topic 04 frozen objects:
 *   1. Resample object (hala_resample_t)
 *   2. Interpolation strategy table (hala_interp_strategy_t)
 *   3. Scale record (hala_scale_record_t)
 *   4. Quality report (hala_resample_quality_report_t)
 */
#ifndef HALA_GEOM_H
#define HALA_GEOM_H

#include "hala_platform.h"
#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════════
 *  1. Interpolation Methods
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_INTERP_NEAREST  = 0,
    HALA_INTERP_BILINEAR = 1,
    HALA_INTERP_BICUBIC  = 2,   /* Catmull-Rom / Keys cubic */
    HALA_INTERP_LANCZOS2 = 3,   /* Lanczos with a=2 */
    HALA_INTERP_LANCZOS3 = 4,   /* Lanczos with a=3 */
    HALA_INTERP_BSPLINE  = 5,   /* B-spline (smooth, not interpolating) */
    HALA_INTERP_AREA     = 6,   /* Area averaging (for downscaling) */
    HALA_INTERP_COUNT    = 7
} hala_interp_method_t;

typedef struct {
    hala_interp_method_t id;
    const char*          name;
    int32_t              support_radius; /* Kernel support in pixels */
    bool                 is_separable;
    bool                 is_interpolating; /* Passes through sample points */
} hala_interp_strategy_t;

/** Get info about an interpolation method. */
HALA_EXPORT const hala_interp_strategy_t* hala_interp_get_info(hala_interp_method_t method);

/** Evaluate 1D interpolation kernel weight at position x. */
HALA_EXPORT double hala_interp_kernel(hala_interp_method_t method, double x);

/* ══════════════════════════════════════════════════════════════════
 *  2. Border Handling
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_BORDER_ZERO     = 0,   /* Pad with zeros */
    HALA_BORDER_CLAMP    = 1,   /* Clamp to edge */
    HALA_BORDER_REFLECT  = 2,   /* Mirror reflection */
    HALA_BORDER_WRAP     = 3,   /* Periodic/tiling */
    HALA_BORDER_CONSTANT = 4    /* Pad with constant value */
} hala_border_mode_t;

/** Apply border handling to get a valid coordinate. */
HALA_EXPORT int64_t hala_border_index(int64_t idx, int64_t size, hala_border_mode_t mode);

/* ══════════════════════════════════════════════════════════════════
 *  3. Geometric Transform Object
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_GEOM_IDENTITY     = 0,
    HALA_GEOM_TRANSLATE    = 1,
    HALA_GEOM_SCALE        = 2,
    HALA_GEOM_ROTATE       = 3,
    HALA_GEOM_SHEAR        = 4,
    HALA_GEOM_AFFINE       = 5,  /* General 2x3 affine */
    HALA_GEOM_PERSPECTIVE  = 6,  /* 3x3 homography */
    HALA_GEOM_POLYNOMIAL   = 7,  /* Polynomial warp */
    HALA_GEOM_THINPLATE    = 8,  /* Thin-plate spline */
    HALA_GEOM_BARREL       = 9,  /* Barrel/pincushion distortion */
    HALA_GEOM_CUSTOM_MAP   = 10  /* User-supplied coordinate map */
} hala_geom_type_t;

/**
 * Geometric transform object.
 * Stores the transform parameters and can map coordinates forward/inverse.
 */
typedef struct {
    hala_geom_type_t    type;
    double              matrix[3][3];   /* 3x3 homogeneous matrix */
    double              inv_matrix[3][3]; /* Cached inverse */
    bool                inv_valid;
    hala_interp_method_t interp;
    hala_border_mode_t  border;
    double              border_value;
    /* For barrel distortion */
    double              k1, k2, k3;     /* Radial distortion coefficients */
    double              p1, p2;         /* Tangential distortion */
    double              cx, cy;         /* Distortion center */
} hala_geom_transform_t;

/** Create identity transform. */
HALA_EXPORT hala_geom_transform_t hala_geom_identity(void);

/** Create translation transform. */
HALA_EXPORT hala_geom_transform_t hala_geom_translate(double tx, double ty);

/** Create scale transform (around origin). */
HALA_EXPORT hala_geom_transform_t hala_geom_scale(double sx, double sy);

/** Create scale transform around a center point. */
HALA_EXPORT hala_geom_transform_t hala_geom_scale_center(double sx, double sy, double cx, double cy);

/** Create rotation transform (degrees, around origin). */
HALA_EXPORT hala_geom_transform_t hala_geom_rotate_deg(double angle_deg);

/** Create rotation around a center point (degrees). */
HALA_EXPORT hala_geom_transform_t hala_geom_rotate_center(double angle_deg, double cx, double cy);

/** Create shear transform. */
HALA_EXPORT hala_geom_transform_t hala_geom_shear(double shx, double shy);

/** Create affine transform from 2x3 matrix (row-major: [a b tx; c d ty]). */
HALA_EXPORT hala_geom_transform_t hala_geom_affine(const double m[6]);

/** Create perspective transform from 3x3 matrix. */
HALA_EXPORT hala_geom_transform_t hala_geom_perspective(const double m[9]);

/** Create barrel distortion transform. */
HALA_EXPORT hala_geom_transform_t hala_geom_barrel(
    double k1, double k2, double k3,
    double p1, double p2,
    double cx, double cy
);

/** Compose two transforms: result = b * a (apply a first, then b). */
HALA_EXPORT hala_geom_transform_t hala_geom_compose(
    const hala_geom_transform_t* a,
    const hala_geom_transform_t* b
);

/** Invert a transform. */
HALA_EXPORT hala_geom_transform_t hala_geom_invert(const hala_geom_transform_t* t);

/** Map a point forward: (x,y) -> (x',y'). */
HALA_EXPORT void hala_geom_map_forward(
    const hala_geom_transform_t* t,
    double x, double y,
    double* out_x, double* out_y
);

/** Map a point inverse: (x',y') -> (x,y). */
HALA_EXPORT void hala_geom_map_inverse(
    const hala_geom_transform_t* t,
    double x, double y,
    double* out_x, double* out_y
);

/* ══════════════════════════════════════════════════════════════════
 *  4. Coordinate Map (precomputed pixel mapping)
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_array_t*   map_x;      /* [H, W] float64 source X coordinates */
    hala_array_t*   map_y;      /* [H, W] float64 source Y coordinates */
    int64_t         dst_width;
    int64_t         dst_height;
    int64_t         src_width;
    int64_t         src_height;
} hala_coord_map_t;

/** Build a coordinate map from a transform. */
HALA_EXPORT hala_coord_map_t* hala_coord_map_build(
    const hala_geom_transform_t* t,
    int64_t src_w, int64_t src_h,
    int64_t dst_w, int64_t dst_h
);

/** Apply a coordinate map to remap an image. */
HALA_EXPORT hala_array_t* hala_coord_map_apply(
    const hala_coord_map_t* map,
    const hala_array_t* src,
    hala_interp_method_t interp,
    hala_border_mode_t border
);

/** Free a coordinate map. */
HALA_EXPORT void hala_coord_map_free(hala_coord_map_t* map);

/* ══════════════════════════════════════════════════════════════════
 *  5. Image Transform Operations
 * ══════════════════════════════════════════════════════════════════ */

/** Apply a geometric transform to an image. */
HALA_EXPORT hala_array_t* hala_image_transform(
    const hala_array_t* img,
    const hala_geom_transform_t* t,
    int64_t dst_w, int64_t dst_h
);

/** Resize with specified interpolation. */
HALA_EXPORT hala_array_t* hala_image_resize(
    const hala_array_t* img,
    int64_t new_w, int64_t new_h,
    hala_interp_method_t interp
);

/** Resize by scale factor. */
HALA_EXPORT hala_array_t* hala_image_resize_scale(
    const hala_array_t* img,
    double scale_x, double scale_y,
    hala_interp_method_t interp
);

/** Rotate image (degrees). Output size auto-calculated to fit. */
HALA_EXPORT hala_array_t* hala_image_rotate_full(
    const hala_array_t* img,
    double angle_deg,
    hala_interp_method_t interp,
    hala_border_mode_t border
);

/** Flip image horizontally. */
HALA_EXPORT hala_array_t* hala_image_flip_h(const hala_array_t* img);

/** Flip image vertically. */
HALA_EXPORT hala_array_t* hala_image_flip_v(const hala_array_t* img);

/** Transpose image (swap rows and columns). */
HALA_EXPORT hala_array_t* hala_image_transpose(const hala_array_t* img);

/** Crop a rectangular region. */
HALA_EXPORT hala_array_t* hala_image_crop(
    const hala_array_t* img,
    int64_t x, int64_t y,
    int64_t w, int64_t h
);

/** Pad image with border. */
HALA_EXPORT hala_array_t* hala_image_pad(
    const hala_array_t* img,
    int64_t top, int64_t bottom,
    int64_t left, int64_t right,
    hala_border_mode_t mode,
    double value
);

/** Perspective warp (4-point correspondence). */
HALA_EXPORT hala_array_t* hala_image_perspective_warp(
    const hala_array_t* img,
    const double src_pts[8],  /* 4 source points: x0,y0,x1,y1,x2,y2,x3,y3 */
    const double dst_pts[8],  /* 4 destination points */
    int64_t dst_w, int64_t dst_h,
    hala_interp_method_t interp
);

/** Undistort image (remove barrel/pincushion distortion). */
HALA_EXPORT hala_array_t* hala_image_undistort(
    const hala_array_t* img,
    double k1, double k2, double k3,
    double p1, double p2,
    double fx, double fy,
    double cx, double cy
);

/* ══════════════════════════════════════════════════════════════════
 *  6. Resampling & Pyramid
 * ══════════════════════════════════════════════════════════════════ */

/** Downsample by 2x with Gaussian pre-filter (pyrDown). */
HALA_EXPORT hala_array_t* hala_image_pyr_down(const hala_array_t* img);

/** Upsample by 2x with interpolation (pyrUp). */
HALA_EXPORT hala_array_t* hala_image_pyr_up(const hala_array_t* img);

/** Build Gaussian pyramid (returns array of levels). */
HALA_EXPORT hala_status_t hala_image_gaussian_pyramid(
    const hala_array_t* img,
    int32_t num_levels,
    hala_array_t** levels  /* Output: array of num_levels arrays */
);

/** Build Laplacian pyramid. */
HALA_EXPORT hala_status_t hala_image_laplacian_pyramid(
    const hala_array_t* img,
    int32_t num_levels,
    hala_array_t** levels
);

/** Reconstruct image from Laplacian pyramid. */
HALA_EXPORT hala_array_t* hala_image_laplacian_reconstruct(
    hala_array_t** levels,
    int32_t num_levels
);

HALA_EXPORT hala_array_t* hala_video_frame_interpolation(
    const hala_array_t* frame_a,
    const hala_array_t* frame_b,
    double alpha
);

HALA_EXPORT hala_array_t* hala_video_temporal_median(const hala_array_t* frames);
HALA_EXPORT hala_array_t* hala_video_motion_energy(const hala_array_t* frames);
HALA_EXPORT hala_array_t* hala_video_summary_keyframes(
    const hala_array_t* frames,
    int32_t n_keyframes
);

/* ══════════════════════════════════════════════════════════════════
 *  7. Sampling Trace & Error Report (diagnostics)
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_geom_type_t    transform_type;
    hala_interp_method_t interp_method;
    hala_border_mode_t  border_mode;
    int64_t             src_width, src_height;
    int64_t             dst_width, dst_height;
    int64_t             pixels_sampled;
    int64_t             pixels_out_of_bounds;
    double              elapsed_us;
} hala_sampling_trace_t;

typedef struct {
    double  max_position_error;     /* Max |mapped - expected| */
    double  mean_position_error;
    double  max_intensity_error;    /* Max |resampled - reference| */
    double  mean_intensity_error;
    double  psnr;                   /* Peak signal-to-noise ratio */
    int32_t test_points;
    bool    invertible;
} hala_geom_error_report_t;

/** Compute error report for a transform roundtrip. */
HALA_EXPORT hala_geom_error_report_t hala_geom_compute_error(
    const hala_geom_transform_t* t,
    int64_t width, int64_t height,
    int32_t num_test_points
);

/* ══════════════════════════════════════════════════════════════════
 *  8. Resample Quality Report
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_interp_method_t method;
    double  scale_x, scale_y;
    double  psnr;
    double  ssim;               /* Structural similarity (simplified) */
    double  max_error;
    double  mean_error;
    int64_t src_pixels;
    int64_t dst_pixels;
} hala_resample_quality_report_t;

/** Compute quality report comparing resampled image to reference. */
HALA_EXPORT hala_resample_quality_report_t hala_resample_quality_compute(
    const hala_array_t* reference,
    const hala_array_t* resampled,
    hala_interp_method_t method,
    double scale_x, double scale_y
);

/** Print quality report. */
HALA_EXPORT void hala_resample_quality_print(const hala_resample_quality_report_t* report);

/* ══════════════════════════════════════════════════════════════════
 *  9. Homography Estimation
 * ══════════════════════════════════════════════════════════════════ */

/**
 * Estimate homography from point correspondences using DLT.
 * src_pts and dst_pts: arrays of [x0,y0, x1,y1, ...], at least 4 points.
 */
HALA_EXPORT hala_geom_transform_t hala_geom_estimate_homography(
    const double* src_pts,
    const double* dst_pts,
    int32_t num_points
);

/**
 * Estimate affine transform from point correspondences.
 * At least 3 points required.
 */
HALA_EXPORT hala_geom_transform_t hala_geom_estimate_affine(
    const double* src_pts,
    const double* dst_pts,
    int32_t num_points
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_GEOM_H */
