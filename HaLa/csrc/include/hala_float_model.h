/**
 * hala_float_model.h - IEEE 754 floating-point model for HaLa numerical kernel
 *
 * Topic 01: Float Model & Rounding Behavior
 * Frozen objects: Precision Family Declaration, Rounding Mode Snapshot,
 *                 Exception Flag Record, Reference Comparison Archive
 *
 * C11, extern "C" wrapped, prefix: hala_fp_
 */
#pragma once
#ifndef HALA_FLOAT_MODEL_H
#define HALA_FLOAT_MODEL_H

#include "hala_platform.h"
#include "hala_dtype.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Floating-point classification ──────────────────────────────── */
typedef enum {
    HALA_FP_NORMAL              = 0,
    HALA_FP_SUBNORMAL           = 1,
    HALA_FP_ZERO                = 2,
    HALA_FP_INFINITE            = 3,
    HALA_FP_QUIET_NAN           = 4,
    HALA_FP_SIGNALING_NAN       = 5,
    HALA_FP_NEGATIVE_NORMAL     = 6,
    HALA_FP_NEGATIVE_SUBNORMAL  = 7,
    HALA_FP_NEGATIVE_ZERO       = 8,
    HALA_FP_NEGATIVE_INFINITE   = 9
} hala_fp_class_t;

/* ── Precision family descriptor ────────────────────────────────── */
typedef struct {
    const char* name;               /* "float32", "float64", "float80", "float128" */
    int32_t     total_bits;
    int32_t     mantissa_bits;
    int32_t     exponent_bits;
    int32_t     exponent_bias;
    int32_t     radix;              /* always 2 */
    double      epsilon;
    double      min_positive;       /* smallest positive subnormal */
    double      min_normal;         /* smallest positive normal */
    double      max_finite;
    int32_t     has_infinity;
    int32_t     has_quiet_nan;
    int32_t     has_signaling_nan;
    int32_t     has_denorm;
} hala_fp_precision_family_t;

/* ── Rounding modes (IEEE 754-2008 S4.3) ────────────────────────── */
typedef enum {
    HALA_FP_ROUND_NEAREST_EVEN   = 0,
    HALA_FP_ROUND_TOWARD_ZERO    = 1,
    HALA_FP_ROUND_TOWARD_POS_INF = 2,
    HALA_FP_ROUND_TOWARD_NEG_INF = 3,
    HALA_FP_ROUND_NEAREST_AWAY   = 4
} hala_fp_round_mode_t;

/* ── Rounding mode snapshot ─────────────────────────────────────── */
typedef struct {
    hala_fp_round_mode_t current_mode;
    hala_fp_round_mode_t previous_mode;
    uint64_t             timestamp_ns;
    uint32_t             switch_count;
} hala_fp_round_snapshot_t;

/* ── IEEE 754 exception flags ───────────────────────────────────── */
typedef enum {
    HALA_FP_EXC_INVALID   = 0x01,
    HALA_FP_EXC_DIVBYZERO = 0x02,
    HALA_FP_EXC_OVERFLOW  = 0x04,
    HALA_FP_EXC_UNDERFLOW = 0x08,
    HALA_FP_EXC_INEXACT   = 0x10,
    HALA_FP_EXC_ALL       = 0x1F
} hala_fp_exception_t;

/* ── Per-exception detail record ────────────────────────────────── */
typedef struct {
    uint64_t    trigger_count;
    double      first_trigger_val;
    double      last_trigger_val;
    const char* first_trigger_loc;
    uint64_t    first_trigger_ns;
    uint64_t    last_trigger_ns;
} hala_fp_exception_detail_t;

/* ── Aggregate exception flag record ────────────────────────────── */
typedef struct {
    uint32_t                   active_flags;
    hala_fp_exception_detail_t invalid;
    hala_fp_exception_detail_t divbyzero;
    hala_fp_exception_detail_t overflow;
    hala_fp_exception_detail_t underflow;
    hala_fp_exception_detail_t inexact;
} hala_fp_exception_flags_t;

/* ── Reference comparison result ────────────────────────────────── */
typedef struct {
    double   computed;
    double   reference;
    double   absolute_error;
    double   relative_error;
    int64_t  ulp_error;
    double   tolerance_abs;
    double   tolerance_rel;
    int64_t  tolerance_ulp;
    int32_t  within_abs_tol;
    int32_t  within_rel_tol;
    int32_t  within_ulp_tol;
    int32_t  both_nan;
    int32_t  both_inf;
} hala_fp_reference_compare_t;

/* ── Bit-level decomposition ────────────────────────────────────── */
typedef struct {
    uint64_t raw_bits;
    int32_t  sign;
    int32_t  exponent_raw;
    int32_t  exponent;
    uint64_t mantissa;
    int32_t  is_normal;
} hala_fp_bits_t;

/* ── Floating-point environment context ─────────────────────────── */
typedef struct {
    hala_fp_precision_family_t  precision;
    hala_fp_round_snapshot_t    rounding;
    hala_fp_exception_flags_t   exceptions;
    int32_t                     trap_enabled;
} hala_fp_env_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Precision family queries
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_get_family_f32(hala_fp_precision_family_t* out);
HALA_EXPORT hala_status_t hala_fp_get_family_f64(hala_fp_precision_family_t* out);
HALA_EXPORT hala_status_t hala_fp_get_family_f80(hala_fp_precision_family_t* out);
HALA_EXPORT hala_status_t hala_fp_get_family_f128(hala_fp_precision_family_t* out);
HALA_EXPORT hala_status_t hala_fp_get_family_by_dtype(hala_dtype_t dtype,
                                                       hala_fp_precision_family_t* out);

/* ═══════════════════════════════════════════════════════════════════
 * API - Rounding mode management
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_get_round_mode(hala_fp_round_mode_t* out);
HALA_EXPORT hala_status_t hala_fp_set_round_mode(hala_fp_round_mode_t mode);
HALA_EXPORT hala_status_t hala_fp_save_round_snapshot(hala_fp_round_snapshot_t* snap);
HALA_EXPORT hala_status_t hala_fp_restore_round_snapshot(const hala_fp_round_snapshot_t* snap);

/* ═══════════════════════════════════════════════════════════════════
 * API - Exception flag management
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_clear_exceptions(uint32_t mask);
HALA_EXPORT hala_status_t hala_fp_test_exceptions(uint32_t mask, uint32_t* result);
HALA_EXPORT hala_status_t hala_fp_raise_exception(hala_fp_exception_t exc,
                                                   double trigger_val,
                                                   const char* location);
HALA_EXPORT hala_status_t hala_fp_get_exception_flags(hala_fp_exception_flags_t* out);
HALA_EXPORT hala_status_t hala_fp_reset_exception_flags(hala_fp_exception_flags_t* flags);

/* ═══════════════════════════════════════════════════════════════════
 * API - Float classification
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_fp_class_t hala_fp_classify_f32(float x);
HALA_EXPORT hala_fp_class_t hala_fp_classify_f64(double x);

HALA_EXPORT bool hala_fp_is_nan_f32(float x);
HALA_EXPORT bool hala_fp_is_nan_f64(double x);
HALA_EXPORT bool hala_fp_is_inf_f32(float x);
HALA_EXPORT bool hala_fp_is_inf_f64(double x);
HALA_EXPORT bool hala_fp_is_finite_f32(float x);
HALA_EXPORT bool hala_fp_is_finite_f64(double x);
HALA_EXPORT bool hala_fp_is_subnormal_f32(float x);
HALA_EXPORT bool hala_fp_is_subnormal_f64(double x);

/* ═══════════════════════════════════════════════════════════════════
 * API - ULP distance and error metrics
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT int64_t hala_fp_ulp_dist_f32(float a, float b);
HALA_EXPORT int64_t hala_fp_ulp_dist_f64(double a, double b);
HALA_EXPORT double  hala_fp_abs_error(double a, double b);
HALA_EXPORT double  hala_fp_rel_error(double computed, double reference);
HALA_EXPORT double  hala_fp_epsilon_at_f64(double x);

/* ═══════════════════════════════════════════════════════════════════
 * API - Reference comparison archive
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_reference_compare(double computed,
                                                     double reference,
                                                     double tol_abs,
                                                     double tol_rel,
                                                     int64_t tol_ulp,
                                                     hala_fp_reference_compare_t* out);
HALA_EXPORT bool hala_fp_ref_passed(const hala_fp_reference_compare_t* arch);

/* ═══════════════════════════════════════════════════════════════════
 * API - Software rounding (independent of FPU state)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_fp_round_nearest_even_f64(double x);
HALA_EXPORT double hala_fp_round_toward_zero_f64(double x);
HALA_EXPORT double hala_fp_round_toward_pos_inf_f64(double x);
HALA_EXPORT double hala_fp_round_toward_neg_inf_f64(double x);

/* ═══════════════════════════════════════════════════════════════════
 * API - Safe comparison
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT bool hala_fp_safe_eq_f64(double a, double b, double epsilon);

/* ═══════════════════════════════════════════════════════════════════
 * API - Environment context
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_env_create(hala_fp_env_t* env);
HALA_EXPORT hala_status_t hala_fp_env_save(hala_fp_env_t* env);
HALA_EXPORT hala_status_t hala_fp_env_restore(const hala_fp_env_t* env);
HALA_EXPORT hala_status_t hala_fp_env_destroy(hala_fp_env_t* env);

#ifdef __cplusplus
}
#endif

#endif /* HALA_FLOAT_MODEL_H */
