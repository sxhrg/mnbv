/**
 * hala_winsimd.h - Windows-friendly scalar SIMD fallback kernels
 *
 * Topic 23: Windows SIMD Friendly Implementation
 * Frozen objects: vector path asset table, ISA dispatch record,
 *                 numeric drift comparison, low-end fallback statement.
 *
 * C11, extern "C" wrapped, prefix: hala_simd_
 */
#pragma once
#ifndef HALA_WINSIMD_H
#define HALA_WINSIMD_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HALA_SIMD_KERNEL_SUM_F64 = 0,
    HALA_SIMD_KERNEL_DOT_F64 = 1,
    HALA_SIMD_KERNEL_AXPY_F64 = 2,
    HALA_SIMD_KERNEL_NRM2_F64 = 3,
    HALA_SIMD_KERNEL_SCAL_F64 = 4,
    HALA_SIMD_KERNEL_COPY_F64 = 5,
    HALA_SIMD_KERNEL_ASUM_F64 = 6,
    HALA_SIMD_KERNEL_MAX_F64 = 7,
    HALA_SIMD_KERNEL_MIN_F64 = 8,
    HALA_SIMD_KERNEL_VMUL_F64 = 9,
    HALA_SIMD_KERNEL_VADD_F64 = 10,
    HALA_SIMD_KERNEL_FILL_F64 = 11,
    HALA_SIMD_KERNEL_KAHAN_SUM_F64 = 12
} hala_simd_kernel_t;

typedef enum {
    HALA_SIMD_PATH_SCALAR_REFERENCE = 0,
    HALA_SIMD_PATH_SCALAR_UNROLLED = 1,
    HALA_SIMD_PATH_SCALAR_COMPENSATED = 2,
    HALA_SIMD_PATH_SCALAR_STABLE_NORM = 3,
    HALA_SIMD_PATH_MEMORY_FALLBACK = 4
} hala_simd_path_kind_t;

typedef struct {
    hala_simd_kernel_t    kernel;
    const char*           kernel_name;
    hala_simd_path_kind_t path_kind;
    const char*           path_name;
    int32_t               lane_width;
    int32_t               unroll_factor;
    int32_t               requires_alignment;
    int32_t               overlap_safe;
    int32_t               deterministic;
    const char*           drift_policy;
} hala_simd_vector_path_asset_t;

typedef struct {
    const char* requested_isa;
    const char* resolved_isa;
    const char* compiler_name;
    const char* os_name;
    int32_t     lane_width;
    int32_t     uses_scalar_fallback;
    int32_t     supports_unaligned_access;
    int32_t     overlap_safe_copy;
    int32_t     prefers_compensated_reduction;
    int32_t     asset_count;
} hala_simd_isa_dispatch_record_t;

typedef struct {
    hala_simd_kernel_t kernel;
    const char*        kernel_name;
    int64_t            sample_count;
    int32_t            compared_as_vector;
    double             reference_metric;
    double             candidate_metric;
    double             aggregate_abs_diff;
    double             max_abs_diff;
    double             max_rel_diff;
    double             tolerance_abs;
    double             tolerance_rel;
    int32_t            within_tolerance;
} hala_simd_numeric_drift_t;

typedef struct {
    const char* backend_name;
    const char* os_name;
    const char* compiler_name;
    int32_t     enabled;
    int32_t     lane_width;
    int32_t     max_unroll_factor;
    int32_t     supports_unaligned_access;
    int32_t     overlap_safe_copy;
    int32_t     deterministic_reduction;
    int32_t     supports_low_end_cpu;
    const char* statement;
} hala_simd_fallback_statement_t;

HALA_EXPORT hala_status_t hala_simd_fallback_statement_init(hala_simd_fallback_statement_t* out);
HALA_EXPORT int32_t hala_simd_vector_path_asset_count(void);
HALA_EXPORT const hala_simd_vector_path_asset_t* hala_simd_vector_path_asset_get(int32_t index);
HALA_EXPORT hala_status_t hala_simd_dispatch_record_init(hala_simd_isa_dispatch_record_t* out);
HALA_EXPORT hala_status_t hala_simd_numeric_drift_compare(hala_simd_kernel_t kernel,
                                                          double scalar_param,
                                                          const double* a,
                                                          const double* b,
                                                          int64_t n,
                                                          double tol_abs,
                                                          double tol_rel,
                                                          hala_simd_numeric_drift_t* out);

HALA_EXPORT double hala_simd_sum_f64(const double* data, int64_t n);
HALA_EXPORT double hala_simd_dot_f64(const double* a, const double* b, int64_t n);
HALA_EXPORT void hala_simd_axpy_f64(double alpha, const double* x, double* y, int64_t n);
HALA_EXPORT double hala_simd_nrm2_f64(const double* data, int64_t n);
HALA_EXPORT void hala_simd_scal_f64(double alpha, double* x, int64_t n);
HALA_EXPORT void hala_simd_copy_f64(const double* src, double* dst, int64_t n);
HALA_EXPORT double hala_simd_asum_f64(const double* data, int64_t n);
HALA_EXPORT double hala_simd_max_f64(const double* data, int64_t n);
HALA_EXPORT double hala_simd_min_f64(const double* data, int64_t n);
HALA_EXPORT void hala_simd_vmul_f64(const double* a, const double* b, double* c, int64_t n);
HALA_EXPORT void hala_simd_vadd_f64(const double* a, const double* b, double* c, int64_t n);
HALA_EXPORT void hala_simd_fill_f64(double value, double* x, int64_t n);
HALA_EXPORT double hala_simd_kahan_sum_f64(const double* data, int64_t n);

#ifdef __cplusplus
}
#endif

#endif /* HALA_WINSIMD_H */
