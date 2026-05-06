/**
 * hala_quadrature.h - Numerical integration and adaptive quadrature
 *
 * Topic 09: Numerical Integration & Adaptive Quadrature
 * Frozen objects: Integration Domain Object, Subinterval Tree,
 *                 Error Accumulation Table, Adaptive Trace Record
 *
 * C11, extern "C" wrapped, prefix: hala_qd_
 */
#pragma once
#ifndef HALA_QUADRATURE_H
#define HALA_QUADRATURE_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef double (*hala_qd_func_t)(double x, void* ctx);
typedef double (*hala_qd_func2_t)(double x, double y, void* ctx);

/* ── Quadrature result ──────────────────────────────────────────── */
typedef struct {
    double   value;
    double   error_estimate;
    int32_t  n_evals;
    int32_t  n_subdivisions;
    int32_t  converged;
} hala_qd_result_t;

/* ── Options ────────────────────────────────────────────────────── */
typedef struct {
    double   tol_abs;
    double   tol_rel;
    int32_t  max_subdivisions;
    int32_t  max_evals;
    int32_t  gauss_order;       /* 7, 15, 21, 31 for Gauss-Kronrod */
} hala_qd_options_t;

typedef enum {
    HALA_QD_DOMAIN_FINITE               = 0,
    HALA_QD_DOMAIN_SEMI_INFINITE_UPPER  = 1,
    HALA_QD_DOMAIN_SEMI_INFINITE_LOWER  = 2,
    HALA_QD_DOMAIN_DOUBLE_INFINITE      = 3
} hala_qd_domain_kind_t;

typedef struct {
    hala_qd_domain_kind_t kind;
    double   a;
    double   b;
    double   scale_hint;
    int32_t  orientation;
    int32_t  uses_transform;
} hala_qd_domain_t;

typedef struct {
    double   a;
    double   b;
    double   estimate;
    double   error_estimate;
    int32_t  depth;
    int32_t  parent_index;
    int32_t  left_child;
    int32_t  right_child;
    int32_t  is_leaf;
    int32_t  accepted;
} hala_qd_subinterval_t;

#define HALA_QD_MAX_SUBINTERVALS 512

typedef struct {
    hala_qd_subinterval_t nodes[HALA_QD_MAX_SUBINTERVALS];
    int32_t count;
    int32_t root_index;
    int32_t leaf_count;
    int32_t max_depth_seen;
} hala_qd_subinterval_tree_t;

typedef struct {
    int32_t depth;
    int32_t visits;
    int32_t accepted;
    double  total_error;
    double  max_error;
} hala_qd_error_bucket_t;

#define HALA_QD_MAX_ERROR_BUCKETS 64

typedef struct {
    hala_qd_error_bucket_t buckets[HALA_QD_MAX_ERROR_BUCKETS];
    int32_t count;
    double  total_error;
    double  max_error;
} hala_qd_error_table_t;

typedef struct {
    double   a;
    double   b;
    double   estimate;
    double   error_estimate;
    double   tolerance;
    int32_t  depth;
    int32_t  evals;
    int32_t  accepted;
} hala_qd_trace_entry_t;

#define HALA_QD_MAX_TRACE_ENTRIES 512

typedef struct {
    hala_qd_domain_t           domain;
    hala_qd_subinterval_tree_t tree;
    hala_qd_error_table_t      errors;
    hala_qd_trace_entry_t      entries[HALA_QD_MAX_TRACE_ENTRIES];
    int32_t                    count;
    int32_t                    truncated;
    int32_t                    converged;
} hala_qd_trace_record_t;

HALA_EXPORT hala_status_t hala_qd_domain_make(hala_qd_domain_t* domain,
                                                hala_qd_domain_kind_t kind,
                                                double a, double b);
HALA_EXPORT hala_status_t hala_qd_subinterval_tree_init(hala_qd_subinterval_tree_t* tree);
HALA_EXPORT hala_status_t hala_qd_error_table_init(hala_qd_error_table_t* table);
HALA_EXPORT hala_status_t hala_qd_trace_record_init(hala_qd_trace_record_t* trace,
                                                      const hala_qd_domain_t* domain);

/* ═══════════════════════════════════════════════════════════════════
 * API - Basic rules
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_qd_trapezoid(hala_qd_func_t f, void* ctx, double a, double b, int32_t n);
HALA_EXPORT double hala_qd_simpson(hala_qd_func_t f, void* ctx, double a, double b, int32_t n);
HALA_EXPORT double hala_qd_romberg(hala_qd_func_t f, void* ctx, double a, double b,
                                     double tol, int32_t max_iter, hala_qd_result_t* result);

/* ═══════════════════════════════════════════════════════════════════
 * API - Gauss quadrature
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_qd_gauss_legendre(hala_qd_func_t f, void* ctx, double a, double b, int32_t n);
HALA_EXPORT double hala_qd_gauss_hermite(hala_qd_func_t f, void* ctx, int32_t n);
HALA_EXPORT double hala_qd_gauss_laguerre(hala_qd_func_t f, void* ctx, int32_t n);

/* ═══════════════════════════════════════════════════════════════════
 * API - Gauss-Kronrod adaptive
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_qd_options_default(hala_qd_options_t* opts);
HALA_EXPORT hala_status_t hala_qd_adaptive(hala_qd_func_t f, void* ctx,
                                             double a, double b,
                                             const hala_qd_options_t* opts,
                                             hala_qd_result_t* result);
HALA_EXPORT hala_status_t hala_qd_adaptive_trace(hala_qd_func_t f, void* ctx,
                                                   double a, double b,
                                                   const hala_qd_options_t* opts,
                                                   hala_qd_result_t* result,
                                                   hala_qd_trace_record_t* trace);

/* ═══════════════════════════════════════════════════════════════════
 * API - Special integrals
 * ═══════════════════════════════════════════════════════════════════ */

/* Semi-infinite: [a, +inf) via tanh-sinh transform */
HALA_EXPORT hala_status_t hala_qd_semi_infinite(hala_qd_func_t f, void* ctx,
                                                  double a, const hala_qd_options_t* opts,
                                                  hala_qd_result_t* result);

/* Double integral over rectangle [ax,bx] x [ay,by] */
HALA_EXPORT hala_status_t hala_qd_dblquad(hala_qd_func2_t f, void* ctx,
                                            double ax, double bx,
                                            double ay, double by,
                                            const hala_qd_options_t* opts,
                                            hala_qd_result_t* result);

/* Tanh-sinh (double exponential) quadrature */
HALA_EXPORT hala_status_t hala_qd_tanh_sinh(hala_qd_func_t f, void* ctx,
                                              double a, double b,
                                              double tol, hala_qd_result_t* result);
HALA_EXPORT double hala_qd_clenshaw_curtis(hala_qd_func_t f, void* ctx,
                                             double a, double b, int32_t n);
HALA_EXPORT hala_status_t hala_qd_adaptive_simpson(hala_qd_func_t f, void* ctx,
                                                     double a, double b,
                                                     double tol,
                                                     hala_qd_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_QUADRATURE_H */
