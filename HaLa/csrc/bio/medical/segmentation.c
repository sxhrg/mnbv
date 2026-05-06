#include "segmentation.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

hala_segmentation_mask_t* hala_segmentation_mask_create(size_t width, size_t height, size_t depth) {
    hala_segmentation_mask_t* mask = (hala_segmentation_mask_t*)malloc(sizeof(hala_segmentation_mask_t));
    if (!mask) return NULL;

    mask->width = width;
    mask->height = height;
    mask->depth = depth;
    mask->n_labels = 2;

    size_t total = width * height * depth;
    mask->mask = (uint8_t*)calloc(total, sizeof(uint8_t));

    mask->label_names = (char**)malloc(2 * sizeof(char*));
    if (mask->label_names) {
        mask->label_names[0] = strdup("background");
        mask->label_names[1] = strdup("foreground");
    }

    if (!mask->mask || !mask->label_names) {
        free(mask->mask);
        free(mask->label_names);
        free(mask);
        return NULL;
    }

    return mask;
}

int hala_segment_threshold(const hala_dicom_image_t* image,
                           double threshold,
                           hala_segmentation_mask_t* mask) {
    if (!image || !mask) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t total = image->width * image->height * image->depth;
    uint16_t* pixels = (uint16_t*)image->pixel_data;

    for (size_t i = 0; i < total; i++) {
        mask->mask[i] = (pixels[i] > threshold) ? 1 : 0;
    }

    return HALA_BIO_SUCCESS;
}

int hala_segment_region_growing(const hala_dicom_image_t* image,
                                size_t seed_x, size_t seed_y, size_t seed_z,
                                double tolerance,
                                hala_segmentation_mask_t* mask) {
    if (!image || !mask) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t width = image->width;
    size_t height = image->height;
    size_t depth = image->depth;

    if (seed_x >= width || seed_y >= height || seed_z >= depth) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    uint16_t* pixels = (uint16_t*)image->pixel_data;
    size_t seed_idx = seed_z * width * height + seed_y * width + seed_x;
    uint16_t seed_value = pixels[seed_idx];

    // 简化版区域生长：使用队列
    size_t* queue = (size_t*)malloc(width * height * depth * sizeof(size_t));
    if (!queue) return HALA_BIO_ERROR_MEMORY;

    size_t queue_start = 0;
    size_t queue_end = 0;

    queue[queue_end++] = seed_idx;
    mask->mask[seed_idx] = 1;

    int dx[] = {-1, 1, 0, 0, 0, 0};
    int dy[] = {0, 0, -1, 1, 0, 0};
    int dz[] = {0, 0, 0, 0, -1, 1};

    while (queue_start < queue_end) {
        size_t idx = queue[queue_start++];
        size_t z = idx / (width * height);
        size_t y = (idx % (width * height)) / width;
        size_t x = idx % width;

        for (int i = 0; i < 6; i++) {
            int nx = (int)x + dx[i];
            int ny = (int)y + dy[i];
            int nz = (int)z + dz[i];

            if (nx >= 0 && nx < (int)width &&
                ny >= 0 && ny < (int)height &&
                nz >= 0 && nz < (int)depth) {

                size_t nidx = nz * width * height + ny * width + nx;

                if (mask->mask[nidx] == 0) {
                    double diff = fabs((double)pixels[nidx] - seed_value);
                    if (diff <= tolerance) {
                        mask->mask[nidx] = 1;
                        queue[queue_end++] = nidx;
                    }
                }
            }
        }
    }

    free(queue);
    return HALA_BIO_SUCCESS;
}

int hala_segment_watershed(const hala_dicom_image_t* image,
                           hala_segmentation_mask_t* mask) {
    if (!image || !mask) return HALA_BIO_ERROR_INVALID_INPUT;

    // 分水岭算法实现复杂，这里提供占位符
    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

int hala_segment_active_contour(const hala_dicom_image_t* image,
                                const uint8_t* initial_contour,
                                int max_iterations,
                                hala_segmentation_mask_t* mask) {
    if (!image || !mask) return HALA_BIO_ERROR_INVALID_INPUT;

    // 活动轮廓算法实现复杂，这里提供占位符
    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

int hala_segment_graph_cut(const hala_dicom_image_t* image,
                           const uint8_t* foreground_seeds,
                           const uint8_t* background_seeds,
                           hala_segmentation_mask_t* mask) {
    if (!image || !mask) return HALA_BIO_ERROR_INVALID_INPUT;

    // 图割算法实现复杂，这里提供占位符
    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

int hala_segment_metrics(const hala_segmentation_mask_t* pred,
                         const hala_segmentation_mask_t* ground_truth,
                         double* dice_score,
                         double* iou,
                         double* hausdorff_distance) {
    if (!pred || !ground_truth) return HALA_BIO_ERROR_INVALID_INPUT;

    if (pred->width != ground_truth->width ||
        pred->height != ground_truth->height ||
        pred->depth != ground_truth->depth) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    size_t total = pred->width * pred->height * pred->depth;

    // 计算Dice系数
    if (dice_score) {
        size_t intersection = 0;
        size_t pred_sum = 0;
        size_t gt_sum = 0;

        for (size_t i = 0; i < total; i++) {
            if (pred->mask[i] && ground_truth->mask[i]) intersection++;
            if (pred->mask[i]) pred_sum++;
            if (ground_truth->mask[i]) gt_sum++;
        }

        *dice_score = (pred_sum + gt_sum > 0) ?
                      (2.0 * intersection) / (pred_sum + gt_sum) : 0.0;
    }

    // 计算IoU
    if (iou) {
        size_t intersection = 0;
        size_t union_count = 0;

        for (size_t i = 0; i < total; i++) {
            if (pred->mask[i] && ground_truth->mask[i]) intersection++;
            if (pred->mask[i] || ground_truth->mask[i]) union_count++;
        }

        *iou = (union_count > 0) ? (double)intersection / union_count : 0.0;
    }

    // Hausdorff距离（简化版）
    if (hausdorff_distance) {
        *hausdorff_distance = 0.0;  // 占位符
    }

    return HALA_BIO_SUCCESS;
}

int hala_segment_morphology_erode(hala_segmentation_mask_t* mask, int kernel_size) {
    if (!mask || kernel_size < 1) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t width = mask->width;
    size_t height = mask->height;
    size_t depth = mask->depth;

    uint8_t* temp = (uint8_t*)malloc(width * height * depth);
    if (!temp) return HALA_BIO_ERROR_MEMORY;

    memcpy(temp, mask->mask, width * height * depth);

    int half_k = kernel_size / 2;

    for (size_t z = 0; z < depth; z++) {
        for (size_t y = 0; y < height; y++) {
            for (size_t x = 0; x < width; x++) {
                size_t idx = z * width * height + y * width + x;

                int min_val = 1;
                for (int dz = -half_k; dz <= half_k; dz++) {
                    for (int dy = -half_k; dy <= half_k; dy++) {
                        for (int dx = -half_k; dx <= half_k; dx++) {
                            int nx = (int)x + dx;
                            int ny = (int)y + dy;
                            int nz = (int)z + dz;

                            if (nx >= 0 && nx < (int)width &&
                                ny >= 0 && ny < (int)height &&
                                nz >= 0 && nz < (int)depth) {
                                size_t nidx = nz * width * height + ny * width + nx;
                                if (temp[nidx] == 0) min_val = 0;
                            }
                        }
                    }
                }

                mask->mask[idx] = min_val;
            }
        }
    }

    free(temp);
    return HALA_BIO_SUCCESS;
}

int hala_segment_morphology_dilate(hala_segmentation_mask_t* mask, int kernel_size) {
    if (!mask || kernel_size < 1) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t width = mask->width;
    size_t height = mask->height;
    size_t depth = mask->depth;

    uint8_t* temp = (uint8_t*)malloc(width * height * depth);
    if (!temp) return HALA_BIO_ERROR_MEMORY;

    memcpy(temp, mask->mask, width * height * depth);

    int half_k = kernel_size / 2;

    for (size_t z = 0; z < depth; z++) {
        for (size_t y = 0; y < height; y++) {
            for (size_t x = 0; x < width; x++) {
                size_t idx = z * width * height + y * width + x;

                int max_val = 0;
                for (int dz = -half_k; dz <= half_k; dz++) {
                    for (int dy = -half_k; dy <= half_k; dy++) {
                        for (int dx = -half_k; dx <= half_k; dx++) {
                            int nx = (int)x + dx;
                            int ny = (int)y + dy;
                            int nz = (int)z + dz;

                            if (nx >= 0 && nx < (int)width &&
                                ny >= 0 && ny < (int)height &&
                                nz >= 0 && nz < (int)depth) {
                                size_t nidx = nz * width * height + ny * width + nx;
                                if (temp[nidx] == 1) max_val = 1;
                            }
                        }
                    }
                }

                mask->mask[idx] = max_val;
            }
        }
    }

    free(temp);
    return HALA_BIO_SUCCESS;
}

int hala_segment_morphology_open(hala_segmentation_mask_t* mask, int kernel_size) {
    int ret = hala_segment_morphology_erode(mask, kernel_size);
    if (ret != HALA_BIO_SUCCESS) return ret;
    return hala_segment_morphology_dilate(mask, kernel_size);
}

int hala_segment_morphology_close(hala_segmentation_mask_t* mask, int kernel_size) {
    int ret = hala_segment_morphology_dilate(mask, kernel_size);
    if (ret != HALA_BIO_SUCCESS) return ret;
    return hala_segment_morphology_erode(mask, kernel_size);
}

void hala_segmentation_mask_destroy(hala_segmentation_mask_t* mask) {
    if (!mask) return;

    free(mask->mask);

    if (mask->label_names) {
        for (size_t i = 0; i < mask->n_labels; i++) {
            free(mask->label_names[i]);
        }
        free(mask->label_names);
    }

    free(mask);
}
