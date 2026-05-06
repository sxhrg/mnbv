/**
 * hala_series.h - Sequences, series and convergence control
 *
 * Topic 12: Sequences, Series & Convergence Control
 * Frozen objects: Series Term Cache, Convergence Criterion Card,
 *                 Acceleration Strategy Record, Truncation Error Description
 *
 * C11, extern "C" wrapped, prefix: hala_sr_
 */
#pragma once
#ifndef HALA_SERIES_H
#define HALA_SERIES_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef double (*hala_sr_term_func_t)(int64_t n, void* ctx);

typedef enum {
    HALA_SR_CONVERGED = 0,
    HALA_SR_MAX_TERMS = 1,
    HALA_SR_DIVERGED = 2,
    HALA_SR_OSCILLATING = 3
} hala_sr_status_t;

typedef struct {
    double partial_sum;
    double last_term;
    double error_estimate;
    int64_t terms_used;
    hala_sr_status_t status;
} hala_sr_result_t;

typedef struct {
    double partial_sum;
    double abs_sum;
    double last_term;
    double max_abs_term;
    int64_t first_index;
    int64_t terms_used;
} hala_sr_term_cache_t;

typedef enum {
    HALA_SR_CRITERION_MIXED = 0,
    HALA_SR_CRITERION_ABSOLUTE = 1,
    HALA_SR_CRITERION_RELATIVE = 2,
    HALA_SR_CRITERION_ALTERNATING = 3
} hala_sr_criterion_kind_t;

typedef struct {
    hala_sr_criterion_kind_t kind;
    double tol_abs;
    double tol_rel;
    int32_t min_terms;
    int32_t consecutive_passes;
} hala_sr_criterion_card_t;

typedef enum {
    HALA_SR_ACCEL_NONE = 0,
    HALA_SR_ACCEL_EULER = 1,
    HALA_SR_ACCEL_AITKEN = 2,
    HALA_SR_ACCEL_RICHARDSON = 3,
    HALA_SR_ACCEL_LEVIN = 4,
    HALA_SR_ACCEL_EPSILON = 5
} hala_sr_accel_t;

typedef struct {
    hala_sr_accel_t method;
    int32_t inputs_used;
    double baseline_value;
    double accelerated_value;
    double delta;
} hala_sr_accel_record_t;

typedef enum {
    HALA_SR_TAIL_NONE = 0,
    HALA_SR_TAIL_LAST_TERM = 1,
    HALA_SR_TAIL_GEOMETRIC = 2,
    HALA_SR_TAIL_ALTERNATING = 3
} hala_sr_tail_model_t;

typedef struct {
    hala_sr_tail_model_t model;
    double estimate;
    double bound;
    double ratio_hint;
    int32_t certified;
} hala_sr_truncation_desc_t;

HALA_EXPORT hala_status_t hala_sr_criterion_default(hala_sr_criterion_card_t* card);
HALA_EXPORT hala_status_t hala_sr_term_cache_reset(hala_sr_term_cache_t* cache, int64_t first_index);

HALA_EXPORT hala_status_t hala_sr_sum_with_card(hala_sr_term_func_t term, void* ctx,
                                                int64_t n_start, int64_t max_terms,
                                                const hala_sr_criterion_card_t* card,
                                                hala_sr_term_cache_t* cache,
                                                hala_sr_truncation_desc_t* truncation,
                                                hala_sr_result_t* result);

HALA_EXPORT hala_status_t hala_sr_sum(hala_sr_term_func_t term, void* ctx,
                                      int64_t n_start, int64_t max_terms,
                                      double tol, hala_sr_result_t* result);

HALA_EXPORT hala_status_t hala_sr_sum_alternating(hala_sr_term_func_t abs_term, void* ctx,
                                                  int64_t max_terms, double tol,
                                                  hala_sr_result_t* result);

HALA_EXPORT hala_status_t hala_sr_accelerate(const double* partial_sums, int32_t n,
                                             hala_sr_accel_t method, double* result);

HALA_EXPORT hala_status_t hala_sr_accelerate_record(const double* partial_sums, int32_t n,
                                                    hala_sr_accel_t method,
                                                    double* result,
                                                    hala_sr_accel_record_t* record);

HALA_EXPORT double hala_sr_aitken(double s0, double s1, double s2);
HALA_EXPORT hala_status_t hala_sr_wynn_epsilon(const double* sums, int32_t n, double* result);
HALA_EXPORT hala_status_t hala_sr_euler_transform(hala_sr_term_func_t abs_term, void* ctx,
                                                  int32_t n_terms, double* result);
HALA_EXPORT hala_status_t hala_sr_richardson(const double* approx, int32_t n,
                                             double ratio, double* result);
HALA_EXPORT hala_status_t hala_sr_levin_u(const double* terms, int32_t n, double* result);

HALA_EXPORT double hala_sr_exp_series(double x, int32_t max_terms, double tol);
HALA_EXPORT double hala_sr_sin_series(double x, int32_t max_terms, double tol);
HALA_EXPORT double hala_sr_cos_series(double x, int32_t max_terms, double tol);
HALA_EXPORT double hala_sr_ln1p_series(double x, int32_t max_terms, double tol);
HALA_EXPORT double hala_sr_atan_series(double x, int32_t max_terms, double tol);

HALA_EXPORT int32_t hala_sr_ratio_test(hala_sr_term_func_t term, void* ctx,
                                       int64_t n_start, int32_t n_check);
HALA_EXPORT int32_t hala_sr_root_test(hala_sr_term_func_t term, void* ctx,
                                      int64_t n_start, int32_t n_check);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SERIES_H */
