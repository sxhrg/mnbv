/**
 * hala_diff.h - Numerical differentiation and sensitivity estimation
 *
 * Topic 10: Numerical Differentiation & Sensitivity Estimation
 * Frozen objects: Difference Template Archive, Sensitivity Result Pack,
 *                 Noise Amplification Diagnostic, Step Size Selection Record
 *
 * C11, extern "C" wrapped, prefix: hala_df_
 */
#pragma once
#ifndef HALA_DIFF_H
#define HALA_DIFF_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef double (*hala_df_func_t)(double x, void* ctx);
typedef double (*hala_df_mfunc_t)(const double* x, int32_t n, void* ctx);
typedef struct {
    double val;
    double eps;
} hala_df_dual_t;
typedef hala_df_dual_t (*hala_df_dual_func_t)(hala_df_dual_t x, void* ctx);
typedef hala_df_dual_t (*hala_df_dual_mfunc_t)(const hala_df_dual_t* x, int32_t n, void* ctx);

/* ── Step size selection record ─────────────────────────────────── */
typedef struct {
    double   optimal_h;
    double   truncation_error;
    double   roundoff_error;
    double   total_error;
    int32_t  order;
} hala_df_step_record_t;

/* ── Sensitivity result ─────────────────────────────────────────── */
typedef struct {
    double   derivative;
    double   error_estimate;
    double   step_used;
    int32_t  order;
    int32_t  function_evals;
} hala_df_result_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Scalar derivatives
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_df_forward(hala_df_func_t f, void* ctx, double x, double h);
HALA_EXPORT double hala_df_backward(hala_df_func_t f, void* ctx, double x, double h);
HALA_EXPORT double hala_df_central(hala_df_func_t f, void* ctx, double x, double h);
HALA_EXPORT double hala_df_central_4th(hala_df_func_t f, void* ctx, double x, double h);
HALA_EXPORT double hala_df_richardson(hala_df_func_t f, void* ctx, double x, double h);

/* Second derivative */
HALA_EXPORT double hala_df_second(hala_df_func_t f, void* ctx, double x, double h);
HALA_EXPORT double hala_df_second_4th(hala_df_func_t f, void* ctx, double x, double h);

/* With error estimate */
HALA_EXPORT hala_status_t hala_df_adaptive(hala_df_func_t f, void* ctx, double x,
                                             hala_df_result_t* result);

/* ═══════════════════════════════════════════════════════════════════
 * API - Optimal step size
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_df_optimal_step(hala_df_func_t f, void* ctx, double x,
                                                 int32_t order, hala_df_step_record_t* out);

/* ═══════════════════════════════════════════════════════════════════
 * API - Gradient and Jacobian
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_df_gradient(hala_df_mfunc_t f, void* ctx,
                                             const double* x, int32_t n,
                                             double h, double* grad);

HALA_EXPORT hala_status_t hala_df_jacobian(hala_df_mfunc_t* funcs, int32_t m,
                                             void* ctx, const double* x, int32_t n,
                                             double h, double* jac);

HALA_EXPORT hala_status_t hala_df_hessian(hala_df_mfunc_t f, void* ctx,
                                            const double* x, int32_t n,
                                            double h, double* hess);

/* Autodiff via dual numbers */
HALA_EXPORT hala_df_dual_t hala_df_dual_make(double value, double derivative);
HALA_EXPORT hala_df_dual_t hala_df_dual_variable(double value);
HALA_EXPORT hala_df_dual_t hala_df_dual_constant(double value);
HALA_EXPORT hala_df_dual_t hala_df_dual_add(hala_df_dual_t a, hala_df_dual_t b);
HALA_EXPORT hala_df_dual_t hala_df_dual_sub(hala_df_dual_t a, hala_df_dual_t b);
HALA_EXPORT hala_df_dual_t hala_df_dual_mul(hala_df_dual_t a, hala_df_dual_t b);
HALA_EXPORT hala_df_dual_t hala_df_dual_div(hala_df_dual_t a, hala_df_dual_t b);
HALA_EXPORT hala_df_dual_t hala_df_dual_neg(hala_df_dual_t a);
HALA_EXPORT hala_df_dual_t hala_df_dual_sin(hala_df_dual_t a);
HALA_EXPORT hala_df_dual_t hala_df_dual_cos(hala_df_dual_t a);
HALA_EXPORT hala_df_dual_t hala_df_dual_exp(hala_df_dual_t a);
HALA_EXPORT double hala_df_autodiff(hala_df_dual_func_t f, void* ctx, double x);
HALA_EXPORT hala_status_t hala_df_gradient_autodiff(hala_df_dual_mfunc_t f, void* ctx,
                                                      const double* x, int32_t n,
                                                      double* grad);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DIFF_H */
