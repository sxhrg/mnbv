/**
 * hala_filter.h - Convolution, morphology, edge detection, and feature extraction
 *
 * Part of HaLa Image/CV/Video subsystem (Direction 11, Topics 05 & 06).
 *
 * Topic 05 frozen objects:
 *   1. Convolution object (hala_conv_obj_t)
 *   2. Kernel configuration table (hala_kernel_config_t)
 *   3. Morphology trace record (hala_morph_trace_t)
 *   4. Result comparison archive (hala_filter_compare_t)
 *
 * Topic 06 frozen objects:
 *   1. Feature object (hala_feature_t / hala_keypoint_t)
 *   2. Detection threshold table (hala_detect_config_t)
 *   3. Keypoint archive (hala_keypoint_archive_t)
 *   4. Stability report (hala_feature_stability_t)
 */
#ifndef HALA_FILTER_H
#define HALA_FILTER_H

#include "hala_platform.h"
#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════════
 *  Topic 05 Part 1: Kernel Configuration & Convolution Object
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_KERN_CUSTOM     = 0,
    HALA_KERN_GAUSSIAN   = 1,
    HALA_KERN_BOX        = 2,
    HALA_KERN_SOBEL_X    = 3,
    HALA_KERN_SOBEL_Y    = 4,
    HALA_KERN_SCHARR_X   = 5,
    HALA_KERN_SCHARR_Y   = 6,
    HALA_KERN_PREWITT_X  = 7,
    HALA_KERN_PREWITT_Y  = 8,
    HALA_KERN_LAPLACIAN  = 9,
    HALA_KERN_LOG        = 10,  /* Laplacian of Gaussian */
    HALA_KERN_DOG        = 11,  /* Difference of Gaussians */
    HALA_KERN_GABOR      = 12,
    HALA_KERN_UNSHARP    = 13,
    HALA_KERN_COUNT      = 14
} hala_kernel_type_t;

typedef struct {
    hala_kernel_type_t  type;
    const char*         name;
    bool                is_separable;
    bool                is_symmetric;
    int32_t             default_size;
} hala_kernel_config_t;

/** Get kernel config info. */
HALA_EXPORT const hala_kernel_config_t* hala_kernel_get_config(hala_kernel_type_t type);

/** Create a predefined kernel. */
HALA_EXPORT hala_array_t* hala_kernel_create(hala_kernel_type_t type, int32_t size, double param);

/** Create Gaussian kernel with given sigma. */
HALA_EXPORT hala_array_t* hala_kernel_gaussian(int32_t size, double sigma);

/** Create 1D Gaussian kernel (for separable convolution). */
HALA_EXPORT hala_array_t* hala_kernel_gaussian_1d(int32_t size, double sigma);

/** Create Gabor kernel. */
HALA_EXPORT hala_array_t* hala_kernel_gabor(int32_t size, double sigma, double theta, double lambda, double gamma, double psi);

/** Create Laplacian of Gaussian kernel. */
HALA_EXPORT hala_array_t* hala_kernel_log(int32_t size, double sigma);

/** Convolution object for reusable filter pipelines. */
typedef struct {
    hala_array_t*       kernel;
    hala_array_t*       kernel_h;   /* Horizontal 1D kernel (if separable) */
    hala_array_t*       kernel_v;   /* Vertical 1D kernel (if separable) */
    hala_kernel_type_t  type;
    bool                is_separable;
    int32_t             border_mode; /* 0=zero, 1=clamp, 2=reflect */
} hala_conv_obj_t;

/** Create a convolution object from a kernel. */
HALA_EXPORT hala_conv_obj_t* hala_conv_obj_create(hala_array_t* kernel, int32_t border_mode);

/** Create a separable convolution object. */
HALA_EXPORT hala_conv_obj_t* hala_conv_obj_create_separable(hala_array_t* kernel_h, hala_array_t* kernel_v, int32_t border_mode);

/** Apply convolution object to an image. */
HALA_EXPORT hala_array_t* hala_conv_obj_apply(const hala_conv_obj_t* conv, const hala_array_t* img);

/** Free convolution object. */
HALA_EXPORT void hala_conv_obj_free(hala_conv_obj_t* conv);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 05 Part 2: Advanced Filtering
 * ══════════════════════════════════════════════════════════════════ */

/** Separable 2D convolution (faster for separable kernels). */
HALA_EXPORT hala_array_t* hala_conv2d_separable(const hala_array_t* img, const hala_array_t* kh, const hala_array_t* kv);

/** Box blur (uniform averaging). */
HALA_EXPORT hala_array_t* hala_box_blur(const hala_array_t* img, int32_t ksize);

/** Gaussian blur with specified sigma. */
HALA_EXPORT hala_array_t* hala_gaussian_blur_sigma(const hala_array_t* img, double sigma);

/** Unsharp mask sharpening. */
HALA_EXPORT hala_array_t* hala_unsharp_mask(const hala_array_t* img, double sigma, double amount, double threshold);

/** Non-local means denoising. */
HALA_EXPORT hala_array_t* hala_nlm_denoise(const hala_array_t* img, int32_t search_window, int32_t patch_size, double h);

/** Wiener filter (frequency domain deconvolution, simplified). */
HALA_EXPORT hala_array_t* hala_wiener_filter(const hala_array_t* img, const hala_array_t* psf, double noise_var);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 05 Part 3: Morphology (extended)
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_MORPH_RECT    = 0,
    HALA_MORPH_CROSS   = 1,
    HALA_MORPH_ELLIPSE = 2,
    HALA_MORPH_DIAMOND = 3
} hala_morph_shape_t;

/** Create a structuring element. */
HALA_EXPORT hala_array_t* hala_morph_element(hala_morph_shape_t shape, int32_t width, int32_t height);

/** Morphological gradient: dilate - erode. */
HALA_EXPORT hala_array_t* hala_morph_gradient(const hala_array_t* img, const hala_array_t* kernel);

/** Top-hat: img - open(img). */
HALA_EXPORT hala_array_t* hala_morph_tophat(const hala_array_t* img, const hala_array_t* kernel);

/** Black-hat: close(img) - img. */
HALA_EXPORT hala_array_t* hala_morph_blackhat(const hala_array_t* img, const hala_array_t* kernel);

/** Hit-or-miss transform. */
HALA_EXPORT hala_array_t* hala_morph_hitmiss(const hala_array_t* img, const hala_array_t* kernel1, const hala_array_t* kernel2);

/** Iterative erosion/dilation. */
HALA_EXPORT hala_array_t* hala_erode_n(const hala_array_t* img, const hala_array_t* kernel, int32_t iterations);
HALA_EXPORT hala_array_t* hala_dilate_n(const hala_array_t* img, const hala_array_t* kernel, int32_t iterations);

/** Morphological reconstruction (geodesic dilation). */
HALA_EXPORT hala_array_t* hala_morph_reconstruct(const hala_array_t* marker, const hala_array_t* mask);

/** Distance transform (Euclidean approximation). */
HALA_EXPORT hala_array_t* hala_distance_transform(const hala_array_t* binary_img);

/** Skeletonize (morphological thinning). */
HALA_EXPORT hala_array_t* hala_skeletonize(const hala_array_t* binary_img);

/** Morphology trace record. */
typedef struct {
    hala_morph_shape_t  element_shape;
    int32_t             element_width, element_height;
    int32_t             iterations;
    const char*         operation;
    int64_t             pixels_changed;
    double              elapsed_us;
} hala_morph_trace_t;

/* ══════════════════════════════════════════════════════════════════
 *  Topic 05 Part 4: Filter Comparison
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    double  psnr;
    double  max_diff;
    double  mean_diff;
    double  ssim;
    int64_t num_pixels;
} hala_filter_compare_t;

/** Compare two images (e.g., filtered vs reference). */
HALA_EXPORT hala_filter_compare_t hala_filter_compare(const hala_array_t* a, const hala_array_t* b);

/** Print comparison result. */
HALA_EXPORT void hala_filter_compare_print(const hala_filter_compare_t* cmp);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 06 Part 1: Edge Detection (extended)
 * ══════════════════════════════════════════════════════════════════ */

/** Scharr gradient operator. */
HALA_EXPORT hala_array_t* hala_scharr(const hala_array_t* img, int32_t axis);

/** Prewitt gradient operator. */
HALA_EXPORT hala_array_t* hala_prewitt(const hala_array_t* img, int32_t axis);

/** Laplacian operator. */
HALA_EXPORT hala_array_t* hala_laplacian(const hala_array_t* img);

/** Laplacian of Gaussian (LoG) edge detection. */
HALA_EXPORT hala_array_t* hala_log_edge(const hala_array_t* img, double sigma);

/** Full Canny edge detector with non-maximum suppression and hysteresis. */
HALA_EXPORT hala_array_t* hala_canny_full(const hala_array_t* img, double sigma, double low_thresh, double high_thresh);

/** Gradient magnitude and direction. */
HALA_EXPORT hala_status_t hala_gradient_mag_dir(
    const hala_array_t* img,
    hala_array_t** magnitude,
    hala_array_t** direction
);

/** Zero-crossing detection (for LoG). */
HALA_EXPORT hala_array_t* hala_zero_crossings(const hala_array_t* img, double threshold);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 06 Part 2: Corner & Interest Point Detection
 * ══════════════════════════════════════════════════════════════════ */

/** Keypoint structure. */
typedef struct {
    double  x, y;           /* Sub-pixel position */
    double  response;       /* Detector response strength */
    double  scale;          /* Detection scale */
    double  angle;          /* Orientation (degrees) */
    int32_t octave;
    int32_t class_id;       /* Feature class (for matching) */
} hala_keypoint_t;

/** Keypoint archive (collection of keypoints). */
typedef struct {
    hala_keypoint_t*    points;
    int32_t             count;
    int32_t             capacity;
} hala_keypoint_archive_t;

/** Create empty keypoint archive. */
HALA_EXPORT hala_keypoint_archive_t* hala_keypoint_archive_create(int32_t initial_capacity);

/** Add a keypoint to archive. */
HALA_EXPORT hala_status_t hala_keypoint_archive_add(hala_keypoint_archive_t* archive, const hala_keypoint_t* kp);

/** Sort keypoints by response (descending). */
HALA_EXPORT void hala_keypoint_archive_sort(hala_keypoint_archive_t* archive);

/** Keep only top N keypoints. */
HALA_EXPORT void hala_keypoint_archive_retain_top(hala_keypoint_archive_t* archive, int32_t n);

/** Non-maximum suppression on keypoints (remove nearby weaker points). */
HALA_EXPORT void hala_keypoint_archive_nms(hala_keypoint_archive_t* archive, double radius);

/** Free keypoint archive. */
HALA_EXPORT void hala_keypoint_archive_free(hala_keypoint_archive_t* archive);

/** Harris corner detector. */
HALA_EXPORT hala_keypoint_archive_t* hala_harris_corners(
    const hala_array_t* img,
    double k,               /* Harris parameter (typically 0.04-0.06) */
    double threshold,
    int32_t block_size,
    double sigma
);

/** Harris corner response map. */
HALA_EXPORT hala_array_t* hala_harris_response(
    const hala_array_t* img,
    double k,
    int32_t block_size,
    double sigma
);

/** Shi-Tomasi (Good Features to Track). */
HALA_EXPORT hala_keypoint_archive_t* hala_shi_tomasi(
    const hala_array_t* img,
    int32_t max_corners,
    double quality_level,
    double min_distance,
    int32_t block_size
);

/** FAST corner detector. */
HALA_EXPORT hala_keypoint_archive_t* hala_fast_corners(
    const hala_array_t* img,
    int32_t threshold,
    bool    nonmax_suppression
);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 06 Part 3: Feature Descriptors
 * ══════════════════════════════════════════════════════════════════ */

/** Feature descriptor (fixed-length vector per keypoint). */
typedef struct {
    float*      data;           /* Descriptor vectors [count x dim] */
    int32_t     count;
    int32_t     dim;            /* Descriptor dimension */
} hala_descriptor_set_t;

/** Free descriptor set. */
HALA_EXPORT void hala_descriptor_set_free(hala_descriptor_set_t* desc);

/** Compute oriented BRIEF descriptors. */
HALA_EXPORT hala_descriptor_set_t* hala_brief_descriptors(
    const hala_array_t* img,
    const hala_keypoint_archive_t* keypoints,
    int32_t patch_size,
    int32_t descriptor_bits
);

/** Simple HOG (Histogram of Oriented Gradients) descriptor for a patch. */
HALA_EXPORT hala_descriptor_set_t* hala_hog_descriptors(
    const hala_array_t* img,
    const hala_keypoint_archive_t* keypoints,
    int32_t cell_size,
    int32_t num_bins
);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 06 Part 4: Feature Matching
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t query_idx;
    int32_t train_idx;
    float   distance;
} hala_match_t;

typedef struct {
    hala_match_t*   matches;
    int32_t         count;
    int32_t         capacity;
} hala_match_set_t;

/** Brute-force descriptor matching (L2 distance). */
HALA_EXPORT hala_match_set_t* hala_match_bruteforce(
    const hala_descriptor_set_t* query,
    const hala_descriptor_set_t* train
);

/** Ratio test filtering (Lowe's ratio test). */
HALA_EXPORT hala_match_set_t* hala_match_ratio_test(
    const hala_descriptor_set_t* query,
    const hala_descriptor_set_t* train,
    float ratio_threshold
);

/** Free match set. */
HALA_EXPORT void hala_match_set_free(hala_match_set_t* matches);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 06 Part 5: Feature Stability Report
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t     total_keypoints;
    int32_t     repeatable_keypoints;   /* Detected in both images */
    double      repeatability;          /* ratio */
    double      mean_localization_error;
    double      mean_response;
    double      matching_score;         /* Correct matches / total */
    const char* detector_name;
} hala_feature_stability_t;

/** Compute feature stability between two views. */
HALA_EXPORT hala_feature_stability_t hala_feature_stability_compute(
    const hala_keypoint_archive_t* kp1,
    const hala_keypoint_archive_t* kp2,
    const hala_match_set_t* matches,
    double position_tolerance
);

/** Print stability report. */
HALA_EXPORT void hala_feature_stability_print(const hala_feature_stability_t* report);

/* ══════════════════════════════════════════════════════════════════
 *  Topic 06 Part 6: Detection Configuration
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    const char*     detector_name;
    double          threshold;
    int32_t         max_features;
    double          min_distance;
    int32_t         block_size;
    double          sigma;
    bool            nonmax_suppression;
    int32_t         num_octaves;
    int32_t         num_scales_per_octave;
} hala_detect_config_t;

/** Create default detection config for a given detector. */
HALA_EXPORT hala_detect_config_t hala_detect_config_default(const char* detector_name);

#ifdef __cplusplus
}
#endif

#endif /* HALA_FILTER_H */
