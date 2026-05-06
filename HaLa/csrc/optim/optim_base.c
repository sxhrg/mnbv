/**
 * optim_base.c - Unified optimization foundation implementation
 *
 * Pure C (C99) implementation of all utility functions declared in
 * hala_optim_base.h.  No external library dependencies.
 */

#define HALA_BUILDING

#include "hala_optim_base.h"

#include <string.h>   /* memcpy, memset */
#include <math.h>     /* INFINITY */
#include <stdlib.h>   /* realloc */

/* ═══════════════════════════════════════════════════════════════════════════
 * 1.  Solver options
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_solve_options_t hala_solve_options_default(void)
{
    hala_solve_options_t opts;
    memset(&opts, 0, sizeof(opts));

    opts.solver      = HALA_SOLVER_AUTO;
    opts.max_iter    = 10000;
    opts.max_feval   = 0;           /* no cap */
    opts.tol_primal  = 1e-8;
    opts.tol_dual    = 1e-8;
    opts.tol_gap     = 1e-8;
    opts.tol_obj     = 1e-12;
    opts.time_limit  = 0.0;         /* no limit */
    opts.verbose     = 0;
    opts.threads     = 0;           /* auto */
    opts.presolve    = 1;
    opts.scaling     = 1;
    opts.warm_start  = NULL;
    opts.user_data   = NULL;

    return opts;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 2.  Solve result
 * ═══════════════════════════════════════════════════════════════════════════ */

void hala_solve_result_free(hala_solve_result_t* r)
{
    if (!r) return;

    if (r->_pool) {
        hala_arena_destroy(r->_pool);
        r->_pool = NULL;
    } else {
        hala_free(r->x);
        hala_free(r->dual_vars);
        hala_free(r->reduced_costs);
        hala_free(r->slack);
        hala_free(r->basis_status);
    }

    hala_solve_log_free(&r->log);

    r->x              = NULL;
    r->dual_vars      = NULL;
    r->reduced_costs  = NULL;
    r->slack          = NULL;
    r->basis_status   = NULL;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 3.  Solve log
 * ═══════════════════════════════════════════════════════════════════════════ */

#define HALA_LOG_DEFAULT_CAPACITY 64

hala_status_t hala_solve_log_init(hala_solve_log_t* log, int64_t initial_capacity)
{
    if (!log) return HALA_ERR_INVALID_ARG;

    if (initial_capacity <= 0)
        initial_capacity = HALA_LOG_DEFAULT_CAPACITY;

    log->entries  = (hala_solve_log_entry_t*)hala_calloc(
                        (size_t)initial_capacity,
                        sizeof(hala_solve_log_entry_t));
    if (!log->entries) return HALA_ERR_OUT_OF_MEMORY;

    log->count    = 0;
    log->capacity = initial_capacity;
    return HALA_OK;
}

hala_status_t hala_solve_log_append(hala_solve_log_t*             log,
                                     const hala_solve_log_entry_t* entry)
{
    if (!log || !entry) return HALA_ERR_INVALID_ARG;

    if (log->count >= log->capacity) {
        int64_t new_cap = log->capacity * 2;
        if (new_cap <= 0) new_cap = HALA_LOG_DEFAULT_CAPACITY;

        hala_solve_log_entry_t* new_buf =
            (hala_solve_log_entry_t*)realloc(
                log->entries,
                (size_t)new_cap * sizeof(hala_solve_log_entry_t));
        if (!new_buf) return HALA_ERR_OUT_OF_MEMORY;

        log->entries  = new_buf;
        log->capacity = new_cap;
    }

    log->entries[log->count++] = *entry;
    return HALA_OK;
}

void hala_solve_log_free(hala_solve_log_t* log)
{
    if (!log) return;
    hala_free(log->entries);
    log->entries  = NULL;
    log->count    = 0;
    log->capacity = 0;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 4.  Variable bounds
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_var_bounds_t* hala_var_bounds_create(int64_t n)
{
    if (n <= 0) return NULL;

    hala_var_bounds_t* b = (hala_var_bounds_t*)hala_calloc(1, sizeof(*b));
    if (!b) return NULL;

    b->lower = (double*)hala_calloc((size_t)n, sizeof(double));
    b->upper = (double*)hala_calloc((size_t)n, sizeof(double));
    b->types = (hala_var_type_t*)hala_calloc((size_t)n, sizeof(hala_var_type_t));

    if (!b->lower || !b->upper || !b->types) {
        hala_free(b->lower);
        hala_free(b->upper);
        hala_free(b->types);
        hala_free(b);
        return NULL;
    }

    b->n = n;

    /* Default bounds: [-inf, +inf], continuous */
    for (int64_t i = 0; i < n; ++i) {
        b->lower[i] = -INFINITY;
        b->upper[i] =  INFINITY;
        b->types[i] =  HALA_VAR_CONTINUOUS;
    }

    return b;
}

void hala_var_bounds_free(hala_var_bounds_t* bounds)
{
    if (!bounds) return;
    hala_free(bounds->lower);
    hala_free(bounds->upper);
    hala_free(bounds->types);
    hala_free(bounds);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 5.  Dense linear constraints
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_linear_constraints_t* hala_linear_constraints_create(int64_t m, int64_t n)
{
    if (m <= 0 || n <= 0) return NULL;

    hala_linear_constraints_t* c =
        (hala_linear_constraints_t*)hala_calloc(1, sizeof(*c));
    if (!c) return NULL;

    c->A       = (double*)hala_calloc((size_t)(m * n), sizeof(double));
    c->b_lower = (double*)hala_calloc((size_t)m, sizeof(double));
    c->b_upper = (double*)hala_calloc((size_t)m, sizeof(double));
    c->types   = (hala_constraint_type_t*)hala_calloc(
                     (size_t)m, sizeof(hala_constraint_type_t));

    if (!c->A || !c->b_lower || !c->b_upper || !c->types) {
        hala_free(c->A);
        hala_free(c->b_lower);
        hala_free(c->b_upper);
        hala_free(c->types);
        hala_free(c);
        return NULL;
    }

    c->m = m;
    c->n = n;
    return c;
}

void hala_linear_constraints_free(hala_linear_constraints_t* cons)
{
    if (!cons) return;
    hala_free(cons->A);
    hala_free(cons->b_lower);
    hala_free(cons->b_upper);
    hala_free(cons->types);
    hala_free(cons);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 6.  Sparse CSR matrix
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_sparse_csr_t* hala_sparse_csr_create(int64_t nrows, int64_t ncols, int64_t nnz)
{
    if (nrows <= 0 || ncols <= 0 || nnz < 0) return NULL;

    hala_sparse_csr_t* csr = (hala_sparse_csr_t*)hala_calloc(1, sizeof(*csr));
    if (!csr) return NULL;

    csr->row_ptr = (int64_t*)hala_calloc((size_t)(nrows + 1), sizeof(int64_t));
    csr->col_idx = (nnz > 0)
                   ? (int64_t*)hala_calloc((size_t)nnz, sizeof(int64_t))
                   : NULL;
    csr->values  = (nnz > 0)
                   ? (double*)hala_calloc((size_t)nnz, sizeof(double))
                   : NULL;

    if (!csr->row_ptr || (nnz > 0 && (!csr->col_idx || !csr->values))) {
        hala_free(csr->row_ptr);
        hala_free(csr->col_idx);
        hala_free(csr->values);
        hala_free(csr);
        return NULL;
    }

    csr->nrows = nrows;
    csr->ncols = ncols;
    csr->nnz   = nnz;
    return csr;
}

void hala_sparse_csr_free(hala_sparse_csr_t* csr)
{
    if (!csr) return;
    hala_free(csr->row_ptr);
    hala_free(csr->col_idx);
    hala_free(csr->values);
    hala_free(csr);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 7.  Sparse linear constraints
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_sparse_constraints_t* hala_sparse_constraints_create(int64_t m,
                                                           int64_t n,
                                                           int64_t nnz)
{
    if (m <= 0 || n <= 0 || nnz < 0) return NULL;

    hala_sparse_constraints_t* c =
        (hala_sparse_constraints_t*)hala_calloc(1, sizeof(*c));
    if (!c) return NULL;

    /* Inline CSR – allocate sub-arrays directly */
    c->A.row_ptr = (int64_t*)hala_calloc((size_t)(m + 1), sizeof(int64_t));
    c->A.col_idx = (nnz > 0)
                   ? (int64_t*)hala_calloc((size_t)nnz, sizeof(int64_t))
                   : NULL;
    c->A.values  = (nnz > 0)
                   ? (double*)hala_calloc((size_t)nnz, sizeof(double))
                   : NULL;
    c->b_lower   = (double*)hala_calloc((size_t)m, sizeof(double));
    c->b_upper   = (double*)hala_calloc((size_t)m, sizeof(double));
    c->types     = (hala_constraint_type_t*)hala_calloc(
                       (size_t)m, sizeof(hala_constraint_type_t));

    if (!c->A.row_ptr
        || (nnz > 0 && (!c->A.col_idx || !c->A.values))
        || !c->b_lower || !c->b_upper || !c->types)
    {
        hala_free(c->A.row_ptr);
        hala_free(c->A.col_idx);
        hala_free(c->A.values);
        hala_free(c->b_lower);
        hala_free(c->b_upper);
        hala_free(c->types);
        hala_free(c);
        return NULL;
    }

    c->m       = m;
    c->n       = n;
    c->A.nrows = m;
    c->A.ncols = n;
    c->A.nnz   = nnz;
    return c;
}

void hala_sparse_constraints_free(hala_sparse_constraints_t* cons)
{
    if (!cons) return;
    hala_free(cons->A.row_ptr);
    hala_free(cons->A.col_idx);
    hala_free(cons->A.values);
    hala_free(cons->b_lower);
    hala_free(cons->b_upper);
    hala_free(cons->types);
    hala_free(cons);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 8.  Warm start
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_warm_start_t* hala_warm_start_create(int64_t n, int64_t m)
{
    if (n <= 0 || m <= 0) return NULL;

    hala_warm_start_t* ws = (hala_warm_start_t*)hala_calloc(1, sizeof(*ws));
    if (!ws) return NULL;

    ws->x            = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->dual_vars    = (double*)hala_calloc((size_t)m, sizeof(double));
    ws->basis_status = (int32_t*)hala_calloc((size_t)n, sizeof(int32_t));

    if (!ws->x || !ws->dual_vars || !ws->basis_status) {
        hala_free(ws->x);
        hala_free(ws->dual_vars);
        hala_free(ws->basis_status);
        hala_free(ws);
        return NULL;
    }

    ws->n = n;
    ws->m = m;
    return ws;
}

void hala_warm_start_free(hala_warm_start_t* ws)
{
    if (!ws) return;
    hala_free(ws->x);
    hala_free(ws->dual_vars);
    hala_free(ws->basis_status);
    hala_free(ws);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 9.  Status name
 * ═══════════════════════════════════════════════════════════════════════════ */

const char* hala_optim_status_name(hala_optim_status_t status)
{
    switch (status) {
        case HALA_OPTIM_OK:               return "OK";
        case HALA_OPTIM_CONVERGED:        return "CONVERGED";
        case HALA_OPTIM_MAX_ITER:         return "MAX_ITER";
        case HALA_OPTIM_MAX_FEVAL:        return "MAX_FEVAL";
        case HALA_OPTIM_INFEASIBLE:       return "INFEASIBLE";
        case HALA_OPTIM_UNBOUNDED:        return "UNBOUNDED";
        case HALA_OPTIM_NUMERICAL_ERROR:  return "NUMERICAL_ERROR";
        case HALA_OPTIM_INVALID_MODEL:    return "INVALID_MODEL";
        case HALA_OPTIM_STALL:            return "STALL";
        case HALA_OPTIM_USER_ABORT:       return "USER_ABORT";
        case HALA_OPTIM_DUAL_INFEASIBLE:  return "DUAL_INFEASIBLE";
        case HALA_OPTIM_ILL_CONDITIONED:  return "ILL_CONDITIONED";
        default:                          return "UNKNOWN";
    }
}
