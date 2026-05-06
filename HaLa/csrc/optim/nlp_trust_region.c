/**
 * nlp_trust_region.c - Trust-region method for nonlinear optimization
 */

#define HALA_BUILDING
#include "hala_nonlinear_optim.h"
#include <math.h>
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static void solve_trust_region_subproblem(const double* H, const double* g, int64_t n,
                                           double delta, double* d)
{
    /* Solve: minimize (1/2) d^T H d + g^T d  subject to ||d|| <= delta
       Using Cauchy point approximation (simplified) */

    double g_norm = 0.0;
    for (int64_t i = 0; i < n; i++) {
        g_norm += g[i] * g[i];
    }
    g_norm = sqrt(g_norm);

    if (g_norm < 1e-14) {
        memset(d, 0, (size_t)n * sizeof(double));
        return;
    }

    /* Cauchy point: d = -tau * g, where tau minimizes model along -g */
    double Hg_dot_g = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double Hg_i = 0.0;
        for (int64_t j = 0; j < n; j++) {
            Hg_i += H[i * n + j] * g[j];
        }
        Hg_dot_g += g[i] * Hg_i;
    }

    double tau;
    if (Hg_dot_g <= 0.0) {
        tau = delta / g_norm;
    } else {
        tau = MIN(g_norm * g_norm / Hg_dot_g, delta / g_norm);
    }

    for (int64_t i = 0; i < n; i++) {
        d[i] = -tau * g[i];
    }
}

hala_nlp_result_t hala_nlp_solve_trust_region(
    const hala_nlp_problem_t*   problem,
    const double*               x0,
    const hala_solve_options_t* opts)
{
    hala_nlp_result_t result = {0};

    if (!problem || !x0 || !opts) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    const int64_t n = problem->n;

    result.x = (double*)hala_calloc((size_t)n, sizeof(double));
    result.grad = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!result.x || !result.grad) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_nlp_result_free(&result);
        return result;
    }

    memcpy(result.x, x0, (size_t)n * sizeof(double));

    double* hess = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    double* d = (double*)hala_calloc((size_t)n, sizeof(double));
    double* x_trial = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!hess || !d || !x_trial) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        goto cleanup;
    }

    /* Trust-region parameters */
    double delta = 1.0;
    const double delta_max = 100.0;
    const double eta = 0.15;

    int32_t iter;
    for (iter = 0; iter < opts->max_iter; iter++) {
        double f_val = problem->obj(result.x, n, problem->user_data);
        problem->grad(result.x, n, result.grad, problem->user_data);
        result.n_feval++;
        result.n_geval++;

        /* Check convergence */
        double grad_norm = 0.0;
        for (int64_t i = 0; i < n; i++) {
            grad_norm += result.grad[i] * result.grad[i];
        }
        grad_norm = sqrt(grad_norm);

        if (grad_norm < opts->tol_primal) {
            result.status = HALA_OPTIM_CONVERGED;
            break;
        }

        /* Build Hessian */
        if (problem->hess) {
            problem->hess(result.x, n, hess, problem->user_data);
            result.n_heval++;
        } else {
            /* Identity approximation */
            memset(hess, 0, (size_t)(n * n) * sizeof(double));
            for (int64_t i = 0; i < n; i++) {
                hess[i * n + i] = 1.0;
            }
        }

        /* Solve trust-region subproblem */
        solve_trust_region_subproblem(hess, result.grad, n, delta, d);

        /* Compute predicted reduction */
        double pred_red = 0.0;
        for (int64_t i = 0; i < n; i++) {
            pred_red -= result.grad[i] * d[i];
            for (int64_t j = 0; j < n; j++) {
                pred_red -= 0.5 * d[i] * hess[i * n + j] * d[j];
            }
        }

        /* Trial point */
        for (int64_t i = 0; i < n; i++) {
            x_trial[i] = result.x[i] + d[i];
        }

        double f_trial = problem->obj(x_trial, n, problem->user_data);
        result.n_feval++;

        /* Actual reduction */
        double actual_red = f_val - f_trial;

        /* Compute ratio */
        double rho = (fabs(pred_red) > 1e-14) ? (actual_red / pred_red) : 0.0;

        /* Update trust region */
        if (rho < 0.25) {
            delta *= 0.25;
        } else if (rho > 0.75) {
            double d_norm = 0.0;
            for (int64_t i = 0; i < n; i++) {
                d_norm += d[i] * d[i];
            }
            d_norm = sqrt(d_norm);
            if (d_norm > 0.8 * delta) {
                delta = MIN(2.0 * delta, delta_max);
            }
        }

        /* Accept or reject step */
        if (rho > eta) {
            memcpy(result.x, x_trial, (size_t)n * sizeof(double));
        }

        if (delta < 1e-10) {
            result.status = HALA_OPTIM_STALL;
            break;
        }
    }

    result.obj_value = problem->obj(result.x, n, problem->user_data);
    result.iterations = iter;

    if (result.status == HALA_OPTIM_OK && iter >= opts->max_iter) {
        result.status = HALA_OPTIM_MAX_ITER;
    }

cleanup:
    hala_free(hess);
    hala_free(d);
    hala_free(x_trial);

    return result;
}
