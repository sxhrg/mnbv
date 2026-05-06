/**
 * lp_model.c - LP model lifecycle and utility functions
 *
 * Implements model creation/destruction, validation, basis management,
 * optimality reporting, and presolve for the HaLa LP solver.
 */

#define HALA_BUILDING
#include "hala_lp.h"

#include <math.h>    /* INFINITY, fabs, isinf */
#include <string.h>  /* memset, memcpy */

/* ═══════════════════════════════════════════════════════════════════════════
 * Internal helpers
 * ═══════════════════════════════════════════════════════════════════════════ */

/* Compute dense row i of A times vector x, length n. */
static double dot_row_dense(const double* A, int64_t i, int64_t n,
                             const double* x)
{
    double s = 0.0;
    const double* row = A + i * n;
    int64_t j;
    for (j = 0; j < n; ++j)
        s += row[j] * x[j];
    return s;
}

/* Compute sparse row i of A_sparse times vector x. */
static double dot_row_sparse(const hala_sparse_csr_t* A, int64_t i,
                              const double* x)
{
    double s = 0.0;
    int64_t k;
    for (k = A->row_ptr[i]; k < A->row_ptr[i + 1]; ++k)
        s += A->values[k] * x[A->col_idx[k]];
    return s;
}

static int hala_lp_is_valid_con_type_local(hala_constraint_type_t type)
{
    return type == HALA_CONS_EQ
        || type == HALA_CONS_LE
        || type == HALA_CONS_GE
        || type == HALA_CONS_RANGE;
}

static int hala_lp_has_nan_local(double value)
{
    return value != value;
}

static int hala_lp_isfinite_bits_local(double value)
{
    uint64_t bits = 0;

    memcpy(&bits, &value, sizeof(bits));
    return (bits & UINT64_C(0x7ff0000000000000)) != UINT64_C(0x7ff0000000000000);
}

static int hala_lp_isinf_bits_local(double value)
{
    uint64_t bits = 0;

    memcpy(&bits, &value, sizeof(bits));
    return (bits & UINT64_C(0x7fffffffffffffff)) == UINT64_C(0x7ff0000000000000);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 1.  hala_lp_model_create
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_lp_model_t* hala_lp_model_create(int64_t n, int64_t m)
{
    int64_t i;
    hala_lp_model_t* model;

    if (n <= 0 || m < 0)
        return NULL;

    model = (hala_lp_model_t*)hala_calloc(1, sizeof(hala_lp_model_t));
    if (!model)
        return NULL;

    model->n = n;
    model->m = m;
    model->sense = 1; /* minimize */

    /* Objective cost vector */
    model->c = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!model->c) goto fail;

    /* Dense constraint matrix */
    if (m > 0) {
        model->A = (double*)hala_calloc((size_t)(m * n), sizeof(double));
        if (!model->A) goto fail;

        model->b_lower = (double*)hala_calloc((size_t)m, sizeof(double));
        if (!model->b_lower) goto fail;

        model->b_upper = (double*)hala_calloc((size_t)m, sizeof(double));
        if (!model->b_upper) goto fail;

        model->con_types = (hala_constraint_type_t*)hala_calloc(
                (size_t)m, sizeof(hala_constraint_type_t));
        if (!model->con_types) goto fail;
    }

    /* Variable bounds: lb = 0, ub = +inf */
    model->lb = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!model->lb) goto fail;

    model->ub = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!model->ub) goto fail;
    for (i = 0; i < n; ++i)
        model->ub[i] = INFINITY;

    return model;

fail:
    hala_free(model->c);
    hala_free(model->A);
    hala_free(model->b_lower);
    hala_free(model->b_upper);
    hala_free(model->con_types);
    hala_free(model->lb);
    hala_free(model->ub);
    hala_free(model);
    return NULL;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 2.  hala_lp_model_create_sparse
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_lp_model_t* hala_lp_model_create_sparse(int64_t n, int64_t m, int64_t nnz)
{
    int64_t i;
    hala_lp_model_t* model;

    if (n <= 0 || m < 0 || nnz < 0)
        return NULL;

    model = (hala_lp_model_t*)hala_calloc(1, sizeof(hala_lp_model_t));
    if (!model)
        return NULL;

    model->n = n;
    model->m = m;
    model->sense = 1; /* minimize */

    /* Objective cost vector */
    model->c = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!model->c) goto fail;

    /* Sparse constraint matrix */
    if (m > 0) {
        model->A_sparse = hala_sparse_csr_create(m, n, nnz);
        if (!model->A_sparse) goto fail;

        model->b_lower = (double*)hala_calloc((size_t)m, sizeof(double));
        if (!model->b_lower) goto fail;

        model->b_upper = (double*)hala_calloc((size_t)m, sizeof(double));
        if (!model->b_upper) goto fail;

        model->con_types = (hala_constraint_type_t*)hala_calloc(
                (size_t)m, sizeof(hala_constraint_type_t));
        if (!model->con_types) goto fail;
    }

    /* Variable bounds: lb = 0, ub = +inf */
    model->lb = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!model->lb) goto fail;

    model->ub = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!model->ub) goto fail;
    for (i = 0; i < n; ++i)
        model->ub[i] = INFINITY;

    return model;

fail:
    hala_free(model->c);
    if (model->A_sparse) hala_sparse_csr_free(model->A_sparse);
    hala_free(model->b_lower);
    hala_free(model->b_upper);
    hala_free(model->con_types);
    hala_free(model->lb);
    hala_free(model->ub);
    hala_free(model);
    return NULL;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 3.  hala_lp_model_free
 * ═══════════════════════════════════════════════════════════════════════════ */

void hala_lp_model_free(hala_lp_model_t* model)
{
    int64_t i;

    if (!model)
        return;

    if (model->_pool) {
        /* All sub-allocations belong to the pool; destroy it in one shot. */
        hala_arena_destroy(model->_pool);
        hala_free(model);
        return;
    }

    /* Free individual arrays */
    hala_free(model->c);
    hala_free(model->A);
    hala_free(model->b_lower);
    hala_free(model->b_upper);
    hala_free(model->con_types);
    hala_free(model->lb);
    hala_free(model->ub);

    if (model->A_sparse)
        hala_sparse_csr_free(model->A_sparse);

    /* Free variable name strings */
    if (model->var_names) {
        for (i = 0; i < model->n; ++i)
            if (model->var_names[i])
                hala_free((void*)model->var_names[i]);
        hala_free((void*)model->var_names);
    }

    /* Free constraint name strings */
    if (model->con_names) {
        for (i = 0; i < model->m; ++i)
            if (model->con_names[i])
                hala_free((void*)model->con_names[i]);
        hala_free((void*)model->con_names);
    }

    hala_free((void*)model->model_name);
    hala_free(model);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 4.  hala_lp_model_validate
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_status_t hala_lp_model_validate(const hala_lp_model_t* model)
{
    int64_t i;
    int64_t j;

    if (!model)
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    if (model->n <= 0)
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    if (model->m < 0)
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    if (!model->c)
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    if (model->sense != 1 && model->sense != -1)
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    if (hala_lp_has_nan_local(model->obj_offset))
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    for (j = 0; j < model->n; ++j) {
        if (hala_lp_has_nan_local(model->c[j]))
            return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
    }

    if (model->m > 0) {
        /* Exactly one of A / A_sparse must be set when constraints exist. */
        if ((model->A != NULL) == (model->A_sparse != NULL))
            return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

        if (!model->b_lower || !model->b_upper || !model->con_types)
            return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

        if (model->A) {
            for (i = 0; i < model->m; ++i) {
                for (j = 0; j < model->n; ++j) {
                    if (hala_lp_has_nan_local(model->A[i * model->n + j]))
                        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                }
            }
        } else {
            if (model->A_sparse->nrows != model->m
                || model->A_sparse->ncols != model->n
                || !model->A_sparse->row_ptr
                || !model->A_sparse->col_idx
                || !model->A_sparse->values)
            {
                return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
            }

            if (model->A_sparse->row_ptr[0] != 0
                || model->A_sparse->row_ptr[model->m] != model->A_sparse->nnz)
            {
                return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
            }

            for (i = 0; i < model->m; ++i) {
                if (model->A_sparse->row_ptr[i] > model->A_sparse->row_ptr[i + 1])
                    return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
            }

            for (j = 0; j < model->A_sparse->nnz; ++j) {
                if (model->A_sparse->col_idx[j] < 0
                    || model->A_sparse->col_idx[j] >= model->n
                    || hala_lp_has_nan_local(model->A_sparse->values[j]))
                {
                    return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                }
            }
        }

        for (i = 0; i < model->m; ++i) {
            double bl = model->b_lower[i];
            double bu = model->b_upper[i];
            hala_constraint_type_t type = model->con_types[i];

            if (!hala_lp_is_valid_con_type_local(type)
                || hala_lp_has_nan_local(bl)
                || hala_lp_has_nan_local(bu))
            {
                return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
            }

            switch (type) {
                case HALA_CONS_EQ:
                    if (!hala_lp_isfinite_bits_local(bl)
                        && !hala_lp_isfinite_bits_local(bu))
                        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                    if (hala_lp_isfinite_bits_local(bl)
                        && hala_lp_isfinite_bits_local(bu)
                        && fabs(bl - bu) > 1e-12)
                        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                    break;
                case HALA_CONS_LE:
                    if (!hala_lp_isfinite_bits_local(bu))
                        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                    break;
                case HALA_CONS_GE:
                    if (!hala_lp_isfinite_bits_local(bl))
                        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                    break;
                case HALA_CONS_RANGE:
                    if (!hala_lp_isfinite_bits_local(bl)
                        || !hala_lp_isfinite_bits_local(bu))
                        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
                    if (bl > bu)
                        return (hala_status_t)HALA_OPTIM_INFEASIBLE;
                    break;
            }
        }
    } else if (model->A != NULL || model->A_sparse != NULL) {
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;
    }

    /* Check lb[i] <= ub[i] for all variables */
    for (i = 0; i < model->n; ++i) {
        double lb = model->lb ? model->lb[i] : 0.0;
        double ub = model->ub ? model->ub[i] : INFINITY;

        if (hala_lp_has_nan_local(lb) || hala_lp_has_nan_local(ub))
            return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

        if (lb > ub)
            return (hala_status_t)HALA_OPTIM_INFEASIBLE;
    }

    return (hala_status_t)HALA_OPTIM_OK;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 5.  hala_lp_result_free
 * ═══════════════════════════════════════════════════════════════════════════ */

void hala_lp_result_free(hala_lp_result_t* result)
{
    if (!result)
        return;

    /* Free the base solve result (handles _pool or individual fields) */
    hala_solve_result_free(&result->base);

    /* Free basis arrays */
    hala_lp_basis_free(&result->basis);

    /* Free LP-specific arrays */
    hala_free(result->row_activity);
    result->row_activity = NULL;

    hala_free(result->ranges_obj);
    result->ranges_obj = NULL;

    hala_free(result->ranges_rhs);
    result->ranges_rhs = NULL;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 6.  hala_lp_basis_create
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_lp_basis_t hala_lp_basis_create(int64_t n, int64_t m)
{
    hala_lp_basis_t basis;
    memset(&basis, 0, sizeof(basis));

    if (n <= 0 || m < 0)
        return basis;

    basis.n = n;
    basis.m = m;

    basis.var_status = (hala_basis_status_t*)hala_calloc(
            (size_t)n, sizeof(hala_basis_status_t));
    if (!basis.var_status) goto fail;

    if (m > 0) {
        basis.con_status = (hala_basis_status_t*)hala_calloc(
                (size_t)m, sizeof(hala_basis_status_t));
        if (!basis.con_status) goto fail;

        basis.basic_vars = (int64_t*)hala_calloc((size_t)m, sizeof(int64_t));
        if (!basis.basic_vars) goto fail;
    }

    basis.valid = 0;
    return basis;

fail:
    hala_free(basis.var_status);
    hala_free(basis.con_status);
    hala_free(basis.basic_vars);
    memset(&basis, 0, sizeof(basis));
    return basis;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 7.  hala_lp_basis_free
 * ═══════════════════════════════════════════════════════════════════════════ */

void hala_lp_basis_free(hala_lp_basis_t* basis)
{
    if (!basis)
        return;

    hala_free(basis->var_status);
    basis->var_status = NULL;

    hala_free(basis->con_status);
    basis->con_status = NULL;

    hala_free(basis->basic_vars);
    basis->basic_vars = NULL;

    basis->valid = 0;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 8.  hala_lp_compute_optimality_report
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_lp_optimality_report_t hala_lp_compute_optimality_report(
        const hala_lp_model_t*  model,
        const hala_lp_result_t* result)
{
    hala_lp_optimality_report_t rep;
    int64_t i, j;
    double ax_i, viol, rc, cs, dual_obj;
    const double* x;
    const double* y;   /* dual variables / multipliers */
    const double* rc_vec; /* reduced costs */

    memset(&rep, 0, sizeof(rep));
    rep.primal_violation_idx = -1;
    rep.dual_violation_idx   = -1;

    if (!model || !result)
        return rep;

    x      = result->base.x;
    y      = result->base.dual_vars;
    rc_vec = result->base.reduced_costs;

    if (!x)
        return rep;

    /* ── Primal feasibility: check b_lower <= Ax <= b_upper ── */
    for (i = 0; i < model->m; ++i) {
        if (model->A)
            ax_i = dot_row_dense(model->A, i, model->n, x);
        else if (model->A_sparse)
            ax_i = dot_row_sparse(model->A_sparse, i, x);
        else
            ax_i = 0.0;

        viol = 0.0;
        if (model->b_lower && ax_i < model->b_lower[i] - 1e-10)
            viol = model->b_lower[i] - ax_i;
        if (model->b_upper && ax_i > model->b_upper[i] + 1e-10) {
            double v2 = ax_i - model->b_upper[i];
            if (v2 > viol) viol = v2;
        }

        if (viol > 0.0) {
            rep.n_primal_violations++;
            rep.sum_primal_violations += viol;
            if (viol > rep.max_primal_violation) {
                rep.max_primal_violation  = viol;
                rep.primal_violation_idx  = i;
            }
        }
    }

    /* ── Dual feasibility: check reduced costs for non-basic variables ── */
    if (rc_vec) {
        for (j = 0; j < model->n; ++j) {
            rc = rc_vec[j];
            /* For minimization: non-basic at lower bound -> rc >= 0
             *                   non-basic at upper bound -> rc <= 0 */
            viol = 0.0;
            if (result->basis.var_status) {
                hala_basis_status_t st = result->basis.var_status[j];
                if (st == HALA_BASIS_AT_LOWER && rc < -1e-10)
                    viol = -rc;
                else if (st == HALA_BASIS_AT_UPPER && rc > 1e-10)
                    viol = rc;
            } else {
                /* Without basis info, flag any large |rc| for non-basic */
                if (fabs(rc) > 1e-10)
                    viol = fabs(rc);
            }

            if (viol > 0.0) {
                rep.n_dual_violations++;
                rep.sum_dual_violations += viol;
                if (viol > rep.max_dual_violation) {
                    rep.max_dual_violation = viol;
                    rep.dual_violation_idx = j;
                }
            }
        }
    }

    /* ── Complementary slackness: x_j * rc_j = 0 and s_i * y_i = 0 ── */
    if (rc_vec) {
        for (j = 0; j < model->n; ++j) {
            cs = fabs(x[j] * rc_vec[j]);
            rep.sum_comp_slack += cs;
            if (cs > rep.max_comp_slack)
                rep.max_comp_slack = cs;
        }
    }
    if (y && result->base.slack) {
        for (i = 0; i < model->m; ++i) {
            cs = fabs(result->base.slack[i] * y[i]);
            rep.sum_comp_slack += cs;
            if (cs > rep.max_comp_slack)
                rep.max_comp_slack = cs;
        }
    }

    /* ── Primal objective: c^T x + obj_offset ── */
    rep.primal_obj = model->obj_offset;
    for (j = 0; j < model->n; ++j)
        rep.primal_obj += model->c[j] * x[j];

    /* ── Dual objective: b^T y (using b_lower for GE/EQ, b_upper for LE) ── */
    dual_obj = 0.0;
    if (y) {
        for (i = 0; i < model->m; ++i) {
            if (!model->con_types) {
                if (model->b_lower) dual_obj += model->b_lower[i] * y[i];
            } else {
                switch (model->con_types[i]) {
                    case HALA_CONS_EQ:
                    case HALA_CONS_GE:
                        if (model->b_lower)
                            dual_obj += model->b_lower[i] * y[i];
                        break;
                    case HALA_CONS_LE:
                        if (model->b_upper) dual_obj += model->b_upper[i] * y[i];
                        break;
                    case HALA_CONS_RANGE:
                        /* Use whichever bound is active based on sign of y[i] */
                        if (y[i] >= 0.0) {
                            if (model->b_lower) dual_obj += model->b_lower[i] * y[i];
                        } else {
                            if (model->b_upper) dual_obj += model->b_upper[i] * y[i];
                        }
                        break;
                }
            }
        }
    }
    rep.dual_obj = dual_obj;
    if (!y && rep.n_dual_violations == 0)
        rep.dual_obj = rep.primal_obj;

    /* ── Duality gap ── */
    rep.duality_gap  = fabs(rep.primal_obj - rep.dual_obj);
    rep.relative_gap = rep.duality_gap / (1.0 + fabs(rep.primal_obj));

    /* Basis quality fields are left at 0 (populated by solver internals) */

    return rep;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 9.  hala_lp_presolve_opts_default
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_lp_presolve_opts_t hala_lp_presolve_opts_default(void)
{
    hala_lp_presolve_opts_t opts;
    opts.enabled              = 1;
    opts.max_rounds           = 10;
    opts.remove_fixed         = 1;
    opts.remove_redundant     = 1;
    opts.bound_tightening     = 1;
    opts.coefficient_reduction= 1;
    opts.dual_fixing          = 1;
    return opts;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 10.  hala_lp_presolve
 * ═══════════════════════════════════════════════════════════════════════════ */

/*
 * Dense-only presolve.  Sparse models are passed through unchanged for now
 * (a full sparse presolve requires additional infrastructure).
 *
 * Reductions implemented:
 *   a. Fixed-variable substitution  (lb[j] == ub[j])
 *   b. Empty-row removal            (all A[i,j] == 0)
 *   c. Bound tightening             (single-variable rows)
 *   d. Infeasibility detection      (lb[j] > ub[j] or contradictory bounds)
 */
hala_status_t hala_lp_presolve(hala_lp_model_t*              model,
                                const hala_lp_presolve_opts_t* opts)
{
    int32_t round, changed;
    int64_t i, j;
    int32_t max_rounds;

    if (!model || !opts)
        return (hala_status_t)HALA_OPTIM_INVALID_MODEL;

    if (!opts->enabled)
        return (hala_status_t)HALA_OPTIM_OK;

    /* Only dense models are handled; sparse pass-through */
    if (!model->A)
        return (hala_status_t)HALA_OPTIM_OK;

    max_rounds = (opts->max_rounds > 0) ? opts->max_rounds : 10;

    for (round = 0; round < max_rounds; ++round) {
        changed = 0;

        /* ── (d) Infeasibility: lb > ub ── */
        if (model->lb && model->ub) {
            for (j = 0; j < model->n; ++j) {
                if (model->lb[j] > model->ub[j] + 1e-12)
                    return (hala_status_t)HALA_OPTIM_INFEASIBLE;
            }
        }

        /* ── (a) Fixed-variable substitution ── */
        if (opts->remove_fixed && model->lb && model->ub && model->m > 0) {
            for (j = 0; j < model->n; ++j) {
                double val = model->lb[j];
                if (fabs(model->ub[j] - val) < 1e-12) {
                    /* x[j] is fixed to val; substitute into every constraint */
                    for (i = 0; i < model->m; ++i) {
                        double aij = model->A[i * model->n + j];
                        if (aij == 0.0) continue;
                        /* Adjust RHS: b_lower[i] -= aij*val, b_upper[i] -= aij*val */
                        if (model->b_lower) model->b_lower[i] -= aij * val;
                        if (model->b_upper) model->b_upper[i] -= aij * val;
                        /* Zero out the column entry */
                        model->A[i * model->n + j] = 0.0;
                        changed = 1;
                    }
                    /* Also zero the objective contribution */
                    model->obj_offset += model->c[j] * val;
                    model->c[j] = 0.0;
                }
            }
        }

        /* ── (b) Empty-row removal ── */
        if (opts->remove_redundant && model->m > 0) {
            for (i = 0; i < model->m; ++i) {
                int32_t all_zero = 1;
                for (j = 0; j < model->n; ++j) {
                    if (model->A[i * model->n + j] != 0.0) {
                        all_zero = 0;
                        break;
                    }
                }
                if (all_zero) {
                    /* Check feasibility of the empty row */
                    double bl = model->b_lower ? model->b_lower[i] : -INFINITY;
                    double bu = model->b_upper ? model->b_upper[i] :  INFINITY;
                    /* 0 must satisfy bl <= 0 <= bu */
                    if (bl > 1e-12 || bu < -1e-12)
                        return (hala_status_t)HALA_OPTIM_INFEASIBLE;

                    /* Remove row i by shifting remaining rows up */
                    if (i < model->m - 1) {
                        int64_t rows_after = model->m - 1 - i;
                        memmove(model->A + i * model->n,
                                model->A + (i + 1) * model->n,
                                (size_t)(rows_after * model->n) * sizeof(double));
                        if (model->b_lower)
                            memmove(model->b_lower + i, model->b_lower + i + 1,
                                    (size_t)rows_after * sizeof(double));
                        if (model->b_upper)
                            memmove(model->b_upper + i, model->b_upper + i + 1,
                                    (size_t)rows_after * sizeof(double));
                        if (model->con_types)
                            memmove(model->con_types + i, model->con_types + i + 1,
                                    (size_t)rows_after * sizeof(hala_constraint_type_t));
                    }
                    model->m--;
                    i--; /* re-check this index */
                    changed = 1;
                }
            }
        }

        /* ── (c) Bound tightening via single-variable rows ── */
        if (opts->bound_tightening && model->lb && model->ub && model->m > 0) {
            for (i = 0; i < model->m; ++i) {
                /* Count non-zeros in row i */
                int64_t nz_count = 0;
                int64_t nz_col   = -1;
                double  nz_val   = 0.0;
                for (j = 0; j < model->n; ++j) {
                    double aij = model->A[i * model->n + j];
                    if (aij != 0.0) {
                        nz_count++;
                        nz_col = j;
                        nz_val = aij;
                        if (nz_count > 1) break;
                    }
                }
                if (nz_count != 1) continue;

                /* Row i: nz_val * x[nz_col] in [b_lower[i], b_upper[i]] */
                double bl = model->b_lower ? model->b_lower[i] : -INFINITY;
                double bu = model->b_upper ? model->b_upper[i] :  INFINITY;
                double new_lb, new_ub;

                if (nz_val > 0.0) {
                    new_lb = bl / nz_val;
                    new_ub = bu / nz_val;
                } else {
                    new_lb = bu / nz_val;
                    new_ub = bl / nz_val;
                }

                /* Tighten */
                if (new_lb > model->lb[nz_col] + 1e-12) {
                    model->lb[nz_col] = new_lb;
                    changed = 1;
                }
                if (new_ub < model->ub[nz_col] - 1e-12) {
                    model->ub[nz_col] = new_ub;
                    changed = 1;
                }

                /* Detect infeasibility after tightening */
                if (model->lb[nz_col] > model->ub[nz_col] + 1e-12)
                    return (hala_status_t)HALA_OPTIM_INFEASIBLE;
            }
        }

        if (!changed)
            break;
    }

    return (hala_status_t)HALA_OPTIM_OK;
}
