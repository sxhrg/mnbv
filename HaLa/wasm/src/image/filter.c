/**
 * HaLa WASM - Image Processing Filters
 * 图像处理 - 滤波器模块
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
// 二维卷积
// ============================================================================

/**
 * 二维卷积（图像滤波核心）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_convolve(
    const double* image, int64_t height, int64_t width,
    const double* kernel, int64_t kernel_size,
    double* output
) {
    if (!image || !kernel || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (height <= 0 || width <= 0 || kernel_size <= 0 || kernel_size % 2 == 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    int64_t k_half = kernel_size / 2;

    for (int64_t i = 0; i < height; i++) {
        for (int64_t j = 0; j < width; j++) {
            double sum = 0.0;

            for (int64_t ki = 0; ki < kernel_size; ki++) {
                for (int64_t kj = 0; kj < kernel_size; kj++) {
                    int64_t ii = i + ki - k_half;
                    int64_t jj = j + kj - k_half;

                    // 边界处理：镜像
                    if (ii < 0) ii = -ii;
                    if (ii >= height) ii = 2 * height - ii - 2;
                    if (jj < 0) jj = -jj;
                    if (jj >= width) jj = 2 * width - jj - 2;

                    sum += image[ii * width + jj] * kernel[ki * kernel_size + kj];
                }
            }

            output[i * width + j] = sum;
        }
    }

    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// 高斯滤波
// ============================================================================

/**
 * 生成高斯核
 */
static void generate_gaussian_kernel(double* kernel, int64_t size, double sigma) {
    int64_t half = size / 2;
    double sum = 0.0;

    for (int64_t i = 0; i < size; i++) {
        for (int64_t j = 0; j < size; j++) {
            int64_t x = i - half;
            int64_t y = j - half;
            double value = exp(-(x * x + y * y) / (2.0 * sigma * sigma));
            kernel[i * size + j] = value;
            sum += value;
        }
    }

    // 归一化
    for (int64_t i = 0; i < size * size; i++) {
        kernel[i] /= sum;
    }
}

/**
 * 高斯模糊
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_gaussian_blur(
    const double* image, int64_t height, int64_t width,
    double sigma,
    int64_t kernel_size,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (kernel_size % 2 == 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double* kernel = (double*)malloc(kernel_size * kernel_size * sizeof(double));
    if (!kernel) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    generate_gaussian_kernel(kernel, kernel_size, sigma);
    hala_status_t status = hala_image_convolve(image, height, width,
                                                kernel, kernel_size, output);
    free(kernel);
    return status;
}

// ============================================================================
// 边缘检测
// ============================================================================

/**
 * Sobel边缘检测
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_sobel(
    const double* image, int64_t height, int64_t width,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // Sobel算子
    double sobel_x[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1};
    double sobel_y[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1};

    double* grad_x = (double*)malloc(height * width * sizeof(double));
    double* grad_y = (double*)malloc(height * width * sizeof(double));

    if (!grad_x || !grad_y) {
        free(grad_x);
        free(grad_y);
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    hala_image_convolve(image, height, width, sobel_x, 3, grad_x);
    hala_image_convolve(image, height, width, sobel_y, 3, grad_y);

    // 计算梯度幅值
    for (int64_t i = 0; i < height * width; i++) {
        output[i] = sqrt(grad_x[i] * grad_x[i] + grad_y[i] * grad_y[i]);
    }

    free(grad_x);
    free(grad_y);
    return HALA_STATUS_SUCCESS;
}

/**
 * Laplacian边缘检测
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_laplacian(
    const double* image, int64_t height, int64_t width,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    // Laplacian算子
    double laplacian[9] = {0, 1, 0, 1, -4, 1, 0, 1, 0};

    return hala_image_convolve(image, height, width, laplacian, 3, output);
}

// ============================================================================
// 形态学操作
// ============================================================================

/**
 * 腐蚀
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_erode(
    const double* image, int64_t height, int64_t width,
    int64_t kernel_size,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (kernel_size % 2 == 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    int64_t k_half = kernel_size / 2;

    for (int64_t i = 0; i < height; i++) {
        for (int64_t j = 0; j < width; j++) {
            double min_val = image[i * width + j];

            for (int64_t ki = -k_half; ki <= k_half; ki++) {
                for (int64_t kj = -k_half; kj <= k_half; kj++) {
                    int64_t ii = i + ki;
                    int64_t jj = j + kj;

                    if (ii >= 0 && ii < height && jj >= 0 && jj < width) {
                        double val = image[ii * width + jj];
                        if (val < min_val) {
                            min_val = val;
                        }
                    }
                }
            }

            output[i * width + j] = min_val;
        }
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 膨胀
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_dilate(
    const double* image, int64_t height, int64_t width,
    int64_t kernel_size,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (kernel_size % 2 == 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    int64_t k_half = kernel_size / 2;

    for (int64_t i = 0; i < height; i++) {
        for (int64_t j = 0; j < width; j++) {
            double max_val = image[i * width + j];

            for (int64_t ki = -k_half; ki <= k_half; ki++) {
                for (int64_t kj = -k_half; kj <= k_half; kj++) {
                    int64_t ii = i + ki;
                    int64_t jj = j + kj;

                    if (ii >= 0 && ii < height && jj >= 0 && jj < width) {
                        double val = image[ii * width + jj];
                        if (val > max_val) {
                            max_val = val;
                        }
                    }
                }
            }

            output[i * width + j] = max_val;
        }
    }

    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// 图像变换
// ============================================================================

/**
 * 图像缩放（双线性插值）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_resize(
    const double* image, int64_t src_height, int64_t src_width,
    int64_t dst_height, int64_t dst_width,
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    double scale_y = (double)src_height / dst_height;
    double scale_x = (double)src_width / dst_width;

    for (int64_t i = 0; i < dst_height; i++) {
        for (int64_t j = 0; j < dst_width; j++) {
            double src_y = i * scale_y;
            double src_x = j * scale_x;

            int64_t y0 = (int64_t)floor(src_y);
            int64_t x0 = (int64_t)floor(src_x);
            int64_t y1 = (y0 + 1 < src_height) ? y0 + 1 : y0;
            int64_t x1 = (x0 + 1 < src_width) ? x0 + 1 : x0;

            double dy = src_y - y0;
            double dx = src_x - x0;

            double v00 = image[y0 * src_width + x0];
            double v01 = image[y0 * src_width + x1];
            double v10 = image[y1 * src_width + x0];
            double v11 = image[y1 * src_width + x1];

            double v0 = v00 * (1.0 - dx) + v01 * dx;
            double v1 = v10 * (1.0 - dx) + v11 * dx;
            double v = v0 * (1.0 - dy) + v1 * dy;

            output[i * dst_width + j] = v;
        }
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 图像旋转
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_image_rotate(
    const double* image, int64_t height, int64_t width,
    double angle,  // 弧度
    double* output
) {
    if (!image || !output) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }

    double cos_a = cos(angle);
    double sin_a = sin(angle);
    double cx = width / 2.0;
    double cy = height / 2.0;

    for (int64_t i = 0; i < height; i++) {
        for (int64_t j = 0; j < width; j++) {
            double x = j - cx;
            double y = i - cy;

            double src_x = x * cos_a - y * sin_a + cx;
            double src_y = x * sin_a + y * cos_a + cy;

            if (src_x >= 0 && src_x < width - 1 && src_y >= 0 && src_y < height - 1) {
                int64_t x0 = (int64_t)floor(src_x);
                int64_t y0 = (int64_t)floor(src_y);
                int64_t x1 = x0 + 1;
                int64_t y1 = y0 + 1;

                double dx = src_x - x0;
                double dy = src_y - y0;

                double v00 = image[y0 * width + x0];
                double v01 = image[y0 * width + x1];
                double v10 = image[y1 * width + x0];
                double v11 = image[y1 * width + x1];

                double v0 = v00 * (1.0 - dx) + v01 * dx;
                double v1 = v10 * (1.0 - dx) + v11 * dx;
                output[i * width + j] = v0 * (1.0 - dy) + v1 * dy;
            } else {
                output[i * width + j] = 0.0;
            }
        }
    }

    return HALA_STATUS_SUCCESS;
}
