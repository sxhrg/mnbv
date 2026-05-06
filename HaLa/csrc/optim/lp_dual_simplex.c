/**
 * lp_dual_simplex.c - Full-tableau LP solver
 *
 * The frozen LP surface still routes through hala_lp_solve_dual_simplex(),
 * but the internal implementation uses a primal-feasible two-phase tableau
 * simplex. This matches the current Python frozen workflow more closely than
 * the previous dual-only loop while preserving the public ABI and result
 * objects consumed by the Python and Rust surfaces.
 *
 * Algorithm:
 *   1. Convert the general-form LP to equality form with slacks/artificials
 *   2. Build a primal-feasible starting basis (slacks or artificials)
 *   3. Run phase I to drive artificial variables to zero
 *   4. Restore the original objective and run phase II primal simplex
 *   5. Extract solution, basis, row activities, and optimality metrics
 */

#define HALA_BUILDING
#include "hala_lp.h"

#include <string.h>
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <time.h>

/* =========================================================================
 * Constants
 * ========================================================================= */

#define DS_PIVOT_TOL      1.0e-10
#define DS_FEAS_TOL       1.0e-8
#define DS_DUAL_TOL       1.0e-8
#define DS_DEFAULT_ITER   10000

#define DS_ROW_MODEL_UPPER  1
#define DS_ROW_MODEL_LOWER  2
#define DS_ROW_VAR_UPPER    3

/* =========================================================================
 * Internal tableau
 *
 * Layout: (m+1) rows x (n+1) cols, row-major.
 *   Rows 0..m-1  : constraint rows
 *   Row  m       : objective row (reduced costs)
 *   Col  n       : RHS (b-bar)
 *
 * tab[row*(n+1) + col]
 * ========================================================================= */

typedef struct {
    int64_t  m;
    int64_t  n;
    int64_t  n_orig;
    int64_t  m_orig;
    double*  tab;
    int64_t* basis;
    int32_t* is_art;
    int32_t* row_kind;
    int64_t* row_source;
    int64_t* row_dual_col;
    double*  row_dual_scale;
    double*  var_shift;
    double*  var_sign;
} ds_tab_t;

static inline double* TAB(ds_tab_t* t, int64_t r, int64_t c)
{
    return &t->tab[r * (t->n + 1) + c];
}

static ds_tab_t* tab_create(int64_t m, int64_t n, int64_t n_orig, int64_t m_orig)
{
    ds_tab_t* t = (ds_tab_t*)hala_calloc(1, sizeof(ds_tab_t));
    if (!t) return NULL;
    t->m      = m;
    t->n      = n;
    t->n_orig = n_orig;
    t->m_orig = m_orig;
    t->tab    = (double*)hala_calloc((size_t)((m + 1) * (n + 1)), sizeof(double));
    t->basis  = (int64_t*)hala_calloc((size_t)m, sizeof(int64_t));
    t->is_art = (int32_t*)hala_calloc((size_t)n, sizeof(int32_t));
    t->row_kind = (int32_t*)hala_calloc((size_t)m, sizeof(int32_t));
    t->row_source = (int64_t*)hala_alloc((size_t)m * sizeof(int64_t));
    t->row_dual_col = (int64_t*)hala_alloc((size_t)m * sizeof(int64_t));
    t->row_dual_scale = (double*)hala_calloc((size_t)m, sizeof(double));
    t->var_shift = (double*)hala_calloc((size_t)n_orig, sizeof(double));
    t->var_sign = (double*)hala_calloc((size_t)n_orig, sizeof(double));
    if (!t->tab || !t->basis || !t->is_art || !t->row_kind
        || !t->row_source || !t->row_dual_col || !t->row_dual_scale
        || !t->var_shift || !t->var_sign)
    {
        hala_free(t->tab);
        hala_free(t->basis);
        hala_free(t->is_art);
        hala_free(t->row_kind);
        hala_free(t->row_source);
        hala_free(t->row_dual_col);
        hala_free(t->row_dual_scale);
        hala_free(t->var_shift);
        hala_free(t->var_sign);
        hala_free(t);
        return NULL;
    }

    for (int64_t i = 0; i < m; ++i) {
        t->row_source[i] = -1;
        t->row_dual_col[i] = -1;
    }

    return t;
}

static void tab_free(ds_tab_t* t)
{
    if (!t) return;
    hala_free(t->tab);
    hala_free(t->basis);
    hala_free(t->is_art);
    hala_free(t->row_kind);
    hala_free(t->row_source);
    hala_free(t->row_dual_col);
    hala_free(t->row_dual_scale);
    hala_free(t->var_shift);
    hala_free(t->var_sign);
    hala_free(t);
}

static void hala_lp_ds_log_move_local(hala_solve_log_t* dst,
                                      hala_solve_log_t* src)
{
    if (!dst || !src)
        return;

    *dst = *src;
    src->entries = NULL;
    src->count = 0;
    src->capacity = 0;
}

static void hala_lp_ds_log_append_state_local(hala_solve_log_t* log,
                                              const ds_tab_t*    t,
                                              int32_t            iteration,
                                              double             sense,
                                              double             obj_offset,
                                              double             elapsed_sec)
{
    hala_solve_log_entry_t entry;
    int64_t i;
    int64_t j;

    if (!log || !t || !log->entries)
        return;

    memset(&entry, 0, sizeof(entry));
    entry.iteration = iteration;
    entry.primal_obj = sense * (-t->tab[t->m * (t->n + 1) + t->n]) + obj_offset;
    entry.dual_obj = entry.primal_obj;
    entry.elapsed_sec = elapsed_sec;

    for (i = 0; i < t->m; ++i) {
        double rhs = t->tab[i * (t->n + 1) + t->n];
        if (rhs < 0.0)
            entry.primal_infeas += -rhs;
    }

    for (j = 0; j < t->n_orig; ++j) {
        double rc = t->tab[t->m * (t->n + 1) + j];
        if (rc < 0.0)
            entry.dual_infeas += -rc;
    }

    entry.gap = entry.primal_infeas + entry.dual_infeas;
    (void)hala_solve_log_append(log, &entry);
}

static double ds_model_coeff(const hala_lp_model_t* model,
                             int64_t                row,
                             int64_t                col)
{
    if (model->A)
        return model->A[row * model->n + col];

    if (model->A_sparse) {
        int64_t k;
        for (k = model->A_sparse->row_ptr[row];
             k < model->A_sparse->row_ptr[row + 1];
             ++k)
        {
            if (model->A_sparse->col_idx[k] == col)
                return model->A_sparse->values[k];
        }
    }

    return 0.0;
}

static double ds_var_lower_bound(const hala_lp_model_t* model, int64_t col)
{
    return model->lb ? model->lb[col] : 0.0;
}

static double ds_var_upper_bound(const hala_lp_model_t* model, int64_t col)
{
    return model->ub ? model->ub[col] : INFINITY;
}

static double ds_model_row_rhs_shift(const hala_lp_model_t* model,
                                     const ds_tab_t*        t,
                                     int64_t                row)
{
    double rhs_shift = 0.0;

    for (int64_t j = 0; j < model->n; ++j)
        rhs_shift += ds_model_coeff(model, row, j) * t->var_shift[j];

    return rhs_shift;
}

static double ds_model_row_transformed_coeff(const hala_lp_model_t* model,
                                             const ds_tab_t*        t,
                                             int64_t                row,
                                             int64_t                col)
{
    return ds_model_coeff(model, row, col) * t->var_sign[col];
}

static void ds_canonicalize_row(hala_constraint_type_t  sense,
                                double                  rhs,
                                hala_constraint_type_t* canonical_sense,
                                double*                 canonical_rhs,
                                double*                 coeff_scale)
{
    hala_constraint_type_t local_sense = sense;
    double                 local_rhs = rhs;
    double                 local_scale = 1.0;

    if (local_rhs < 0.0) {
        local_rhs = -local_rhs;
        local_scale = -1.0;

        if (local_sense == HALA_CONS_LE)
            local_sense = HALA_CONS_GE;
        else if (local_sense == HALA_CONS_GE)
            local_sense = HALA_CONS_LE;
    }

    if (canonical_sense)
        *canonical_sense = local_sense;
    if (canonical_rhs)
        *canonical_rhs = local_rhs;
    if (coeff_scale)
        *coeff_scale = local_scale;
}

static int32_t ds_row_needs_artificial(hala_constraint_type_t sense, double rhs)
{
    hala_constraint_type_t canonical_sense = sense;

    ds_canonicalize_row(sense, rhs, &canonical_sense, NULL, NULL);
    return canonical_sense == HALA_CONS_EQ || canonical_sense == HALA_CONS_GE;
}

static void ds_fill_tableau_row(ds_tab_t*                t,
                                int64_t                  tab_row,
                                const hala_lp_model_t*   model,
                                hala_constraint_type_t   sense,
                                double                   rhs,
                                int32_t                  row_kind,
                                int64_t                  row_source,
                                int32_t                  is_var_bound_row,
                                int64_t                  art_base,
                                int64_t*                 art_idx)
{
    hala_constraint_type_t canonical_sense = sense;
    double canonical_rhs = rhs;
    double coeff_scale = 1.0;
    int64_t slack_col = t->n_orig + tab_row;

    ds_canonicalize_row(sense,
                        rhs,
                        &canonical_sense,
                        &canonical_rhs,
                        &coeff_scale);

    if (is_var_bound_row) {
        *TAB(t, tab_row, row_source) = coeff_scale;
    } else {
        for (int64_t j = 0; j < t->n_orig; ++j)
            *TAB(t, tab_row, j) = coeff_scale
                                  * ds_model_row_transformed_coeff(model, t, row_source, j);
    }

    *TAB(t, tab_row, t->n) = canonical_rhs;
    t->row_kind[tab_row] = row_kind;
    t->row_source[tab_row] = row_source;
    t->row_dual_col[tab_row] = -1;
    t->row_dual_scale[tab_row] = 0.0;

    if (canonical_sense == HALA_CONS_EQ) {
        int64_t acol = art_base + (*art_idx)++;
        t->is_art[acol] = 1;
        *TAB(t, tab_row, acol) = 1.0;
        t->basis[tab_row] = acol;
        t->row_dual_col[tab_row] = acol;
        t->row_dual_scale[tab_row] = -coeff_scale;
        return;
    }

    if (canonical_sense == HALA_CONS_LE) {
        *TAB(t, tab_row, slack_col) = 1.0;
        t->basis[tab_row] = slack_col;
        if (row_kind == DS_ROW_MODEL_UPPER) {
            t->row_dual_col[tab_row] = slack_col;
            t->row_dual_scale[tab_row] = -1.0;
        } else if (row_kind == DS_ROW_MODEL_LOWER) {
            t->row_dual_col[tab_row] = slack_col;
            t->row_dual_scale[tab_row] = 1.0;
        }
        return;
    }

    {
        int64_t acol = art_base + (*art_idx)++;
        t->is_art[acol] = 1;
        *TAB(t, tab_row, slack_col) = -1.0;
        *TAB(t, tab_row, acol) = 1.0;
        t->basis[tab_row] = acol;
        if (row_kind == DS_ROW_MODEL_UPPER) {
            t->row_dual_col[tab_row] = slack_col;
            t->row_dual_scale[tab_row] = -1.0;
        } else if (row_kind == DS_ROW_MODEL_LOWER) {
            t->row_dual_col[tab_row] = slack_col;
            t->row_dual_scale[tab_row] = 1.0;
        }
    }
}

/* =========================================================================
 * Pivot operation
 * ========================================================================= */

static void tab_pivot(ds_tab_t* t, int64_t prow, int64_t pcol)
{
    int64_t m  = t->m;
    int64_t n  = t->n;
    double  pv = *TAB(t, prow, pcol);

    /* Normalise pivot row */
    for (int64_t j = 0; j <= n; j++)
        *TAB(t, prow, j) /= pv;

    /* Eliminate column in all other rows including objective row */
    for (int64_t i = 0; i <= m; i++) {
        if (i == prow) continue;
        double f = *TAB(t, i, pcol);
        if (f == 0.0) continue;
        for (int64_t j = 0; j <= n; j++)
            *TAB(t, i, j) -= f * *TAB(t, prow, j);
    }

    t->basis[prow] = pcol;
}

/* =========================================================================
 * Objective helpers and primal simplex pivot selection
 * ========================================================================= */

static void tab_reset_objective(ds_tab_t* t)
{
    memset(TAB(t, t->m, 0), 0, (size_t)(t->n + 1) * sizeof(double));
}

static void tab_eliminate_basic_costs(ds_tab_t* t)
{
    int64_t obj_row = t->m;

    for (int64_t i = 0; i < t->m; ++i) {
        int64_t bj       = t->basis[i];
        double  obj_coef = *TAB(t, obj_row, bj);

        if (fabs(obj_coef) < DS_PIVOT_TOL)
            continue;

        for (int64_t j = 0; j <= t->n; ++j)
            *TAB(t, obj_row, j) -= obj_coef * *TAB(t, i, j);
    }
}

static void tab_set_phase1_objective(ds_tab_t* t)
{
    tab_reset_objective(t);

    for (int64_t j = 0; j < t->n; ++j) {
        if (t->is_art[j])
            *TAB(t, t->m, j) = 1.0;
    }

    tab_eliminate_basic_costs(t);
}

static void tab_set_phase2_objective(ds_tab_t*            t,
                                     const hala_lp_model_t* model,
                                     double                 sense)
{
    tab_reset_objective(t);

    for (int64_t j = 0; j < t->n_orig; ++j) {
        double cj = model->c ? model->c[j] : 0.0;
        double shift = t->var_shift[j];
        double transformed_cj = cj * t->var_sign[j];

        *TAB(t, t->m, j) = sense * transformed_cj;
        *TAB(t, t->m, t->n) -= sense * cj * shift;
    }

    tab_eliminate_basic_costs(t);
}

static int64_t primal_entering(const ds_tab_t* t,
                               double          opt_tol,
                               int32_t         skip_artificial)
{
    int64_t best = -1;
    double  most_negative = -opt_tol;

    for (int64_t j = 0; j < t->n; ++j) {
        double rc;

        if (skip_artificial && t->is_art[j])
            continue;

        rc = t->tab[t->m * (t->n + 1) + j];
        if (rc < most_negative) {
            most_negative = rc;
            best = j;
        }
    }

    return best;
}

static int64_t primal_leaving(const ds_tab_t* t, int64_t entering)
{
    int64_t best = -1;
    double  best_ratio = DBL_MAX;

    for (int64_t i = 0; i < t->m; ++i) {
        double coeff = t->tab[i * (t->n + 1) + entering];

        if (coeff <= DS_PIVOT_TOL)
            continue;

        {
            double rhs = t->tab[i * (t->n + 1) + t->n];
            double ratio = rhs / coeff;

            if (ratio < best_ratio - DS_FEAS_TOL) {
                best_ratio = ratio;
                best = i;
            } else if (fabs(ratio - best_ratio) <= DS_FEAS_TOL && best >= 0) {
                if (t->basis[i] < t->basis[best])
                    best = i;
            }
        }
    }

    return best;
}

static void tab_cleanup_artificial_basis(ds_tab_t* t)
{
    for (int64_t i = 0; i < t->m; ++i) {
        int64_t basic = t->basis[i];

        if (!t->is_art[basic])
            continue;
        if (fabs(t->tab[i * (t->n + 1) + t->n]) > DS_FEAS_TOL)
            continue;

        for (int64_t j = 0; j < t->n; ++j) {
            if (t->is_art[j])
                continue;
            if (fabs(t->tab[i * (t->n + 1) + j]) <= DS_PIVOT_TOL)
                continue;

            tab_pivot(t, i, j);
            break;
        }
    }
}

static hala_optim_status_t tab_run_primal_simplex(ds_tab_t*          t,
                                                  int32_t            max_iter,
                                                  int32_t*           iter,
                                                  int32_t*           n_degen,
                                                  double             opt_tol,
                                                  int32_t            skip_artificial,
                                                  const char**       final_msg,
                                                  hala_solve_log_t*  solve_log,
                                                  double             sense,
                                                  double             obj_offset,
                                                  clock_t            solve_clock)
{
    while (*iter < max_iter) {
        int64_t entering = primal_entering(t, opt_tol, skip_artificial);
        int64_t leaving;
        double  rhs_val;

        if (entering < 0) {
            *final_msg = "optimal";
            return HALA_OPTIM_CONVERGED;
        }

        leaving = primal_leaving(t, entering);
        if (leaving < 0) {
            *final_msg = "primal unbounded";
            return HALA_OPTIM_UNBOUNDED;
        }

        rhs_val = t->tab[leaving * (t->n + 1) + t->n];
        if (fabs(rhs_val) <= DS_FEAS_TOL)
            (*n_degen)++;

        tab_pivot(t, leaving, entering);
        (*iter)++;

        if (solve_log) {
            hala_lp_ds_log_append_state_local(
                    solve_log,
                    t,
                    *iter,
                    sense,
                    obj_offset,
                    (double)(clock() - solve_clock) / (double)CLOCKS_PER_SEC);
        }
    }

    *final_msg = "iteration limit reached";
    return HALA_OPTIM_MAX_ITER;
}

/* =========================================================================
 * Standard-form tableau construction
 *
 * Original rows are expanded to canonical tableau rows:
 *   HALA_CONS_LE    : a x + s  = b_upper
 *   HALA_CONS_GE    : a x - s  = b_lower
 *   HALA_CONS_EQ    : a x      = b
 *   HALA_CONS_RANGE : emits one LE row for the upper side and one GE row
 *                     for the lower side
 *
 * Variable domains are normalised before the row build:
 *   finite lb       : x_j = lb_j + z_j, z_j >= 0
 *   only finite ub  : x_j = ub_j - z_j, z_j >= 0
 *   finite lb & ub  : add a dedicated LE row enforcing z_j <= ub_j - lb_j
 *
 * Fully free variables are rejected by the caller because they still require
 * a split-variable expansion that the frozen simplex core does not expose yet.
 * ========================================================================= */

static ds_tab_t* build_tableau(const hala_lp_model_t* model, double sense)
{
    int64_t m_orig = model->m;
    int64_t n_orig = model->n;
    int64_t m_tab = 0;
    int64_t n_art = 0;
    int64_t n_total;
    int64_t art_base;
    int64_t art_idx = 0;
    int64_t row_cursor = 0;
    double* var_shift = NULL;
    double* var_sign = NULL;
    ds_tab_t* t = NULL;

    var_shift = (double*)hala_calloc((size_t)n_orig, sizeof(double));
    var_sign = (double*)hala_calloc((size_t)n_orig, sizeof(double));
    if (!var_shift || !var_sign)
        goto fail;

    for (int64_t i = 0; i < m_orig; ++i) {
        hala_constraint_type_t ct = model->con_types
                                    ? model->con_types[i] : HALA_CONS_LE;
        m_tab += (ct == HALA_CONS_RANGE) ? 2 : 1;
    }

    for (int64_t j = 0; j < n_orig; ++j) {
        double lb = ds_var_lower_bound(model, j);
        double ub = ds_var_upper_bound(model, j);

        if (hala_lp_isfinite_bits_local(lb)) {
            var_shift[j] = lb;
            var_sign[j] = 1.0;
            if (hala_lp_isfinite_bits_local(ub))
                m_tab++;
        } else if (hala_lp_isfinite_bits_local(ub)) {
            var_shift[j] = ub;
            var_sign[j] = -1.0;
        } else {
            goto fail;
        }
    }

    for (int64_t i = 0; i < m_orig; ++i) {
        hala_constraint_type_t ct = model->con_types
                                    ? model->con_types[i] : HALA_CONS_LE;
        double rhs_shift = 0.0;

        for (int64_t j = 0; j < n_orig; ++j)
            rhs_shift += ds_model_coeff(model, i, j) * var_shift[j];

        if (ct == HALA_CONS_EQ) {
            double rhs = (model->b_lower && hala_lp_isfinite_bits_local(model->b_lower[i]))
                         ? model->b_lower[i] - rhs_shift
                         : ((model->b_upper ? model->b_upper[i] : 0.0) - rhs_shift);
            n_art += ds_row_needs_artificial(HALA_CONS_EQ, rhs);
        } else if (ct == HALA_CONS_LE) {
            double rhs = (model->b_upper ? model->b_upper[i] : 0.0) - rhs_shift;
            n_art += ds_row_needs_artificial(HALA_CONS_LE, rhs);
        } else if (ct == HALA_CONS_GE) {
            double rhs = (model->b_lower ? model->b_lower[i] : 0.0) - rhs_shift;
            n_art += ds_row_needs_artificial(HALA_CONS_GE, rhs);
        } else {
            double rhs_upper = (model->b_upper ? model->b_upper[i] : 0.0) - rhs_shift;
            double rhs_lower = (model->b_lower ? model->b_lower[i] : 0.0) - rhs_shift;
            n_art += ds_row_needs_artificial(HALA_CONS_LE, rhs_upper);
            n_art += ds_row_needs_artificial(HALA_CONS_GE, rhs_lower);
        }
    }

    for (int64_t j = 0; j < n_orig; ++j) {
        double lb = ds_var_lower_bound(model, j);
        double ub = ds_var_upper_bound(model, j);

        if (var_sign[j] > 0.0
            && hala_lp_isfinite_bits_local(lb)
            && hala_lp_isfinite_bits_local(ub)) {
            double rhs = ub - var_shift[j];
            n_art += ds_row_needs_artificial(HALA_CONS_LE, rhs);
        }
    }

    n_total = n_orig + m_tab + n_art;
    t = tab_create(m_tab, n_total, n_orig, m_orig);
    if (!t)
        goto fail;

    memcpy(t->var_shift, var_shift, (size_t)n_orig * sizeof(double));
    memcpy(t->var_sign, var_sign, (size_t)n_orig * sizeof(double));
    art_base = n_orig + m_tab;

    for (int64_t i = 0; i < m_orig; ++i) {
        hala_constraint_type_t ct = model->con_types
                                    ? model->con_types[i] : HALA_CONS_LE;
        double rhs_shift = ds_model_row_rhs_shift(model, t, i);

        if (ct == HALA_CONS_EQ) {
            double rhs = (model->b_lower && hala_lp_isfinite_bits_local(model->b_lower[i]))
                         ? model->b_lower[i] - rhs_shift
                         : ((model->b_upper ? model->b_upper[i] : 0.0) - rhs_shift);
            ds_fill_tableau_row(
                    t,
                    row_cursor++,
                    model,
                    HALA_CONS_EQ,
                    rhs,
                    DS_ROW_MODEL_UPPER,
                    i,
                    0,
                    art_base,
                    &art_idx);
        } else if (ct == HALA_CONS_LE) {
            double rhs = (model->b_upper ? model->b_upper[i] : 0.0) - rhs_shift;
            ds_fill_tableau_row(
                    t,
                    row_cursor++,
                    model,
                    HALA_CONS_LE,
                    rhs,
                    DS_ROW_MODEL_UPPER,
                    i,
                    0,
                    art_base,
                    &art_idx);
        } else if (ct == HALA_CONS_GE) {
            double rhs = (model->b_lower ? model->b_lower[i] : 0.0) - rhs_shift;
            ds_fill_tableau_row(
                    t,
                    row_cursor++,
                    model,
                    HALA_CONS_GE,
                    rhs,
                    DS_ROW_MODEL_LOWER,
                    i,
                    0,
                    art_base,
                    &art_idx);
        } else {
            double rhs_upper = (model->b_upper ? model->b_upper[i] : 0.0) - rhs_shift;
            double rhs_lower = (model->b_lower ? model->b_lower[i] : 0.0) - rhs_shift;
            ds_fill_tableau_row(
                    t,
                    row_cursor++,
                    model,
                    HALA_CONS_LE,
                    rhs_upper,
                    DS_ROW_MODEL_UPPER,
                    i,
                    0,
                    art_base,
                    &art_idx);
            ds_fill_tableau_row(
                    t,
                    row_cursor++,
                    model,
                    HALA_CONS_GE,
                    rhs_lower,
                    DS_ROW_MODEL_LOWER,
                    i,
                    0,
                    art_base,
                    &art_idx);
        }
    }

    for (int64_t j = 0; j < n_orig; ++j) {
        double lb = ds_var_lower_bound(model, j);
        double ub = ds_var_upper_bound(model, j);

        if (t->var_sign[j] > 0.0
            && hala_lp_isfinite_bits_local(lb)
            && hala_lp_isfinite_bits_local(ub)) {
            double rhs = ub - t->var_shift[j];
            ds_fill_tableau_row(
                    t,
                    row_cursor++,
                    model,
                    HALA_CONS_LE,
                    rhs,
                    DS_ROW_VAR_UPPER,
                    j,
                    1,
                    art_base,
                    &art_idx);
        }
    }

    tab_set_phase2_objective(t, model, sense);

    hala_free(var_shift);
    hala_free(var_sign);
    return t;

fail:
    hala_free(var_shift);
    hala_free(var_sign);
    tab_free(t);
    return NULL;
}

/* =========================================================================
 * Result helpers
 * ========================================================================= */

static hala_lp_result_t make_error_result(hala_optim_status_t status,
                                           const char*         msg)
{
    hala_lp_result_t r;
    memset(&r, 0, sizeof(r));
    r.base.status  = status;
    r.base.message = msg;
    return r;
}

static int32_t ds_preferred_row_kind_for_constraint(
        const hala_lp_model_t* model,
        const double*          row_activity,
        int64_t                row)
{
    hala_constraint_type_t ct = model->con_types
                                ? model->con_types[row] : HALA_CONS_LE;

    if (ct == HALA_CONS_GE)
        return DS_ROW_MODEL_LOWER;

    if (ct == HALA_CONS_RANGE && row_activity) {
        double value = row_activity[row];
        double lower = model->b_lower ? model->b_lower[row] : value;
        double upper = model->b_upper ? model->b_upper[row] : value;
        double dist_lower = fabs(value - lower);
        double dist_upper = fabs(upper - value);
        return (dist_lower <= dist_upper) ? DS_ROW_MODEL_LOWER : DS_ROW_MODEL_UPPER;
    }

    return DS_ROW_MODEL_UPPER;
}

static int64_t ds_find_basis_row_for_constraint(const ds_tab_t* t,
                                                int64_t         source,
                                                int32_t         preferred_kind)
{
    int64_t fallback = -1;

    for (int64_t row = 0; row < t->m; ++row) {
        if (t->row_source[row] != source || t->row_kind[row] == DS_ROW_VAR_UPPER)
            continue;

        if (fallback < 0)
            fallback = row;
        if (t->row_kind[row] == preferred_kind)
            return row;
    }

    return fallback;
}

static double ds_constraint_slack_value(const hala_lp_model_t* model,
                                        const double*          row_activity,
                                        int64_t                row)
{
    hala_constraint_type_t ct = model->con_types
                                ? model->con_types[row] : HALA_CONS_LE;
    double value = row_activity ? row_activity[row] : 0.0;
    double lower = model->b_lower ? model->b_lower[row] : -INFINITY;
    double upper = model->b_upper ? model->b_upper[row] : INFINITY;

    switch (ct) {
        case HALA_CONS_EQ:
            return 0.0;
        case HALA_CONS_LE:
            return upper - value;
        case HALA_CONS_GE:
            return value - lower;
        case HALA_CONS_RANGE:
            return fmin(value - lower, upper - value);
    }

    return 0.0;
}

static double ds_tableau_row_dual_value(const ds_tab_t* t, int64_t row)
{
    int64_t col;

    if (!t || row < 0 || row >= t->m || !t->row_dual_col || !t->row_dual_scale)
        return 0.0;

    col = t->row_dual_col[row];
    if (col < 0 || col >= t->n)
        return 0.0;

    return t->row_dual_scale[row] * t->tab[t->m * (t->n + 1) + col];
}

static hala_basis_status_t ds_constraint_basis_status_local(
        const hala_lp_model_t* model,
        const double*          row_activity,
        int64_t                row)
{
    hala_constraint_type_t ct;
    double value;
    double lower;
    double upper;
    int32_t lower_active;
    int32_t upper_active;

    if (!model || !row_activity || row < 0 || row >= model->m)
        return HALA_BASIS_FREE;

    ct = model->con_types ? model->con_types[row] : HALA_CONS_LE;
    value = row_activity[row];
    lower = model->b_lower ? model->b_lower[row] : -INFINITY;
    upper = model->b_upper ? model->b_upper[row] : INFINITY;
    lower_active = hala_lp_isfinite_bits_local(lower)
                   && fabs(value - lower) <= DS_FEAS_TOL;
    upper_active = hala_lp_isfinite_bits_local(upper)
                   && fabs(value - upper) <= DS_FEAS_TOL;

    switch (ct) {
        case HALA_CONS_EQ:
            return HALA_BASIS_FIXED;
        case HALA_CONS_LE:
            return upper_active ? HALA_BASIS_AT_UPPER : HALA_BASIS_FREE;
        case HALA_CONS_GE:
            return lower_active ? HALA_BASIS_AT_LOWER : HALA_BASIS_FREE;
        case HALA_CONS_RANGE:
            if (lower_active && upper_active)
                return HALA_BASIS_FIXED;
            if (lower_active)
                return HALA_BASIS_AT_LOWER;
            if (upper_active)
                return HALA_BASIS_AT_UPPER;
            return HALA_BASIS_FREE;
    }

    return HALA_BASIS_FREE;
}

static hala_lp_result_t build_result(const hala_lp_model_t* model,
                                      ds_tab_t*              t,
                                      hala_optim_status_t    status,
                                      const char*            msg,
                                      int32_t                n_iter,
                                      int32_t                n_degen,
                                      double                 sense,
                                      double                 obj_offset,
                                      hala_solve_log_t*      solve_log)
{
    hala_lp_result_t r;
    memset(&r, 0, sizeof(r));
    hala_lp_ds_log_move_local(&r.base.log, solve_log);

    int64_t m_orig = model->m;
    int64_t n_orig = model->n;

    r.base.status  = status;
    r.base.message = msg;
    r.base.n       = n_orig;
    r.base.m       = m_orig;
    r.base.n_iter  = n_iter;

    r.report.n_total_pivots      = n_iter;
    r.report.n_degenerate_pivots = n_degen;

    if (status != HALA_OPTIM_CONVERGED && status != HALA_OPTIM_MAX_ITER)
        return r;

    /* Primal solution */
    r.base.x = (double*)hala_calloc((size_t)n_orig, sizeof(double));
    if (!r.base.x) {
        r.base.status  = HALA_OPTIM_NUMERICAL_ERROR;
        r.base.message = "allocation failure";
        return r;
    }

    /* Start from lb shifts */
    for (int64_t j = 0; j < n_orig; j++)
        r.base.x[j] = t->var_shift[j];

    /* Add basic variable values */
    for (int64_t i = 0; i < t->m; i++) {
        int64_t bj = t->basis[i];
        if (bj < n_orig)
            r.base.x[bj] += t->var_sign[bj] * t->tab[i * (t->n + 1) + t->n];
    }

    /* Objective value: tableau stores negated obj in RHS of obj row */
    double raw_obj = -t->tab[t->m * (t->n + 1) + t->n];
    r.base.obj_value = sense * raw_obj + obj_offset;

    /* Reduced costs */
    r.base.reduced_costs = (double*)hala_calloc((size_t)n_orig, sizeof(double));
    if (r.base.reduced_costs) {
        for (int64_t j = 0; j < n_orig; j++)
            r.base.reduced_costs[j] = sense * t->tab[t->m * (t->n + 1) + j];
    }

    /* Original-row dual multipliers recovered from row-specific slack/art columns. */
    r.base.dual_vars = (double*)hala_calloc((size_t)m_orig, sizeof(double));
    if (r.base.dual_vars) {
        for (int64_t row = 0; row < t->m; ++row) {
            int64_t source = t->row_source[row];

            if (source < 0 || source >= m_orig || t->row_kind[row] == DS_ROW_VAR_UPPER)
                continue;

            r.base.dual_vars[source] += sense * ds_tableau_row_dual_value(t, row);
        }
    }

    /* Row activity: A x */
    r.row_activity = (double*)hala_calloc((size_t)m_orig, sizeof(double));
    if (r.row_activity) {
        for (int64_t i = 0; i < m_orig; i++) {
            double act = 0.0;
            for (int64_t j = 0; j < n_orig; j++) {
                double aij = ds_model_coeff(model, i, j);
                act += aij * r.base.x[j];
            }
            r.row_activity[i] = act;
        }
    }

    /* Slack values for the original user-facing constraints. */
    r.base.slack = (double*)hala_calloc((size_t)m_orig, sizeof(double));
    if (r.base.slack) {
        for (int64_t i = 0; i < m_orig; ++i)
            r.base.slack[i] = ds_constraint_slack_value(model, r.row_activity, i);
    }

    /* Basis status per variable */
    r.base.basis_status = (int32_t*)hala_calloc((size_t)n_orig, sizeof(int32_t));
    if (r.base.basis_status) {
        for (int64_t j = 0; j < n_orig; j++) {
            double lb = ds_var_lower_bound(model, j);
            double ub = ds_var_upper_bound(model, j);
            int32_t is_basic = 0;

            for (int64_t i = 0; i < t->m; ++i) {
                if (t->basis[i] == j) {
                    is_basic = 1;
                    break;
                }
            }

            if (is_basic) {
                r.base.basis_status[j] = (int32_t)HALA_BASIS_BASIC;
            } else if (hala_lp_isfinite_bits_local(lb)
                       && hala_lp_isfinite_bits_local(ub)
                       && fabs(ub - lb) <= DS_FEAS_TOL) {
                r.base.basis_status[j] = (int32_t)HALA_BASIS_FIXED;
            } else if (hala_lp_isfinite_bits_local(ub)
                       && fabs(r.base.x[j] - ub) <= DS_FEAS_TOL) {
                r.base.basis_status[j] = (int32_t)HALA_BASIS_AT_UPPER;
            } else if (hala_lp_isfinite_bits_local(lb)
                       && fabs(r.base.x[j] - lb) <= DS_FEAS_TOL) {
                r.base.basis_status[j] = (int32_t)HALA_BASIS_AT_LOWER;
            } else {
                r.base.basis_status[j] = (int32_t)HALA_BASIS_FREE;
            }
        }
    }

    /* LP basis record */
    r.basis.n     = n_orig;
    r.basis.m     = m_orig;
    r.basis.valid = 1;

    r.basis.basic_vars = (int64_t*)hala_alloc((size_t)m_orig * sizeof(int64_t));
    if (r.basis.basic_vars) {
        for (int64_t i = 0; i < m_orig; ++i)
            r.basis.basic_vars[i] = -1;
        for (int64_t i = 0; i < m_orig; ++i) {
            int32_t preferred_kind = ds_preferred_row_kind_for_constraint(model, r.row_activity, i);
            int64_t basis_row = ds_find_basis_row_for_constraint(t, i, preferred_kind);
            if (basis_row >= 0)
                r.basis.basic_vars[i] = t->basis[basis_row];
        }
    }

    r.basis.var_status = (hala_basis_status_t*)hala_calloc(
                             (size_t)n_orig, sizeof(hala_basis_status_t));
    if (r.basis.var_status && r.base.basis_status) {
        for (int64_t j = 0; j < n_orig; j++)
            r.basis.var_status[j] = (hala_basis_status_t)r.base.basis_status[j];
    }

    r.basis.con_status = (hala_basis_status_t*)hala_calloc(
                             (size_t)m_orig, sizeof(hala_basis_status_t));
    if (r.basis.con_status) {
        for (int64_t i = 0; i < m_orig; i++)
            r.basis.con_status[i] = ds_constraint_basis_status_local(
                    model,
                    r.row_activity,
                    i);
    }

    /* Infeasibility norms */
    double pinfeas = 0.0, dinfeas = 0.0;
    for (int64_t i = 0; i < t->m; i++) {
        double v = t->tab[i * (t->n + 1) + t->n];
        if (v < 0.0) pinfeas += -v;
    }
    for (int64_t j = 0; j < n_orig; j++) {
        double v = t->tab[t->m * (t->n + 1) + j];
        if (v < 0.0) dinfeas += -v;
    }
    r.base.primal_infeas = pinfeas;
    r.base.dual_infeas   = dinfeas;

    return r;
}

static int32_t ds_model_needs_bound_normalization(
        const hala_lp_model_t* model)
{
    if (!model)
        return 0;

    for (int64_t j = 0; j < model->n; ++j) {
        double lb = ds_var_lower_bound(model, j);
        double ub = ds_var_upper_bound(model, j);

        if (!hala_lp_isfinite_bits_local(lb) && hala_lp_isfinite_bits_local(ub))
            return 1;
    }

    return 0;
}

static hala_lp_model_t* ds_build_bound_normalized_model(
        const hala_lp_model_t* model,
        double**               shift_out,
        double**               sign_out)
{
    hala_lp_model_t* transformed = NULL;
    double*          shift = NULL;
    double*          sign = NULL;

    if (shift_out)
        *shift_out = NULL;
    if (sign_out)
        *sign_out = NULL;

    if (!model)
        return NULL;

    shift = (double*)hala_calloc((size_t)model->n, sizeof(double));
    sign = (double*)hala_calloc((size_t)model->n, sizeof(double));
    if (!shift || !sign)
        goto fail;

    if (model->A_sparse) {
        int64_t nnz = model->A_sparse->nnz;
        transformed = hala_lp_model_create_sparse(model->n, model->m, nnz);
    } else {
        transformed = hala_lp_model_create(model->n, model->m);
    }
    if (!transformed)
        goto fail;

    transformed->sense = model->sense;
    transformed->obj_offset = model->obj_offset;

    for (int64_t j = 0; j < model->n; ++j) {
        double lb = ds_var_lower_bound(model, j);
        double ub = ds_var_upper_bound(model, j);

        if (!hala_lp_isfinite_bits_local(lb) && !hala_lp_isfinite_bits_local(ub))
            goto fail;

        if (hala_lp_isfinite_bits_local(lb)) {
            shift[j] = lb;
            sign[j] = 1.0;
            transformed->lb[j] = 0.0;
            transformed->ub[j] = hala_lp_isfinite_bits_local(ub)
                                 ? (ub - lb) : INFINITY;
        } else {
            shift[j] = ub;
            sign[j] = -1.0;
            transformed->lb[j] = 0.0;
            transformed->ub[j] = INFINITY;
        }

        transformed->c[j] = (model->c ? model->c[j] : 0.0) * sign[j];
        transformed->obj_offset += (model->c ? model->c[j] : 0.0) * shift[j];
    }

    if (model->m > 0) {
        for (int64_t i = 0; i < model->m; ++i) {
            double rhs_shift = 0.0;

            for (int64_t j = 0; j < model->n; ++j)
                rhs_shift += ds_model_coeff(model, i, j) * shift[j];

            transformed->b_lower[i] = model->b_lower
                                      ? (model->b_lower[i] - rhs_shift)
                                      : -INFINITY;
            transformed->b_upper[i] = model->b_upper
                                      ? (model->b_upper[i] - rhs_shift)
                                      : INFINITY;
            transformed->con_types[i] = model->con_types
                                        ? model->con_types[i]
                                        : HALA_CONS_LE;
        }

        if (model->A_sparse) {
            hala_sparse_csr_t* src = model->A_sparse;
            hala_sparse_csr_t* dst = transformed->A_sparse;

            memcpy(dst->row_ptr,
                   src->row_ptr,
                   (size_t)(model->m + 1) * sizeof(int64_t));
            memcpy(dst->col_idx,
                   src->col_idx,
                   (size_t)src->nnz * sizeof(int64_t));
            for (int64_t k = 0; k < src->nnz; ++k) {
                int64_t col = src->col_idx[k];
                dst->values[k] = src->values[k] * sign[col];
            }
        } else if (model->A) {
            for (int64_t i = 0; i < model->m; ++i) {
                for (int64_t j = 0; j < model->n; ++j) {
                    transformed->A[i * model->n + j]
                            = model->A[i * model->n + j] * sign[j];
                }
            }
        }
    }

    if (shift_out)
        *shift_out = shift;
    if (sign_out)
        *sign_out = sign;
    return transformed;

fail:
    hala_free(shift);
    hala_free(sign);
    hala_lp_model_free(transformed);
    return NULL;
}

static int32_t ds_remap_bound_status_local(int32_t status, double sign)
{
    if (sign >= 0.0)
        return status;

    if (status == (int32_t)HALA_BASIS_AT_LOWER)
        return (int32_t)HALA_BASIS_AT_UPPER;
    if (status == (int32_t)HALA_BASIS_AT_UPPER)
        return (int32_t)HALA_BASIS_AT_LOWER;
    return status;
}

static void ds_remap_bound_normalized_result(
        const double*      shift,
        const double*      sign,
        hala_lp_result_t*  result)
{
    if (!shift || !sign || !result || result->base.n <= 0)
        return;

    for (int64_t j = 0; j < result->base.n; ++j) {
        if (result->base.x)
            result->base.x[j] = shift[j] + sign[j] * result->base.x[j];

        if (result->base.reduced_costs)
            result->base.reduced_costs[j] *= sign[j];

        if (result->base.basis_status) {
            result->base.basis_status[j] = ds_remap_bound_status_local(
                    result->base.basis_status[j],
                    sign[j]);
        }

        if (result->basis.var_status) {
            result->basis.var_status[j] = (hala_basis_status_t)
                    ds_remap_bound_status_local((int32_t)result->basis.var_status[j],
                                                sign[j]);
        }
    }
}

/* =========================================================================
 * hala_lp_solve_dual_simplex
 * ========================================================================= */

static hala_lp_result_t hala_lp_solve_dual_simplex_core(
        const hala_lp_model_t*      model,
        const hala_solve_options_t* opts)
{
    hala_solve_log_t solve_log;
    clock_t solve_clock;

    memset(&solve_log, 0, sizeof(solve_log));

    /* Validate */
    if (!model)
        return make_error_result(HALA_OPTIM_INVALID_MODEL, "null model");
    if (model->n <= 0 || model->m <= 0)
        return make_error_result(HALA_OPTIM_INVALID_MODEL, "invalid dimensions");
    if (!model->A && !model->A_sparse)
        return make_error_result(HALA_OPTIM_INVALID_MODEL, "no constraint matrix");
    for (int64_t j = 0; j < model->n; ++j) {
        if (!hala_lp_isfinite_bits_local(ds_var_lower_bound(model, j))
            && !hala_lp_isfinite_bits_local(ds_var_upper_bound(model, j)))
        {
            return make_error_result(
                    HALA_OPTIM_INVALID_MODEL,
                    "free variables are not yet supported by the frozen simplex core");
        }
    }

    /* Options */
    hala_solve_options_t def_opts;
    if (!opts) {
        def_opts = hala_solve_options_default();
        opts     = &def_opts;
    }

    double  feas_tol = opts->tol_primal > 0.0 ? opts->tol_primal : DS_FEAS_TOL;
    double  dual_tol = opts->tol_dual   > 0.0 ? opts->tol_dual   : DS_DUAL_TOL;
    int32_t max_iter = opts->max_iter   > 0   ? opts->max_iter   : DS_DEFAULT_ITER;

    /* sense: +1 = minimise (default), -1 = maximise */
    double sense      = (model->sense == -1) ? -1.0 : 1.0;
    double obj_offset = model->obj_offset;

    /* Build tableau */
    ds_tab_t* t = build_tableau(model, sense);
    if (!t)
        return make_error_result(HALA_OPTIM_NUMERICAL_ERROR,
                                 "tableau allocation failed");

    int32_t iter    = 0;
    int32_t n_degen = 0;
    hala_optim_status_t final_status = HALA_OPTIM_CONVERGED;
    const char*         final_msg    = "optimal";
    int32_t has_artificials = 0;

    for (int64_t j = 0; j < t->n; ++j) {
        if (t->is_art[j]) {
            has_artificials = 1;
            break;
        }
    }

    if (has_artificials) {
        double phase1_objective;

        tab_set_phase1_objective(t);
        final_status = tab_run_primal_simplex(
                t,
                max_iter,
                &iter,
                &n_degen,
                dual_tol,
                0,
                &final_msg,
                NULL,
                1.0,
                0.0,
                0);

        if (final_status != HALA_OPTIM_CONVERGED) {
            if (final_status == HALA_OPTIM_UNBOUNDED) {
                final_status = HALA_OPTIM_NUMERICAL_ERROR;
                final_msg = "phase-I tableau became unbounded";
            }
        } else {
            phase1_objective = -t->tab[t->m * (t->n + 1) + t->n];
            if (phase1_objective > feas_tol) {
                final_status = HALA_OPTIM_INFEASIBLE;
                final_msg = "infeasible (phase-I artificial sum is positive)";
            }
        }

        if (final_status == HALA_OPTIM_CONVERGED)
            tab_cleanup_artificial_basis(t);
    }

    if (final_status == HALA_OPTIM_CONVERGED) {
        tab_set_phase2_objective(t, model, sense);

        if (hala_solve_log_init(&solve_log, 16) != HALA_OK)
            memset(&solve_log, 0, sizeof(solve_log));

        solve_clock = clock();
        hala_lp_ds_log_append_state_local(
                &solve_log,
                t,
                iter,
                sense,
                obj_offset,
                0.0);

        final_status = tab_run_primal_simplex(
                t,
                max_iter,
                &iter,
                &n_degen,
                dual_tol,
                1,
                &final_msg,
                &solve_log,
                sense,
                obj_offset,
                solve_clock);
    }

    /* Check for artificial variables remaining in basis at non-zero level */
    if (final_status == HALA_OPTIM_CONVERGED) {
        for (int64_t i = 0; i < t->m; i++) {
            int64_t bj  = t->basis[i];
            double  val = t->tab[i * (t->n + 1) + t->n];
            if (t->is_art[bj] && fabs(val) > feas_tol) {
                final_status = HALA_OPTIM_INFEASIBLE;
                final_msg    = "infeasible (artificial in basis)";
                break;
            }
        }
    }

    hala_lp_result_t result = build_result(model, t, final_status, final_msg,
                                            iter, n_degen, sense, obj_offset,
                                            &solve_log);
    tab_free(t);
    return result;
}

hala_lp_result_t hala_lp_solve_dual_simplex(
        const hala_lp_model_t*      model,
        const hala_solve_options_t* opts)
{
    hala_lp_result_t result;

    if (!ds_model_needs_bound_normalization(model))
        return hala_lp_solve_dual_simplex_core(model, opts);

    {
        hala_lp_model_t* normalized = NULL;
        double* shift = NULL;
        double* sign = NULL;

        normalized = ds_build_bound_normalized_model(model, &shift, &sign);
        if (!normalized)
            return make_error_result(HALA_OPTIM_NUMERICAL_ERROR,
                                     "bound normalization failed");

        result = hala_lp_solve_dual_simplex_core(normalized, opts);
        ds_remap_bound_normalized_result(shift, sign, &result);

        hala_free(shift);
        hala_free(sign);
        hala_lp_model_free(normalized);
    }

    return result;
}
