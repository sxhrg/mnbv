/**
 * HaLa WASM - Signal Processing Filters
 * 信号处理 - 滤波器模块
 */

#include <emscripten.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef enum {
    HALA_STATUS_SUCCESS = 0,
    HALA_STATUS_ERROR_NULL_POINTER = -1,
    HALA_STATUS_ERROR_INVALID_SIZE = -2
} hala_status_t;

// ============================================================================
// 卷积
// ============================================================================

/**
 * 一维卷积
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_convolve(
    const double* signal, int64_t signal_len,
    const double* kernel, int64_t kernel_len,
    double* output
) {
    if (!signal || !kernel || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (signal_len <= 0 || kernel_len <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    int64_t output_len = signal_len + kernel_len - 1;

    // 初始化输出
    for (int64_t i = 0; i < output_len; i++) {
        output[i] = 0.0;
    }

    // 卷积
    for (int64_t i = 0; i < signal_len; i++) {
        for (int64_t j = 0; j < kernel_len; j++) {
            output[i + j] += signal[i] * kernel[j];
        }
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 一维相关
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_correlate(
    const double* signal, int64_t signal_len,
    const double* kernel, int64_t kernel_len,
    double* output
) {
    if (!signal || !kernel || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 翻转kernel并调用卷积
    double* kernel_flipped = (double*)malloc(kernel_len * sizeof(double));
    if (!kernel_flipped) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    for (int64_t i = 0; i < kernel_len; i++) {
        kernel_flipped[i] = kernel[kernel_len - 1 - i];
    }

    hala_status_t status = hala_signal_convolve(signal, signal_len,
                                                 kernel_flipped, kernel_len,
                                                 output);
    free(kernel_flipped);
    return status;
}

// ============================================================================
// 移动平均滤波器
// ============================================================================

/**
 * 简单移动平均
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_moving_average(
    const double* input, int64_t length,
    int64_t window_size,
    double* output
) {
    if (!input || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0 || window_size <= 0 || window_size > length) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < length; i++) {
        double sum = 0.0;
        int64_t count = 0;

        int64_t start = (i - window_size / 2 < 0) ? 0 : i - window_size / 2;
        int64_t end = (i + window_size / 2 >= length) ? length - 1 : i + window_size / 2;

        for (int64_t j = start; j <= end; j++) {
            sum += input[j];
            count++;
        }

        output[i] = sum / count;
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 指数移动平均
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_exponential_moving_average(
    const double* input, int64_t length,
    double alpha,  // 平滑因子 (0, 1)
    double* output
) {
    if (!input || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0 || alpha <= 0.0 || alpha >= 1.0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    output[0] = input[0];
    for (int64_t i = 1; i < length; i++) {
        output[i] = alpha * input[i] + (1.0 - alpha) * output[i - 1];
    }

    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// FIR滤波器
// ============================================================================

/**
 * 低通FIR滤波器（窗函数法）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_fir_lowpass(
    const double* input, int64_t length,
    double cutoff_freq,  // 归一化截止频率 (0, 0.5)
    int64_t filter_order,
    double* output
) {
    if (!input || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0 || filter_order <= 0 || cutoff_freq <= 0.0 || cutoff_freq >= 0.5) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 生成理想低通滤波器系数
    double* h = (double*)malloc(filter_order * sizeof(double));
    if (!h) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    int64_t M = filter_order - 1;
    for (int64_t n = 0; n < filter_order; n++) {
        int64_t n_shifted = n - M / 2;
        if (n_shifted == 0) {
            h[n] = 2.0 * cutoff_freq;
        } else {
            h[n] = sin(2.0 * M_PI * cutoff_freq * n_shifted) / (M_PI * n_shifted);
        }

        // 应用Hamming窗
        h[n] *= 0.54 - 0.46 * cos(2.0 * M_PI * n / M);
    }

    // 归一化
    double sum = 0.0;
    for (int64_t n = 0; n < filter_order; n++) {
        sum += h[n];
    }
    for (int64_t n = 0; n < filter_order; n++) {
        h[n] /= sum;
    }

    // 应用滤波器
    for (int64_t i = 0; i < length; i++) {
        output[i] = 0.0;
        for (int64_t j = 0; j < filter_order; j++) {
            int64_t idx = i - j;
            if (idx >= 0 && idx < length) {
                output[i] += h[j] * input[idx];
            }
        }
    }

    free(h);
    return HALA_STATUS_SUCCESS;
}

/**
 * 高通FIR滤波器
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_fir_highpass(
    const double* input, int64_t length,
    double cutoff_freq,
    int64_t filter_order,
    double* output
) {
    if (!input || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 先应用低通滤波器
    double* lowpass = (double*)malloc(length * sizeof(double));
    if (!lowpass) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    hala_status_t status = hala_signal_fir_lowpass(input, length, cutoff_freq,
                                                    filter_order, lowpass);

    // 高通 = 原信号 - 低通
    if (status == HALA_STATUS_SUCCESS) {
        for (int64_t i = 0; i < length; i++) {
            output[i] = input[i] - lowpass[i];
        }
    }

    free(lowpass);
    return status;
}

/**
 * 带通FIR滤波器
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_fir_bandpass(
    const double* input, int64_t length,
    double low_freq, double high_freq,
    int64_t filter_order,
    double* output
) {
    if (!input || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (low_freq >= high_freq) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double* temp = (double*)malloc(length * sizeof(double));
    if (!temp) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 低通滤波（高频截止）
    hala_status_t status = hala_signal_fir_lowpass(input, length, high_freq,
                                                    filter_order, temp);

    // 高通滤波（低频截止）
    if (status == HALA_STATUS_SUCCESS) {
        status = hala_signal_fir_highpass(temp, length, low_freq,
                                          filter_order, output);
    }

    free(temp);
    return status;
}

// ============================================================================
// IIR滤波器（简单实现）
// ============================================================================

/**
 * 一阶IIR低通滤波器
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_iir_lowpass_1st(
    const double* input, int64_t length,
    double alpha,  // 平滑因子
    double* output
) {
    return hala_signal_exponential_moving_average(input, length, alpha, output);
}

/**
 * 中值滤波器
 */
static int compare_double(const void* a, const void* b) {
    double diff = *(const double*)a - *(const double*)b;
    return (diff > 0) - (diff < 0);
}

EMSCRIPTEN_KEEPALIVE
hala_status_t hala_signal_median_filter(
    const double* input, int64_t length,
    int64_t window_size,
    double* output
) {
    if (!input || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (length <= 0 || window_size <= 0 || window_size > length) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double* window = (double*)malloc(window_size * sizeof(double));
    if (!window) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    for (int64_t i = 0; i < length; i++) {
        int64_t count = 0;
        int64_t start = (i - window_size / 2 < 0) ? 0 : i - window_size / 2;
        int64_t end = (i + window_size / 2 >= length) ? length - 1 : i + window_size / 2;

        for (int64_t j = start; j <= end; j++) {
            window[count++] = input[j];
        }

        qsort(window, count, sizeof(double), compare_double);
        output[i] = window[count / 2];
    }

    free(window);
    return HALA_STATUS_SUCCESS;
}
