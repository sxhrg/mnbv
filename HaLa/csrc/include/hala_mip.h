/**
 * hala_mip.h - Mixed Integer Programming solver interface
 *
 * Provides branch-and-bound and branch-and-cut methods for:
 *
 *   minimize    c^T x
 *   subject to  b_lower <= A x <= b_upper
 *               lb <= x <= ub
 *               x_i integer for i in I
 */
#ifndef HALA_MIP_H
#define HALA_MIP_H

#include "hala_optim_base.h"
#include "hala_lp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * MIP model (extends LP model with integrality constraints)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_lp_model_t* lp_model;      /* Base LP relaxation */
    hala_var_type_t* var_types;     /* Variable types [n] */

    /* MIP-specific parameters */
    double           mip_gap_abs;   /* Absolute MIP gap tolerance */
    double           mip_gap_rel;   /* Relative MIP gap tolerance */
    int32_t          max_nodes;     /* Max branch-and-bound nodes */
    int32_t          max_cuts;      /* Max cutting planes per round */

    hala_pool_t*     _pool;
} hala_mip_model_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * MIP result
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_optim_status_t status;
    double              obj_value;      /* Best integer solution value */
    double              obj_bound;      /* Best bound (lower/upper) */
    double              mip_gap;        /* Optimality gap */
    double*             x;              /* Integer solution [n] */

    int32_t             iterations;
    int32_t             nodes_explored; /* Branch-and-bound nodes */
    int32_t             cuts_added;     /* Total cuts added */
    double              solve_time;

    hala_solve_log_t    log;
    hala_pool_t*        _pool;
} hala_mip_result_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Model lifecycle
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_mip_model_t* hala_mip_model_create(int64_t n, int64_t m);
HALA_EXPORT void hala_mip_model_free(hala_mip_model_t* model);
HALA_EXPORT hala_status_t hala_mip_model_validate(const hala_mip_model_t* model);

/* ═══════════════════════════════════════════════════════════════════════════
 * Solvers
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_mip_solve_branch_and_bound - Branch-and-bound algorithm
 */
HALA_EXPORT hala_mip_result_t hala_mip_solve_branch_and_bound(
    const hala_mip_model_t*     model,
    const hala_solve_options_t* opts
);

/**
 * hala_mip_solve_branch_and_cut - Branch-and-cut with cutting planes
 */
HALA_EXPORT hala_mip_result_t hala_mip_solve_branch_and_cut(
    const hala_mip_model_t*     model,
    const hala_solve_options_t* opts
);

/**
 * hala_mip_solve - Automatic solver selection
 */
HALA_EXPORT hala_mip_result_t hala_mip_solve(
    const hala_mip_model_t*     model,
    const hala_solve_options_t* opts
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Result management
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT void hala_mip_result_free(hala_mip_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MIP_H */
