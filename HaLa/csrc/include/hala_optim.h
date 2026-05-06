/**
 * hala_optim.h - Optimization library
 */
#ifndef HALA_OPTIM_H
#define HALA_OPTIM_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Objective function: f(x) -> scalar */
typedef double (*hala_optim_func_t)(const double* x, int64_t n, void* ctx);

/** Gradient function: grad(x, out_grad) */
typedef void (*hala_optim_grad_t)(const double* x, double* grad, int64_t n, void* ctx);

/** Optimization result */
typedef struct {
    hala_array_t* x;       /* Solution */
    double        fun;     /* Function value at solution */
    int32_t       n_iter;  /* Iterations */
    int32_t       n_feval; /* Function evaluations */
    int32_t       status;  /* 0=converged */
    const char*   message;
} hala_optim_result_t;

HALA_EXPORT void hala_optim_result_free(hala_optim_result_t* r);

/** L-BFGS quasi-Newton */
HALA_EXPORT hala_optim_result_t hala_lbfgs(
    hala_optim_func_t f, hala_optim_grad_t g,
    const double* x0, int64_t n, int32_t m,
    double tol, int32_t maxiter, void* ctx);

/** Newton's method (exact Hessian via finite differences) */
HALA_EXPORT hala_optim_result_t hala_newton(
    hala_optim_func_t f, hala_optim_grad_t g,
    const double* x0, int64_t n,
    double tol, int32_t maxiter, void* ctx);

/** Nelder-Mead simplex (derivative-free) */
HALA_EXPORT hala_optim_result_t hala_nelder_mead(
    hala_optim_func_t f, const double* x0, int64_t n,
    double tol, int32_t maxiter, void* ctx);

/** Conjugate gradient (Fletcher-Reeves) */
HALA_EXPORT hala_optim_result_t hala_cg_optim(
    hala_optim_func_t f, hala_optim_grad_t g,
    const double* x0, int64_t n,
    double tol, int32_t maxiter, void* ctx);

#ifdef __cplusplus
}
#endif

#endif /* HALA_OPTIM_H */
