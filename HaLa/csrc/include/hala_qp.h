/**
 * hala_qp.h - Quadratic Programming solver interface
 *
 * Provides active-set and interior-point methods for solving convex QP:
 *
 *   minimize    (1/2) x^T Q x + c^T x
 *   subject to  b_lower <= A x <= b_upper
 *               lb      <=   x <= ub
 *
 * Dependency chain:
 *   hala_platform.h -> hala_memory.h -> hala_optim_base.h -> hala_qp.h
 */
#ifndef HALA_QP_H
#define HALA_QP_H

#include "hala_optim_base.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * QP model object
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t             n;              /* Number of variables                  */
    int64_t             m;              /* Number of constraints                */

    /* Objective: (1/2) x^T Q x + c^T x + obj_offset */
    double*             Q;              /* Hessian matrix [n x n], row-major    */
    hala_sparse_csr_t*  Q_sparse;       /* Sparse Hessian (CSR), NULL if dense  */
    double*             c;              /* Linear cost vector [n]               */
    double              obj_offset;     /* Constant offset                      */

    /* Constraints: b_lower <= A x <= b_upper */
    double*             A;              /* Dense constraint matrix [m x n]      */
    hala_sparse_csr_t*  A_sparse;       /* Sparse constraint matrix (CSR)       */
    double*             b_lower;        /* Constraint lower bounds [m]          */
    double*             b_upper;        /* Constraint upper bounds [m]          */
    hala_constraint_type_t* con_types;  /* Constraint types [m]                 */

    /* Variable bounds */
    double*             lb;             /* Variable lower bounds [n]            */
    double*             ub;             /* Variable upper bounds [n]            */

    /* Names (optional) */
    const char**        var_names;      /* Variable names [n]                   */
    const char**        con_names;      /* Constraint names [m]                 */
    const char*         model_name;     /* Model name                           */

    hala_pool_t*        _pool;          /* Memory pool                          */
} hala_qp_model_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * QP result
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_optim_status_t status;         /* Solver status                        */
    double              obj_value;      /* Optimal objective value              */
    double*             x;              /* Primal solution [n]                  */
    double*             dual_vars;      /* Dual variables [m]                   */
    double*             reduced_costs;  /* Reduced costs [n]                    */
    int32_t*            basis_status;   /* Basis status [n]                     */

    int32_t             iterations;     /* Number of iterations                 */
    int32_t             n_feval;        /* Function evaluations                 */
    double              solve_time;     /* Wall-clock time (seconds)            */

    hala_solve_log_t    log;            /* Detailed iteration log               */
    hala_pool_t*        _pool;          /* Memory pool                          */
} hala_qp_result_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Model lifecycle
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_qp_model_t* hala_qp_model_create(int64_t n, int64_t m);
HALA_EXPORT void hala_qp_model_free(hala_qp_model_t* model);
HALA_EXPORT hala_status_t hala_qp_model_validate(const hala_qp_model_t* model);

/* ═══════════════════════════════════════════════════════════════════════════
 * Solvers
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_qp_solve_active_set - Active-set method for convex QP
 *
 * Suitable for small to medium-scale problems with dense Hessian.
 * Warm-start capable.
 */
HALA_EXPORT hala_qp_result_t hala_qp_solve_active_set(
    const hala_qp_model_t*      model,
    const hala_solve_options_t* opts
);

/**
 * hala_qp_solve_interior_point - Primal-dual interior-point method
 *
 * Suitable for large-scale problems, especially with sparse matrices.
 * Polynomial-time convergence for convex QP.
 */
HALA_EXPORT hala_qp_result_t hala_qp_solve_interior_point(
    const hala_qp_model_t*      model,
    const hala_solve_options_t* opts
);

/**
 * hala_qp_solve - Automatic solver selection
 */
HALA_EXPORT hala_qp_result_t hala_qp_solve(
    const hala_qp_model_t*      model,
    const hala_solve_options_t* opts
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Result management
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT void hala_qp_result_free(hala_qp_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_QP_H */
