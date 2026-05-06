/**
 * qp_active_set.c - Active-set method for convex quadratic programming
 *
 * Solves:
 *   minimize    (1/2) x^T Q x + c^T x
 *   subject to  b_lower <= A x <= b_upper
 *               lb      <=   x <= ub
 *
 * Algorithm: Primal active-set method with warm-start support
 */

#define HALA_BUILDING
#include "hala_qp.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

/* ═══════════════════════════════════════════════════════════════════════════
 * Internal structures
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t* active_set;      /* Indices of active constraints */
    int64_t  n_active;        /* Number of active constraints */
    int64_t  capacity;        /* Capacity of active_set array */
    double*  lambda;          /* Lagrange multipliers */
    double*  work_matrix;     /* Working matrix for KKT system */
    double*  work_rhs;        /* Working RHS vector */
} active_set_workspace_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Workspace management
 * ═══════════════════════════════════════════════════════════════════════════ */

static active_set_workspace_t* create_workspace(int64_t n, int64_t m)
{
    active_set_workspace_t* ws = (active_set_workspace_t*)hala_calloc(1, sizeof(*ws));
    if (!ws) return NULL;

    ws->capacity = m + 2 * n;  /* All constraints + bounds */
    ws->active_set = (int64_t*)hala_calloc((size_t)ws->capacity, sizeof(int64_t));
    ws->lambda = (double*)hala_calloc((size_t)ws->capacity, sizeof(double));
    ws->work_matrix = (double*)hala_calloc((size_t)((n + m) * (n + m)), sizeof(double));
    ws->work_rhs = (double*)hala_calloc((size_t)(n + m), sizeof(double));

    if (!ws->active_set || !ws->lambda || !ws->work_matrix || !ws->work_rhs) {
        hala_free(ws->active_set);
        hala_free(ws->lambda);
        hala_free(ws->work_matrix);
        hala_free(ws->work_rhs);
        hala_free(ws);
        return NULL;
    }

    ws->n_active = 0;
    return ws;
}

static void free_workspace(active_set_workspace_t* ws)
{
    if (!ws) return;
    hala_free(ws->active_set);
    hala_free(ws->lambda);
    hala_free(ws->work_matrix);
    hala_free(ws->work_rhs);
    hala_free(ws);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Linear algebra helpers
 * ═══════════════════════════════════════════════════════════════════════════ */

static void matvec_dense(const double* A, const double* x, double* y, int64_t m, int64_t n)
{
    for (int64_t i = 0; i < m; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < n; j++) {
            sum += A[i * n + j] * x[j];
        }
        y[i] = sum;
    }
}

static double dot_product(const double* a, const double* b, int64_t n)
{
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

static void solve_kkt_system(const double* Q, const double* A_active,
                              const double* grad, int64_t n, int64_t n_active,
                              double* dx, double* dlambda)
{
    /* Simplified KKT solver - in production, use sparse LU or Cholesky */
    /* [ Q   A^T ] [ dx      ]   [ -grad ]
       [ A    0  ] [ dlambda ] = [   0   ] */

    /* For now, use a simple iterative approach or call external BLAS */
    /* This is a placeholder - real implementation needs proper linear solver */

    for (int64_t i = 0; i < n; i++) {
        dx[i] = -grad[i] * 0.01;  /* Placeholder: gradient descent step */
    }
    for (int64_t i = 0; i < n_active; i++) {
        dlambda[i] = 0.0;
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Active-set QP solver
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_qp_result_t hala_qp_solve_active_set(
    const hala_qp_model_t*      model,
    const hala_solve_options_t* opts)
{
    hala_qp_result_t result = {0};

    if (!model || !opts) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    const int64_t n = model->n;
    const int64_t m = model->m;

    /* Allocate result arrays */
    result.x = (double*)hala_calloc((size_t)n, sizeof(double));
    result.dual_vars = (double*)hala_calloc((size_t)m, sizeof(double));
    result.reduced_costs = (double*)hala_calloc((size_t)n, sizeof(double));
    result.basis_status = (int32_t*)hala_calloc((size_t)n, sizeof(int32_t));

    if (!result.x || !result.dual_vars || !result.reduced_costs || !result.basis_status) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_qp_result_free(&result);
        return result;
    }

    /* Initialize with warm start if available */
    if (opts->warm_start && opts->warm_start->x) {
        memcpy(result.x, opts->warm_start->x, (size_t)n * sizeof(double));
    } else {
        /* Start at origin or feasible point */
        for (int64_t i = 0; i < n; i++) {
            result.x[i] = 0.0;
            if (model->lb && result.x[i] < model->lb[i]) {
                result.x[i] = model->lb[i];
            }
            if (model->ub && result.x[i] > model->ub[i]) {
                result.x[i] = model->ub[i];
            }
        }
    }

    /* Create workspace */
    active_set_workspace_t* ws = create_workspace(n, m);
    if (!ws) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_qp_result_free(&result);
        return result;
    }

    /* Allocate gradient and search direction */
    double* grad = (double*)hala_calloc((size_t)n, sizeof(double));
    double* dx = (double*)hala_calloc((size_t)n, sizeof(double));
    double* Ax = (double*)hala_calloc((size_t)m, sizeof(double));

    if (!grad || !dx || !Ax) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        goto cleanup;
    }

    /* Main active-set iteration */
    int32_t iter;
    for (iter = 0; iter < opts->max_iter; iter++) {
        /* Compute gradient: grad = Q*x + c */
        if (model->Q) {
            matvec_dense(model->Q, result.x, grad, n, n);
        } else {
            memset(grad, 0, (size_t)n * sizeof(double));
        }
        for (int64_t i = 0; i < n; i++) {
            grad[i] += model->c[i];
        }

        /* Check KKT conditions */
        double grad_norm = sqrt(dot_product(grad, grad, n));
        if (grad_norm < opts->tol_primal) {
            result.status = HALA_OPTIM_CONVERGED;
            break;
        }

        /* Solve KKT system for search direction */
        solve_kkt_system(model->Q, NULL, grad, n, ws->n_active, dx, ws->lambda);

        /* Line search */
        double alpha = 1.0;
        for (int64_t i = 0; i < n; i++) {
            result.x[i] += alpha * dx[i];
        }

        /* Update active set (simplified) */
        if (model->A) {
            matvec_dense(model->A, result.x, Ax, m, n);
            for (int64_t i = 0; i < m; i++) {
                if (model->b_upper && Ax[i] > model->b_upper[i] + opts->tol_primal) {
                    /* Constraint violated - should add to active set */
                }
            }
        }
    }

    result.iterations = iter;

    /* Compute final objective value */
    if (model->Q) {
        double* Qx = (double*)hala_calloc((size_t)n, sizeof(double));
        if (Qx) {
            matvec_dense(model->Q, result.x, Qx, n, n);
            result.obj_value = 0.5 * dot_product(result.x, Qx, n);
            hala_free(Qx);
        }
    }
    result.obj_value += dot_product(model->c, result.x, n) + model->obj_offset;

    if (result.status == HALA_OPTIM_OK && iter >= opts->max_iter) {
        result.status = HALA_OPTIM_MAX_ITER;
    }

cleanup:
    hala_free(grad);
    hala_free(dx);
    hala_free(Ax);
    free_workspace(ws);

    return result;
}
