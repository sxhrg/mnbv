/**
 * hala_ode.h - ODE solver library
 */
#ifndef HALA_ODE_H
#define HALA_ODE_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/** ODE right-hand side function: dy/dt = f(t, y) */
typedef void (*hala_ode_func_t)(double t, const double* y, double* dydt, int64_t n, void* ctx);

/** Event function for event detection */
typedef double (*hala_ode_event_t)(double t, const double* y, int64_t n, void* ctx);

/** ODE solver result */
typedef struct {
    hala_array_t* t;     /* Time points [n_steps] */
    hala_array_t* y;     /* Solution [n_steps, n_vars] */
    int32_t       status; /* 0=success, <0=error */
    int64_t       n_eval; /* Number of function evaluations */
} hala_ode_result_t;

HALA_EXPORT void hala_ode_result_free(hala_ode_result_t* r);

/** RK4 fixed-step solver */
HALA_EXPORT hala_ode_result_t hala_ode_rk4(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double dt, void* ctx);

/** Dormand-Prince 5(4) adaptive solver */
HALA_EXPORT hala_ode_result_t hala_ode_dopri5(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol, void* ctx);

/** BDF implicit solver (for stiff systems) */
HALA_EXPORT hala_ode_result_t hala_ode_bdf(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol, void* ctx);

/** Adams-Bashforth-Moulton predictor-corrector */
HALA_EXPORT hala_ode_result_t hala_ode_adams(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol, void* ctx);

/** Jacobian function type for implicit solvers: J[i*n+j] = df_i/dy_j */
typedef void (*hala_ode_jac_fn_t)(
    double t, const double* y, double* jac, int64_t n, void* ctx);

/** Radau IIA 5th-order (3-stage) implicit solver for stiff ODEs and DAEs.
 *  @param jac  Optional Jacobian (NULL = finite-difference approximation) */
HALA_EXPORT hala_ode_result_t hala_ode_radau(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol,
    hala_ode_jac_fn_t jac, void* ctx);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ODE_H */
