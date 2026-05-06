/**
 * hala_cv_advanced.h - Advanced Computer Vision and Deep Learning APIs
 *
 * Part of HaLa Image/CV/Video subsystem - Extended functionality
 */
#ifndef HALA_CV_ADVANCED_H
#define HALA_CV_ADVANCED_H

#include "hala_platform.h"
#include "hala_array.h"
#include "hala_image.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════════
 *  Optical Flow
 * ══════════════════════════════════════════════════════════════════ */

/** Lucas-Kanade sparse optical flow */
HALA_EXPORT hala_status_t hala_optical_flow_lk(
    const hala_array_t* img1,
    const hala_array_t* img2,
    const hala_array_t* points,
    hala_array_t** flow_out,
    int32_t window_size);

/** Farneback dense optical flow */
HALA_EXPORT hala_array_t* hala_optical_flow_farneback(
    const hala_array_t* img1,
    const hala_array_t* img2,
    double pyr_scale,
    int32_t levels,
    int32_t winsize,
    int32_t iterations);

/** Visualize optical flow as color image */
HALA_EXPORT hala_array_t* hala_optical_flow_visualize(const hala_array_t* flow);

/* ══════════════════════════════════════════════════════════════════
 *  Stereo Vision
 * ══════════════════════════════════════════════════════════════════ */

/** Block matching stereo */
HALA_EXPORT hala_array_t* hala_stereo_block_matching(
    const hala_array_t* left,
    const hala_array_t* right,
    int32_t block_size,
    int32_t max_disparity);

/** Semi-Global Matching (SGM) */
HALA_EXPORT hala_array_t* hala_stereo_sgm(
    const hala_array_t* left,
    const hala_array_t* right,
    int32_t max_disparity,
    double p1,
    double p2);

/** Convert disparity to depth */
HALA_EXPORT hala_array_t* hala_disparity_to_depth(
    const hala_array_t* disparity,
    double focal_length,
    double baseline);

/** 3D point cloud reconstruction */
HALA_EXPORT hala_array_t* hala_reconstruct_3d(
    const hala_array_t* disparity,
    double focal_length,
    double baseline,
    double cx,
    double cy);

/** Refine disparity map */
HALA_EXPORT hala_array_t* hala_disparity_refine(
    const hala_array_t* disparity,
    const hala_array_t* left_img,
    int32_t filter_size);

/** Stereo camera parameters */
typedef struct {
    double focal_length;
    double baseline;
    double cx, cy;
    double k1, k2, p1, p2;
} hala_stereo_params_t;

HALA_EXPORT hala_stereo_params_t* hala_stereo_params_create(
    double focal_length, double baseline, double cx, double cy);
HALA_EXPORT void hala_stereo_params_free(hala_stereo_params_t* params);

/* ══════════════════════════════════════════════════════════════════
 *  Object Detection
 * ══════════════════════════════════════════════════════════════════ */

/** HOG parameters */
typedef struct {
    int32_t cell_size;
    int32_t block_size;
    int32_t num_bins;
    bool signed_gradients;
} hala_hog_params_t;

/** Compute HOG features */
HALA_EXPORT hala_array_t* hala_hog_compute(
    const hala_array_t* img,
    const hala_hog_params_t* params);

/** Haar feature types */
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

/** Compute integral image */
HALA_EXPORT hala_array_t* hala_integral_image(const hala_array_t* img);

/** Compute rectangle sum from integral image */
HALA_EXPORT double hala_integral_rect_sum(
    const hala_array_t* integral,
    int32_t x, int32_t y,
    int32_t width, int32_t height);

/** Compute Haar feature value */
HALA_EXPORT double hala_haar_feature_compute(
    const hala_array_t* integral,
    const hala_haar_feature_t* feature);

/** Detection result */
typedef struct {
    int32_t x, y, width, height;
    double score;
} hala_detection_t;

typedef struct {
    int32_t num_detections;
    hala_detection_t* detections;
} hala_detection_list_t;

/** Sliding window detection */
HALA_EXPORT hala_detection_list_t* hala_sliding_window_detect(
    const hala_array_t* img,
    int32_t window_width,
    int32_t window_height,
    int32_t stride,
    double (*classifier)(const hala_array_t*, void*),
    void* classifier_data,
    double threshold);

/** Non-maximum suppression */
HALA_EXPORT double hala_iou(const hala_detection_t* a, const hala_detection_t* b);
HALA_EXPORT hala_detection_list_t* hala_nms(
    const hala_detection_list_t* detections,
    double iou_threshold);

HALA_EXPORT void hala_detection_list_free(hala_detection_list_t* list);

/* ══════════════════════════════════════════════════════════════════
 *  Image Enhancement
 * ══════════════════════════════════════════════════════════════════ */

/** CLAHE (Contrast Limited Adaptive Histogram Equalization) */
HALA_EXPORT hala_array_t* hala_clahe(
    const hala_array_t* img,
    int32_t tile_size,
    double clip_limit);

/** Adjust contrast and brightness */
HALA_EXPORT hala_array_t* hala_adjust_contrast(
    const hala_array_t* img,
    double alpha,
    double beta);

/** Gamma correction */
HALA_EXPORT hala_array_t* hala_gamma_correction(
    const hala_array_t* img,
    double gamma);

/** BM3D denoising */
HALA_EXPORT hala_array_t* hala_bm3d_denoise(
    const hala_array_t* img,
    double sigma,
    int32_t block_size,
    int32_t search_window);

/** Anisotropic diffusion */
HALA_EXPORT hala_array_t* hala_anisotropic_diffusion(
    const hala_array_t* img,
    int32_t iterations,
    double kappa,
    double lambda);

/** Super-resolution (bicubic) */
HALA_EXPORT hala_array_t* hala_super_resolution_bicubic(
    const hala_array_t* img,
    int32_t scale_factor);

/** Image inpainting */
HALA_EXPORT hala_array_t* hala_inpaint(
    const hala_array_t* img,
    const hala_array_t* mask,
    int32_t radius);

/** Retinex enhancement */
HALA_EXPORT hala_array_t* hala_retinex_ssr(
    const hala_array_t* img,
    double sigma);

HALA_EXPORT hala_array_t* hala_retinex_msr(
    const hala_array_t* img,
    const double* sigmas,
    int32_t num_scales);

/** White balance */
HALA_EXPORT hala_array_t* hala_white_balance_gray_world(const hala_array_t* img);

/* ══════════════════════════════════════════════════════════════════
 *  Deep Learning Layers
 * ══════════════════════════════════════════════════════════════════ */

/** Convolutional layer */
typedef struct {
    int32_t in_channels;
    int32_t out_channels;
    int32_t kernel_size;
    int32_t stride;
    int32_t padding;
    hala_array_t* weights;
    hala_array_t* bias;
} hala_conv2d_layer_t;

HALA_EXPORT hala_conv2d_layer_t* hala_conv2d_layer_create(
    int32_t in_channels,
    int32_t out_channels,
    int32_t kernel_size,
    int32_t stride,
    int32_t padding);

HALA_EXPORT void hala_conv2d_layer_free(hala_conv2d_layer_t* layer);

HALA_EXPORT hala_array_t* hala_conv2d_layer_forward(
    const hala_conv2d_layer_t* layer,
    const hala_array_t* input);

/** Pooling layers */
HALA_EXPORT hala_array_t* hala_max_pool2d(
    const hala_array_t* input,
    int32_t kernel_size,
    int32_t stride);

HALA_EXPORT hala_array_t* hala_avg_pool2d(
    const hala_array_t* input,
    int32_t kernel_size,
    int32_t stride);

/** Activation functions */
HALA_EXPORT hala_array_t* hala_relu(const hala_array_t* input);
HALA_EXPORT hala_array_t* hala_leaky_relu(const hala_array_t* input, double alpha);
HALA_EXPORT hala_array_t* hala_sigmoid(const hala_array_t* input);
HALA_EXPORT hala_array_t* hala_softmax(const hala_array_t* input, int32_t axis);

/** Batch normalization */
typedef struct {
    int32_t num_features;
    hala_array_t* gamma;
    hala_array_t* beta;
    hala_array_t* running_mean;
    hala_array_t* running_var;
    double momentum;
    double epsilon;
} hala_batch_norm2d_t;

HALA_EXPORT hala_batch_norm2d_t* hala_batch_norm2d_create(int32_t num_features);
HALA_EXPORT void hala_batch_norm2d_free(hala_batch_norm2d_t* bn);
HALA_EXPORT hala_array_t* hala_batch_norm2d_forward(
    hala_batch_norm2d_t* bn,
    const hala_array_t* input,
    bool training);

/** Dropout */
HALA_EXPORT hala_array_t* hala_dropout(
    const hala_array_t* input,
    double p,
    bool training);

/* ══════════════════════════════════════════════════════════════════
 *  Pose Estimation
 * ══════════════════════════════════════════════════════════════════ */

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

/** Detect poses from heatmaps */
HALA_EXPORT hala_pose_result_t* hala_detect_poses_from_heatmaps(
    const hala_array_t* heatmaps,
    const hala_array_t* pafs,
    double keypoint_threshold,
    double paf_threshold);

/** Draw pose on image */
HALA_EXPORT hala_array_t* hala_draw_pose(
    const hala_array_t* img,
    const hala_pose_t* pose,
    double thickness);

/** Compute angle between limbs */
HALA_EXPORT double hala_compute_limb_angle(
    const hala_pose_keypoint_t* kp1,
    const hala_pose_keypoint_t* kp2,
    const hala_pose_keypoint_t* kp3);

/** Check if pose is standing */
HALA_EXPORT bool hala_is_pose_standing(const hala_pose_t* pose);

HALA_EXPORT void hala_pose_result_free(hala_pose_result_t* result);

/* ══════════════════════════════════════════════════════════════════
 *  Face Detection and Recognition
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t x, y, width, height;
    double confidence;
} hala_face_bbox_t;

typedef struct {
    double x, y;
} hala_face_landmark_t;

typedef struct {
    hala_face_bbox_t bbox;
    hala_face_landmark_t landmarks[5];
    double* embedding;
    int32_t embedding_dim;
} hala_face_t;

typedef struct {
    int32_t num_faces;
    hala_face_t* faces;
} hala_face_result_t;

/** Cascade classifier for face detection */
typedef struct {
    int32_t num_stages;
    int32_t* num_features_per_stage;
    double** thresholds;
    double* stage_thresholds;
} hala_cascade_classifier_t;

HALA_EXPORT hala_cascade_classifier_t* hala_cascade_classifier_create(int32_t num_stages);
HALA_EXPORT void hala_cascade_classifier_free(hala_cascade_classifier_t* cascade);

/** MTCNN-style face detection */
HALA_EXPORT hala_face_result_t* hala_detect_faces_mtcnn(
    const hala_array_t* img,
    double min_face_size,
    double scale_factor,
    const double* thresholds);

/** Face alignment */
HALA_EXPORT hala_array_t* hala_align_face(
    const hala_array_t* img,
    const hala_face_landmark_t* landmarks,
    int32_t output_size);

/** Extract face embedding */
HALA_EXPORT hala_array_t* hala_extract_face_embedding(
    const hala_array_t* aligned_face,
    int32_t embedding_dim);

/** Compare faces */
HALA_EXPORT double hala_compare_faces(
    const hala_array_t* embedding1,
    const hala_array_t* embedding2);

HALA_EXPORT double hala_face_distance(
    const hala_array_t* embedding1,
    const hala_array_t* embedding2);

HALA_EXPORT bool hala_verify_face(
    const hala_array_t* embedding1,
    const hala_array_t* embedding2,
    double threshold);

/** Face database */
typedef struct {
    int32_t num_faces;
    hala_array_t** embeddings;
    char** labels;
} hala_face_database_t;

HALA_EXPORT hala_face_database_t* hala_face_database_create(int32_t capacity);
HALA_EXPORT void hala_face_database_free(hala_face_database_t* db);
HALA_EXPORT int32_t hala_face_database_search(
    const hala_face_database_t* db,
    const hala_array_t* query_embedding,
    double* best_similarity);

HALA_EXPORT void hala_face_result_free(hala_face_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_CV_ADVANCED_H */
