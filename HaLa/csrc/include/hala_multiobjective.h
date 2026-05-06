/**
 * hala_multiobjective.h - Multi-objective optimization
 *
 * Provides methods for solving multi-objective optimization problems:
 * - Weighted sum method
 * - Epsilon-constraint method
 * - Pareto front generation
 * - NSGA-II (Non-dominated Sorting Genetic Algorithm)
 */
#ifndef HALA_MULTIOBJECTIVE_H
#define HALA_MULTIOBJECTIVE_H

#include "hala_optim_base.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * Multi-objective problem definition
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef void (*hala_mo_obj_func_t)(const double* x, int64_t n, int64_t n_obj, double* f, void* user_data);

typedef struct {
    int64_t             n;          /* Number of variables */
    int64_t             n_obj;      /* Number of objectives */
    hala_mo_obj_func_t  objectives; /* Multi-objective function */
    double*             lb;         /* Lower bounds [n] */
    double*             ub;         /* Upper bounds [n] */
    void*               user_data;
    hala_pool_t*        _pool;
} hala_mo_problem_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Pareto front representation
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t  n_solutions;       /* Number of Pareto-optimal solutions */
    int64_t  n;                 /* Problem dimension */
    int64_t  n_obj;             /* Number of objectives */
    double** x_pareto;          /* Pareto solutions [n_solutions][n] */
    double** f_pareto;          /* Objective values [n_solutions][n_obj] */
    hala_pool_t* _pool;
} hala_pareto_front_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Multi-objective result
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_optim_status_t  status;
    hala_pareto_front_t* pareto_front;  /* Pareto-optimal solutions */
    int32_t              iterations;
    int32_t              n_feval;
    double               solve_time;
    hala_solve_log_t     log;
    hala_pool_t*         _pool;
} hala_mo_result_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Problem lifecycle
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_mo_problem_t* hala_mo_problem_create(int64_t n, int64_t n_obj);
HALA_EXPORT void hala_mo_problem_free(hala_mo_problem_t* problem);

/* ═══════════════════════════════════════════════════════════════════════════
 * Solvers
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * hala_mo_solve_weighted_sum - Weighted sum method
 *
 * Solves: minimize sum_i w_i * f_i(x)
 * Generates Pareto front by varying weights.
 */
HALA_EXPORT hala_mo_result_t hala_mo_solve_weighted_sum(
    const hala_mo_problem_t*    problem,
    int32_t                     n_weights,
    const hala_solve_options_t* opts
);

/**
 * hala_mo_solve_epsilon_constraint - Epsilon-constraint method
 *
 * Solves: minimize f_1(x) subject to f_i(x) <= epsilon_i for i > 1
 */
HALA_EXPORT hala_mo_result_t hala_mo_solve_epsilon_constraint(
    const hala_mo_problem_t*    problem,
    const double*               epsilon_grid,
    int32_t                     n_grid_points,
    const hala_solve_options_t* opts
);

/**
 * hala_mo_solve_nsga2 - NSGA-II genetic algorithm
 *
 * Non-dominated sorting genetic algorithm for multi-objective optimization.
 */
HALA_EXPORT hala_mo_result_t hala_mo_solve_nsga2(
    const hala_mo_problem_t*    problem,
    int32_t                     population_size,
    const hala_solve_options_t* opts
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Pareto front utilities
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT void hala_pareto_front_free(hala_pareto_front_t* front);

/**
 * Check if solution a dominates solution b
 */
HALA_EXPORT int hala_pareto_dominates(const double* f_a, const double* f_b, int64_t n_obj);

/* ═══════════════════════════════════════════════════════════════════════════
 * Result management
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT void hala_mo_result_free(hala_mo_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MULTIOBJECTIVE_H */
