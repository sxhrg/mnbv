#ifndef HALA_BIO_SEGMENTATION_H
#define HALA_BIO_SEGMENTATION_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 分割算法
typedef enum {
    HALA_SEG_THRESHOLD,
    HALA_SEG_REGION_GROWING,
    HALA_SEG_WATERSHED,
    HALA_SEG_ACTIVE_CONTOUR,
    HALA_SEG_GRAPH_CUT
} hala_segmentation_method_t;

// 阈值分割
int hala_segment_threshold(const hala_dicom_image_t* image,
                           double threshold,
                           hala_segmentation_mask_t* mask);

// 区域生长分割
int hala_segment_region_growing(const hala_dicom_image_t* image,
                                size_t seed_x, size_t seed_y, size_t seed_z,
                                double tolerance,
                                hala_segmentation_mask_t* mask);

// 分水岭分割
int hala_segment_watershed(const hala_dicom_image_t* image,
                           hala_segmentation_mask_t* mask);

// 活动轮廓分割
int hala_segment_active_contour(const hala_dicom_image_t* image,
                                const uint8_t* initial_contour,
                                int max_iterations,
                                hala_segmentation_mask_t* mask);

// 图割分割
int hala_segment_graph_cut(const hala_dicom_image_t* image,
                           const uint8_t* foreground_seeds,
                           const uint8_t* background_seeds,
                           hala_segmentation_mask_t* mask);

// 计算分割指标
int hala_segment_metrics(const hala_segmentation_mask_t* pred,
                         const hala_segmentation_mask_t* ground_truth,
                         double* dice_score,
                         double* iou,
                         double* hausdorff_distance);

// 形态学操作
int hala_segment_morphology_erode(hala_segmentation_mask_t* mask, int kernel_size);
int hala_segment_morphology_dilate(hala_segmentation_mask_t* mask, int kernel_size);
int hala_segment_morphology_open(hala_segmentation_mask_t* mask, int kernel_size);
int hala_segment_morphology_close(hala_segmentation_mask_t* mask, int kernel_size);

// 创建分割掩码
hala_segmentation_mask_t* hala_segmentation_mask_create(size_t width, size_t height, size_t depth);

// 销毁分割掩码
void hala_segmentation_mask_destroy(hala_segmentation_mask_t* mask);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_SEGMENTATION_H
