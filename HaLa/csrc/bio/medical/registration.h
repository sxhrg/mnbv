#ifndef HALA_BIO_REGISTRATION_H
#define HALA_BIO_REGISTRATION_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 配准方法
typedef enum {
    HALA_REG_RIGID,
    HALA_REG_AFFINE,
    HALA_REG_DEFORMABLE,
    HALA_REG_DEMONS
} hala_registration_method_t;

// 相似性度量
typedef enum {
    HALA_METRIC_SSD,           // Sum of Squared Differences
    HALA_METRIC_NCC,           // Normalized Cross Correlation
    HALA_METRIC_MI,            // Mutual Information
    HALA_METRIC_NMI            // Normalized Mutual Information
} hala_similarity_metric_t;

// 变换矩阵
typedef struct {
    double matrix[4][4];
    int is_rigid;
} hala_transform_t;

// 刚性配准
int hala_register_rigid(const hala_dicom_image_t* fixed,
                        const hala_dicom_image_t* moving,
                        hala_similarity_metric_t metric,
                        hala_transform_t* transform);

// 仿射配准
int hala_register_affine(const hala_dicom_image_t* fixed,
                         const hala_dicom_image_t* moving,
                         hala_similarity_metric_t metric,
                         hala_transform_t* transform);

// 可变形配准
int hala_register_deformable(const hala_dicom_image_t* fixed,
                             const hala_dicom_image_t* moving,
                             double** deformation_field);

// 应用变换
int hala_apply_transform(const hala_dicom_image_t* image,
                         const hala_transform_t* transform,
                         hala_dicom_image_t* output);

// 计算相似性度量
double hala_compute_similarity(const hala_dicom_image_t* image1,
                               const hala_dicom_image_t* image2,
                               hala_similarity_metric_t metric);

// 多模态配准
int hala_register_multimodal(const hala_dicom_image_t* fixed,
                             const hala_dicom_image_t* moving,
                             hala_transform_t* transform);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_REGISTRATION_H
