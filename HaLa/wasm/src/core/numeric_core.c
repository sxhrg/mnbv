/**
 * HaLa WASM - Numeric Core
 * 数值计算核心模块
 */

#include <emscripten.h>
#include <math.h>
#include <string.h>
#include <stdint.h>

// 状态码
typedef enum {
    HALA_STATUS_SUCCESS = 0,
    HALA_STATUS_ERROR_NULL_POINTER = -1,
    HALA_STATUS_ERROR_INVALID_SIZE = -2,
    HALA_STATUS_ERROR_DIMENSION_MISMATCH = -3,
    HALA_STATUS_ERROR_MEMORY = -4
} hala_status_t;

// 数据类型
typedef enum {
    HALA_DTYPE_F64 = 0,
    HALA_DTYPE_F32 = 1,
    HALA_DTYPE_I32 = 2,
    HALA_DTYPE_I64 = 3
} hala_dtype_t;

// 向量视图
typedef struct {
    const double* data;
    int64_t length;
    hala_dtype_t dtype;
} hala_dense_vector_view_t;

typedef struct {
    double* data;
    int64_t length;
    hala_dtype_t dtype;
} hala_dense_vector_view_mut_t;

// ============================================================================
// BLAS Level 1 - 向量归约操作
// ============================================================================

/**
 * 向量求和: sum(x)
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_sum(
    const hala_dense_vector_view_t* x,
    double* out_value
) {
    if (!x || !x->data || !out_value) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double sum = 0.0;
    for (int64_t i = 0; i < x->length; i++) {
        sum += x->data[i];
    }
    *out_value = sum;
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量绝对值求和: sum(|x|)
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_asum(
    const hala_dense_vector_view_t* x,
    double* out_value
) {
    if (!x || !x->data || !out_value) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double sum = 0.0;
    for (int64_t i = 0; i < x->length; i++) {
        sum += fabs(x->data[i]);
    }
    *out_value = sum;
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量L2范数: sqrt(sum(x^2))
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_nrm2(
    const hala_dense_vector_view_t* x,
    double* out_value
) {
    if (!x || !x->data || !out_value) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double sum_sq = 0.0;
    for (int64_t i = 0; i < x->length; i++) {
        double val = x->data[i];
        sum_sq += val * val;
    }
    *out_value = sqrt(sum_sq);
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量点积: x · y
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_dot(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    double* out_value
) {
    if (!x || !x->data || !y || !y->data || !out_value) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length != y->length) {
        return HALA_STATUS_ERROR_DIMENSION_MISMATCH;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    double dot = 0.0;
    for (int64_t i = 0; i < x->length; i++) {
        dot += x->data[i] * y->data[i];
    }
    *out_value = dot;
    return HALA_STATUS_SUCCESS;
}

// ============================================================================
// BLAS Level 1 - 向量操作
// ============================================================================

/**
 * 向量复制: y = x
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_copy(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_mut_t* y
) {
    if (!x || !x->data || !y || !y->data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length != y->length) {
        return HALA_STATUS_ERROR_DIMENSION_MISMATCH;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    // 允许完全别名（no-op）
    if (x->data == y->data) {
        return HALA_STATUS_SUCCESS;
    }

    memcpy(y->data, x->data, x->length * sizeof(double));
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量填充: x = value
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_fill(
    double value,
    const hala_dense_vector_view_mut_t* x
) {
    if (!x || !x->data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < x->length; i++) {
        x->data[i] = value;
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量缩放: x = alpha * x
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_scal(
    double alpha,
    const hala_dense_vector_view_mut_t* x
) {
    if (!x || !x->data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < x->length; i++) {
        x->data[i] *= alpha;
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量加法: y = alpha * x + y
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_axpy(
    double alpha,
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_mut_t* y
) {
    if (!x || !x->data || !y || !y->data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length != y->length) {
        return HALA_STATUS_ERROR_DIMENSION_MISMATCH;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < x->length; i++) {
        y->data[i] += alpha * x->data[i];
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量逐元素加法: out = x + y
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_vadd(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    const hala_dense_vector_view_mut_t* out
) {
    if (!x || !x->data || !y || !y->data || !out || !out->data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length != y->length || x->length != out->length) {
        return HALA_STATUS_ERROR_DIMENSION_MISMATCH;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < x->length; i++) {
        out->data[i] = x->data[i] + y->data[i];
    }
    return HALA_STATUS_SUCCESS;
}

/**
 * 向量逐元素乘法: out = x * y
 */
EMSCRIPTEN_KEEPALIVE
hala_status_t hala_dense_vector_vmul(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    const hala_dense_vector_view_mut_t* out
) {
    if (!x || !x->data || !y || !y->data || !out || !out->data) {
        return HALA_STATUS_ERROR_NULL_POINTER;
    }
    if (x->length != y->length || x->length != out->length) {
        return HALA_STATUS_ERROR_DIMENSION_MISMATCH;
    }
    if (x->length <= 0) {
        return HALA_STATUS_ERROR_INVALID_SIZE;
    }

    for (int64_t i = 0; i < x->length; i++) {
        out->data[i] = x->data[i] * y->data[i];
    }
    return HALA_STATUS_SUCCESS;
}
