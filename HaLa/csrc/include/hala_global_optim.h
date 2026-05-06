/**
 * hala_global_optim.h - Global optimization algorithms
 *
 * Provides methods for finding global optima including:
 * - Branch-and-bound with convex relaxations
 * - Differential evolution
 * - Simulated annealing
 * - Particle swarm optimization
 */
#ifndef HALA_GLOBAL_OPTIM_H
#define HALA_GLOBAL_OPTIM_H

#include "hala_optim_base.h"
#include "hala_nonlinear_optim.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * Global optimization result
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_optim_status_t status;
    double              obj_value;      /* Best objective found */
    double              obj_bound;      /* Best lower bound (if available) */
    double*             x;              /* Best solution [n] */

    int32_t             iterations;
    int32_t             n_feval;
    double              solve_time;

    hala_solve_log_t    log;
    hala_pool_t*        _pool;
} hala_global_result_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Differential Evolution
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t population_size;    /* Population size (default: 10*n) */
    double  F;                  /* Differential weight (0.5-1.0) */
    double  CR;                 /* Crossover probability (0.5-0.9) */
    int32_t strategy;           /* DE strategy variant */
} hala_de_options_t;

HALA_EXPORT hala_global_result_t hala_global_solve_differential_evolution(
    hala_nlp_obj_func_t         obj,
    int64_t                     n,
    const double*               lb,
    const double*               ub,
    const hala_de_options_t*    de_opts,
    const hala_solve_options_t* opts,
    void*                       user_data
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Simulated Annealing
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    double  T_init;             /* Initial temperature */
    double  T_min;              /* Minimum temperature */
    double  alpha;              /* Cooling rate (0.8-0.99) */
    int32_t steps_per_temp;     /* Steps at each temperature */
} hala_sa_options_t;

HALA_EXPORT hala_global_result_t hala_global_solve_simulated_annealing(
    hala_nlp_obj_func_t         obj,
    const double*               x0,
    int64_t                     n,
    const double*               lb,
    const double*               ub,
    const hala_sa_options_t*    sa_opts,
    const hala_solve_options_t* opts,
    void*                       user_data
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Particle Swarm Optimization
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t swarm_size;         /* Number of particles */
    double  omega;              /* Inertia weight */
    double  phi_p;              /* Cognitive parameter */
    double  phi_g;              /* Social parameter */
} hala_pso_options_t;

HALA_EXPORT hala_global_result_t hala_global_solve_particle_swarm(
    hala_nlp_obj_func_t         obj,
    int64_t                     n,
    const double*               lb,
    const double*               ub,
    const hala_pso_options_t*   pso_opts,
    const hala_solve_options_t* opts,
    void*                       user_data
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Result management
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT void hala_global_result_free(hala_global_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_GLOBAL_OPTIM_H */
