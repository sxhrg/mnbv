/**
 * HaLa WASM - Memory Management
 * 内存管理模块
 */

#include <emscripten.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

// ============================================================================
// 内存分配和释放
// ============================================================================

/**
 * 分配向量内存
 */
EMSCRIPTEN_KEEPALIVE
double* hala_alloc_vector(int64_t length) {
    if (length <= 0) {
        return NULL;
    }
    return (double*)malloc(length * sizeof(double));
}

/**
 * 分配矩阵内存（行主序）
 */
EMSCRIPTEN_KEEPALIVE
double* hala_alloc_matrix(int64_t rows, int64_t cols) {
    if (rows <= 0 || cols <= 0) {
        return NULL;
    }
    return (double*)malloc(rows * cols * sizeof(double));
}

/**
 * 释放内存
 */
EMSCRIPTEN_KEEPALIVE
void hala_free(void* ptr) {
    if (ptr) {
        free(ptr);
    }
}

/**
 * 从JavaScript数组复制到WASM内存
 */
EMSCRIPTEN_KEEPALIVE
void hala_copy_from_js(double* dest, const double* src, int64_t length) {
    if (dest && src && length > 0) {
        memcpy(dest, src, length * sizeof(double));
    }
}

/**
 * 从WASM内存复制到JavaScript数组
 */
EMSCRIPTEN_KEEPALIVE
void hala_copy_to_js(double* dest, const double* src, int64_t length) {
    if (dest && src && length > 0) {
        memcpy(dest, src, length * sizeof(double));
    }
}

/**
 * 创建向量并初始化为零
 */
EMSCRIPTEN_KEEPALIVE
double* hala_create_vector_zeros(int64_t length) {
    double* vec = hala_alloc_vector(length);
    if (vec) {
        memset(vec, 0, length * sizeof(double));
    }
    return vec;
}

/**
 * 创建矩阵并初始化为零
 */
EMSCRIPTEN_KEEPALIVE
double* hala_create_matrix_zeros(int64_t rows, int64_t cols) {
    double* mat = hala_alloc_matrix(rows, cols);
    if (mat) {
        memset(mat, 0, rows * cols * sizeof(double));
    }
    return mat;
}

/**
 * 创建单位矩阵
 */
EMSCRIPTEN_KEEPALIVE
double* hala_create_matrix_identity(int64_t n) {
    double* mat = hala_create_matrix_zeros(n, n);
    if (mat) {
        for (int64_t i = 0; i < n; i++) {
            mat[i * n + i] = 1.0;
        }
    }
    return mat;
}

/**
 * 获取内存使用统计
 */
typedef struct {
    int64_t total_allocated;
    int64_t total_freed;
    int64_t current_usage;
} hala_memory_stats_t;

static hala_memory_stats_t g_memory_stats = {0, 0, 0};

EMSCRIPTEN_KEEPALIVE
void hala_get_memory_stats(hala_memory_stats_t* stats) {
    if (stats) {
        *stats = g_memory_stats;
    }
}

EMSCRIPTEN_KEEPALIVE
void hala_reset_memory_stats(void) {
    g_memory_stats.total_allocated = 0;
    g_memory_stats.total_freed = 0;
    g_memory_stats.current_usage = 0;
}
