/**
 * HaLa WASM - Signal Processing
 * 信号处理模块 - FFT实现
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

// 复数结构
typedef struct {
    double real;
    double imag;
} hala_complex_t;

// ============================================================================
// 复数运算
// ============================================================================

static inline hala_complex_t complex_add(hala_complex_t a, hala_complex_t b) {
    hala_complex_t result;
    result.real = a.real + b.real;
    result.imag = a.imag + b.imag;
    return result;
}

static inline hala_complex_t complex_sub(hala_complex_t a, hala_complex_t b) {
    hala_complex_t result;
    result.real = a.real - b.real;
    result.imag = a.imag - b.imag;
    return result;
}

static inline hala_complex_t complex_mul(hala_complex_t a, hala_complex_t b) {
    hala_complex_t result;
    result.real = a.real * b.real - a.imag * b.imag;
    result.imag = a.real * b.imag + a.imag * b.real;
    return result;
}

static inline hala_complex_t complex_exp(double theta) {
    hala_complex_t result;
    result.real = cos(theta);
    result.imag = sin(theta);
    return result;
}

// ============================================================================
// FFT实现（Cooley-Tukey算法）
// ============================================================================

/**
 * 位反转排列
 */
static void bit_reverse_copy(hala_complex_t* dst, const hala_complex_t* src, int64_t n) {
    int64_t bits = 0;
    int64_t temp = n;
    while (temp > 1) {
        bits++;
        temp >>= 1;
    }

    for (int64_t i = 0; i < n; i++) {
        int64_t j = 0;
        int64_t temp_i = i;
        for (int64_t b = 0; b < bits; b++) {
            j = (j << 1) | (temp_i & 1);
            temp_i >>= 1;
        }
        dst[j] = src[i];
    }
}

/**
 * FFT核心算法（迭代实现）
 */
static hala_status_t fft_core(hala_complex_t* data, int64_t n, int direction) {
    if (!data || n <= 0) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 检查n是否为2的幂
    if ((n & (n - 1)) != 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 位反转排列
    hala_complex_t* temp = (hala_complex_t*)malloc(n * sizeof(hala_complex_t));
    if (!temp) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    bit_reverse_copy(temp, data, n);
    memcpy(data, temp, n * sizeof(hala_complex_t));
    free(temp);

    // FFT迭代
    for (int64_t s = 1; s <= (int64_t)log2(n); s++) {
        int64_t m = 1 << s;
        int64_t m2 = m >> 1;

        hala_complex_t wm = complex_exp(direction * 2.0 * M_PI / m);

        for (int64_t k = 0; k < n; k += m) {
            hala_complex_t w = {1.0, 0.0};

            for (int64_t j = 0; j < m2; j++) {
                hala_complex_t t = complex_mul(w, data[k + j + m2]);
                hala_complex_t u = data[k + j];

                data[k + j] = complex_add(u, t);
                data[k + j + m2] = complex_sub(u, t);

                w = complex_mul(w, wm);
            }
        }
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 正向FFT
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_fft_forward(
    const double* real_in,
    const double* imag_in,
    int64_t n,
    double* real_out,
    double* imag_out
) {
    if (!real_in || !real_out || !imag_out) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    hala_complex_t* data = (hala_complex_t*)malloc(n * sizeof(hala_complex_t));
    if (!data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 复制输入数据
    for (int64_t i = 0; i < n; i++) {
        data[i].real = real_in[i];
        data[i].imag = imag_in ? imag_in[i] : 0.0;
    }

    // 执行FFT
    hala_status_t status = fft_core(data, n, -1);

    // 复制输出数据
    if (status == HALA_STATUS_SUCCESS) {
        for (int64_t i = 0; i < n; i++) {
            real_out[i] = data[i].real;
            imag_out[i] = data[i].imag;
        }
    }

    free(data);
    return status;
}

/**
 * 逆向FFT
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_fft_inverse(
    const double* real_in,
    const double* imag_in,
    int64_t n,
    double* real_out,
    double* imag_out
) {
    if (!real_in || !imag_in || !real_out || !imag_out) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    hala_complex_t* data = (hala_complex_t*)malloc(n * sizeof(hala_complex_t));
    if (!data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // 复制输入数据
    for (int64_t i = 0; i < n; i++) {
        data[i].real = real_in[i];
        data[i].imag = imag_in[i];
    }

    // 执行IFFT
    hala_status_t status = fft_core(data, n, 1);

    // 归一化并复制输出数据
    if (status == HALA_STATUS_SUCCESS) {
        for (int64_t i = 0; i < n; i++) {
            real_out[i] = data[i].real / n;
            imag_out[i] = data[i].imag / n;
        }
    }

    free(data);
    return status;
}

/**
 * 实数FFT（优化版本）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_fft_real(
    const double* input,
    int64_t n,
    double* real_out,
    double* imag_out
) {
    return hala_fft_forward(input, NULL, n, real_out, imag_out);
}

/**
 * 计算功率谱
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_fft_power_spectrum(
    const double* input,
    int64_t n,
    double* power_out
) {
    if (!input || !power_out) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    double* real = (double*)malloc(n * sizeof(double));
    double* imag = (double*)malloc(n * sizeof(double));

    if (!real || !imag) {
        free(real);
        free(imag);
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    hala_status_t status = hala_fft_real(input, n, real, imag);

    if (status == HALA_STATUS_SUCCESS) {
        for (int64_t i = 0; i < n; i++) {
            power_out[i] = real[i] * real[i] + imag[i] * imag[i];
        }
    }

    free(real);
    free(imag);
    return status;
}

/**
 * 计算幅度谱
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_fft_magnitude_spectrum(
    const double* input,
    int64_t n,
    double* magnitude_out
) {
    hala_status_t status = hala_fft_power_spectrum(input, n, magnitude_out);

    if (status == HALA_STATUS_SUCCESS) {
        for (int64_t i = 0; i < n; i++) {
            magnitude_out[i] = sqrt(magnitude_out[i]);
        }
    }

    return status;
}

/**
 * 计算相位谱
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_fft_phase_spectrum(
    const double* input,
    int64_t n,
    double* phase_out
) {
    if (!input || !phase_out) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    double* real = (double*)malloc(n * sizeof(double));
    double* imag = (double*)malloc(n * sizeof(double));

    if (!real || !imag) {
        free(real);
        free(imag);
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    hala_status_t status = hala_fft_real(input, n, real, imag);

    if (status == HALA_STATUS_SUCCESS) {
        for (int64_t i = 0; i < n; i++) {
            phase_out[i] = atan2(imag[i], real[i]);
        }
    }

    free(real);
    free(imag);
    return status;
}
