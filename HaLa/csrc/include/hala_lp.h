/**
 * hala_lp.h - Linear Programming solver interface
 *
 * Defines the model object, result types, and solver function declarations
 * for all LP algorithms provided by HaLa.  Supports both dense and sparse
 * constraint matrices, primal/dual simplex, revised simplex, and
 * interior-point methods.
 *
 * Dependency chain:
 *   hala_platform.h -> hala_memory.h -> hala_optim_base.h -> hala_lp.h
 *
 * All functions are pure C (C99) and safe to call from C++ translation units.
 */
#ifndef HALA_LP_H
#define HALA_LP_H

#include "hala_optim_base.h"

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * 1.  LP model object
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_lp_model_t
 *
 * Encapsulates a complete linear program:
 *
 *   minimize (or maximize)  c^T x + obj_offset
 *   subject to              b_lower <= A x <= b_upper
 *                           lb      <=   x <= ub
 *
 * The constraint matrix may be supplied in either dense row-major form (A)
 * or sparse CSR form (A_sparse).  Exactly one must be non-NULL; the other
 * must be NULL.
 *
 * NULL pointer conventions:
 *   lb        = NULL  ->  lower bound of 0 for all variables
 *   ub        = NULL  ->  +infinity for all variables
 *   var_names = NULL  ->  variables are unnamed
 *   con_names = NULL  ->  constraints are unnamed
 *   model_name= NULL  ->  model is unnamed
 *
 * Memory ownership:
 *   When _pool is non-NULL all pointer fields are sub-allocated from that
 *   pool and are freed together by hala_lp_model_free().
 *   When _pool is NULL the caller owns each pointer individually.
 */
typedef struct {
    /* Problem dimensions */
    int64_t             n;              /* Number of decision variables         */
    int64_t             m;              /* Number of constraints                */

    /* Objective: minimize/maximize  c^T x + obj_offset */
    double*             c;              /* Cost vector [n]                      */
    double              obj_offset;     /* Constant offset added to objective   */
    int32_t             sense;          /* 1 = minimize, -1 = maximize          */

    /* Constraints: b_lower <= A x <= b_upper */
    double*             A;              /* Dense constraint matrix [m x n],
                                           row-major; NULL if sparse            */
    hala_sparse_csr_t*  A_sparse;       /* Sparse constraint matrix (CSR);
                                           NULL if dense                        */
    double*             b_lower;        /* Constraint lower bounds [m]          */
    double*             b_upper;        /* Constraint upper bounds [m]          */
    hala_constraint_type_t* con_types;  /* Constraint types [m]                 */

    /* Variable bounds */
    double*             lb;             /* Variable lower bounds [n], NULL = 0  */
    double*             ub;             /* Variable upper bounds [n], NULL = +inf*/

    /* Names (optional, used for diagnostics and IO) */
    const char**        var_names;      /* Variable names [n], NULL = unnamed   */
    const char**        con_names;      /* Constraint names [m], NULL = unnamed */
    const char*         model_name;     /* Model name, NULL = unnamed           */

    /* Internal */
    hala_pool_t*        _pool;          /* Memory pool for unified deallocation */
} hala_lp_model_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 2.  LP optimality report
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_lp_optimality_report_t
 *
 * Detailed post-solve quality metrics covering primal feasibility, dual
 * feasibility, complementary slackness, objective gap, basis conditioning,
 * and timing.  Populated by hala_lp_compute_optimality_report().
 */
typedef struct {
    /* Primal feasibility */
    double      max_primal_violation;   /* Max constraint violation             */
    int64_t     primal_violation_idx;   /* Index of worst violated constraint   */
    double      sum_primal_violations;  /* Sum of all constraint violations     */
    int32_t     n_primal_violations;    /* Count of violated constraints        */

    /* Dual feasibility */
    double      max_dual_violation;     /* Max reduced-cost violation           */
    int64_t     dual_violation_idx;     /* Index of worst variable              */
    double      sum_dual_violations;    /* Sum of all dual violations           */
    int32_t     n_dual_violations;      /* Count of dually infeasible variables */

    /* Complementary slackness */
    double      max_comp_slack;         /* Max complementarity violation        */
    double      sum_comp_slack;         /* Sum of complementarity violations    */

    /* Objective */
    double      primal_obj;             /* Primal objective value               */
    double      dual_obj;               /* Dual objective value                 */
    double      duality_gap;            /* |primal_obj - dual_obj|              */
    double      relative_gap;           /* gap / (1 + |primal_obj|)             */

    /* Basis quality */
    double      basis_condition;        /* Condition number estimate of basis   */
    int32_t     n_degenerate_pivots;    /* Number of degenerate pivots          */
    int32_t     n_total_pivots;         /* Total pivots performed               */

    /* Timing (seconds) */
    double      presolve_sec;           /* Time spent in presolve               */
    double      solve_sec;              /* Time spent in core solve             */
    double      postsolve_sec;          /* Time spent in postsolve              */
} hala_lp_optimality_report_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 3.  LP basis record
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_lp_basis_t
 *
 * Records the simplex basis at termination.  var_status and con_status use
 * hala_basis_status_t values.  basic_vars[i] gives the index of the basic
 * variable occupying row i of the basis matrix.
 *
 * valid == 1 indicates the basis has been factored and is numerically sound.
 */
typedef struct {
    int64_t             n;              /* Number of variables                  */
    int64_t             m;              /* Number of constraints                */
    hala_basis_status_t* var_status;    /* Basis status per variable [n]        */
    hala_basis_status_t* con_status;    /* Basis status per slack variable [m]  */
    int64_t*            basic_vars;     /* Indices of basic variables [m]       */
    int32_t             valid;          /* 1 if basis is valid and factored     */
} hala_lp_basis_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 4.  LP solve result
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_lp_result_t
 *
 * Extends hala_solve_result_t with LP-specific information: the simplex
 * basis, a detailed optimality report, row activities, and sensitivity
 * ranges for the objective coefficients and RHS values.
 *
 * ranges_obj[2*j]   = lower allowable change for c[j]
 * ranges_obj[2*j+1] = upper allowable change for c[j]
 * ranges_rhs[2*i]   = lower allowable change for b[i]
 * ranges_rhs[2*i+1] = upper allowable change for b[i]
 *
 * ranges_obj and ranges_rhs are NULL until hala_lp_sensitivity_obj() /
 * hala_lp_sensitivity_rhs() are called.
 */
typedef struct {
    hala_solve_result_t         base;         /* Unified result (status, x, obj,
                                                 dual_vars, reduced_costs, etc.) */
    hala_lp_basis_t             basis;        /* Simplex basis at termination    */
    hala_lp_optimality_report_t report;       /* Detailed optimality metrics     */
    double*                     row_activity; /* A x values [m]                  */
    double*                     ranges_obj;   /* Obj coefficient ranges [2*n]    */
    double*                     ranges_rhs;   /* RHS ranges [2*m]                */
} hala_lp_result_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 5.  LP presolve options
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_lp_presolve_opts_t
 *
 * Controls which presolve reductions are applied before the main solve.
 * Use hala_lp_presolve_opts_default() to obtain a sensible starting point.
 */
typedef struct {
    int32_t     enabled;               /* 0 = off, 1 = on                      */
    int32_t     max_rounds;            /* Max presolve rounds; 0 = auto        */
    int32_t     remove_fixed;          /* Remove fixed variables (lb == ub)    */
    int32_t     remove_redundant;      /* Remove redundant constraints         */
    int32_t     bound_tightening;      /* Tighten variable bounds              */
    int32_t     coefficient_reduction; /* Reduce large coefficients            */
    int32_t     dual_fixing;           /* Fix variables via dual information   */
} hala_lp_presolve_opts_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 6.  Function declarations
 * ═══════════════════════════════════════════════════════════════════════════ */

/* ── 6.1  Model lifecycle ─────────────────────────────────────────────────── */

/**
 * Allocate and zero-initialise an LP model for n variables and m constraints
 * using a dense constraint matrix.
 * Returns NULL on allocation failure.
 */
HALA_EXPORT hala_lp_model_t* hala_lp_model_create(int64_t n, int64_t m);

/**
 * Allocate and zero-initialise an LP model for n variables and m constraints
 * using a sparse (CSR) constraint matrix with nnz non-zero entries.
 * Returns NULL on allocation failure.
 */
HALA_EXPORT hala_lp_model_t* hala_lp_model_create_sparse(int64_t n,
                                                           int64_t m,
                                                           int64_t nnz);

/**
 * Free all memory owned by model and the struct itself.
 * If model->_pool is non-NULL the entire pool is destroyed; otherwise each
 * pointer field is freed individually.
 * Passing NULL is a no-op.
 */
HALA_EXPORT void hala_lp_model_free(hala_lp_model_t* model);

/**
 * Validate model dimensions, pointer consistency, and bound feasibility.
 * Returns HALA_STATUS_OK if the model is well-formed, or a negative status
 * code with a description available via hala_optim_status_name().
 */
HALA_EXPORT hala_status_t hala_lp_model_validate(const hala_lp_model_t* model);

/* ── 6.2  Solvers ─────────────────────────────────────────────────────────── */

/**
 * hala_lp_solve
 *
 * Main entry point.  Selects the algorithm automatically based on
 * opts->solver (HALA_SOLVER_AUTO lets the library choose) and problem
 * characteristics.  Returns a fully populated hala_lp_result_t.
 *
 * The caller must release result resources with hala_lp_result_free().
 */
HALA_EXPORT hala_lp_result_t hala_lp_solve(const hala_lp_model_t*    model,
                                             const hala_solve_options_t* opts);

/**
 * Solve using the primal simplex method.
 * Equivalent to calling hala_lp_solve() with opts->solver set to
 * HALA_SOLVER_SIMPLEX_PRIMAL.
 */
HALA_EXPORT hala_lp_result_t hala_lp_solve_primal_simplex(
        const hala_lp_model_t*    model,
        const hala_solve_options_t* opts);

/**
 * Solve using the dual simplex method.
 * Equivalent to calling hala_lp_solve() with opts->solver set to
 * HALA_SOLVER_SIMPLEX_DUAL.
 */
HALA_EXPORT hala_lp_result_t hala_lp_solve_dual_simplex(
        const hala_lp_model_t*    model,
        const hala_solve_options_t* opts);

/**
 * Solve using the revised simplex method (sparse basis factorisation).
 * Equivalent to calling hala_lp_solve() with opts->solver set to
 * HALA_SOLVER_SIMPLEX_REVISED.
 */
HALA_EXPORT hala_lp_result_t hala_lp_solve_revised_simplex(
        const hala_lp_model_t*    model,
        const hala_solve_options_t* opts);

/**
 * Solve using a primal-dual interior-point (barrier) method.
 * Equivalent to calling hala_lp_solve() with opts->solver set to
 * HALA_SOLVER_INTERIOR_POINT.
 */
HALA_EXPORT hala_lp_result_t hala_lp_solve_interior_point(
        const hala_lp_model_t*    model,
        const hala_solve_options_t* opts);

/**
 * Return the native LP bridge signature required by the frozen Python
 * workflow before it accepts a loaded LP binary for shadow validation.
 */
HALA_EXPORT const char* hala_lp_frozen_bridge_signature(void);

/**
 * Execute the native frozen LP regression pack inside the loaded binary.
 * Returns 1 when the bridge matches the foundation-frozen native contract.
 */
HALA_EXPORT int32_t hala_lp_frozen_self_test(void);

/**
 * Read a checked-in frozen LP asset as UTF-8 text from
 * asset_root/relative_path.
 * Caller must free *out_data with hala_free().
 */
HALA_EXPORT hala_status_t hala_lp_load_checked_in_asset_text_by_relative_path(
    const char* asset_root,
    const char* relative_path,
    char**      out_data,
    size_t*     out_len
);

/* ── 6.3  Result and diagnostics ─────────────────────────────────────────── */

/**
 * Free all memory owned by result.
 * If result->base._pool is non-NULL the entire pool is destroyed; otherwise
 * each pointer field (including basis arrays and range arrays) is freed
 * individually.  The struct itself is not freed (it may be stack-allocated).
 * Passing NULL is a no-op.
 */
HALA_EXPORT void hala_lp_result_free(hala_lp_result_t* result);

/**
 * Compute a detailed optimality report from a solved model and its result.
 * The returned struct is fully value-typed (no heap pointers) and requires
 * no explicit cleanup.
 *
 * Requires result->base.status >= HALA_OPTIM_OK and valid primal/dual
 * solution vectors in result->base.
 */
HALA_EXPORT hala_lp_optimality_report_t hala_lp_compute_optimality_report(
        const hala_lp_model_t*  model,
        const hala_lp_result_t* result);

/**
 * Allocate and zero-initialise a hala_lp_basis_t for n variables and
 * m constraints.  Returns a zero-initialised struct on allocation failure
 * with valid == 0.
 */
HALA_EXPORT hala_lp_basis_t hala_lp_basis_create(int64_t n, int64_t m);

/**
 * Free all heap memory owned by basis.
 * Does not free the hala_lp_basis_t struct itself (it may be embedded).
 */
HALA_EXPORT void hala_lp_basis_free(hala_lp_basis_t* basis);

/* ── 6.4  Sensitivity analysis ────────────────────────────────────────────── */

/**
 * hala_lp_sensitivity_obj
 *
 * Compute the allowable ranges for each objective coefficient c[j] over
 * which the current basis remains optimal.
 *
 * ranges_out must point to a caller-allocated array of 2*n doubles.
 * On success:
 *   ranges_out[2*j]   = lower allowable change (delta, typically <= 0)
 *   ranges_out[2*j+1] = upper allowable change (delta, typically >= 0)
 *
 * Returns HALA_STATUS_OK on success, or a negative code on failure.
 */
HALA_EXPORT hala_status_t hala_lp_sensitivity_obj(
        const hala_lp_model_t*  model,
        const hala_lp_result_t* result,
        double*                 ranges_out);

/**
 * hala_lp_sensitivity_rhs
 *
 * Compute the allowable ranges for each RHS value b[i] over which the
 * current basis remains feasible.
 *
 * ranges_out must point to a caller-allocated array of 2*m doubles.
 * On success:
 *   ranges_out[2*i]   = lower allowable change (delta, typically <= 0)
 *   ranges_out[2*i+1] = upper allowable change (delta, typically >= 0)
 *
 * Returns HALA_STATUS_OK on success, or a negative code on failure.
 */
HALA_EXPORT hala_status_t hala_lp_sensitivity_rhs(
        const hala_lp_model_t*  model,
        const hala_lp_result_t* result,
        double*                 ranges_out);

/* ── 6.5  Presolve ────────────────────────────────────────────────────────── */

/**
 * Return a hala_lp_presolve_opts_t populated with sensible defaults.
 * (enabled=1, max_rounds=0/auto, all reductions on.)
 */
HALA_EXPORT hala_lp_presolve_opts_t hala_lp_presolve_opts_default(void);

/**
 * Apply presolve reductions to model in-place.
 * The model is modified: redundant constraints and fixed variables may be
 * removed, bounds may be tightened, and coefficients may be scaled.
 *
 * Returns HALA_STATUS_OK on success.
 * Returns HALA_OPTIM_INFEASIBLE if presolve detects infeasibility.
 * Returns HALA_OPTIM_UNBOUNDED  if presolve detects unboundedness.
 */
HALA_EXPORT hala_status_t hala_lp_presolve(hala_lp_model_t*              model,
                                             const hala_lp_presolve_opts_t* opts);

/* ── 6.6  MPS / LP-format IO ─────────────────────────────────────────────── */

/**
 * Read an LP model from an MPS file (fixed or free format, auto-detected).
 * On success *model_out is set to a newly allocated hala_lp_model_t that
 * the caller must free with hala_lp_model_free().
 * Returns HALA_STATUS_OK on success, or a negative code on IO / parse error.
 */
HALA_EXPORT hala_status_t hala_lp_read_mps(const char*       filename,
                                             hala_lp_model_t** model_out);

/**
 * Write an LP model to an MPS file (free MPS format).
 * Returns HALA_STATUS_OK on success, or a negative code on IO error.
 */
HALA_EXPORT hala_status_t hala_lp_write_mps(const char*            filename,
                                              const hala_lp_model_t* model);

/**
 * Read an LP model from a file in LP format (CPLEX / GLPK style).
 * On success *model_out is set to a newly allocated hala_lp_model_t that
 * the caller must free with hala_lp_model_free().
 * Returns HALA_STATUS_OK on success, or a negative code on IO / parse error.
 */
HALA_EXPORT hala_status_t hala_lp_read_lp_format(const char*       filename,
                                                   hala_lp_model_t** model_out);

/**
 * Write an LP model to a file in LP format (CPLEX / GLPK style).
 * Returns HALA_STATUS_OK on success, or a negative code on IO error.
 */
HALA_EXPORT hala_status_t hala_lp_write_lp_format(const char*            filename,
                                                    const hala_lp_model_t* model);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_LP_H */
