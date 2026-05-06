/**
 * HaLa Numeric Module — C API
 *
 * Comprehensive numeric computing: integration, interpolation, differentiation,
 * root-finding, polynomial ops, FFT helpers, spectral methods, BVP/DAE solvers.
 *
 * Pure C11, no external dependencies beyond math.h/stdlib.h/string.h.
 * Designed to replace Python numeric implementations with native C performance.
 *
 * Copyright (c) HaLa Project
 */

#ifndef HALA_NUMERIC_H
#define HALA_NUMERIC_H

#include <stddef.h>
#include <stdint.h>
#include "hala_error_propagation.h"
#include "hala_formatbridge.h"
#include "hala_interval.h"
#include "hala_quality.h"
#include "hala_tutorial.h"
#include "hala_winsimd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════
 *  1. Numerical Integration (Quadrature)
 * ══════════════════════════════════════════════════════════════ */

/** Callback: scalar function f(x, user_data) */
typedef double (*HalaScalarFunc)(double x, void *data);

/** Callback: multi-dim function f(x[], ndim, user_data) */
typedef double (*HalaMultiFunc)(const double *x, int ndim, void *data);

/** Adaptive Gauss-Kronrod quadrature (G7-K15) */
double hala_quad_gauss_kronrod(HalaScalarFunc f, double a, double b,
                               void *data, double tol, double *err_out);

/** Adaptive Simpson quadrature */
double hala_quad_adaptive_simpson(HalaScalarFunc f, double a, double b,
                                  void *data, double tol, double *err_out);

/** Romberg integration */
double hala_quad_romberg(HalaScalarFunc f, double a, double b,
                         void *data, int max_order, double tol, double *err_out);

/** Gauss-Legendre quadrature (fixed n-point) */
double hala_quad_gauss_legendre(HalaScalarFunc f, double a, double b,
                                void *data, int n_points);

/** Gauss-Hermite quadrature (integral over (-inf, inf) with weight exp(-x^2)) */
double hala_quad_gauss_hermite(HalaScalarFunc f, void *data, int n_points);

/** Gauss-Laguerre quadrature (integral over [0, inf) with weight exp(-x)) */
double hala_quad_gauss_laguerre(HalaScalarFunc f, void *data, int n_points);

/** Trapezoidal rule for discrete data */
double hala_quad_trapz(const double *y, const double *x, int n);

/** Simpson's rule for discrete data */
double hala_quad_simps(const double *y, const double *x, int n);

/** Cumulative trapezoidal integration */
void hala_quad_cumtrapz(const double *y, const double *x, int n, double *out);

/** Double integral: ∫∫ f(x,y) dy dx */
double hala_quad_dblquad(double (*f)(double x, double y, void *data),
                         double xa, double xb,
                         double (*ya)(double x), double (*yb)(double x),
                         void *data, double tol, double *err_out);

/** Monte Carlo integration in n-dimensions */
double hala_quad_monte_carlo(HalaMultiFunc f, const double *lo, const double *hi,
                             int ndim, void *data, int n_samples, double *err_out);

/* ══════════════════════════════════════════════════════════════
 *  2. Interpolation
 * ══════════════════════════════════════════════════════════════ */

/** Cubic spline interpolation (natural boundary) */
typedef struct {
    int n;
    double *x;      /* knots (n) */
    double *a, *b, *c, *d;  /* coefficients (n-1 each) */
} HalaCubicSpline;

int  hala_interp_cubic_spline_build(const double *x, const double *y, int n,
                                     HalaCubicSpline *spline);
double hala_interp_cubic_spline_eval(const HalaCubicSpline *spline, double xi);
void hala_interp_cubic_spline_eval_batch(const HalaCubicSpline *spline,
                                          const double *xi, double *yi, int ni);
void hala_interp_cubic_spline_free(HalaCubicSpline *spline);

/** Lagrange interpolation */
void hala_interp_lagrange(const double *x, const double *y, int n,
                           const double *xi, double *yi, int ni);

/** Newton divided-difference interpolation */
void hala_interp_newton(const double *x, const double *y, int n,
                         const double *xi, double *yi, int ni);

/** Hermite interpolation (with derivatives) */
void hala_interp_hermite(const double *x, const double *y, const double *dy,
                          int n, const double *xi, double *yi, int ni);

/** Barycentric interpolation */
void hala_interp_barycentric(const double *x, const double *y, int n,
                              const double *xi, double *yi, int ni);

/** PCHIP (Piecewise Cubic Hermite Interpolating Polynomial) */
void hala_interp_pchip(const double *x, const double *y, int n,
                        const double *xi, double *yi, int ni);

/** Akima interpolation */
void hala_interp_akima(const double *x, const double *y, int n,
                        const double *xi, double *yi, int ni);

/** Linear interpolation (1D) */
void hala_interp_linear(const double *x, const double *y, int n,
                         const double *xi, double *yi, int ni);

/** Bilinear interpolation (2D regular grid) */
void hala_interp_bilinear(const double *x, int nx, const double *y, int ny,
                           const double *z, /* nx*ny row-major */
                           const double *xi, const double *yi, double *zi, int ni);

/* ══════════════════════════════════════════════════════════════
 *  3. Numerical Differentiation
 * ══════════════════════════════════════════════════════════════ */

/** Central difference: f'(x) ≈ (f(x+h) - f(x-h)) / (2h) */
double hala_diff_central(HalaScalarFunc f, double x, void *data, double h);

/** Second derivative via central difference */
double hala_diff_central2(HalaScalarFunc f, double x, void *data, double h);

/** Richardson extrapolation for f'(x) */
double hala_diff_richardson(HalaScalarFunc f, double x, void *data,
                             double h0, int order);

/** Gradient of discrete data (numpy-style) */
void hala_diff_gradient(const double *y, const double *x, int n, double *dy);

/** Numerical Jacobian: J[i][j] = ∂f_i/∂x_j */
void hala_diff_jacobian(void (*f)(const double *x, double *fx, int n, void *data),
                         const double *x, double *J, int n, void *data, double h);

/** Numerical Hessian: H[i][j] = ∂²f/∂x_i∂x_j */
void hala_diff_hessian(HalaMultiFunc f, const double *x, double *H,
                        int n, void *data, double h);

/* ══════════════════════════════════════════════════════════════
 *  4. Root Finding
 * ══════════════════════════════════════════════════════════════ */

/** Bisection method */
double hala_root_bisect(HalaScalarFunc f, double a, double b,
                         void *data, double tol, int max_iter);

/** Brent's method */
double hala_root_brent(HalaScalarFunc f, double a, double b,
                        void *data, double tol, int max_iter);

/** Newton-Raphson (requires derivative) */
double hala_root_newton(HalaScalarFunc f, HalaScalarFunc df,
                         double x0, void *data, double tol, int max_iter);

/** Secant method */
double hala_root_secant(HalaScalarFunc f, double x0, double x1,
                         void *data, double tol, int max_iter);

/** Illinois (modified regula falsi) */
double hala_root_illinois(HalaScalarFunc f, double a, double b,
                           void *data, double tol, int max_iter);

/** Multi-dimensional root finding (Newton) */
int hala_root_newton_nd(void (*f)(const double *x, double *fx, int n, void *data),
                         void (*J)(const double *x, double *Jac, int n, void *data),
                         double *x, int n, void *data, double tol, int max_iter);

/** Broyden's method (quasi-Newton for systems) */
int hala_root_broyden(void (*f)(const double *x, double *fx, int n, void *data),
                       double *x, int n, void *data, double tol, int max_iter);

/* ══════════════════════════════════════════════════════════════
 *  5. Polynomial Operations
 * ══════════════════════════════════════════════════════════════ */

/** Evaluate polynomial: p(x) = c[0]*x^(n-1) + c[1]*x^(n-2) + ... + c[n-1] */
double hala_poly_eval(const double *coeffs, int n, double x);

/** Evaluate polynomial at multiple points */
void hala_poly_eval_batch(const double *coeffs, int n,
                           const double *x, double *y, int nx);

/** Polynomial fit (least squares): fit degree-d polynomial to (x,y) data */
void hala_poly_fit(const double *x, const double *y, int n,
                    int degree, double *coeffs);

/** Polynomial derivative: returns coefficients of p'(x) */
void hala_poly_deriv(const double *coeffs, int n, double *dcoeffs);

/** Polynomial integral: returns coefficients of ∫p(x)dx (constant = 0) */
void hala_poly_integ(const double *coeffs, int n, double *icoeffs);

/** Polynomial multiplication */
void hala_poly_mul(const double *a, int na, const double *b, int nb,
                    double *c); /* c has na+nb-1 coefficients */

/** Polynomial addition (same degree, or zero-padded) */
void hala_poly_add(const double *a, int na, const double *b, int nb,
                    double *c, int *nc);

/** Find real roots of polynomial (companion matrix eigenvalue method) */
int hala_poly_roots(const double *coeffs, int n, double *roots_re, double *roots_im);

/** Chebyshev nodes on [a, b] */
void hala_poly_chebyshev_nodes(double a, double b, int n, double *nodes);

/* ══════════════════════════════════════════════════════════════
 *  6. ODE Solvers
 * ══════════════════════════════════════════════════════════════ */

/** ODE right-hand side: dy/dt = f(t, y, n, data) */
typedef void (*HalaODEFunc)(double t, const double *y, double *dydt,
                             int n, void *data);

/** RK4 fixed-step solver */
void hala_ode_rk4(HalaODEFunc f, double *y, int n, double t0, double t1,
                   int n_steps, void *data, double *t_out, double *y_out);

/** Dormand-Prince 4(5) adaptive solver */
int hala_ode_dopri45(HalaODEFunc f, double *y, int n, double t0, double t1,
                      void *data, double atol, double rtol,
                      double *t_out, double *y_out, int max_steps);

/** BDF solver (for stiff systems) */
int hala_ode_bdf(HalaODEFunc f, double *y, int n, double t0, double t1,
                  void *data, double atol, double rtol,
                  double *t_out, double *y_out, int max_steps);

/** Adams-Bashforth-Moulton predictor-corrector */
int hala_ode_abm(HalaODEFunc f, double *y, int n, double t0, double t1,
                  void *data, double atol, double rtol,
                  double *t_out, double *y_out, int max_steps);

/** Simple odeint interface (fixed output times) */
void hala_ode_odeint(HalaODEFunc f, double *y0, int n,
                      const double *t_eval, int n_eval,
                      void *data, double *y_out);

/* ══════════════════════════════════════════════════════════════
 *  7. BVP Solvers
 * ══════════════════════════════════════════════════════════════ */

/** BVP residual function: bc(ya, yb, bc_out, n, data) */
typedef void (*HalaBVPBCFunc)(const double *ya, const double *yb,
                               double *bc, int n, void *data);

/** Shooting method BVP solver */
int hala_bvp_shooting(HalaODEFunc f, HalaBVPBCFunc bc,
                       double *y_init, int n, double a, double b,
                       void *data, double tol, int max_iter,
                       double *x_out, double *y_out, int n_mesh);

/** Finite difference BVP solver */
int hala_bvp_fd(HalaODEFunc f, HalaBVPBCFunc bc,
                 double *y_init, int n, double a, double b,
                 void *data, double tol, int max_iter,
                 double *x_out, double *y_out, int n_mesh);

/* ══════════════════════════════════════════════════════════════
 *  8. DAE Solvers
 * ══════════════════════════════════════════════════════════════ */

/** DAE residual: F(t, y, y', n, data) = 0 */
typedef void (*HalaDAEFunc)(double t, const double *y, const double *yp,
                             double *res, int n, void *data);

/** Index-1 DAE solver (BDF-based) */
int hala_dae_solve(HalaDAEFunc F, double *y, double *yp, int n,
                    double t0, double t1, void *data,
                    double atol, double rtol,
                    double *t_out, double *y_out, int max_steps);

/* ══════════════════════════════════════════════════════════════
 *  9. Spectral Methods
 * ══════════════════════════════════════════════════════════════ */

/** Chebyshev differentiation matrix (n x n) */
void hala_spectral_cheb_diff(int n, double *D, double *x);

/** Second-order Chebyshev differentiation matrix */
void hala_spectral_cheb_diff2(int n, double *D2, double *x);

/** Fourier differentiation matrix (periodic, n x n) */
void hala_spectral_fourier_diff(int n, double *D);

/** Spectral BVP solver (Chebyshev collocation) */
int hala_spectral_solve_bvp(const double *L_coeffs, const double *rhs,
                              int n, double bc_left, double bc_right,
                              double *solution);

/* ══════════════════════════════════════════════════════════════
 *  10. Random Number Generation
 * ══════════════════════════════════════════════════════════════ */

/** Xoshiro256** PRNG state */
typedef struct { uint64_t s[4]; } HalaRNG;

void   hala_rng_seed(HalaRNG *rng, uint64_t seed);
double hala_rng_uniform(HalaRNG *rng);                /* [0, 1) */
double hala_rng_normal(HalaRNG *rng);                 /* N(0,1) */
double hala_rng_exponential(HalaRNG *rng, double lambda);
int    hala_rng_poisson(HalaRNG *rng, double lambda);
void   hala_rng_shuffle(HalaRNG *rng, int *arr, int n);
void   hala_rng_choice(HalaRNG *rng, int n, int k, int *out); /* sample without replacement */

/** Fill array with uniform random values */
void hala_rng_fill_uniform(HalaRNG *rng, double *out, int n, double lo, double hi);

/** Fill array with normal random values */
void hala_rng_fill_normal(HalaRNG *rng, double *out, int n, double mu, double sigma);

/* ══════════════════════════════════════════════════════════════
 *  11. Statistics (basic, supplements hala_stats.h)
 * ══════════════════════════════════════════════════════════════ */

double hala_stat_mean(const double *x, int n);
double hala_stat_variance(const double *x, int n, int ddof);
double hala_stat_std(const double *x, int n, int ddof);
double hala_stat_median(const double *x, int n);
double hala_stat_percentile(const double *x, int n, double p);
double hala_stat_skewness(const double *x, int n);
double hala_stat_kurtosis(const double *x, int n);
void   hala_stat_histogram(const double *x, int n, int n_bins,
                            double *edges, double *counts);
double hala_stat_correlation(const double *x, const double *y, int n);
double hala_stat_covariance(const double *x, const double *y, int n);

/* ══════════════════════════════════════════════════════════════
 *  12. Utility
 * ══════════════════════════════════════════════════════════════ */

/** Linspace: fill array with n evenly spaced values in [a, b] */
void hala_linspace(double a, double b, int n, double *out);

/** Arange: fill array with values [start, start+step, ...) < stop */
int hala_arange(double start, double stop, double step, double *out, int max_n);

/** Sort array in-place (quicksort) */
void hala_sort(double *x, int n);

/** Argsort: return indices that sort the array */
void hala_argsort(const double *x, int n, int *indices);

/** Run self-tests */
void hala_numeric_run_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NUMERIC_H */
