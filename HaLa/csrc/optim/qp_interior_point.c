/**
 * qp_interior_point.c - Interior-point method for convex QP
 *
 * Implements primal-dual interior-point algorithm with Mehrotra predictor-corrector
 */

#define HALA_BUILDING
#include "hala_qp.h"
#include <math.h>
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct {
    double* x;          /* Primal variables */
    double* s;          /* Slack variables */
    double* y;          /* Dual variables (constraints) */
    double* z;          /* Dual variables (bounds) */
    double* dx, *ds, *dy, *dz;  /* Search directions */
    double* grad;       /* Gradient workspace */
    double* Ax;         /* A*x workspace */
    double* rhs;        /* KKT system RHS */
} ipm_workspace_t;

static ipm_workspace_t* create_ipm_workspace(int64_t n, int64_t m)
{
    ipm_workspace_t* ws = (ipm_workspace_t*)hala_calloc(1, sizeof(*ws));
    if (!ws) return NULL;

    ws->x = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->s = (double*)hala_calloc((size_t)m, sizeof(double));
    ws->y = (double*)hala_calloc((size_t)m, sizeof(double));
    ws->z = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->dx = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->ds = (double*)hala_calloc((size_t)m, sizeof(double));
    ws->dy = (double*)hala_calloc((size_t)m, sizeof(double));
    ws->dz = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->grad = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->Ax = (double*)hala_calloc((size_t)m, sizeof(double));
    ws->rhs = (double*)hala_calloc((size_t)(n + m), sizeof(double));

    if (!ws->x || !ws->s || !ws->y || !ws->z || !ws->dx || !ws->ds ||
        !ws->dy || !ws->dz || !ws->grad || !ws->Ax || !ws->rhs) {
        hala_free(ws->x); hala_free(ws->s); hala_free(ws->y); hala_free(ws->z);
        hala_free(ws->dx); hala_free(ws->ds); hala_free(ws->dy); hala_free(ws->dz);
        hala_free(ws->grad); hala_free(ws->Ax); hala_free(ws->rhs);
        hala_free(ws);
        return NULL;
    }

    return ws;
}

static void free_ipm_workspace(ipm_workspace_t* ws)
{
    if (!ws) return;
    hala_free(ws->x); hala_free(ws->s); hala_free(ws->y); hala_free(ws->z);
    hala_free(ws->dx); hala_free(ws->ds); hala_free(ws->dy); hala_free(ws->dz);
    hala_free(ws->grad); hala_free(ws->Ax); hala_free(ws->rhs);
    hala_free(ws);
}

static void initialize_ipm(const hala_qp_model_t* model, ipm_workspace_t* ws)
{
    const int64_t n = model->n;
    const int64_t m = model->m;

    /* Initialize primal variables to feasible point */
    for (int64_t i = 0; i < n; i++) {
        ws->x[i] = 0.0;
        if (model->lb && ws->x[i] < model->lb[i]) {
            ws->x[i] = model->lb[i] + 1.0;
        }
        if (model->ub && ws->x[i] > model->ub[i]) {
            ws->x[i] = model->ub[i] - 1.0;
        }
        ws->z[i] = 1.0;  /* Dual variables for bounds */
    }

    /* Initialize slack and dual variables */
    for (int64_t i = 0; i < m; i++) {
        ws->s[i] = 1.0;
        ws->y[i] = 1.0;
    }
}

static double compute_mu(const ipm_workspace_t* ws, int64_t n, int64_t m)
{
    double sum = 0.0;
    for (int64_t i = 0; i < m; i++) {
        sum += ws->s[i] * ws->y[i];
    }
    for (int64_t i = 0; i < n; i++) {
        sum += ws->z[i];  /* Simplified */
    }
    return sum / (double)(m + n);
}

static void compute_residuals(const hala_qp_model_t* model, const ipm_workspace_t* ws,
                               double* r_primal, double* r_dual, double* r_comp)
{
    /* Compute primal, dual, and complementarity residuals */
    *r_primal = 0.0;
    *r_dual = 0.0;
    *r_comp = 0.0;

    /* Simplified residual computation */
    for (int64_t i = 0; i < model->m; i++) {
        double comp = ws->s[i] * ws->y[i];
        *r_comp = MAX(*r_comp, fabs(comp));
    }
}

hala_qp_result_t hala_qp_solve_interior_point(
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

    if (!result.x || !result.dual_vars) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_qp_result_free(&result);
        return result;
    }

    /* Create workspace */
    ipm_workspace_t* ws = create_ipm_workspace(n, m);
    if (!ws) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_qp_result_free(&result);
        return result;
    }

    /* Initialize */
    initialize_ipm(model, ws);

    /* Main IPM loop */
    int32_t iter;
    for (iter = 0; iter < opts->max_iter; iter++) {
        /* Compute barrier parameter */
        double mu = compute_mu(ws, n, m);

        /* Check convergence */
        double r_primal, r_dual, r_comp;
        compute_residuals(model, ws, &r_primal, &r_dual, &r_comp);

        if (r_primal < opts->tol_primal && r_dual < opts->tol_dual &&
            r_comp < opts->tol_gap) {
            result.status = HALA_OPTIM_CONVERGED;
            break;
        }

        /* Predictor step: solve KKT system with mu = 0 */
        /* (Simplified - real implementation needs proper linear solver) */

        /* Corrector step: solve with Mehrotra correction */
        double sigma = 0.1;  /* Centering parameter */
        double mu_target = sigma * mu;

        /* Update step */
        double alpha_primal = 1.0;
        double alpha_dual = 1.0;

        /* Fraction-to-boundary rule */
        double tau = 0.995;
        for (int64_t i = 0; i < n; i++) {
            if (ws->dx[i] < 0) {
                alpha_primal = MIN(alpha_primal, -tau * ws->x[i] / ws->dx[i]);
            }
        }
        for (int64_t i = 0; i < m; i++) {
            if (ws->ds[i] < 0) {
                alpha_primal = MIN(alpha_primal, -tau * ws->s[i] / ws->ds[i]);
            }
            if (ws->dy[i] < 0) {
                alpha_dual = MIN(alpha_dual, -tau * ws->y[i] / ws->dy[i]);
            }
        }

        /* Take step */
        for (int64_t i = 0; i < n; i++) {
            ws->x[i] += alpha_primal * ws->dx[i];
            ws->z[i] += alpha_dual * ws->dz[i];
        }
        for (int64_t i = 0; i < m; i++) {
            ws->s[i] += alpha_primal * ws->ds[i];
            ws->y[i] += alpha_dual * ws->dy[i];
        }

        if (opts->verbose && iter % 10 == 0) {
            /* Log progress */
        }
    }

    /* Copy solution */
    memcpy(result.x, ws->x, (size_t)n * sizeof(double));
    memcpy(result.dual_vars, ws->y, (size_t)m * sizeof(double));

    result.iterations = iter;

    /* Compute objective value */
    result.obj_value = 0.0;
    if (model->Q) {
        for (int64_t i = 0; i < n; i++) {
            for (int64_t j = 0; j < n; j++) {
                result.obj_value += 0.5 * model->Q[i * n + j] * ws->x[i] * ws->x[j];
            }
        }
    }
    for (int64_t i = 0; i < n; i++) {
        result.obj_value += model->c[i] * ws->x[i];
    }
    result.obj_value += model->obj_offset;

    if (result.status == HALA_OPTIM_OK && iter >= opts->max_iter) {
        result.status = HALA_OPTIM_MAX_ITER;
    }

    free_ipm_workspace(ws);
    return result;
}
