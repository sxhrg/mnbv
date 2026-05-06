/**
 * HaLa WASM - Statistics Module
 * 统计函数模块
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
// 描述统计
// ============================================================================

/**
 * 计算均值
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_mean(
    const double* data, int64_t length,
    double* result
) {
    if (!data || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double sum = 0.0;
    for (int64_t i = 0; i < length; i++) {
        sum += data[i];
    }
    *result = sum / length;
    return HALA_STATUS_SUCCESS;
}

/**
 * 计算方差
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_variance(
    const double* data, int64_t length,
    int ddof,  // 自由度修正（0=总体方差，1=样本方差）
    double* result
) {
    if (!data || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= ddof) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 计算均值
    double mean = 0.0;
    hala_stats_mean(data, length, &mean);

    // 计算方差
    double sum_sq = 0.0;
    for (int64_t i = 0; i < length; i++) {
        double diff = data[i] - mean;
        sum_sq += diff * diff;
    }
    *result = sum_sq / (length - ddof);
    return HALA_STATUS_SUCCESS;
}

/**
 * 计算标准差
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_std(
    const double* data, int64_t length,
    int ddof,
    double* result
) {
    hala_status_t status = hala_stats_variance(data, length, ddof, result);
    if (status == HALA_STATUS_SUCCESS) {
        *result = sqrt(*result);
    }
    return status;
}

/**
 * 计算中位数
 */
static int compare_double(const void* a, const void* b) {
    double diff = *(const double*)a - *(const double*)b;
    return (diff > 0) - (diff < 0);
}

EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_median(
    const double* data, int64_t length,
    double* result
) {
    if (!data || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 复制数据并排序
    double* sorted = (double*)malloc(length * sizeof(double));
    if (!sorted) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    for (int64_t i = 0; i < length; i++) {
        sorted[i] = data[i];
    }
    qsort(sorted, length, sizeof(double), compare_double);

    // 计算中位数
    if (length % 2 == 0) {
        *result = (sorted[length / 2 - 1] + sorted[length / 2]) / 2.0;
    } else {
        *result = sorted[length / 2];
    }

    free(sorted);
    return HALA_STATUS_SUCCESS;
}

/**
 * 计算最小值
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_min(
    const double* data, int64_t length,
    double* result
) {
    if (!data || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double min_val = data[0];
    for (int64_t i = 1; i < length; i++) {
        if (data[i] < min_val) {
            min_val = data[i];
        }
    }
    *result = min_val;
    return HALA_STATUS_SUCCESS;
}

/**
 * 计算最大值
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_max(
    const double* data, int64_t length,
    double* result
) {
    if (!data || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double max_val = data[0];
    for (int64_t i = 1; i < length; i++) {
        if (data[i] > max_val) {
            max_val = data[i];
        }
    }
    *result = max_val;
    return HALA_STATUS_SUCCESS;
}

/**
 * 计算相关系数
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_correlation(
    const double* x, const double* y, int64_t length,
    double* result
) {
    if (!x || !y || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 1) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 计算均值
    double mean_x = 0.0, mean_y = 0.0;
    hala_stats_mean(x, length, &mean_x);
    hala_stats_mean(y, length, &mean_y);

    // 计算协方差和标准差
    double cov = 0.0, var_x = 0.0, var_y = 0.0;
    for (int64_t i = 0; i < length; i++) {
        double dx = x[i] - mean_x;
        double dy = y[i] - mean_y;
        cov += dx * dy;
        var_x += dx * dx;
        var_y += dy * dy;
    }

    // 计算相关系数
    double denom = sqrt(var_x * var_y);
    if (denom < 1e-14) {
        *result = 0.0;
    } else {
        *result = cov / denom;
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 计算协方差
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_covariance(
    const double* x, const double* y, int64_t length,
    int ddof,
    double* result
) {
    if (!x || !y || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= ddof) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double mean_x = 0.0, mean_y = 0.0;
    hala_stats_mean(x, length, &mean_x);
    hala_stats_mean(y, length, &mean_y);

    double cov = 0.0;
    for (int64_t i = 0; i < length; i++) {
        cov += (x[i] - mean_x) * (y[i] - mean_y);
    }
    *result = cov / (length - ddof);

    return HALA_STATUS_SUCCESS;
}

/**
 * 计算百分位数
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_percentile(
    const double* data, int64_t length,
    double percentile,  // 0-100
    double* result
) {
    if (!data || !result) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0 || percentile < 0.0 || percentile > 100.0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double* sorted = (double*)malloc(length * sizeof(double));
    if (!sorted) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    for (int64_t i = 0; i < length; i++) {
        sorted[i] = data[i];
    }
    qsort(sorted, length, sizeof(double), compare_double);

    double index = (percentile / 100.0) * (length - 1);
    int64_t lower = (int64_t)floor(index);
    int64_t upper = (int64_t)ceil(index);

    if (lower == upper) {
        *result = sorted[lower];
    } else {
        double weight = index - lower;
        *result = sorted[lower] * (1.0 - weight) + sorted[upper] * weight;
    }

    free(sorted);
    return HALA_STATUS_SUCCESS;
}

/**
 * 线性回归（最小二乘法）
 * y = slope * x + intercept
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_stats_linear_regression(
    const double* x, const double* y, int64_t length,
    double* slope, double* intercept, double* r_squared
) {
    if (!x || !y || !slope || !intercept) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 1) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double mean_x = 0.0, mean_y = 0.0;
    hala_stats_mean(x, length, &mean_x);
    hala_stats_mean(y, length, &mean_y);

    double sum_xy = 0.0, sum_xx = 0.0, sum_yy = 0.0;
    for (int64_t i = 0; i < length; i++) {
        double dx = x[i] - mean_x;
        double dy = y[i] - mean_y;
        sum_xy += dx * dy;
        sum_xx += dx * dx;
        sum_yy += dy * dy;
    }

    if (sum_xx < 1e-14) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    *slope = sum_xy / sum_xx;
    *intercept = mean_y - (*slope) * mean_x;

    if (r_squared) {
        if (sum_yy < 1e-14) {
            *r_squared = 1.0;
        } else {
            *r_squared = (sum_xy * sum_xy) / (sum_xx * sum_yy);
        }
    }

    return HALA_STATUS_SUCCESS;
}
