/**
 * hala_interp.h - Interpolation and approximation theory
 *
 * Topic 07: Interpolation & Approximation Theory
 * Frozen objects: Node Strategy Table, Basis Function Object,
 *                 Error Bound Record, Approximation Model Archive
 *
 * C11, extern "C" wrapped, prefix: hala_ip_
 */
#pragma once
#ifndef HALA_INTERP_H
#define HALA_INTERP_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Node distribution strategy ─────────────────────────────────── */
typedef enum {
    HALA_IP_NODES_UNIFORM    = 0,
    HALA_IP_NODES_CHEBYSHEV  = 1,  /* Chebyshev zeros */
    HALA_IP_NODES_CHEBYSHEV2 = 2,  /* Chebyshev extrema */
    HALA_IP_NODES_LEGENDRE   = 3,  /* Gauss-Legendre */
    HALA_IP_NODES_CUSTOM     = 4
} hala_ip_node_strategy_t;

/* ── Basis function type ────────────────────────────────────────── */
typedef enum {
    HALA_IP_BASIS_LAGRANGE   = 0,
    HALA_IP_BASIS_NEWTON     = 1,
    HALA_IP_BASIS_CHEBYSHEV  = 2,
    HALA_IP_BASIS_HERMITE    = 3,
    HALA_IP_BASIS_BARYCENTRIC = 4,
    HALA_IP_BASIS_PCHIP      = 5,  /* piecewise cubic Hermite */
    HALA_IP_BASIS_AKIMA      = 6,
    HALA_IP_BASIS_RBF        = 7   /* radial basis function */
} hala_ip_basis_type_t;

/* ── Error bound record ─────────────────────────────────────────── */
typedef struct {
    double   max_error;       /* max |f(x) - p(x)| on test points */
    double   rms_error;       /* RMS error */
    double   lebesgue_const;  /* estimated Lebesgue constant */
    int32_t  degree;          /* polynomial degree */
    int32_t  n_nodes;         /* number of interpolation nodes */
    int32_t  n_test_points;   /* number of test points used */
} hala_ip_error_bound_t;

/* ── Approximation model archive ────────────────────────────────── */
typedef struct {
    hala_ip_basis_type_t    basis;
    hala_ip_node_strategy_t node_strategy;
    int32_t  n_nodes;
    double*  nodes;       /* x-coordinates of nodes */
    double*  values;      /* f(x) at nodes */
    double*  coeffs;      /* basis coefficients */
    double*  weights;     /* barycentric weights (if applicable) */
    double   domain_lo;
    double   domain_hi;
    hala_ip_error_bound_t error;
} hala_ip_model_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Node generation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ip_nodes_uniform(double a, double b, int32_t n, double* out);
HALA_EXPORT hala_status_t hala_ip_nodes_chebyshev(double a, double b, int32_t n, double* out);
HALA_EXPORT hala_status_t hala_ip_nodes_chebyshev2(double a, double b, int32_t n, double* out);

/* ═══════════════════════════════════════════════════════════════════
 * API - Pointwise interpolation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_ip_lagrange(const double* x, const double* y, int32_t n, double t);
HALA_EXPORT double hala_ip_newton_dd(const double* x, const double* y, int32_t n, double t);
HALA_EXPORT double hala_ip_barycentric(const double* x, const double* y, const double* w,
                                        int32_t n, double t);
HALA_EXPORT double hala_ip_neville(const double* x, const double* y, int32_t n, double t);

/* ═══════════════════════════════════════════════════════════════════
 * API - Barycentric weights
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ip_barycentric_weights(const double* x, int32_t n, double* w);

/* ═══════════════════════════════════════════════════════════════════
 * API - Piecewise interpolation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ip_pchip_build(const double* x, const double* y, int32_t n,
                                                double* slopes);
HALA_EXPORT double        hala_ip_pchip_eval(const double* x, const double* y,
                                               const double* slopes, int32_t n, double t);

HALA_EXPORT hala_status_t hala_ip_akima_build(const double* x, const double* y, int32_t n,
                                                double* slopes);
HALA_EXPORT double        hala_ip_akima_eval(const double* x, const double* y,
                                               const double* slopes, int32_t n, double t);

/* ═══════════════════════════════════════════════════════════════════
 * API - Polynomial approximation (least squares, minimax)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ip_polyfit(const double* x, const double* y, int32_t n,
                                           int32_t degree, double* coeffs);
HALA_EXPORT double        hala_ip_polyeval(const double* coeffs, int32_t degree, double t);

/* Chebyshev approximation */
HALA_EXPORT hala_status_t hala_ip_cheb_approx(double (*f)(double), double a, double b,
                                                int32_t n, double* coeffs);
HALA_EXPORT double        hala_ip_cheb_eval(const double* coeffs, int32_t n,
                                              double a, double b, double t);

/* ═══════════════════════════════════════════════════════════════════
 * API - Rational approximation (Pade)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ip_pade(const double* taylor_coeffs, int32_t m, int32_t n,
                                        double* num_coeffs, double* den_coeffs);
HALA_EXPORT double        hala_ip_rational_eval(const double* num, int32_t m,
                                                  const double* den, int32_t n, double t);

/* ═══════════════════════════════════════════════════════════════════
 * API - Error estimation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ip_estimate_error(double (*f)(double),
                                                   const double* x, const double* y,
                                                   int32_t n, int32_t n_test,
                                                   hala_ip_error_bound_t* out);

HALA_EXPORT double hala_ip_lebesgue_constant(const double* x, int32_t n, int32_t n_test);

/* ═══════════════════════════════════════════════════════════════════
 * API - Model lifecycle
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_ip_model_t* hala_ip_model_create(hala_ip_basis_type_t basis,
                                                     const double* x, const double* y,
                                                     int32_t n);
HALA_EXPORT double           hala_ip_model_eval(const hala_ip_model_t* m, double t);
HALA_EXPORT void             hala_ip_model_destroy(hala_ip_model_t* m);

HALA_EXPORT hala_status_t hala_ip_thiele_build(const double* x, const double* y,
                                                int32_t n, double* rho);
HALA_EXPORT double        hala_ip_thiele_eval(const double* x, const double* rho,
                                               int32_t n, double t);
HALA_EXPORT double        hala_ip_rational_interp(const double* x, const double* y,
                                                   int32_t n, double t,
                                                   double* error_est);

#ifdef __cplusplus
}
#endif

#endif /* HALA_INTERP_H */
