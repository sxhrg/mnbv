/**
 * HaLa WASM - Linear Algebra Core
 * 线性代数核心模块
 */

#include <emscripten.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

typedef enum {
    HALA_STATUS_SUCCESS = 0,
    HALA_STATUS_ERROR_NULL_POINTER = -1,
    HALA_STATUS_ERROR_INVALID_SIZE = -2,
    HALA_STATUS_ERROR_DIMENSION_MISMATCH = -3,
    HALA_STATUS_ERROR_MEMORY = -4,
    HALA_STATUS_ERROR_SINGULAR = -5
} hala_status_t;

// 矩阵结构（行主序）
typedef struct {
    double* data;
    int64_t rows;
    int64_t cols;
} hala_matrix_t;

// ============================================================================
// 矩阵基础操作
// ============================================================================

/**
 * 矩阵乘法: C = A * B
 * A: m x k, B: k x n, C: m x n
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_multiply(
    const double* A, int64_t m, int64_t k,
    const double* B, int64_t k2, int64_t n,
    double* C
) {
    if (!A || !B || !C) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (k != k2) {
        return HALA_STATUS_ERROR_DIMENSION_MISMATCH;
    }
    if (m <= 0 || k <= 0 || n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 简单实现（未优化）
    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < n; j++) {
            double sum = 0.0;
            for (int64_t p = 0; p < k; p++) {
                sum += A[i * k + p] * B[p * n + j];
            }
            C[i * n + j] = sum;
        }
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 矩阵转置: B = A^T
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_transpose(
    const double* A, int64_t m, int64_t n,
    double* B
) {
    if (!A || !B) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (m <= 0 || n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < n; j++) {
            B[j * m + i] = A[i * n + j];
        }
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 矩阵加法: C = A + B
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_add(
    const double* A, const double* B,
    int64_t m, int64_t n,
    double* C
) {
    if (!A || !B || !C) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (m <= 0 || n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    int64_t size = m * n;
    for (int64_t i = 0; i < size; i++) {
        C[i] = A[i] + B[i];
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 矩阵缩放: B = alpha * A
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_scale(
    double alpha,
    const double* A, int64_t m, int64_t n,
    double* B
) {
    if (!A || !B) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (m <= 0 || n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    int64_t size = m * n;
    for (int64_t i = 0; i < size; i++) {
        B[i] = alpha * A[i];
    }
    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// 矩阵分解
// ============================================================================

/**
 * LU分解（简化版，无选主元）
 * A = L * U
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_lu_decompose(
    double* A, int64_t n,
    int* pivot
) {
    if (!A || !pivot) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 初始化pivot
    for (int64_t i = 0; i < n; i++) {
        pivot[i] = i;
    }

    for (int64_t k = 0; k < n - 1; k++) {
        // 检查对角元素
        if (fabs(A[k * n + k]) < 1e-14) {
            return HALA_STATUS_ERROR_SINGULAR;
        }

        // 消元
        for (int64_t i = k + 1; i < n; i++) {
            double factor = A[i * n + k] / A[k * n + k];
            A[i * n + k] = factor;

            for (int64_t j = k + 1; j < n; j++) {
                A[i * n + j] -= factor * A[k * n + j];
            }
        }
    }

    return HALA_STATUS_SUCCESS;
}

/**
 * 求解线性方程组 Ax = b（使用LU分解）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_solve(
    const double* A, int64_t n,
    const double* b,
    double* x
) {
    if (!A || !b || !x) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 复制A和b（因为LU分解会修改）
    double* A_copy = (double*)malloc(n * n * sizeof(double));
    double* b_copy = (double*)malloc(n * sizeof(double));
    int* pivot = (int*)malloc(n * sizeof(int));

    if (!A_copy || !b_copy || !pivot) {
        free(A_copy);
        free(b_copy);
        free(pivot);
        return HALA_STATUS_ERROR_MEMORY;
    }

    memcpy(A_copy, A, n * n * sizeof(double));
    memcpy(b_copy, b, n * sizeof(double));

    // LU分解
    hala_status_t status = hala_matrix_lu_decompose(A_copy, n, pivot);
    if (status != HALA_STATUS_SUCCESS) {
        free(A_copy);
        free(b_copy);
        free(pivot);
        return status;
    }

    // 前向替换 Ly = b
    for (int64_t i = 0; i < n; i++) {
        x[i] = b_copy[i];
        for (int64_t j = 0; j < i; j++) {
            x[i] -= A_copy[i * n + j] * x[j];
        }
    }

    // 后向替换 Ux = y
    for (int64_t i = n - 1; i >= 0; i--) {
        for (int64_t j = i + 1; j < n; j++) {
            x[i] -= A_copy[i * n + j] * x[j];
        }
        x[i] /= A_copy[i * n + i];
    }

    free(A_copy);
    free(b_copy);
    free(pivot);
    return HALA_STATUS_SUCCESS;
}

/**
 * 矩阵求逆（使用LU分解）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_inverse(
    const double* A, int64_t n,
    double* A_inv
) {
    if (!A || !A_inv) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double* b = (double*)malloc(n * sizeof(double));
    double* x = (double*)malloc(n * sizeof(double));

    if (!b || !x) {
        free(b);
        free(x);
        return HALA_STATUS_ERROR_MEMORY;
    }

    // 对每一列求解 A * x = e_i
    for (int64_t i = 0; i < n; i++) {
        // 设置单位向量
        memset(b, 0, n * sizeof(double));
        b[i] = 1.0;

        // 求解
        hala_status_t status = hala_matrix_solve(A, n, b, x);
        if (status != HALA_STATUS_SUCCESS) {
            free(b);
            free(x);
            return status;
        }

        // 复制结果到逆矩阵的第i列
        for (int64_t j = 0; j < n; j++) {
            A_inv[j * n + i] = x[j];
        }
    }

    free(b);
    free(x);
    return HALA_STATUS_SUCCESS;
}

/**
 * 矩阵行列式（使用LU分解）
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_matrix_determinant(
    const double* A, int64_t n,
    double* det
) {
    if (!A || !det) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (n <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double* A_copy = (double*)malloc(n * n * sizeof(double));
    int* pivot = (int*)malloc(n * sizeof(int));

    if (!A_copy || !pivot) {
        free(A_copy);
        free(pivot);
        return HALA_STATUS_ERROR_MEMORY;
    }

    memcpy(A_copy, A, n * n * sizeof(double));

    hala_status_t status = hala_matrix_lu_decompose(A_copy, n, pivot);
    if (status != HALA_STATUS_SUCCESS) {
        free(A_copy);
        free(pivot);
        *det = 0.0;
        return status;
    }

    // 行列式 = 对角元素的乘积
    *det = 1.0;
    for (int64_t i = 0; i < n; i++) {
        *det *= A_copy[i * n + i];
    }

    free(A_copy);
    free(pivot);
    return HALA_STATUS_SUCCESS;
}
