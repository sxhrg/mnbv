#include "registration.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

// 初始化单位变换矩阵
static void init_identity_transform(hala_transform_t* transform) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            transform->matrix[i][j] = (i == j) ? 1.0 : 0.0;
        }
    }
}

int hala_register_rigid(const hala_dicom_image_t* fixed,
                        const hala_dicom_image_t* moving,
                        hala_similarity_metric_t metric,
                        hala_transform_t* transform) {
    if (!fixed || !moving || !transform) return HALA_BIO_ERROR_INVALID_INPUT;

    // 简化版刚性配准：初始化为单位变换
    init_identity_transform(transform);
    transform->is_rigid = 1;

    // 实际实现需要优化算法（如梯度下降、Powell等）
    // 这里提供占位符

    return HALA_BIO_SUCCESS;
}

int hala_register_affine(const hala_dicom_image_t* fixed,
                         const hala_dicom_image_t* moving,
                         hala_similarity_metric_t metric,
                         hala_transform_t* transform) {
    if (!fixed || !moving || !transform) return HALA_BIO_ERROR_INVALID_INPUT;

    // 简化版仿射配准
    init_identity_transform(transform);
    transform->is_rigid = 0;

    return HALA_BIO_SUCCESS;
}

int hala_register_deformable(const hala_dicom_image_t* fixed,
                             const hala_dicom_image_t* moving,
                             double** deformation_field) {
    if (!fixed || !moving || !deformation_field) return HALA_BIO_ERROR_INVALID_INPUT;

    // 可变形配准需要计算每个像素的位移向量
    size_t total = fixed->width * fixed->height * fixed->depth;
    double* field = (double*)calloc(total * 3, sizeof(double));  // 3D位移向量

    if (!field) return HALA_BIO_ERROR_MEMORY;

    *deformation_field = field;
    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

int hala_apply_transform(const hala_dicom_image_t* image,
                         const hala_transform_t* transform,
                         hala_dicom_image_t* output) {
    if (!image || !transform || !output) return HALA_BIO_ERROR_INVALID_INPUT;

    // 复制图像元数据
    output->width = image->width;
    output->height = image->height;
    output->depth = image->depth;
    output->bits_allocated = image->bits_allocated;
    output->bits_stored = image->bits_stored;

    // 分配输出像素数据
    size_t total = image->width * image->height * image->depth;
    size_t bytes_per_pixel = (image->bits_allocated + 7) / 8;
    output->pixel_data = malloc(total * bytes_per_pixel);

    if (!output->pixel_data) return HALA_BIO_ERROR_MEMORY;

    uint16_t* in_pixels = (uint16_t*)image->pixel_data;
    uint16_t* out_pixels = (uint16_t*)output->pixel_data;

    // 应用变换（简化版：最近邻插值）
    for (size_t z = 0; z < image->depth; z++) {
        for (size_t y = 0; y < image->height; y++) {
            for (size_t x = 0; x < image->width; x++) {
                // 应用变换矩阵
                double tx = transform->matrix[0][0] * x +
                           transform->matrix[0][1] * y +
                           transform->matrix[0][2] * z +
                           transform->matrix[0][3];
                double ty = transform->matrix[1][0] * x +
                           transform->matrix[1][1] * y +
                           transform->matrix[1][2] * z +
                           transform->matrix[1][3];
                double tz = transform->matrix[2][0] * x +
                           transform->matrix[2][1] * y +
                           transform->matrix[2][2] * z +
                           transform->matrix[2][3];

                // 最近邻插值
                int nx = (int)round(tx);
                int ny = (int)round(ty);
                int nz = (int)round(tz);

                size_t out_idx = z * image->width * image->height +
                                y * image->width + x;

                if (nx >= 0 && nx < (int)image->width &&
                    ny >= 0 && ny < (int)image->height &&
                    nz >= 0 && nz < (int)image->depth) {
                    size_t in_idx = nz * image->width * image->height +
                                   ny * image->width + nx;
                    out_pixels[out_idx] = in_pixels[in_idx];
                } else {
                    out_pixels[out_idx] = 0;
                }
            }
        }
    }

    return HALA_BIO_SUCCESS;
}

double hala_compute_similarity(const hala_dicom_image_t* image1,
                               const hala_dicom_image_t* image2,
                               hala_similarity_metric_t metric) {
    if (!image1 || !image2) return -1.0;

    if (image1->width != image2->width ||
        image1->height != image2->height ||
        image1->depth != image2->depth) {
        return -1.0;
    }

    size_t total = image1->width * image1->height * image1->depth;
    uint16_t* pixels1 = (uint16_t*)image1->pixel_data;
    uint16_t* pixels2 = (uint16_t*)image2->pixel_data;

    switch (metric) {
        case HALA_METRIC_SSD: {
            // Sum of Squared Differences
            double ssd = 0.0;
            for (size_t i = 0; i < total; i++) {
                double diff = (double)pixels1[i] - pixels2[i];
                ssd += diff * diff;
            }
            return -ssd;  // 负值，因为越小越好
        }

        case HALA_METRIC_NCC: {
            // Normalized Cross Correlation
            double mean1 = 0.0, mean2 = 0.0;
            for (size_t i = 0; i < total; i++) {
                mean1 += pixels1[i];
                mean2 += pixels2[i];
            }
            mean1 /= total;
            mean2 /= total;

            double numerator = 0.0;
            double denom1 = 0.0, denom2 = 0.0;

            for (size_t i = 0; i < total; i++) {
                double diff1 = pixels1[i] - mean1;
                double diff2 = pixels2[i] - mean2;
                numerator += diff1 * diff2;
                denom1 += diff1 * diff1;
                denom2 += diff2 * diff2;
            }

            double denom = sqrt(denom1 * denom2);
            return (denom > 0) ? (numerator / denom) : 0.0;
        }

        case HALA_METRIC_MI: {
            // Mutual Information (简化版)
            return 0.0;  // 占位符
        }

        case HALA_METRIC_NMI: {
            // Normalized Mutual Information (简化版)
            return 0.0;  // 占位符
        }

        default:
            return -1.0;
    }
}

int hala_register_multimodal(const hala_dicom_image_t* fixed,
                             const hala_dicom_image_t* moving,
                             hala_transform_t* transform) {
    if (!fixed || !moving || !transform) return HALA_BIO_ERROR_INVALID_INPUT;

    // 多模态配准通常使用互信息作为相似性度量
    return hala_register_rigid(fixed, moving, HALA_METRIC_MI, transform);
}
