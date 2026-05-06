/**
 * hala_optim_base.h - Unified optimization foundation
 *
 * Provides the common type system, data structures, and utility function
 * declarations shared by all HaLa optimization solvers.  This header is
 * pure C (C99) and is safe to include from C++ translation units.
 *
 * Dependency chain:
 *   hala_platform.h  ->  hala_memory.h  ->  hala_optim_base.h
 */
#ifndef HALA_OPTIM_BASE_H
#define HALA_OPTIM_BASE_H

#include "hala_memory.h"   /* hala_pool_t, hala_status_t, HALA_EXPORT */

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * 1.  Optimization-domain status codes
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_optim_status_t
 *
 * Positive values indicate successful (or acceptable) termination.
 * Zero means "OK / not yet run".
 * Negative values indicate failure.
 */
typedef enum {
    HALA_OPTIM_OK                = 0,   /* No error / not yet solved          */
    HALA_OPTIM_CONVERGED         = 1,   /* Normal convergence                 */
    HALA_OPTIM_MAX_ITER          = 2,   /* Iteration limit reached            */
    HALA_OPTIM_MAX_FEVAL         = 3,   /* Function-evaluation limit reached  */

    HALA_OPTIM_INFEASIBLE        = -1,  /* Problem is infeasible              */
    HALA_OPTIM_UNBOUNDED         = -2,  /* Problem is unbounded               */
    HALA_OPTIM_NUMERICAL_ERROR   = -3,  /* Numerical failure                  */
    HALA_OPTIM_INVALID_MODEL     = -4,  /* Model data is invalid              */
    HALA_OPTIM_STALL             = -5,  /* Progress stalled                   */
    HALA_OPTIM_USER_ABORT        = -6,  /* Aborted by user callback           */
    HALA_OPTIM_DUAL_INFEASIBLE   = -7,  /* Dual problem is infeasible         */
    HALA_OPTIM_ILL_CONDITIONED   = -8   /* Matrix / problem is ill-conditioned*/
} hala_optim_status_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 2.  Variable type
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_VAR_CONTINUOUS      = 0,   /* Real-valued variable                   */
    HALA_VAR_INTEGER         = 1,   /* General integer variable               */
    HALA_VAR_BINARY          = 2,   /* Binary (0-1) variable                  */
    HALA_VAR_SEMI_CONTINUOUS = 3,   /* Semi-continuous: 0 or [lb, ub]         */
    HALA_VAR_SEMI_INTEGER    = 4    /* Semi-integer: 0 or integer in [lb, ub] */
} hala_var_type_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 3.  Constraint type
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_CONS_EQ    = 0,    /* Equality:  expr  = b                           */
    HALA_CONS_LE    = 1,    /* Upper:     expr <= b_upper                     */
    HALA_CONS_GE    = 2,    /* Lower:     expr >= b_lower                     */
    HALA_CONS_RANGE = 3     /* Range:  b_lower <= expr <= b_upper             */
} hala_constraint_type_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 4.  Solver type
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    /* Automatic selection */
    HALA_SOLVER_AUTO                  = 0,

    /* LP – simplex family */
    HALA_SOLVER_SIMPLEX_PRIMAL        = 1,
    HALA_SOLVER_SIMPLEX_DUAL          = 2,
    HALA_SOLVER_SIMPLEX_REVISED       = 3,

    /* LP/QP – interior-point */
    HALA_SOLVER_INTERIOR_POINT        = 4,

    /* MIP */
    HALA_SOLVER_BRANCH_AND_BOUND      = 5,
    HALA_SOLVER_BRANCH_AND_CUT        = 6,

    /* NLP – gradient-based */
    HALA_SOLVER_ACTIVE_SET            = 7,
    HALA_SOLVER_SQP                   = 8,
    HALA_SOLVER_IPOPT_STYLE           = 9,
    HALA_SOLVER_AUGMENTED_LAGRANGIAN  = 10,
    HALA_SOLVER_PENALTY               = 11,
    HALA_SOLVER_TRUST_REGION          = 12,
    HALA_SOLVER_LBFGS                 = 13,
    HALA_SOLVER_CG                    = 14,

    /* Derivative-free / metaheuristic */
    HALA_SOLVER_NELDER_MEAD           = 15,
    HALA_SOLVER_DIFFERENTIAL_EVOLUTION= 16,
    HALA_SOLVER_GENETIC_ALGORITHM     = 17,
    HALA_SOLVER_SIMULATED_ANNEALING   = 18,
    HALA_SOLVER_PARTICLE_SWARM        = 19,
    HALA_SOLVER_CMA_ES                = 20,
    HALA_SOLVER_BAYESIAN              = 21,

    /* Convex / large-scale */
    HALA_SOLVER_ADMM                  = 22,
    HALA_SOLVER_PROXIMAL_GRADIENT     = 23,
    HALA_SOLVER_SUBGRADIENT           = 24,
    HALA_SOLVER_CUTTING_PLANE         = 25
} hala_solver_type_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 5.  Basis status
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_BASIS_BASIC      = 0,  /* Variable is basic                          */
    HALA_BASIS_AT_LOWER   = 1,  /* Non-basic at lower bound                   */
    HALA_BASIS_AT_UPPER   = 2,  /* Non-basic at upper bound                   */
    HALA_BASIS_FREE       = 3,  /* Non-basic free (value = 0)                 */
    HALA_BASIS_FIXED      = 4,  /* Fixed variable (lb == ub)                  */
    HALA_BASIS_SUPERBASIC = 5   /* Superbasic (NLP)                           */
} hala_basis_status_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 6.  Variable bounds
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_var_bounds_t
 *
 * Describes box constraints and variable types for n decision variables.
 * NULL pointers carry the following defaults:
 *   lower  = NULL  ->  -infinity for all variables
 *   upper  = NULL  ->  +infinity for all variables
 *   types  = NULL  ->  HALA_VAR_CONTINUOUS for all variables
 */
typedef struct {
    int64_t          n;      /* Number of variables                           */
    double*          lower;  /* Lower-bound array [n], NULL = unbounded below */
    double*          upper;  /* Upper-bound array [n], NULL = unbounded above */
    hala_var_type_t* types;  /* Variable-type array [n], NULL = all continuous*/
} hala_var_bounds_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 7.  Dense linear constraints
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_linear_constraints_t
 *
 * Stores m linear constraints over n variables in dense row-major form.
 * For constraint i:
 *   HALA_CONS_EQ    ->  A[i,:] x  = b_lower[i]  (b_upper ignored)
 *   HALA_CONS_LE    ->  A[i,:] x <= b_upper[i]  (b_lower ignored)
 *   HALA_CONS_GE    ->  A[i,:] x >= b_lower[i]  (b_upper ignored)
 *   HALA_CONS_RANGE ->  b_lower[i] <= A[i,:] x <= b_upper[i]
 */
typedef struct {
    int64_t                 m;        /* Number of constraints                */
    int64_t                 n;        /* Number of variables                  */
    double*                 A;        /* Constraint matrix [m x n], row-major */
    double*                 b_lower;  /* Lower RHS array [m]                  */
    double*                 b_upper;  /* Upper RHS array [m]                  */
    hala_constraint_type_t* types;    /* Constraint-type array [m]            */
} hala_linear_constraints_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 8.  Sparse matrix – CSR format
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_sparse_csr_t
 *
 * Compressed Sparse Row representation (0-based indices).
 *   row_ptr[i] .. row_ptr[i+1]-1  ->  column indices of row i
 *   col_idx[k], values[k]         ->  column index and value of entry k
 */
typedef struct {
    int64_t  nrows;    /* Number of rows                                      */
    int64_t  ncols;    /* Number of columns                                   */
    int64_t  nnz;      /* Number of non-zero entries                          */
    int64_t* row_ptr;  /* Row pointer array [nrows + 1]                       */
    int64_t* col_idx;  /* Column index array [nnz]                            */
    double*  values;   /* Value array [nnz]                                   */
} hala_sparse_csr_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 9.  Sparse linear constraints
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_sparse_constraints_t
 *
 * Same semantics as hala_linear_constraints_t but the constraint matrix A
 * is stored in CSR format for large-scale problems.
 */
typedef struct {
    int64_t                 m;        /* Number of constraints                */
    int64_t                 n;        /* Number of variables                  */
    hala_sparse_csr_t       A;        /* Sparse constraint matrix             */
    double*                 b_lower;  /* Lower RHS array [m]                  */
    double*                 b_upper;  /* Upper RHS array [m]                  */
    hala_constraint_type_t* types;    /* Constraint-type array [m]            */
} hala_sparse_constraints_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 10.  Solver options
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_solve_options_t
 *
 * Universal option block passed to every solver.  Use
 * hala_solve_options_default() to obtain a sensible starting point and
 * override only the fields you need.
 */
typedef struct {
    hala_solver_type_t  solver;       /* Solver algorithm selection           */
    int32_t             max_iter;     /* Max iterations; 0 = solver default   */
    int32_t             max_feval;    /* Max function evaluations; 0 = no cap */
    double              tol_primal;   /* Primal feasibility tolerance         */
    double              tol_dual;     /* Dual feasibility tolerance           */
    double              tol_gap;      /* Duality-gap tolerance                */
    double              tol_obj;      /* Objective-change tolerance           */
    double              time_limit;   /* Wall-clock limit (s); 0.0 = no limit */
    int32_t             verbose;      /* 0=silent 1=summary 2=iter 3=verbose  */
    int32_t             threads;      /* Worker threads; 0 = auto             */
    int32_t             presolve;     /* 0=off 1=auto 2=aggressive            */
    int32_t             scaling;      /* 0=off 1=auto                         */
    void*               warm_start;   /* Pointer to hala_warm_start_t or NULL */
    void*               user_data;    /* Caller-defined context pointer       */
} hala_solve_options_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 11.  Per-iteration log entry
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t  iteration;      /* Iteration index (0-based)                     */
    double   primal_obj;     /* Primal objective value                        */
    double   dual_obj;       /* Dual objective value                          */
    double   primal_infeas;  /* Primal infeasibility norm                     */
    double   dual_infeas;    /* Dual infeasibility norm                       */
    double   gap;            /* Duality gap                                   */
    double   elapsed_sec;    /* Wall-clock time since solve start             */
    int32_t  n_feval;        /* Cumulative function evaluations               */
} hala_solve_log_entry_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 12.  Solve log (dynamic array of entries)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_solve_log_entry_t* entries;   /* Entry array                         */
    int64_t                 count;     /* Number of valid entries              */
    int64_t                 capacity;  /* Allocated capacity                   */
} hala_solve_log_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 13.  Unified solve result
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_solve_result_t
 *
 * Returned by every solver.  All pointer fields are owned by _pool (when
 * non-NULL) and are freed together by hala_solve_result_free().
 * When _pool is NULL the caller is responsible for individual fields.
 */
typedef struct {
    hala_optim_status_t  status;          /* Termination status               */
    const char*          message;         /* Human-readable status string     */

    /* Primal solution */
    double*              x;               /* Primal solution vector [n]       */
    int64_t              n;               /* Number of primal variables       */
    double               obj_value;       /* Objective value at x             */

    /* Dual information */
    double*              dual_vars;       /* Lagrange multipliers [m]         */
    double*              reduced_costs;   /* Reduced costs [n]                */
    double*              slack;           /* Constraint slack values [m]      */
    int64_t              m;               /* Number of constraints            */

    /* Solver statistics */
    int32_t              n_iter;          /* Total iterations performed       */
    int32_t              n_feval;         /* Total function evaluations       */
    double               solve_time_sec;  /* Total wall-clock solve time (s)  */
    double               primal_infeas;   /* Final primal infeasibility norm  */
    double               dual_infeas;     /* Final dual infeasibility norm    */
    double               gap;             /* Final duality gap                */

    /* Basis information (LP / QP) */
    int32_t*             basis_status;    /* hala_basis_status_t per var [n]  */

    /* Iteration log */
    hala_solve_log_t     log;

    /* Memory pool – used for unified deallocation; may be NULL */
    hala_pool_t*         _pool;
} hala_solve_result_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 14.  Warm-start data
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_warm_start_t
 *
 * Provides an initial point for the solver.  Pass a pointer to this struct
 * via hala_solve_options_t::warm_start.  Any field may be NULL if unknown.
 */
typedef struct {
    double*   x;            /* Initial primal solution [n]                    */
    double*   dual_vars;    /* Initial dual variables / multipliers [m]       */
    int32_t*  basis_status; /* Initial basis status per variable [n]          */
    int64_t   n;            /* Number of primal variables                     */
    int64_t   m;            /* Number of constraints                          */
} hala_warm_start_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 15.  Utility function declarations
 * ═══════════════════════════════════════════════════════════════════════════ */

/* ── Options ──────────────────────────────────────────────────────────────── */

/** Return a hala_solve_options_t populated with sensible defaults. */
HALA_EXPORT hala_solve_options_t hala_solve_options_default(void);

/* ── Result ───────────────────────────────────────────────────────────────── */

/**
 * Free all memory owned by result r.
 * If r->_pool is non-NULL the entire pool is destroyed; otherwise each
 * pointer field is freed individually via hala_free().
 * The struct itself is not freed (it may be stack-allocated).
 */
HALA_EXPORT void hala_solve_result_free(hala_solve_result_t* r);

/* ── Solve log ────────────────────────────────────────────────────────────── */

/** Initialise an empty log with the given initial capacity (0 = default). */
HALA_EXPORT hala_status_t hala_solve_log_init(hala_solve_log_t* log,
                                               int64_t           initial_capacity);

/** Append one entry to the log, growing the buffer if necessary. */
HALA_EXPORT hala_status_t hala_solve_log_append(hala_solve_log_t*             log,
                                                 const hala_solve_log_entry_t* entry);

/** Release memory held by the log.  Does not free the hala_solve_log_t itself. */
HALA_EXPORT void hala_solve_log_free(hala_solve_log_t* log);

/* ── Variable bounds ──────────────────────────────────────────────────────── */

/**
 * Allocate a hala_var_bounds_t for n variables.
 * lower, upper, and types arrays are allocated and zero-initialised.
 * Returns NULL on allocation failure.
 */
HALA_EXPORT hala_var_bounds_t* hala_var_bounds_create(int64_t n);

/** Free all memory owned by bounds and the struct itself. */
HALA_EXPORT void hala_var_bounds_free(hala_var_bounds_t* bounds);

/* ── Dense linear constraints ─────────────────────────────────────────────── */

/**
 * Allocate a hala_linear_constraints_t for m constraints over n variables.
 * A, b_lower, b_upper, and types are allocated and zero-initialised.
 * Returns NULL on allocation failure.
 */
HALA_EXPORT hala_linear_constraints_t* hala_linear_constraints_create(int64_t m,
                                                                        int64_t n);

/** Free all memory owned by cons and the struct itself. */
HALA_EXPORT void hala_linear_constraints_free(hala_linear_constraints_t* cons);

/* ── Sparse CSR matrix ────────────────────────────────────────────────────── */

/**
 * Allocate a hala_sparse_csr_t with the given dimensions.
 * row_ptr [nrows+1], col_idx [nnz], and values [nnz] are allocated and
 * zero-initialised.  Returns NULL on allocation failure.
 */
HALA_EXPORT hala_sparse_csr_t* hala_sparse_csr_create(int64_t nrows,
                                                        int64_t ncols,
                                                        int64_t nnz);

/** Free all memory owned by csr and the struct itself. */
HALA_EXPORT void hala_sparse_csr_free(hala_sparse_csr_t* csr);

/* ── Sparse linear constraints ────────────────────────────────────────────── */

/**
 * Allocate a hala_sparse_constraints_t for m constraints over n variables
 * with nnz non-zeros in the constraint matrix.
 * Returns NULL on allocation failure.
 */
HALA_EXPORT hala_sparse_constraints_t* hala_sparse_constraints_create(int64_t m,
                                                                        int64_t n,
                                                                        int64_t nnz);

/** Free all memory owned by cons and the struct itself. */
HALA_EXPORT void hala_sparse_constraints_free(hala_sparse_constraints_t* cons);

/* ── Warm start ───────────────────────────────────────────────────────────── */

/**
 * Allocate a hala_warm_start_t for n primal variables and m constraints.
 * x [n], dual_vars [m], and basis_status [n] are allocated and
 * zero-initialised.  Returns NULL on allocation failure.
 */
HALA_EXPORT hala_warm_start_t* hala_warm_start_create(int64_t n, int64_t m);

/** Free all memory owned by ws and the struct itself. */
HALA_EXPORT void hala_warm_start_free(hala_warm_start_t* ws);

/* ── Diagnostics ──────────────────────────────────────────────────────────── */

/**
 * Return a short ASCII string describing status, e.g. "CONVERGED".
 * The returned pointer is to a static string; do not free it.
 */
HALA_EXPORT const char* hala_optim_status_name(hala_optim_status_t status);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_OPTIM_BASE_H */
