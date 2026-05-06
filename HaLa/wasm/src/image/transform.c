/**
 * HaLa WASM - Image Processing Transform
 * 图像处理 - 变换模块
 */

#include <emscripten.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>

typedef enum {
    HALA_STATUS_SUCCESS = 0,
    HALA_STATUS_ERROR_NULL_POINTER = -1,
    HALA_STATUS_ERROR_INVALID_SIZE = -2
} hala_status_t;

// ============================================================================
// 直方图
// ============================================================================

/**
 * 计算直方图
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_histogram(
    const double* image, int64_t height, int64_t width,
    int64_t num_bins,
    double min_val, double max_val,
    int* histogram
) {
    if (!image || !histogram) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (num_bins <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 初始化直方图
    for (int64_t i = 0; i < num_bins; i++) {
        histogram[i] = 0;
    }

    double range = max_val - min_val;
    if (range <= 0.0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 统计
    for (int64_t i = 0; i < height * width; i++) {
        double val = image[i];
        if (val >= min_val && val <= max_val) {
            int64_t bin = (int64_t)((val - min_val) / range * num_bins);
            if (bin >= num_bins) bin = num_bins - 1;
            histogram[bin]++;
        }
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 直方图均衡化
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_histogram_equalization(
    const double* image, int64_t height, int64_t width,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    int64_t num_bins = 256;
    int* hist = (int*)calloc(num_bins, sizeof(int));
    double* cdf = (double*)malloc(num_bins * sizeof(double));

    if (!hist || !cdf) {
        free(hist);
        free(cdf);
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 计算直方图
    hala_image_histogram(image, height, width, num_bins, 0.0, 1.0, hist);

    // 计算累积分布函数
    cdf[0] = (double)hist[0];
    for (int64_t i = 1; i < num_bins; i++) {
        cdf[i] = cdf[i - 1] + hist[i];
    }

    // 归一化CDF
    double total = height * width;
    for (int64_t i = 0; i < num_bins; i++) {
        cdf[i] /= total;
    }

    // 应用均衡化
    for (int64_t i = 0; i < height * width; i++) {
        int64_t bin = (int64_t)(image[i] * (num_bins - 1));
        if (bin >= num_bins) bin = num_bins - 1;
        output[i] = cdf[bin];
    }

    free(hist);
    free(cdf);
    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// 阈值处理
// ============================================================================

/**
 * 二值化
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_threshold(
    const double* image, int64_t height, int64_t width,
    double threshold,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    for (int64_t i = 0; i < height * width; i++) {
        output[i] = (image[i] >= threshold) ? 1.0 : 0.0;
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * Otsu自动阈值
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_threshold_otsu(
    const double* image, int64_t height, int64_t width,
    double* threshold,
    double* output
) {
    if (!image || !threshold || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    int64_t num_bins = 256;
    int* hist = (int*)calloc(num_bins, sizeof(int));

    if (!hist) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 计算直方图
    hala_image_histogram(image, height, width, num_bins, 0.0, 1.0, hist);

    // Otsu方法
    int64_t total = height * width;
    double sum = 0.0;
    for (int64_t i = 0; i < num_bins; i++) {
        sum += i * hist[i];
    }

    double sum_bg = 0.0;
    int64_t weight_bg = 0;
    double max_variance = 0.0;
    int best_threshold = 0;

    for (int64_t t = 0; t < num_bins; t++) {
        weight_bg += hist[t];
        if (weight_bg == 0) continue;

        int64_t weight_fg = total - weight_bg;
        if (weight_fg == 0) break;

        sum_bg += t * hist[t];
        double mean_bg = sum_bg / weight_bg;
        double mean_fg = (sum - sum_bg) / weight_fg;

        double variance = (double)weight_bg * weight_fg * (mean_bg - mean_fg) * (mean_bg - mean_fg);

        if (variance > max_variance) {
            max_variance = variance;
            best_threshold = t;
        }
    }

    *threshold = (double)best_threshold / (num_bins - 1);

    // 应用阈值
    hala_image_threshold(image, height, width, *threshold, output);

    free(hist);
    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// 归一化
// ============================================================================

/**
 * 图像归一化到[0, 1]
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_normalize(
    const double* image, int64_t height, int64_t width,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 找最小值和最大值
    double min_val = image[0];
    double max_val = image[0];

    for (int64_t i = 1; i < height * width; i++) {
        if (image[i] < min_val) min_val = image[i];
        if (image[i] > max_val) max_val = image[i];
    }

    double range = max_val - min_val;
    if (range < 1e-10) {
        // 所有值相同
        for (int64_t i = 0; i < height * width; i++) {
            output[i] = 0.5;
        }
    } else {
        for (int64_t i = 0; i < height * width; i++) {
            output[i] = (image[i] - min_val) / range;
        }
    }

    return HALA_STATUS_SUCCESS;
}
