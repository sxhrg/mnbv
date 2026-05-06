/**
 * hala_c_api.c - Implementation of stable C API
 *
 * Provides stable ABI wrapper around internal HaLa implementation
 */

#include "hala_c_api.h"
#include <string.h>
#include <stdio.h>

// Include internal HaLa headers
#include "hala.h"
#include "hala_array.h"
#include "hala_linalg.h"
#include "hala_fft.h"
#include "hala_special.h"
#include "hala_stats.h"

// ══════════════════════════════════════════════════════════════════
//  Error handling state
// ══════════════════════════════════════════════════════════════════

static __thread hala_error_t g_last_error = {HALA_SUCCESS, "", NULL, 0};
static hala_error_handler_t g_error_handler = NULL;
static void* g_error_handler_data = NULL;

static void set_error(hala_error_code_t code, const char* message,
                     const char* file, int line) {
    g_last_error.code = code;
    strncpy(g_last_error.message, message, sizeof(g_last_error.message) - 1);
    g_last_error.message[sizeof(g_last_error.message) - 1] = '\0';
    g_last_error.file = file;
    g_last_error.line = line;

    if (g_error_handler) {
        g_error_handler(&g_last_error, g_error_handler_data);
    }
}

#define SET_ERROR(code, msg) set_error(code, msg, __FILE__, __LINE__)

// ══════════════════════════════════════════════════════════════════
//  Version Management
// ══════════════════════════════════════════════════════════════════

hala_c_api_version_t hala_c_api_version(void) {
    hala_c_api_version_t ver = {
        .major = HALA_C_API_VERSION_MAJOR,
        .minor = HALA_C_API_VERSION_MINOR,
        .patch = HALA_C_API_VERSION_PATCH,
        .git_hash = HALA_GIT_HASH,
        .build_date = __DATE__
    };
    return ver;
}

int hala_c_api_is_compatible(int major, int minor) {
    if (major != HALA_C_API_VERSION_MAJOR) return 0;
    if (minor > HALA_C_API_VERSION_MINOR) return 0;
    return 1;
}

// ══════════════════════════════════════════════════════════════════
//  Error Handling
// ══════════════════════════════════════════════════════════════════

hala_error_t hala_get_last_error(void) {
    return g_last_error;
}

void hala_clear_error(void) {
    g_last_error.code = HALA_SUCCESS;
    g_last_error.message[0] = '\0';
    g_last_error.file = NULL;
    g_last_error.line = 0;
}

void hala_set_error_handler(hala_error_handler_t handler, void* user_data) {
    g_error_handler = handler;
    g_error_handler_data = user_data;
}

// ══════════════════════════════════════════════════════════════════
//  Data Type Conversion
// ══════════════════════════════════════════════════════════════════

static hala_dtype_t c_dtype_to_internal(hala_c_dtype_t dtype) {
    switch (dtype) {
        case HALA_DTYPE_F32: return HALA_F32;
        case HALA_DTYPE_F64: return HALA_F64;
        case HALA_DTYPE_I8: return HALA_I8;
        case HALA_DTYPE_I16: return HALA_I16;
        case HALA_DTYPE_I32: return HALA_I32;
        case HALA_DTYPE_I64: return HALA_I64;
        case HALA_DTYPE_U8: return HALA_U8;
        case HALA_DTYPE_U16: return HALA_U16;
        case HALA_DTYPE_U32: return HALA_U32;
        case HALA_DTYPE_U64: return HALA_U64;
        case HALA_DTYPE_BOOL: return HALA_BOOL;
        case HALA_DTYPE_C64: return HALA_C64;
        case HALA_DTYPE_C128: return HALA_C128;
        default: return HALA_F64;
    }
}

static hala_c_dtype_t internal_dtype_to_c(hala_dtype_t dtype) {
    switch (dtype) {
        case HALA_F32: return HALA_DTYPE_F32;
        case HALA_F64: return HALA_DTYPE_F64;
        case HALA_I8: return HALA_DTYPE_I8;
        case HALA_I16: return HALA_DTYPE_I16;
        case HALA_I32: return HALA_DTYPE_I32;
        case HALA_I64: return HALA_DTYPE_I64;
        case HALA_U8: return HALA_DTYPE_U8;
        case HALA_U16: return HALA_DTYPE_U16;
        case HALA_U32: return HALA_DTYPE_U32;
        case HALA_U64: return HALA_DTYPE_U64;
        case HALA_BOOL: return HALA_DTYPE_BOOL;
        case HALA_C64: return HALA_DTYPE_C64;
        case HALA_C128: return HALA_DTYPE_C128;
        default: return HALA_DTYPE_F64;
    }
}

size_t hala_c_dtype_size(hala_c_dtype_t dtype) {
    return hala_dtype_size(c_dtype_to_internal(dtype));
}

const char* hala_c_dtype_name(hala_c_dtype_t dtype) {
    return hala_dtype_name(c_dtype_to_internal(dtype));
}

// ══════════════════════════════════════════════════════════════════
//  Array Operations
// ══════════════════════════════════════════════════════════════════

hala_c_array_t hala_c_array_create(const void* data, int32_t ndim,
                                    const int64_t* shape, hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_from_data(
        (void*)data, ndim, shape, c_dtype_to_internal(dtype)
    );
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create array");
    }
    return (hala_c_array_t)arr;
}

hala_c_array_t hala_c_array_from_ptr(void* data, int32_t ndim,
                                      const int64_t* shape, const int64_t* strides,
                                      hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_from_buffer(
        data, ndim, shape, strides, c_dtype_to_internal(dtype)
    );
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create array from pointer");
    }
    return (hala_c_array_t)arr;
}

hala_c_array_t hala_c_array_zeros(int32_t ndim, const int64_t* shape,
                                   hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_zeros(ndim, shape, c_dtype_to_internal(dtype));
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create zeros array");
    }
    return (hala_c_array_t)arr;
}

hala_c_array_t hala_c_array_ones(int32_t ndim, const int64_t* shape,
                                  hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_ones(ndim, shape, c_dtype_to_internal(dtype));
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create ones array");
    }
    return (hala_c_array_t)arr;
}

hala_c_array_t hala_c_array_eye(int64_t n, hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_eye(n, c_dtype_to_internal(dtype));
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create identity matrix");
    }
    return (hala_c_array_t)arr;
}

hala_c_array_t hala_c_array_arange(double start, double stop, double step,
                                    hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_arange(start, stop, step, c_dtype_to_internal(dtype));
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create arange array");
    }
    return (hala_c_array_t)arr;
}

hala_c_array_t hala_c_array_linspace(double start, double stop, int64_t num,
                                      hala_c_dtype_t dtype) {
    hala_clear_error();
    hala_array_t* arr = hala_array_linspace(start, stop, num, c_dtype_to_internal(dtype));
    if (!arr) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to create linspace array");
    }
    return (hala_c_array_t)arr;
}

void hala_c_array_incref(hala_c_array_t array) {
    if (array) {
        hala_array_incref((hala_array_t*)array);
    }
}

void hala_c_array_decref(hala_c_array_t array) {
    if (array) {
        hala_array_decref((hala_array_t*)array);
    }
}

int32_t hala_c_array_ndim(hala_c_array_t array) {
    return array ? ((hala_array_t*)array)->ndim : 0;
}

int64_t hala_c_array_size(hala_c_array_t array) {
    return array ? ((hala_array_t*)array)->size : 0;
}

int64_t hala_c_array_nbytes(hala_c_array_t array) {
    return array ? hala_array_nbytes((hala_array_t*)array) : 0;
}

hala_c_dtype_t hala_c_array_dtype(hala_c_array_t array) {
    return array ? internal_dtype_to_c(((hala_array_t*)array)->dtype) : HALA_DTYPE_F64;
}

void hala_c_array_shape(hala_c_array_t array, int64_t* shape_out) {
    if (array && shape_out) {
        hala_array_t* arr = (hala_array_t*)array;
        memcpy(shape_out, arr->shape, arr->ndim * sizeof(int64_t));
    }
}

void hala_c_array_strides(hala_c_array_t array, int64_t* strides_out) {
    if (array && strides_out) {
        hala_array_t* arr = (hala_array_t*)array;
        memcpy(strides_out, arr->strides, arr->ndim * sizeof(int64_t));
    }
}

void* hala_c_array_data(hala_c_array_t array) {
    return array ? ((hala_array_t*)array)->data : NULL;
}

bool hala_c_array_is_contiguous(hala_c_array_t array) {
    return array ? hala_array_is_contiguous((hala_array_t*)array) : false;
}

hala_c_array_t hala_c_array_contiguous(hala_c_array_t array) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_contiguous((hala_array_t*)array);
    if (!result) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to make array contiguous");
    }
    return (hala_c_array_t)result;
}

hala_c_array_t hala_c_array_copy(hala_c_array_t array) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_copy((hala_array_t*)array);
    if (!result) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to copy array");
    }
    return (hala_c_array_t)result;
}

hala_c_array_t hala_c_array_astype(hala_c_array_t array, hala_c_dtype_t dtype) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_astype((hala_array_t*)array, c_dtype_to_internal(dtype));
    if (!result) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to convert array type");
    }
    return (hala_c_array_t)result;
}

// ══════════════════════════════════════════════════════════════════
//  Shape Operations
// ══════════════════════════════════════════════════════════════════

hala_c_array_t hala_c_array_reshape(hala_c_array_t array, int32_t ndim,
                                     const int64_t* shape) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_reshape((hala_array_t*)array, ndim, shape);
    if (!result) {
        SET_ERROR(HALA_ERROR_DIMENSION_MISMATCH, "Failed to reshape array");
    }
    return (hala_c_array_t)result;
}

hala_c_array_t hala_c_array_transpose(hala_c_array_t array, const int32_t* axes) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_transpose((hala_array_t*)array, axes);
    if (!result) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to transpose array");
    }
    return (hala_c_array_t)result;
}

hala_c_array_t hala_c_array_flatten(hala_c_array_t array) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_flatten((hala_array_t*)array);
    if (!result) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to flatten array");
    }
    return (hala_c_array_t)result;
}

hala_c_array_t hala_c_array_squeeze(hala_c_array_t array) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_array_squeeze((hala_array_t*)array);
    if (!result) {
        SET_ERROR(HALA_ERROR_OUT_OF_MEMORY, "Failed to squeeze array");
    }
    return (hala_c_array_t)result;
}

// ══════════════════════════════════════════════════════════════════
//  Element Access
// ══════════════════════════════════════════════════════════════════

double hala_c_array_get_f64(hala_c_array_t array, int64_t index) {
    if (!array) return 0.0;
    return hala_array_get_f64((hala_array_t*)array, index);
}

void hala_c_array_set_f64(hala_c_array_t array, int64_t index, double value) {
    if (array) {
        hala_array_set_f64((hala_array_t*)array, index, value);
    }
}

// ══════════════════════════════════════════════════════════════════
//  Arithmetic Operations
// ══════════════════════════════════════════════════════════════════

#define IMPL_BINARY_OP(name, func) \
    hala_c_array_t hala_c_##name(hala_c_array_t a, hala_c_array_t b) { \
        hala_clear_error(); \
        if (!a || !b) { \
            SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array"); \
            return NULL; \
        } \
        hala_array_t* result = func((hala_array_t*)a, (hala_array_t*)b); \
        if (!result) { \
            SET_ERROR(HALA_ERROR_RUNTIME, "Operation failed"); \
        } \
        return (hala_c_array_t)result; \
    }

IMPL_BINARY_OP(add, hala_add)
IMPL_BINARY_OP(sub, hala_sub)
IMPL_BINARY_OP(mul, hala_mul)
IMPL_BINARY_OP(div, hala_div)
IMPL_BINARY_OP(matmul, hala_matmul)
IMPL_BINARY_OP(dot, hala_dot)

// ══════════════════════════════════════════════════════════════════
//  Unary Operations
// ══════════════════════════════════════════════════════════════════

#define IMPL_UNARY_OP(name, func) \
    hala_c_array_t hala_c_##name(hala_c_array_t array) { \
        hala_clear_error(); \
        if (!array) { \
            SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array"); \
            return NULL; \
        } \
        hala_array_t* result = func((hala_array_t*)array); \
        if (!result) { \
            SET_ERROR(HALA_ERROR_RUNTIME, "Operation failed"); \
        } \
        return (hala_c_array_t)result; \
    }

IMPL_UNARY_OP(neg, hala_neg)
IMPL_UNARY_OP(abs, hala_abs)
IMPL_UNARY_OP(sqrt, hala_sqrt)
IMPL_UNARY_OP(exp, hala_exp)
IMPL_UNARY_OP(log, hala_log)
IMPL_UNARY_OP(sin, hala_sin)
IMPL_UNARY_OP(cos, hala_cos)
IMPL_UNARY_OP(tan, hala_tan)

// ══════════════════════════════════════════════════════════════════
//  Reduction Operations
// ══════════════════════════════════════════════════════════════════

double hala_c_sum_all(hala_c_array_t array) {
    return array ? hala_sum_all((hala_array_t*)array) : 0.0;
}

double hala_c_mean_all(hala_c_array_t array) {
    return array ? hala_mean_all((hala_array_t*)array) : 0.0;
}

double hala_c_min_all(hala_c_array_t array) {
    return array ? hala_min_all((hala_array_t*)array) : 0.0;
}

double hala_c_max_all(hala_c_array_t array) {
    return array ? hala_max_all((hala_array_t*)array) : 0.0;
}

hala_c_array_t hala_c_sum(hala_c_array_t array, int32_t axis, bool keepdims) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_sum((hala_array_t*)array, axis, keepdims);
    if (!result) {
        SET_ERROR(HALA_ERROR_RUNTIME, "Sum operation failed");
    }
    return (hala_c_array_t)result;
}

hala_c_array_t hala_c_mean(hala_c_array_t array, int32_t axis, bool keepdims) {
    hala_clear_error();
    if (!array) {
        SET_ERROR(HALA_ERROR_INVALID_ARGUMENT, "Null array");
        return NULL;
    }
    hala_array_t* result = hala_mean((hala_array_t*)array, axis, keepdims);
    if (!result) {
        SET_ERROR(HALA_ERROR_RUNTIME, "Mean operation failed");
    }
    return (hala_c_array_t)result;
}

// Similar implementations for min/max...

// ══════════════════════════════════════════════════════════════════
//  Runtime Configuration
// ══════════════════════════════════════════════════════════════════

void hala_c_init(void) {
    hala_init();
}

void hala_c_finalize(void) {
    hala_finalize();
}

const char* hala_c_version(void) {
    return hala_version();
}

const char* hala_c_simd_name(void) {
    return hala_simd_name();
}

void hala_c_set_num_threads(int num_threads) {
    hala_set_num_threads(num_threads);
}

int hala_c_get_num_threads(void) {
    return hala_get_num_threads();
}

// ══════════════════════════════════════════════════════════════════
//  Memory Management
// ══════════════════════════════════════════════════════════════════

size_t hala_c_memory_usage(void) {
    return hala_memory_usage();
}

size_t hala_c_peak_memory_usage(void) {
    return hala_peak_memory_usage();
}

void hala_c_reset_peak_memory(void) {
    hala_reset_peak_memory();
}
