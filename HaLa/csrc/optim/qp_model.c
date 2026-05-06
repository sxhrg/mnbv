/**
 * qp_model.c - QP model lifecycle and utility functions
 */

#define HALA_BUILDING
#include "hala_qp.h"
#include <string.h>
#include <math.h>

/* ═══════════════════════════════════════════════════════════════════════════
 * Model lifecycle
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_qp_model_t* hala_qp_model_create(int64_t n, int64_t m)
{
    if (n <= 0 || m < 0) return NULL;

    hala_qp_model_t* model = (hala_qp_model_t*)hala_calloc(1, sizeof(*model));
    if (!model) return NULL;

    model->n = n;
    model->m = m;

    /* Allocate Hessian and cost vector */
    model->Q = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    model->c = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!model->Q || !model->c) goto fail;

    /* Allocate constraint matrix and bounds */
    if (m > 0) {
        model->A = (double*)hala_calloc((size_t)(m * n), sizeof(double));
        model->b_lower = (double*)hala_calloc((size_t)m, sizeof(double));
        model->b_upper = (double*)hala_calloc((size_t)m, sizeof(double));
        model->con_types = (hala_constraint_type_t*)hala_calloc((size_t)m, sizeof(hala_constraint_type_t));

        if (!model->A || !model->b_lower || !model->b_upper || !model->con_types) goto fail;

        /* Initialize bounds to infinity */
        for (int64_t i = 0; i < m; i++) {
            model->b_lower[i] = -INFINITY;
            model->b_upper[i] = INFINITY;
            model->con_types[i] = HALA_CONS_RANGE;
        }
    }

    /* Allocate variable bounds */
    model->lb = (double*)hala_calloc((size_t)n, sizeof(double));
    model->ub = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!model->lb || !model->ub) goto fail;

    for (int64_t i = 0; i < n; i++) {
        model->lb[i] = -INFINITY;
        model->ub[i] = INFINITY;
    }

    model->obj_offset = 0.0;
    return model;

fail:
    hala_qp_model_free(model);
    return NULL;
}

void hala_qp_model_free(hala_qp_model_t* model)
{
    if (!model) return;

    if (model->_pool) {
        hala_arena_destroy(model->_pool);
    } else {
        hala_free(model->Q);
        hala_free(model->c);
        hala_free(model->A);
        hala_free(model->b_lower);
        hala_free(model->b_upper);
        hala_free(model->con_types);
        hala_free(model->lb);
        hala_free(model->ub);
        if (model->Q_sparse) hala_sparse_csr_free(model->Q_sparse);
        if (model->A_sparse) hala_sparse_csr_free(model->A_sparse);
    }

    hala_free(model);
}

hala_status_t hala_qp_model_validate(const hala_qp_model_t* model)
{
    if (!model) return HALA_ERR_INVALID_ARG;
    if (model->n <= 0 || model->m < 0) return HALA_ERR_INVALID_ARG;

    /* Check that either Q or Q_sparse is provided */
    if (!model->Q && !model->Q_sparse) return HALA_ERR_INVALID_ARG;
    if (model->Q && model->Q_sparse) return HALA_ERR_INVALID_ARG;

    /* Check cost vector */
    if (!model->c) return HALA_ERR_INVALID_ARG;

    /* Check constraints if present */
    if (model->m > 0) {
        if (!model->A && !model->A_sparse) return HALA_ERR_INVALID_ARG;
        if (model->A && model->A_sparse) return HALA_ERR_INVALID_ARG;
        if (!model->b_lower || !model->b_upper) return HALA_ERR_INVALID_ARG;
    }

    /* Check for NaN/Inf in data */
    for (int64_t i = 0; i < model->n; i++) {
        if (isnan(model->c[i]) || isinf(model->c[i])) {
            return HALA_ERR_INVALID_ARG;
        }
    }

    /* Check Q is symmetric (simplified check) */
    if (model->Q) {
        for (int64_t i = 0; i < model->n; i++) {
            for (int64_t j = i + 1; j < model->n; j++) {
                double qij = model->Q[i * model->n + j];
                double qji = model->Q[j * model->n + i];
                if (fabs(qij - qji) > 1e-10) {
                    return HALA_ERR_INVALID_ARG;
                }
            }
        }
    }

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Main solver interface
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_qp_result_t hala_qp_solve(
    const hala_qp_model_t*      model,
    const hala_solve_options_t* opts)
{
    hala_qp_result_t result = {0};

    /* Validate model */
    hala_status_t status = hala_qp_model_validate(model);
    if (status != HALA_OK) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    /* Use default options if not provided */
    hala_solve_options_t default_opts;
    if (!opts) {
        default_opts = hala_solve_options_default();
        opts = &default_opts;
    }

    /* Select solver based on options */
    hala_solver_type_t solver = opts->solver;
    if (solver == HALA_SOLVER_AUTO) {
        /* Automatic selection based on problem size and sparsity */
        if (model->n < 1000 && !model->Q_sparse && !model->A_sparse) {
            solver = HALA_SOLVER_ACTIVE_SET;
        } else {
            solver = HALA_SOLVER_INTERIOR_POINT;
        }
    }

    /* Dispatch to appropriate solver */
    switch (solver) {
        case HALA_SOLVER_ACTIVE_SET:
            result = hala_qp_solve_active_set(model, opts);
            break;

        case HALA_SOLVER_INTERIOR_POINT:
            result = hala_qp_solve_interior_point(model, opts);
            break;

        default:
            result.status = HALA_OPTIM_INVALID_MODEL;
            break;
    }

    return result;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Result management
 * ═══════════════════════════════════════════════════════════════════════════ */

void hala_qp_result_free(hala_qp_result_t* result)
{
    if (!result) return;

    if (result->_pool) {
        hala_arena_destroy(result->_pool);
        result->_pool = NULL;
    } else {
        hala_free(result->x);
        hala_free(result->dual_vars);
        hala_free(result->reduced_costs);
        hala_free(result->basis_status);
    }

    hala_solve_log_free(&result->log);

    result->x = NULL;
    result->dual_vars = NULL;
    result->reduced_costs = NULL;
    result->basis_status = NULL;
}
