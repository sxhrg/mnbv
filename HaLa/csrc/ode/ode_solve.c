/**
 * ode_solve.c - Unified ODE/DAE solve entry point
 *
 * Dispatches to the appropriate solver kernel (RK4, DOPRI5, BDF, Adams)
 * based on configuration or auto-detection. Implements Hairer-Norsett-Wanner
 * initial step size estimation.
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_platform.h"
#include "../include/hala_ode.h"
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

HALA_EXPORT hala_status_t hala_ode_trajectory_finalize(hala_ode_trajectory_t* traj);


static hala_ode_sol_status_t solve_sdirk_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats);
static hala_ode_sol_status_t transfer_result_to_trajectory(
    const hala_ode_result_t* res,
    int64_t                  n_vars,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats);

/* ══════════════════════════════════════════════════════════════════
 *  Platform-specific high-resolution timer
 * ══════════════════════════════════════════════════════════════════ */

#ifdef HALA_WINDOWS
#include <windows.h>
static double get_time_ms(void)
{
    LARGE_INTEGER freq, cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    return (double)cnt.QuadPart / (double)freq.QuadPart * 1000.0;
}
#else
#include <time.h>
static double get_time_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}
#endif

/* ══════════════════════════════════════════════════════════════════
 *  Helper: vector norm (Euclidean / RMS)
 * ══════════════════════════════════════════════════════════════════ */

static double vec_rms_norm(const double* v, int64_t n)
{
    if (n <= 0) return 0.0;
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++)
        sum += v[i] * v[i];
    return sqrt(sum / (double)n);
}

static bool hala_ode_system_requires_implicit_dispatch(const hala_ode_system_t* sys)
{
    if (!sys) return false;

    return sys->type == HALA_ODE_IMPLICIT ||
           sys->type == HALA_ODE_DAE_INDEX1 ||
           sys->type == HALA_ODE_DAE_INDEX2 ||
           sys->type == HALA_ODE_DAE_INDEX3 ||
           sys->mass != NULL;
}

static bool hala_ode_system_requires_mass_preserving_dispatch(const hala_ode_system_t* sys)
{
    if (!sys) return false;

    return sys->type == HALA_ODE_DAE_INDEX1 ||
           sys->type == HALA_ODE_DAE_INDEX2 ||
           sys->type == HALA_ODE_DAE_INDEX3 ||
           sys->mass != NULL;
}

static bool hala_ode_system_type_supported_for_unified_solve(
    hala_ode_system_type_t type)
{
    return type == HALA_ODE_EXPLICIT ||
           type == HALA_ODE_IMPLICIT ||
           type == HALA_ODE_DAE_INDEX1 ||
           type == HALA_ODE_DAE_INDEX2 ||
           type == HALA_ODE_DAE_INDEX3 ||
           type == HALA_ODE_SDE ||
           type == HALA_ODE_HAMILTONIAN ||
           type == HALA_ODE_HYBRID;
}

static const char* hala_ode_system_type_not_implemented_message(
    hala_ode_system_type_t type)
{
    switch (type) {
    case HALA_ODE_DDE:
        return "delay differential equation runtime is not implemented";
    default:
        return "requested system type is not implemented";
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  Auto solver selection
 * ══════════════════════════════════════════════════════════════════ */

static hala_ode_solver_type_t auto_select_solver(const hala_ode_system_t* sys)
{
    /*
     * Preserve implicit-form, mass-matrix and DAE semantics through the SDIRK
     * path. Explicit kernels should not be auto-selected for these systems.
     */
    if (hala_ode_system_requires_implicit_dispatch(sys)) {
        return HALA_SOLVER_SDIRK;
    }

    if (sys && sys->type == HALA_ODE_SDE) {
        return HALA_SOLVER_RK4;
    }

    /* Large system with Jacobian provided -> likely stiff, use BDF */
    if (sys->jacobian != NULL && sys->n_vars > 50) {
        return HALA_SOLVER_BDF;
    }

    /* Default: DOPRI5 (good general-purpose adaptive solver) */
    return HALA_SOLVER_DOPRI5;
}

static hala_ode_solver_type_t resolve_solver_dispatch(
    const hala_ode_system_t* sys,
    hala_ode_solver_type_t   solver)
{
    const bool requires_implicit_dispatch = hala_ode_system_requires_implicit_dispatch(sys);
    const bool requires_mass_preserving_dispatch =
        hala_ode_system_requires_mass_preserving_dispatch(sys);

    switch (solver) {
    case HALA_SOLVER_RK4:
    case HALA_SOLVER_DOPRI5:
    case HALA_SOLVER_ADAMS:
        if (requires_implicit_dispatch) {
            return HALA_SOLVER_SDIRK;
        }
        return solver;
    case HALA_SOLVER_DOPRI853:
    case HALA_SOLVER_VERNER65:
        /*
         * Higher-order explicit profiles are available for standard ODE systems,
         * but implicit-form problems still need to preserve their semantics
         * through the SDIRK path.
         */
        if (requires_implicit_dispatch) {
            return HALA_SOLVER_SDIRK;
        }
        return solver;
    case HALA_SOLVER_BDF:
    case HALA_SOLVER_RADAU:
        /*
         * The legacy BDF/Radau adapters only preserve standard ODE semantics.
         * Route mass-matrix and DAE systems through SDIRK so the native runtime
         * does not silently drop the bound mass operator.
         */
        if (requires_mass_preserving_dispatch) {
            return HALA_SOLVER_SDIRK;
        }
        return solver;
    case HALA_SOLVER_ROSENBROCK:
        /*
         * The Rosenbrock kernel is only defined for standard ODEs. Preserve
         * mass-matrix and DAE semantics by routing those requests through SDIRK.
         */
        if (requires_mass_preserving_dispatch) {
            return HALA_SOLVER_SDIRK;
        }
        return HALA_SOLVER_ROSENBROCK;
    default:
        return solver;
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  Hairer-Norsett-Wanner initial step size estimation
 *
 *  Reference: Hairer, Norsett, Wanner - "Solving Ordinary Differential
 *  Equations I", Section II.4, Algorithm for automatic step size selection.
 * ══════════════════════════════════════════════════════════════════ */

static double estimate_initial_step(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end)
{
    int64_t n = sys->n_vars;
    double  t0 = ic->t0;
    double  rtol = cfg->rtol;
    double  atol = cfg->atol;
    double  h_min = cfg->h_min;
    double  h_max = cfg->h_max;
    double  span = fabs(t_end - t0);

    if (span <= 0.0) return h_min > 0.0 ? h_min : 1e-6;

    /* Allocate workspace */
    double* f0  = (double*)hala_calloc((size_t)n, sizeof(double));
    double* f1  = (double*)hala_calloc((size_t)n, sizeof(double));
    double* y1  = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!f0 || !f1 || !y1) {
        hala_free(f0); hala_free(f1); hala_free(y1);
        /* Fallback: 0.1% of integration span */
        double h = 0.001 * span;
        if (h_min > 0.0 && h < h_min) h = h_min;
        if (h_max > 0.0 && h_max < HUGE_VAL && h > h_max) h = h_max;
        return h;
    }

    /* Evaluate f(t0, y0) */
    sys->rhs(t0, ic->y0, f0, n, sys->user_ctx);

    /* Compute norms */
    double d0 = vec_rms_norm(ic->y0, n);
    double d1 = vec_rms_norm(f0, n);

    /* Step 1: h0 = 0.01 * d0 / d1 */
    double h0;
    if (d0 < 1e-5 || d1 < 1e-5) {
        h0 = 1e-6;
    } else {
        h0 = 0.01 * d0 / d1;
    }

    /* Clamp to span */
    if (h0 > 0.1 * span) h0 = 0.1 * span;

    /* Step 2: Explicit Euler step y1 = y0 + h0 * f0 */
    for (int64_t i = 0; i < n; i++)
        y1[i] = ic->y0[i] + h0 * f0[i];

    /* Evaluate f(t0 + h0, y1) */
    sys->rhs(t0 + h0, y1, f1, n, sys->user_ctx);

    /* Step 3: Estimate second derivative norm
     * d2 = || f1 - f0 || / h0  (approximation of ||y''||) */
    double d2_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double sc = atol + rtol * fabs(ic->y0[i]);
        double diff = (f1[i] - f0[i]) / (sc > 0.0 ? sc : 1.0);
        d2_sum += diff * diff;
    }
    double d2 = sqrt(d2_sum / (double)n) / h0;

    /* Step 4: Propose h1 based on order p=5 (DOPRI5 default)
     * h1 = (0.01 / max(d1, d2))^(1/(p+1)) */
    double max_d = (d1 > d2) ? d1 : d2;
    double h1;
    if (max_d <= 1e-15) {
        h1 = HALA_MAX(1e-6, h0 * 1e-3);
    } else {
        h1 = pow(0.01 / max_d, 1.0 / 6.0); /* 1/(p+1) = 1/6 for p=5 */
    }

    /* Step 5: h = min(100 * h0, h1) */
    double h = HALA_MIN(100.0 * h0, h1);

    /* Clamp to [h_min, h_max] and span */
    if (h > span) h = span;
    if (h_min > 0.0 && h < h_min) h = h_min;
    if (h_max > 0.0 && h_max < HUGE_VAL && h > h_max) h = h_max;
    if (h <= 0.0) h = 1e-10;

    hala_free(f0);
    hala_free(f1);
    hala_free(y1);
    return h;
}

#define HALA_SDIRK_GAMMA          0.29289321881345247560
#define HALA_SDIRK_A21            (1.0 - HALA_SDIRK_GAMMA)
#define HALA_SDIRK_ORDER          2
#define HALA_SDIRK_EMBEDDED_ORDER 1
#define HALA_SDIRK_STEP_SAFETY    0.9
#define HALA_SDIRK_STEP_FAC_MIN   0.2
#define HALA_SDIRK_STEP_FAC_MAX   5.0

#define HALA_ROSENBROCK_D               0.29289321881345247560
#define HALA_ROSENBROCK_E32             7.41421356237309504880
#define HALA_ROSENBROCK_ORDER           2
#define HALA_ROSENBROCK_STEP_SAFETY     0.9
#define HALA_ROSENBROCK_STEP_FAC_MIN    0.2
#define HALA_ROSENBROCK_STEP_FAC_MAX    5.0

#define HALA_EXPLICIT_EXTRAP_BASE_ORDER 5
#define HALA_EXPLICIT_EXTRAP_MAX_LEVELS 4
#define HALA_EXPLICIT_STEP_SAFETY       0.9
#define HALA_EXPLICIT_STEP_FAC_MIN      0.2
#define HALA_EXPLICIT_STEP_FAC_MAX      5.0

typedef struct {
    double* k1;
    double* k2;
    double* k3;
    double* k4;
    double* k5;
    double* k6;
    double* y_tmp;
    double* substep_state;
    double* substep_next;
    double* candidate;
    double* embedded;
    double* err_est;
    double* table[HALA_EXPLICIT_EXTRAP_MAX_LEVELS][HALA_EXPLICIT_EXTRAP_MAX_LEVELS];
} hala_ode_explicit_extrap_workspace_t;

static void hala_ode_explicit_extrap_workspace_release(
    hala_ode_explicit_extrap_workspace_t* work)
{
    if (!work) return;

    hala_free(work->k1);
    hala_free(work->k2);
    hala_free(work->k3);
    hala_free(work->k4);
    hala_free(work->k5);
    hala_free(work->k6);
    hala_free(work->y_tmp);
    hala_free(work->substep_state);
    hala_free(work->substep_next);
    hala_free(work->candidate);
    hala_free(work->embedded);
    hala_free(work->err_est);

    for (int32_t i = 0; i < HALA_EXPLICIT_EXTRAP_MAX_LEVELS; i++) {
        for (int32_t j = 0; j < HALA_EXPLICIT_EXTRAP_MAX_LEVELS; j++) {
            hala_free(work->table[i][j]);
            work->table[i][j] = NULL;
        }
    }

    memset(work, 0, sizeof(*work));
}

static hala_status_t hala_ode_explicit_extrap_workspace_init(
    hala_ode_explicit_extrap_workspace_t* work,
    int64_t                               n_vars)
{
    if (!work || n_vars <= 0) return HALA_ERR_INVALID_ARG;

    memset(work, 0, sizeof(*work));

    work->k1 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->k2 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->k3 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->k4 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->k5 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->k6 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->y_tmp = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->substep_state = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->substep_next = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->candidate = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->embedded = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    work->err_est = (double*)hala_alloc((size_t)n_vars * sizeof(double));

    if (!work->k1 || !work->k2 || !work->k3 || !work->k4 ||
        !work->k5 || !work->k6 || !work->y_tmp ||
        !work->substep_state || !work->substep_next ||
        !work->candidate || !work->embedded || !work->err_est) {
        hala_ode_explicit_extrap_workspace_release(work);
        return HALA_ERR_ALLOC;
    }

    for (int32_t i = 0; i < HALA_EXPLICIT_EXTRAP_MAX_LEVELS; i++) {
        for (int32_t j = 0; j <= i; j++) {
            work->table[i][j] = (double*)hala_alloc((size_t)n_vars * sizeof(double));
            if (!work->table[i][j]) {
                hala_ode_explicit_extrap_workspace_release(work);
                return HALA_ERR_ALLOC;
            }
        }
    }

    return HALA_OK;
}

static hala_status_t hala_ode_dopri5_fixed_step(
    const hala_ode_system_t*                  sys,
    double                                    t,
    const double*                             y,
    int64_t                                   n_vars,
    double                                    h,
    hala_ode_explicit_extrap_workspace_t*     work,
    double*                                   y_out,
    hala_ode_stats_t*                         stats)
{
    if (!sys || !y || !work || !y_out || n_vars <= 0) return HALA_ERR_INVALID_ARG;

    sys->rhs(t, y, work->k1, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        work->y_tmp[i] = y[i] + h * (1.0 / 5.0) * work->k1[i];
    }
    sys->rhs(t + h * (1.0 / 5.0), work->y_tmp, work->k2, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        work->y_tmp[i] = y[i] + h * (
            (3.0 / 40.0) * work->k1[i] +
            (9.0 / 40.0) * work->k2[i]);
    }
    sys->rhs(t + h * (3.0 / 10.0), work->y_tmp, work->k3, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        work->y_tmp[i] = y[i] + h * (
            (44.0 / 45.0) * work->k1[i] +
            (-56.0 / 15.0) * work->k2[i] +
            (32.0 / 9.0) * work->k3[i]);
    }
    sys->rhs(t + h * (4.0 / 5.0), work->y_tmp, work->k4, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        work->y_tmp[i] = y[i] + h * (
            (19372.0 / 6561.0) * work->k1[i] +
            (-25360.0 / 2187.0) * work->k2[i] +
            (64448.0 / 6561.0) * work->k3[i] +
            (-212.0 / 729.0) * work->k4[i]);
    }
    sys->rhs(t + h * (8.0 / 9.0), work->y_tmp, work->k5, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        work->y_tmp[i] = y[i] + h * (
            (9017.0 / 3168.0) * work->k1[i] +
            (-355.0 / 33.0) * work->k2[i] +
            (46732.0 / 5247.0) * work->k3[i] +
            (49.0 / 176.0) * work->k4[i] +
            (-5103.0 / 18656.0) * work->k5[i]);
    }
    sys->rhs(t + h, work->y_tmp, work->k6, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        y_out[i] = y[i] + h * (
            (35.0 / 384.0) * work->k1[i] +
            (500.0 / 1113.0) * work->k3[i] +
            (125.0 / 192.0) * work->k4[i] +
            (-2187.0 / 6784.0) * work->k5[i] +
            (11.0 / 84.0) * work->k6[i]);
    }

    return HALA_OK;
}

static hala_status_t hala_ode_dopri5_integrate_substeps(
    const hala_ode_system_t*                  sys,
    double                                    t,
    const double*                             y,
    int64_t                                   n_vars,
    double                                    h,
    int32_t                                   n_substeps,
    hala_ode_explicit_extrap_workspace_t*     work,
    double*                                   y_out,
    hala_ode_stats_t*                         stats)
{
    const size_t y_bytes = (size_t)n_vars * sizeof(double);
    double sub_h;
    double t_sub = t;

    if (!sys || !y || !work || !y_out || n_vars <= 0 || n_substeps <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    memcpy(work->substep_state, y, y_bytes);
    sub_h = h / (double)n_substeps;

    for (int32_t step = 0; step < n_substeps; step++) {
        hala_status_t status = hala_ode_dopri5_fixed_step(
            sys,
            t_sub,
            work->substep_state,
            n_vars,
            sub_h,
            work,
            work->substep_next,
            stats);
        if (status != HALA_OK) return status;

        memcpy(work->substep_state, work->substep_next, y_bytes);
        t_sub += sub_h;
    }

    memcpy(y_out, work->substep_state, y_bytes);
    return HALA_OK;
}

static hala_status_t hala_ode_explicit_extrapolated_step(
    const hala_ode_system_t*                  sys,
    double                                    t,
    const double*                             y,
    int64_t                                   n_vars,
    double                                    h,
    int32_t                                   levels,
    hala_ode_explicit_extrap_workspace_t*     work,
    hala_ode_stats_t*                         stats)
{
    const size_t y_bytes = (size_t)n_vars * sizeof(double);

    if (!sys || !y || !work || n_vars <= 0) return HALA_ERR_INVALID_ARG;
    if (levels <= 0 || levels > HALA_EXPLICIT_EXTRAP_MAX_LEVELS) {
        return HALA_ERR_INVALID_ARG;
    }

    for (int32_t level = 0; level < levels; level++) {
        const int32_t n_substeps = 1 << level;
        hala_status_t status = hala_ode_dopri5_integrate_substeps(
            sys,
            t,
            y,
            n_vars,
            h,
            n_substeps,
            work,
            work->table[level][0],
            stats);
        if (status != HALA_OK) return status;

        for (int32_t col = 1; col <= level; col++) {
            const double denominator =
                pow(2.0, (double)(HALA_EXPLICIT_EXTRAP_BASE_ORDER + col - 1)) - 1.0;
            if (!isfinite(denominator) || fabs(denominator) <= DBL_EPSILON) {
                return HALA_ERR_INVALID_ARG;
            }

            for (int64_t i = 0; i < n_vars; i++) {
                const double current = work->table[level][col - 1][i];
                const double previous = work->table[level - 1][col - 1][i];
                work->table[level][col][i] =
                    current + (current - previous) / denominator;
            }
        }
    }

    memcpy(work->candidate, work->table[levels - 1][levels - 1], y_bytes);
    if (levels > 1) {
        memcpy(work->embedded, work->table[levels - 1][levels - 2], y_bytes);
    } else {
        memcpy(work->embedded, work->table[levels - 1][0], y_bytes);
    }

    for (int64_t i = 0; i < n_vars; i++) {
        work->err_est[i] = work->candidate[i] - work->embedded[i];
    }

    return HALA_OK;
}

static double hala_ode_explicit_suggest_step(
    const hala_ode_config_t* cfg,
    double                   h_current,
    double                   err_norm,
    int32_t                  order,
    bool                     accepted,
    double                   remaining)
{
    double factor;
    double h_new;

    if (!cfg || h_current <= 0.0 || order <= 0) return 0.0;

    if (!isfinite(err_norm) || err_norm <= 0.0) {
        factor = HALA_EXPLICIT_STEP_FAC_MAX;
    } else {
        factor = HALA_EXPLICIT_STEP_SAFETY * pow(err_norm, -1.0 / (double)order);
    }

    factor = HALA_MIN(HALA_MAX(factor, HALA_EXPLICIT_STEP_FAC_MIN), HALA_EXPLICIT_STEP_FAC_MAX);
    if (!accepted && factor > 1.0) factor = 1.0;

    h_new = h_current * factor;
    if (!isfinite(h_new) || h_new <= 0.0) {
        h_new = h_current * HALA_EXPLICIT_STEP_FAC_MIN;
    }

    if (cfg->h_min > 0.0 && h_new < cfg->h_min) h_new = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h_new > cfg->h_max) {
        h_new = cfg->h_max;
    }
    if (remaining > 0.0 && h_new > remaining) h_new = remaining;

    return h_new;
}

typedef struct {
    double*  y_stage;
    double*  rhs_stage;
    double*  residual;
    double*  delta;
    double*  jacobian;
    double*  matrix;
    double*  mass;
    double*  rhs_tmp;
    double*  y_tmp;
    int64_t* pivot;
} hala_ode_sdirk_workspace_t;

static void hala_ode_sdirk_workspace_release(hala_ode_sdirk_workspace_t* work)
{
    if (!work) return;

    hala_free(work->y_stage);
    hala_free(work->rhs_stage);
    hala_free(work->residual);
    hala_free(work->delta);
    hala_free(work->jacobian);
    hala_free(work->matrix);
    hala_free(work->mass);
    hala_free(work->rhs_tmp);
    hala_free(work->y_tmp);
    hala_free(work->pivot);
    memset(work, 0, sizeof(*work));
}

static hala_status_t hala_ode_sdirk_workspace_init(
    hala_ode_sdirk_workspace_t* work,
    int64_t                     n_vars)
{
    if (!work) return HALA_ERR_NULL_PTR;
    if (n_vars <= 0) return HALA_ERR_INVALID_ARG;

    memset(work, 0, sizeof(*work));

    work->y_stage = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    work->rhs_stage = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    work->residual = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    work->delta = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    work->rhs_tmp = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    work->y_tmp = (double*)hala_calloc((size_t)n_vars, sizeof(double));
    work->pivot = (int64_t*)hala_calloc((size_t)n_vars, sizeof(int64_t));
    work->jacobian = (double*)hala_calloc((size_t)n_vars * (size_t)n_vars, sizeof(double));
    work->matrix = (double*)hala_calloc((size_t)n_vars * (size_t)n_vars, sizeof(double));
    work->mass = (double*)hala_calloc((size_t)n_vars * (size_t)n_vars, sizeof(double));

    if (!work->y_stage || !work->rhs_stage || !work->residual || !work->delta ||
        !work->rhs_tmp || !work->y_tmp || !work->pivot ||
        !work->jacobian || !work->matrix || !work->mass) {
        hala_ode_sdirk_workspace_release(work);
        return HALA_ERR_ALLOC;
    }

    return HALA_OK;
}

static int hala_ode_lu_factor_dense(double* A, int64_t n, int64_t* pivot)
{
    for (int64_t k = 0; k < n; k++) {
        double max_val = 0.0;
        int64_t max_row = k;

        for (int64_t i = k; i < n; i++) {
            double value = fabs(A[i * n + k]);
            if (value > max_val) {
                max_val = value;
                max_row = i;
            }
        }

        pivot[k] = max_row;
        if (max_val < 1.0e-30) return -1;

        if (max_row != k) {
            for (int64_t j = 0; j < n; j++) {
                double tmp = A[k * n + j];
                A[k * n + j] = A[max_row * n + j];
                A[max_row * n + j] = tmp;
            }
        }

        {
            double inv_diag = 1.0 / A[k * n + k];
            for (int64_t i = k + 1; i < n; i++) {
                double factor = A[i * n + k] * inv_diag;
                A[i * n + k] = factor;
                for (int64_t j = k + 1; j < n; j++) {
                    A[i * n + j] -= factor * A[k * n + j];
                }
            }
        }
    }

    return 0;
}

static void hala_ode_lu_solve_dense(
    const double*  LU,
    int64_t        n,
    const int64_t* pivot,
    double*        b)
{
    for (int64_t i = 0; i < n; i++) {
        if (pivot[i] != i) {
            double tmp = b[i];
            b[i] = b[pivot[i]];
            b[pivot[i]] = tmp;
        }
    }

    for (int64_t i = 1; i < n; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < i; j++) {
            sum += LU[i * n + j] * b[j];
        }
        b[i] -= sum;
    }

    for (int64_t i = n - 1; i >= 0; i--) {
        double sum = 0.0;
        for (int64_t j = i + 1; j < n; j++) {
            sum += LU[i * n + j] * b[j];
        }
        b[i] = (b[i] - sum) / LU[i * n + i];
    }
}

static hala_status_t hala_ode_sdirk_fill_mass_matrix(
    const hala_ode_system_t* sys,
    double                   t,
    int64_t                  n_vars,
    double*                  mass)
{
    if (!sys || !mass) return HALA_ERR_NULL_PTR;

    if (sys->mass) {
        sys->mass(t, mass, n_vars, sys->user_ctx);
    } else {
        memset(mass, 0, (size_t)n_vars * (size_t)n_vars * sizeof(double));
        for (int64_t i = 0; i < n_vars; i++) {
            mass[i * n_vars + i] = 1.0;
        }
    }

    return HALA_OK;
}

static hala_status_t hala_ode_sdirk_fill_jacobian(
    const hala_ode_system_t* sys,
    double                   t,
    const double*            y,
    const double*            rhs_base,
    int64_t                  n_vars,
    double*                  jacobian,
    double*                  rhs_tmp,
    double*                  y_tmp,
    hala_ode_stats_t*        stats)
{
    if (!sys || !y || !jacobian || !rhs_tmp || !y_tmp) return HALA_ERR_NULL_PTR;

    if (sys->jacobian) {
        sys->jacobian(t, y, jacobian, n_vars, sys->user_ctx);
        if (stats) stats->n_jac_eval++;
        return HALA_OK;
    }

    if (!rhs_base) return HALA_ERR_NULL_PTR;

    for (int64_t j = 0; j < n_vars; j++) {
        double eps = sqrt(DBL_EPSILON) * HALA_MAX(1.0, fabs(y[j]));
        if (eps <= 0.0) eps = sqrt(DBL_EPSILON);

        memcpy(y_tmp, y, (size_t)n_vars * sizeof(double));
        y_tmp[j] += eps;

        sys->rhs(t, y_tmp, rhs_tmp, n_vars, sys->user_ctx);
        if (stats) stats->n_rhs_eval++;

        for (int64_t i = 0; i < n_vars; i++) {
            jacobian[i * n_vars + j] = (rhs_tmp[i] - rhs_base[i]) / eps;
        }
    }

    if (stats) stats->n_jac_eval++;
    return HALA_OK;
}

static hala_status_t hala_ode_rosenbrock_fill_time_derivative(
    const hala_ode_system_t* sys,
    double                   t,
    const double*            y,
    const double*            rhs_base,
    int64_t                  n_vars,
    double*                  time_derivative,
    double*                  rhs_tmp,
    hala_ode_stats_t*        stats)
{
    double dt_eps;

    if (!sys || !y || !rhs_base || !time_derivative || !rhs_tmp) {
        return HALA_ERR_NULL_PTR;
    }

    dt_eps = sqrt(DBL_EPSILON) * HALA_MAX(1.0, fabs(t));
    if (dt_eps <= 0.0 || !isfinite(dt_eps)) dt_eps = sqrt(DBL_EPSILON);

    sys->rhs(t + dt_eps, y, rhs_tmp, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < n_vars; i++) {
        time_derivative[i] = (rhs_tmp[i] - rhs_base[i]) / dt_eps;
    }

    return HALA_OK;
}

static double hala_ode_sdirk_weighted_error_norm(
    const hala_ode_config_t* cfg,
    const double*            y_curr,
    const double*            y_next,
    const double*            err,
    int64_t                  n_vars)
{
    double sum = 0.0;

    if (!cfg || !y_curr || !y_next || !err || n_vars <= 0) return HUGE_VAL;

    for (int64_t i = 0; i < n_vars; i++) {
        double rtol_i = cfg->rtol_vec ? cfg->rtol_vec[i] : cfg->rtol;
        double atol_i = cfg->atol_vec ? cfg->atol_vec[i] : cfg->atol;
        double scale = atol_i + rtol_i * HALA_MAX(fabs(y_curr[i]), fabs(y_next[i]));
        double ratio;

        if (scale <= 0.0) scale = 1.0;
        ratio = fabs(err[i]) / scale;
        if (!isfinite(ratio)) return HUGE_VAL;
        sum += ratio * ratio;
    }

    return sqrt(sum / (double)n_vars);
}

static double hala_ode_sdirk_suggest_step(
    const hala_ode_config_t* cfg,
    double                   h_current,
    double                   err_norm,
    bool                     accepted,
    double                   remaining)
{
    double factor;
    double h_new;

    if (!cfg || h_current <= 0.0) return 0.0;

    if (!isfinite(err_norm)) {
        factor = accepted ? HALA_SDIRK_STEP_FAC_MAX : HALA_SDIRK_STEP_FAC_MIN;
    } else if (err_norm <= 0.0) {
        factor = accepted ? HALA_SDIRK_STEP_FAC_MAX : HALA_SDIRK_STEP_FAC_MIN;
    } else {
        factor = HALA_SDIRK_STEP_SAFETY * pow(
            err_norm,
            -1.0 / ((double)HALA_SDIRK_EMBEDDED_ORDER + 1.0));
    }

    factor = HALA_MIN(HALA_MAX(factor, HALA_SDIRK_STEP_FAC_MIN), HALA_SDIRK_STEP_FAC_MAX);
    if (!accepted && factor > 1.0) factor = 1.0;

    h_new = h_current * factor;
    if (!isfinite(h_new) || h_new <= 0.0) {
        h_new = h_current * HALA_SDIRK_STEP_FAC_MIN;
    }

    if (cfg->h_min > 0.0 && h_new < cfg->h_min) h_new = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h_new > cfg->h_max) {
        h_new = cfg->h_max;
    }
    if (remaining > 0.0 && h_new > remaining) h_new = remaining;

    return h_new;
}

static double hala_ode_rosenbrock_suggest_step(
    const hala_ode_config_t* cfg,
    double                   h_current,
    double                   err_norm,
    bool                     accepted,
    double                   remaining)
{
    double factor;
    double h_new;

    if (!cfg || h_current <= 0.0) return 0.0;

    if (!isfinite(err_norm)) {
        factor = accepted ? HALA_ROSENBROCK_STEP_FAC_MAX : HALA_ROSENBROCK_STEP_FAC_MIN;
    } else if (err_norm <= 0.0) {
        factor = accepted ? HALA_ROSENBROCK_STEP_FAC_MAX : HALA_ROSENBROCK_STEP_FAC_MIN;
    } else {
        factor = HALA_ROSENBROCK_STEP_SAFETY * pow(
            err_norm,
            -1.0 / ((double)HALA_ROSENBROCK_ORDER + 1.0));
    }

    factor = HALA_MIN(
        HALA_MAX(factor, HALA_ROSENBROCK_STEP_FAC_MIN),
        HALA_ROSENBROCK_STEP_FAC_MAX);
    if (!accepted && factor > 1.0) factor = 1.0;

    h_new = h_current * factor;
    if (!isfinite(h_new) || h_new <= 0.0) {
        h_new = h_current * HALA_ROSENBROCK_STEP_FAC_MIN;
    }

    if (cfg->h_min > 0.0 && h_new < cfg->h_min) h_new = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h_new > cfg->h_max) {
        h_new = cfg->h_max;
    }
    if (remaining > 0.0 && h_new > remaining) h_new = remaining;

    return h_new;
}

static bool hala_ode_ic_has_algebraic_vars(const hala_ode_ic_t* ic)
{
    if (!ic || !ic->algebraic_mask || ic->n_vars <= 0) return false;

    for (int64_t i = 0; i < ic->n_vars; i++) {
        if (ic->algebraic_mask[i]) return true;
    }

    return false;
}

static hala_status_t hala_ode_compute_effective_derivative(
    const hala_ode_system_t* sys,
    double                   t,
    const double*            y,
    int64_t                  n_vars,
    double*                  mass_factor,
    double*                  rhs_buf,
    int64_t*                 pivot,
    double*                  dydt_out)
{
    if (!sys || !y || !dydt_out) return HALA_ERR_NULL_PTR;
    if (n_vars <= 0) return HALA_ERR_INVALID_ARG;

    if (!sys->mass) {
        sys->rhs(t, y, dydt_out, n_vars, sys->user_ctx);
        return HALA_OK;
    }

    if (!mass_factor || !rhs_buf || !pivot) return HALA_ERR_NULL_PTR;

    sys->rhs(t, y, rhs_buf, n_vars, sys->user_ctx);
    if (hala_ode_sdirk_fill_mass_matrix(sys, t, n_vars, mass_factor) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_ode_lu_factor_dense(mass_factor, n_vars, pivot) != 0) {
        return HALA_ERR_SINGULAR;
    }

    memcpy(dydt_out, rhs_buf, (size_t)n_vars * sizeof(double));
    hala_ode_lu_solve_dense(mass_factor, n_vars, pivot, dydt_out);
    return HALA_OK;
}

typedef struct {
    const hala_ode_system_t* sys;
    double*                  mass_factor;
    double*                  rhs_buf;
    int64_t*                 pivot;
    hala_status_t            status;
} hala_ode_mass_rhs_bridge_ctx_t;

static void hala_ode_mass_rhs_bridge(
    double        t,
    const double* y,
    double*       dydt,
    int64_t       n,
    void*         ctx)
{
    hala_ode_mass_rhs_bridge_ctx_t* bridge =
        (hala_ode_mass_rhs_bridge_ctx_t*)ctx;

    if (!bridge || !dydt || !y || n <= 0) {
        if (bridge) bridge->status = HALA_ERR_INVALID_ARG;
        if (dydt && n > 0) {
            memset(dydt, 0, (size_t)n * sizeof(double));
        }
        return;
    }

    if (bridge->status != HALA_OK) {
        memset(dydt, 0, (size_t)n * sizeof(double));
        return;
    }

    bridge->status = hala_ode_compute_effective_derivative(
        bridge->sys,
        t,
        y,
        n,
        bridge->mass_factor,
        bridge->rhs_buf,
        bridge->pivot,
        dydt);
    if (bridge->status != HALA_OK) {
        memset(dydt, 0, (size_t)n * sizeof(double));
    }
}

static bool hala_ode_mass_matrix_bridge_applicable(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic)
{
    if (!sys || !ic || !sys->mass) return false;
    return !hala_ode_ic_has_algebraic_vars(ic);
}

static hala_ode_sol_status_t solve_mass_matrix_bridge_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_mass_rhs_bridge_ctx_t bridge;
    hala_ode_result_t res;
    hala_ode_sol_status_t status;
    const int64_t n_vars = sys ? sys->n_vars : 0;

    if (!sys || !ic || !cfg || !traj || n_vars <= 0) {
        return HALA_ODE_INVALID_INPUT;
    }

    memset(&bridge, 0, sizeof(bridge));
    bridge.sys = sys;
    bridge.mass_factor =
        (double*)hala_alloc((size_t)n_vars * (size_t)n_vars * sizeof(double));
    bridge.rhs_buf = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    bridge.pivot = (int64_t*)hala_alloc((size_t)n_vars * sizeof(int64_t));
    bridge.status = HALA_OK;
    if (!bridge.mass_factor || !bridge.rhs_buf || !bridge.pivot) {
        hala_free(bridge.mass_factor);
        hala_free(bridge.rhs_buf);
        hala_free(bridge.pivot);
        return HALA_ODE_DIVERGED;
    }

    res = hala_ode_dopri5(
        hala_ode_mass_rhs_bridge,
        ic->y0,
        n_vars,
        ic->t0,
        t_end,
        cfg->rtol,
        cfg->atol,
        &bridge);

    if (bridge.status == HALA_ERR_SINGULAR) {
        hala_ode_result_free(&res);
        hala_free(bridge.mass_factor);
        hala_free(bridge.rhs_buf);
        hala_free(bridge.pivot);
        return HALA_ODE_SINGULAR;
    }
    if (bridge.status != HALA_OK) {
        hala_ode_result_free(&res);
        hala_free(bridge.mass_factor);
        hala_free(bridge.rhs_buf);
        hala_free(bridge.pivot);
        return HALA_ODE_DIVERGED;
    }

    status = transfer_result_to_trajectory(&res, n_vars, traj, stats);
    hala_ode_result_free(&res);
    hala_free(bridge.mass_factor);
    hala_free(bridge.rhs_buf);
    hala_free(bridge.pivot);
    return status;
}

static hala_status_t hala_ode_rosenbrock_prepare_linear_system(
    const hala_ode_system_t*    sys,
    double                      t,
    const double*               y,
    const double*               rhs_base,
    double                      h,
    hala_ode_sdirk_workspace_t* work,
    hala_ode_stats_t*           stats)
{
    const int64_t n_vars = sys ? sys->n_vars : 0;

    if (!sys || !y || !rhs_base || !work) return HALA_ERR_NULL_PTR;
    if (sys->mass != NULL) return HALA_ERR_INVALID_ARG;
    if (!isfinite(h) || h <= 0.0) return HALA_ERR_INVALID_ARG;

    if (hala_ode_sdirk_fill_jacobian(
            sys,
            t,
            y,
            rhs_base,
            n_vars,
            work->jacobian,
            work->rhs_tmp,
            work->y_tmp,
            stats) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(
        work->matrix,
        0,
        (size_t)n_vars * (size_t)n_vars * sizeof(double));
    for (int64_t i = 0; i < n_vars; i++) {
        work->matrix[i * n_vars + i] = 1.0;
    }
    for (int64_t i = 0; i < n_vars; i++) {
        for (int64_t j = 0; j < n_vars; j++) {
            work->matrix[i * n_vars + j] -=
                h * HALA_ROSENBROCK_D * work->jacobian[i * n_vars + j];
        }
    }

    if (hala_ode_lu_factor_dense(work->matrix, n_vars, work->pivot) != 0) {
        return HALA_ERR_SINGULAR;
    }
    if (stats) stats->n_lu_decomp++;

    return HALA_OK;
}

static hala_status_t hala_ode_rosenbrock_solve_linear_system(
    const hala_ode_sdirk_workspace_t* work,
    const double*                     rhs,
    double*                           solution,
    int64_t                           n_vars)
{
    if (!work || !rhs || !solution) return HALA_ERR_NULL_PTR;
    if (n_vars <= 0) return HALA_ERR_INVALID_ARG;

    memcpy(solution, rhs, (size_t)n_vars * sizeof(double));
    hala_ode_lu_solve_dense(work->matrix, n_vars, work->pivot, solution);

    for (int64_t i = 0; i < n_vars; i++) {
        if (!isfinite(solution[i])) return HALA_ERR_CONVERGENCE;
    }

    return HALA_OK;
}

static hala_status_t hala_ode_sdirk_stage_solve(
    const hala_ode_system_t*    sys,
    const hala_ode_config_t*    cfg,
    double                      t_stage,
    const double*               y_base,
    double                      gamma_h,
    double*                     k_stage,
    hala_ode_sdirk_workspace_t* work,
    hala_ode_stats_t*           stats)
{
    const double newton_tol = (cfg->newton_tol > 0.0) ? cfg->newton_tol : 1.0e-8;
    const int32_t max_newton = (cfg->max_newton_iter > 0) ? cfg->max_newton_iter : 10;
    const int64_t n_vars = sys->n_vars;

    if (!sys || !cfg || !y_base || !k_stage || !work) return HALA_ERR_NULL_PTR;

    for (int32_t iter = 0; iter < max_newton; iter++) {
        double delta_norm;
        double stage_norm;

        for (int64_t i = 0; i < n_vars; i++) {
            work->y_stage[i] = y_base[i] + gamma_h * k_stage[i];
        }

        sys->rhs(t_stage, work->y_stage, work->rhs_stage, n_vars, sys->user_ctx);
        if (stats) stats->n_rhs_eval++;

        if (hala_ode_sdirk_fill_mass_matrix(sys, t_stage, n_vars, work->mass) != HALA_OK) {
            return HALA_ERR_INVALID_ARG;
        }

        if (hala_ode_sdirk_fill_jacobian(
                sys,
                t_stage,
                work->y_stage,
                work->rhs_stage,
                n_vars,
                work->jacobian,
                work->rhs_tmp,
                work->y_tmp,
                stats) != HALA_OK) {
            return HALA_ERR_INVALID_ARG;
        }

        for (int64_t i = 0; i < n_vars; i++) {
            double mass_times_k = 0.0;
            for (int64_t j = 0; j < n_vars; j++) {
                mass_times_k += work->mass[i * n_vars + j] * k_stage[j];
            }
            work->residual[i] = mass_times_k - work->rhs_stage[i];
        }

        memcpy(
            work->matrix,
            work->mass,
            (size_t)n_vars * (size_t)n_vars * sizeof(double));
        for (int64_t i = 0; i < n_vars; i++) {
            for (int64_t j = 0; j < n_vars; j++) {
                work->matrix[i * n_vars + j] -= gamma_h * work->jacobian[i * n_vars + j];
            }
        }

        if (hala_ode_lu_factor_dense(work->matrix, n_vars, work->pivot) != 0) {
            return HALA_ERR_SINGULAR;
        }
        if (stats) stats->n_lu_decomp++;

        for (int64_t i = 0; i < n_vars; i++) {
            work->delta[i] = -work->residual[i];
        }
        hala_ode_lu_solve_dense(work->matrix, n_vars, work->pivot, work->delta);

        for (int64_t i = 0; i < n_vars; i++) {
            k_stage[i] += work->delta[i];
        }

        if (stats) stats->n_newton_iter++;

        delta_norm = vec_rms_norm(work->delta, n_vars);
        stage_norm = HALA_MAX(1.0, vec_rms_norm(k_stage, n_vars));
        if (!isfinite(delta_norm) || !isfinite(stage_norm)) return HALA_ERR_CONVERGENCE;
        if (delta_norm <= newton_tol * stage_norm) return HALA_OK;
    }

    return HALA_ERR_CONVERGENCE;
}

/* ══════════════════════════════════════════════════════════════════
 *  Internal solver adapters
 *
 *  Each adapter bridges the unified hala_ode_system_t interface to
 *  the legacy hala_ode_result_t-based solver kernels, then copies
 *  results into the trajectory.
 * ══════════════════════════════════════════════════════════════════ */

/**
 * Transfer results from a legacy hala_ode_result_t into the trajectory.
 * Returns HALA_ODE_SUCCESS on success, or an error status.
 */
static hala_ode_sol_status_t transfer_result_to_trajectory(
    const hala_ode_result_t* res,
    int64_t                  n_vars,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    if (res->status != 0) {
        if (stats) stats->n_rhs_eval += res->n_eval;
        return (res->status == -1) ? HALA_ODE_INVALID_INPUT : HALA_ODE_DIVERGED;
    }

    if (!res->t || !res->y) return HALA_ODE_DIVERGED;

    const double* t_data = (const double*)res->t->data;
    const double* y_data = (const double*)res->y->data;
    int64_t n_steps = res->t->shape[0];

    for (int64_t k = 0; k < n_steps; k++) {
        hala_status_t st = hala_ode_trajectory_append(
            traj, t_data[k], &y_data[k * n_vars], n_vars);
        if (st != HALA_OK) return HALA_ODE_DIVERGED;
    }

    if (stats) {
        stats->n_rhs_eval += res->n_eval;
        stats->n_accepted += n_steps > 0 ? n_steps - 1 : 0;
    }

    return HALA_ODE_SUCCESS;
}

static hala_status_t enrich_trajectory_runtime_metadata(
    hala_ode_trajectory_t* traj,
    const hala_ode_system_t* sys)
{
    const double* t_data;
    const double* y_data;
    hala_array_t* new_dydt = NULL;
    hala_array_t* new_h = NULL;
    hala_array_t* new_dense = NULL;
    double* dydt_samples = NULL;
    double* h_samples = NULL;
    double* dense_coeff_samples = NULL;
    double* mass_factor = NULL;
    double* rhs_buf = NULL;
    int64_t* pivot = NULL;
    bool skip_dydt_enrichment = false;
    int64_t n_steps;
    int64_t n_vars;
    int64_t t_shape[1];
    int64_t y_shape[2];
    int64_t dense_shape[3];

    if (!traj || !sys) return HALA_ERR_NULL_PTR;
    if (!traj->t_data || !traj->y_data) return HALA_OK;
    if (!traj->t_data->data || !traj->y_data->data) return HALA_ERR_INVALID_ARG;

    n_steps = traj->n_steps;
    n_vars = sys->n_vars;
    if (n_steps <= 0 || n_vars <= 0) return HALA_OK;
    if (traj->t_data->ndim != 1 || traj->y_data->ndim != 2) return HALA_ERR_SHAPE;
    if (traj->t_data->shape[0] != n_steps || traj->y_data->shape[0] != n_steps) {
        return HALA_ERR_SHAPE;
    }
    if (traj->y_data->shape[1] != n_vars) return HALA_ERR_SHAPE;

    t_data = (const double*)traj->t_data->data;
    y_data = (const double*)traj->y_data->data;

    h_samples = (double*)hala_calloc((size_t)n_steps, sizeof(double));
    if (!h_samples) return HALA_ERR_ALLOC;

    h_samples[0] = 0.0;
    for (int64_t step = 1; step < n_steps; step++) {
        h_samples[step] = t_data[step] - t_data[step - 1];
    }

    t_shape[0] = n_steps;
    new_h = hala_array_from_data(h_samples, 1, t_shape, HALA_F64);
    hala_free(h_samples);
    if (!new_h) return HALA_ERR_ALLOC;

    if (sys->rhs) {
        dydt_samples = (double*)hala_calloc((size_t)n_steps * (size_t)n_vars, sizeof(double));
        if (!dydt_samples) {
            hala_array_decref(new_h);
            return HALA_ERR_ALLOC;
        }

        if (sys->mass) {
            mass_factor =
                (double*)hala_alloc((size_t)n_vars * (size_t)n_vars * sizeof(double));
            rhs_buf = (double*)hala_alloc((size_t)n_vars * sizeof(double));
            pivot = (int64_t*)hala_alloc((size_t)n_vars * sizeof(int64_t));
            if (!mass_factor || !rhs_buf || !pivot) {
                hala_free(dydt_samples);
                hala_free(mass_factor);
                hala_free(rhs_buf);
                hala_free(pivot);
                hala_array_decref(new_h);
                return HALA_ERR_ALLOC;
            }
        }

        for (int64_t step = 0; step < n_steps; step++) {
            hala_status_t deriv_status = hala_ode_compute_effective_derivative(
                sys,
                t_data[step],
                y_data + step * n_vars,
                n_vars,
                mass_factor,
                rhs_buf,
                pivot,
                dydt_samples + step * n_vars);
            if (deriv_status != HALA_OK) {
                if (deriv_status == HALA_ERR_SINGULAR) {
                    /*
                     * Singular mass matrices correspond to true DAE paths with
                     * algebraic rows. Those trajectories can still be consumed
                     * with linear state interpolation, but they do not admit a
                     * globally defined y' archive through M^{-1}f.
                     */
                    skip_dydt_enrichment = true;
                    break;
                }

                hala_free(dydt_samples);
                hala_free(mass_factor);
                hala_free(rhs_buf);
                hala_free(pivot);
                hala_array_decref(new_h);
                return deriv_status;
            }
        }

        hala_free(mass_factor);
        hala_free(rhs_buf);
        hala_free(pivot);
        mass_factor = NULL;
        rhs_buf = NULL;
        pivot = NULL;

        if (skip_dydt_enrichment) {
            hala_free(dydt_samples);
            dydt_samples = NULL;
        } else {
            if (n_steps > 1) {
                dense_coeff_samples = (double*)hala_calloc(
                    (size_t)(n_steps - 1) * (size_t)n_vars * 4u,
                    sizeof(double));
                if (!dense_coeff_samples) {
                    hala_free(dydt_samples);
                    hala_array_decref(new_h);
                    return HALA_ERR_ALLOC;
                }

                for (int64_t step = 0; step < n_steps - 1; step++) {
                    double dt = t_data[step + 1] - t_data[step];
                    if (dt <= 0.0) {
                        hala_free(dydt_samples);
                        hala_free(dense_coeff_samples);
                        hala_array_decref(new_h);
                        return HALA_ERR_INVALID_ARG;
                    }

                    for (int64_t var = 0; var < n_vars; var++) {
                        double y0v = y_data[step * n_vars + var];
                        double y1v = y_data[(step + 1) * n_vars + var];
                        double dy0v = dydt_samples[step * n_vars + var];
                        double dy1v = dydt_samples[(step + 1) * n_vars + var];
                        double* coeff =
                            dense_coeff_samples + (((size_t)step * (size_t)n_vars + (size_t)var) * 4u);

                        coeff[0] = y0v;
                        coeff[1] = dt * dy0v;
                        coeff[2] = 3.0 * (y1v - y0v) - dt * (2.0 * dy0v + dy1v);
                        coeff[3] = 2.0 * (y0v - y1v) + dt * (dy0v + dy1v);
                    }
                }

                dense_shape[0] = n_steps - 1;
                dense_shape[1] = n_vars;
                dense_shape[2] = 4;
                new_dense = hala_array_from_data(dense_coeff_samples, 3, dense_shape, HALA_F64);
                hala_free(dense_coeff_samples);
                dense_coeff_samples = NULL;
                if (!new_dense) {
                    hala_free(dydt_samples);
                    hala_array_decref(new_h);
                    return HALA_ERR_ALLOC;
                }
            }

            y_shape[0] = n_steps;
            y_shape[1] = n_vars;
            new_dydt = hala_array_from_data(dydt_samples, 2, y_shape, HALA_F64);
            hala_free(dydt_samples);
            dydt_samples = NULL;
            if (!new_dydt) {
                if (new_dense) hala_array_decref(new_dense);
                hala_array_decref(new_h);
                return HALA_ERR_ALLOC;
            }
        }
    }

    if (traj->dydt_data) hala_array_decref(traj->dydt_data);
    if (traj->h_data) hala_array_decref(traj->h_data);
    if (traj->dense_coeffs) hala_array_decref(traj->dense_coeffs);

    traj->dydt_data = new_dydt;
    traj->h_data = new_h;
    traj->dense_coeffs = new_dense;
    return HALA_OK;
}

static hala_status_t replace_solution_trajectory_samples(
    hala_ode_solution_t* sol,
    const double*        t_samples,
    const double*        y_samples,
    int64_t              n_steps,
    int64_t              n_vars)
{
    hala_array_t* new_t;
    hala_array_t* new_y;
    int64_t t_shape[1];
    int64_t y_shape[2];

    if (!sol || !t_samples || !y_samples) return HALA_ERR_NULL_PTR;
    if (n_steps <= 0 || n_vars <= 0) return HALA_ERR_INVALID_ARG;

    t_shape[0] = n_steps;
    y_shape[0] = n_steps;
    y_shape[1] = n_vars;

    new_t = hala_array_from_data(t_samples, 1, t_shape, HALA_F64);
    if (!new_t) return HALA_ERR_ALLOC;

    new_y = hala_array_from_data(y_samples, 2, y_shape, HALA_F64);
    if (!new_y) {
        hala_array_decref(new_t);
        return HALA_ERR_ALLOC;
    }

    if (sol->trajectory.t_data) hala_array_decref(sol->trajectory.t_data);
    if (sol->trajectory.y_data) hala_array_decref(sol->trajectory.y_data);
    if (sol->trajectory.dydt_data) {
        hala_array_decref(sol->trajectory.dydt_data);
        sol->trajectory.dydt_data = NULL;
    }
    if (sol->trajectory.h_data) {
        hala_array_decref(sol->trajectory.h_data);
        sol->trajectory.h_data = NULL;
    }
    if (sol->trajectory.err_data) {
        hala_array_decref(sol->trajectory.err_data);
        sol->trajectory.err_data = NULL;
    }
    if (sol->trajectory.dense_coeffs) {
        hala_array_decref(sol->trajectory.dense_coeffs);
        sol->trajectory.dense_coeffs = NULL;
    }

    sol->trajectory.t_data = new_t;
    sol->trajectory.y_data = new_y;
    sol->trajectory.n_steps = n_steps;
    sol->trajectory.capacity = n_steps;
    return sol->system
        ? enrich_trajectory_runtime_metadata(&sol->trajectory, sol->system)
        : HALA_OK;
}

static hala_status_t truncate_solution_at_event(
    hala_ode_solution_t*           sol,
    const hala_ode_event_record_t* event_rec)
{
    const double* t_data;
    const double* y_data;
    double* new_t;
    double* new_y;
    double* y_event;
    int64_t n_steps;
    int64_t n_vars;
    int64_t prefix_count = 0;
    int64_t out_steps;
    double event_tol;
    bool use_existing_sample = false;
    hala_status_t status;

    if (!sol || !event_rec || !sol->system) return HALA_ERR_NULL_PTR;
    if (!sol->trajectory.t_data || !sol->trajectory.y_data) return HALA_ERR_INVALID_ARG;

    n_steps = sol->trajectory.n_steps;
    n_vars = sol->system->n_vars;
    if (n_steps <= 0 || n_vars <= 0) return HALA_ERR_INVALID_ARG;

    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    if (!t_data || !y_data) return HALA_ERR_INVALID_ARG;

    event_tol = 1.0e-9 * HALA_MAX(1.0, fabs(event_rec->t_event));
    while (prefix_count < n_steps && t_data[prefix_count] < event_rec->t_event - event_tol) {
        prefix_count++;
    }

    if (prefix_count < n_steps &&
        fabs(t_data[prefix_count] - event_rec->t_event) <= event_tol) {
        use_existing_sample = true;
    }

    out_steps = prefix_count + 1;
    if (use_existing_sample) out_steps = prefix_count + 1;

    new_t = (double*)hala_alloc((size_t)out_steps * sizeof(double));
    new_y = (double*)hala_alloc((size_t)out_steps * (size_t)n_vars * sizeof(double));
    y_event = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!new_t || !new_y || !y_event) {
        hala_free(new_t);
        hala_free(new_y);
        hala_free(y_event);
        return HALA_ERR_ALLOC;
    }

    if (prefix_count > 0) {
        memcpy(new_t, t_data, (size_t)prefix_count * sizeof(double));
        memcpy(new_y, y_data, (size_t)prefix_count * (size_t)n_vars * sizeof(double));
    }

    status = hala_ode_trajectory_get_state_at(&sol->trajectory, event_rec->t_event, y_event, n_vars);
    if (status != HALA_OK) {
        hala_free(new_t);
        hala_free(new_y);
        hala_free(y_event);
        return status;
    }

    new_t[out_steps - 1] = event_rec->t_event;
    memcpy(new_y + (out_steps - 1) * n_vars, y_event, (size_t)n_vars * sizeof(double));

    status = replace_solution_trajectory_samples(sol, new_t, new_y, out_steps, n_vars);
    hala_free(new_t);
    hala_free(new_y);
    hala_free(y_event);
    if (status != HALA_OK) return status;

    sol->stats.n_accepted = out_steps > 0 ? out_steps - 1 : 0;
    return HALA_OK;
}

static hala_status_t postprocess_solution_events(hala_ode_solution_t* sol)
{
    hala_ode_event_detector_t* det;
    const double* t_data;
    const double* y_data;
    const hala_ode_event_record_t* terminal_event = NULL;
    int64_t n_steps;
    int64_t n_vars;
    int32_t n_records;
    double terminal_time = 0.0;
    double terminal_tol = 0.0;
    bool terminal_hit = false;
    hala_status_t status;

    if (!sol || !sol->system || !sol->config) return HALA_ERR_NULL_PTR;
    if (!sol->trajectory.t_data || !sol->trajectory.y_data) return HALA_OK;
    if (sol->system->n_events <= 0 || !sol->system->events) return HALA_OK;

    n_steps = sol->trajectory.n_steps;
    n_vars = sol->system->n_vars;
    if (n_steps < 2 || n_vars <= 0) return HALA_OK;

    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    if (!t_data || !y_data) return HALA_ERR_INVALID_ARG;

    det = hala_ode_event_detector_create(sol->system, sol->config);
    if (!det) return HALA_ERR_ALLOC;

    status = hala_ode_event_detector_init(det, t_data[0], y_data);
    if (status != HALA_OK) {
        hala_ode_event_detector_destroy(det);
        return status;
    }

    for (int64_t step = 1; step < n_steps; step++) {
        const double* y_prev = y_data + (step - 1) * n_vars;
        const double* y_curr = y_data + step * n_vars;
        int32_t n_before = hala_ode_event_detector_num_records(det);
        bool hit_terminal = hala_ode_event_detector_check(
            det,
            t_data[step - 1],
            y_prev,
            t_data[step],
            y_curr);
        sol->stats.n_event_detect++;

        if (hit_terminal) {
            const hala_ode_event_record_t* det_records = hala_ode_event_detector_get_records(det);
            int32_t n_after = hala_ode_event_detector_num_records(det);

            for (int32_t i = n_before; i < n_after; i++) {
                if (!det_records[i].is_terminal) continue;
                if (!terminal_hit || det_records[i].t_event < terminal_time) {
                    terminal_time = det_records[i].t_event;
                    terminal_hit = true;
                }
            }

            if (terminal_hit) {
                terminal_tol = 1.0e-9 * HALA_MAX(1.0, fabs(terminal_time));
                break;
            }
        }

        hala_ode_event_detector_update(det);
    }

    n_records = hala_ode_event_detector_num_records(det);
    hala_free(sol->events);
    sol->events = NULL;
    sol->n_events_found = 0;

    if (n_records > 0) {
        sol->events = (hala_ode_event_record_t*)hala_alloc(
            (size_t)n_records * sizeof(hala_ode_event_record_t));
        if (!sol->events) {
            hala_ode_event_detector_destroy(det);
            return HALA_ERR_ALLOC;
        }

        if (hala_ode_event_detector_copy_records(det, sol->events, n_records) != n_records) {
            hala_ode_event_detector_destroy(det);
            hala_free(sol->events);
            sol->events = NULL;
            return HALA_ERR_INVALID_ARG;
        }

        sol->n_events_found = n_records;

        if (terminal_hit) {
            int32_t write_idx = 0;

            for (int32_t i = 0; i < n_records; i++) {
                if (sol->events[i].t_event > terminal_time + terminal_tol) continue;
                sol->events[write_idx++] = sol->events[i];
            }
            sol->n_events_found = write_idx;
        }

        for (int32_t i = 0; i < sol->n_events_found; i++) {
            if (sol->events[i].is_terminal &&
                (!terminal_event || sol->events[i].t_event < terminal_event->t_event)) {
                terminal_event = &sol->events[i];
            }
        }
    }

    hala_ode_event_detector_destroy(det);

    if (terminal_event) {
        status = truncate_solution_at_event(sol, terminal_event);
        if (status != HALA_OK) return status;
        sol->status = HALA_ODE_EVENT_TERMINAL;
    }

    status = hala_ode_system_fire_bound_event_hooks(
        sol->system,
        sol->events,
        sol->n_events_found,
        sol->system->n_vars);
    if (status != HALA_OK) return status;

    return HALA_OK;
}

static int64_t estimate_solution_archive_bytes(const hala_ode_solution_t* sol)
{
    double total = 0.0;
    int64_t n_steps;
    int64_t n_vars;

    if (!sol || !sol->system) return 0;

    n_steps = sol->trajectory.n_steps;
    n_vars = sol->system->n_vars;
    if (n_steps > 0) {
        total += (double)n_steps * (double)sizeof(double);
        total += (double)n_steps * (double)n_vars * (double)sizeof(double);
        if (sol->trajectory.dydt_data) {
            total += (double)n_steps * (double)n_vars * (double)sizeof(double);
        }
        if (sol->trajectory.h_data) {
            total += (double)n_steps * (double)sizeof(double);
        }
        if (sol->trajectory.err_data) {
            total += (double)n_steps * (double)sizeof(double);
        }
        if (sol->trajectory.dense_coeffs) {
            total +=
                (double)sol->trajectory.dense_coeffs->size *
                (double)hala_dtype_size(sol->trajectory.dense_coeffs->dtype);
        }
    }

    if (sol->n_events_found > 0) {
        total += (double)sol->n_events_found * (double)sizeof(hala_ode_event_record_t);
    }

    if (total > (double)INT64_MAX) return INT64_MAX;
    return (int64_t)total;
}

/* ── RK4 adapter ──────────────────────────────────────────────── */

static hala_status_t validate_requested_output_times(
    const hala_ode_config_t* cfg,
    double                   t0,
    double                   t_end)
{
    if (!cfg) return HALA_ERR_NULL_PTR;
    if (cfg->n_t_eval < 0) return HALA_ERR_INVALID_ARG;
    if (cfg->n_t_eval == 0) return HALA_OK;
    if (!cfg->t_eval) return HALA_ERR_NULL_PTR;

    for (int64_t i = 0; i < cfg->n_t_eval; i++) {
        double t_eval = cfg->t_eval[i];

        if (!isfinite(t_eval)) return HALA_ERR_INVALID_ARG;
        if (t_eval < t0 || t_eval > t_end) return HALA_ERR_INVALID_ARG;
        if (i > 0 && t_eval < cfg->t_eval[i - 1]) return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

static hala_status_t postprocess_requested_output_times(hala_ode_solution_t* sol)
{
    const hala_ode_config_t* cfg;
    const double* t_src;
    const double* y_src;
    double* t_samples;
    double* y_samples;
    double* y_tmp;
    double t_first;
    double t_last;
    double tol;
    int64_t n_vars;
    int64_t write_idx = 0;
    hala_status_t status;

    if (!sol || !sol->config || !sol->system) return HALA_ERR_NULL_PTR;

    cfg = sol->config;
    if (cfg->n_t_eval <= 0) return HALA_OK;
    if (!sol->trajectory.t_data || !sol->trajectory.y_data) return HALA_ERR_INVALID_ARG;
    if (!sol->trajectory.t_data->data || !sol->trajectory.y_data->data) return HALA_ERR_INVALID_ARG;
    if (sol->trajectory.n_steps <= 0) return HALA_ERR_INVALID_ARG;

    n_vars = sol->system->n_vars;
    t_src = (const double*)sol->trajectory.t_data->data;
    y_src = (const double*)sol->trajectory.y_data->data;
    t_first = t_src[0];
    t_last = t_src[sol->trajectory.n_steps - 1];
    tol = 1.0e-9 * HALA_MAX(1.0, HALA_MAX(fabs(t_first), fabs(t_last)));

    t_samples = (double*)hala_alloc((size_t)(cfg->n_t_eval + 1) * sizeof(double));
    y_samples = (double*)hala_alloc((size_t)(cfg->n_t_eval + 1) * (size_t)n_vars * sizeof(double));
    y_tmp = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!t_samples || !y_samples || !y_tmp) {
        hala_free(t_samples);
        hala_free(y_samples);
        hala_free(y_tmp);
        return HALA_ERR_ALLOC;
    }

    for (int64_t i = 0; i < cfg->n_t_eval; i++) {
        double t_req = cfg->t_eval[i];
        double t_sample;

        if (t_req < t_first - tol) continue;
        if (t_req > t_last + tol) break;

        t_sample = HALA_MIN(HALA_MAX(t_req, t_first), t_last);
        status = hala_ode_trajectory_get_state_at(&sol->trajectory, t_sample, y_tmp, n_vars);
        if (status != HALA_OK) {
            hala_free(t_samples);
            hala_free(y_samples);
            hala_free(y_tmp);
            return status;
        }

        t_samples[write_idx] = t_sample;
        memcpy(y_samples + write_idx * n_vars, y_tmp, (size_t)n_vars * sizeof(double));
        write_idx++;
    }

    if (sol->status == HALA_ODE_EVENT_TERMINAL &&
        (write_idx == 0 || fabs(t_samples[write_idx - 1] - t_last) > tol)) {
        t_samples[write_idx] = t_last;
        memcpy(y_samples + write_idx * n_vars,
               y_src + (sol->trajectory.n_steps - 1) * n_vars,
               (size_t)n_vars * sizeof(double));
        write_idx++;
    }

    if (write_idx <= 0) {
        hala_free(t_samples);
        hala_free(y_samples);
        hala_free(y_tmp);
        return HALA_ERR_INVALID_ARG;
    }

    status = replace_solution_trajectory_samples(sol, t_samples, y_samples, write_idx, n_vars);
    hala_free(t_samples);
    hala_free(y_samples);
    hala_free(y_tmp);
    return status;
}

static hala_ode_sol_status_t solve_rk4_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    (void)cfg;

    /* RK4 is fixed-step; use h0 as dt */
    double dt = h0;
    if (dt <= 0.0) dt = (t_end - ic->t0) / 1000.0;
    if (dt <= 0.0) return HALA_ODE_INVALID_INPUT;

    /* hala_ode_rhs_fn and hala_ode_func_t have identical signatures */
    hala_ode_result_t res = hala_ode_rk4(
        (hala_ode_func_t)sys->rhs, ic->y0, sys->n_vars,
        ic->t0, t_end, dt, sys->user_ctx);

    hala_ode_sol_status_t status = transfer_result_to_trajectory(
        &res, sys->n_vars, traj, stats);

    hala_ode_result_free(&res);
    return status;
}

static hala_status_t hala_ode_hamiltonian_symplectic_step(
    const hala_ode_system_t* sys,
    double                   t,
    const double*            y,
    int64_t                  n_vars,
    double                   h,
    double*                  rhs_work,
    double*                  stage_state,
    double*                  y_out,
    hala_ode_stats_t*        stats)
{
    const int64_t half = n_vars / 2;

    if (!sys || !y || !rhs_work || !stage_state || !y_out || n_vars <= 0 || (n_vars % 2) != 0) {
        return HALA_ERR_INVALID_ARG;
    }

    sys->rhs(t, y, rhs_work, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    memcpy(stage_state, y, (size_t)n_vars * sizeof(double));
    for (int64_t i = 0; i < half; i++) {
        stage_state[half + i] = y[half + i] + 0.5 * h * rhs_work[half + i];
    }

    sys->rhs(t, stage_state, rhs_work, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    memcpy(y_out, stage_state, (size_t)n_vars * sizeof(double));
    for (int64_t i = 0; i < half; i++) {
        y_out[i] = y[i] + h * rhs_work[i];
    }

    sys->rhs(t + h, y_out, rhs_work, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;

    for (int64_t i = 0; i < half; i++) {
        y_out[half + i] = stage_state[half + i] + 0.5 * h * rhs_work[half + i];
    }

    return HALA_OK;
}

static hala_ode_sol_status_t solve_hamiltonian_symplectic_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_status_t status;
    hala_ode_sol_status_t solve_status = HALA_ODE_SUCCESS;
    double* y_curr = NULL;
    double* y_next = NULL;
    double* rhs_work = NULL;
    double* stage_state = NULL;
    double t = ic->t0;
    double h = h0;
    const int64_t n_vars = sys->n_vars;
    const double final_tol = 1.0e-12 * HALA_MAX(1.0, fabs(t_end));

    if (!sys || !ic || !cfg || !traj) return HALA_ODE_INVALID_INPUT;
    if ((n_vars % 2) != 0) return HALA_ODE_INVALID_INPUT;

    y_curr = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    y_next = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    rhs_work = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    stage_state = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!y_curr || !y_next || !rhs_work || !stage_state) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    memcpy(y_curr, ic->y0, (size_t)n_vars * sizeof(double));
    if (h <= 0.0) {
        h = estimate_initial_step(sys, ic, cfg, t_end);
    }
    if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
    if (h <= 0.0 || !isfinite(h)) {
        solve_status = HALA_ODE_INVALID_INPUT;
        goto cleanup;
    }

    status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }
    status = hala_ode_trajectory_set_step_metadata(traj, 0, NULL, n_vars, 0.0, 0.0);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    while (t < t_end - final_tol) {
        double remaining = t_end - t;

        if (stats &&
            stats->n_accepted + stats->n_rejected >= cfg->max_steps) {
            solve_status = HALA_ODE_MAX_STEPS;
            break;
        }

        if (remaining <= final_tol) break;
        if (h > remaining) h = remaining;
        if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
        if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
        if (h > remaining) h = remaining;
        if (h <= 0.0 || !isfinite(h)) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }

        status = hala_ode_hamiltonian_symplectic_step(
            sys, t, y_curr, n_vars, h, rhs_work, stage_state, y_next, stats);
        if (status != HALA_OK) {
            solve_status = (status == HALA_ERR_INVALID_ARG)
                ? HALA_ODE_INVALID_INPUT
                : HALA_ODE_DIVERGED;
            break;
        }

        t += h;
        if (fabs(t_end - t) <= final_tol) t = t_end;
        memcpy(y_curr, y_next, (size_t)n_vars * sizeof(double));

        status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
        if (status != HALA_OK) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }
        status = hala_ode_trajectory_set_step_metadata(
            traj, traj->n_steps - 1, NULL, n_vars, h, 0.0);
        if (status != HALA_OK) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }
        if (stats) stats->n_accepted++;
    }

cleanup:
    hala_free(y_curr);
    hala_free(y_next);
    hala_free(rhs_work);
    hala_free(stage_state);
    return solve_status;
}

static uint64_t hala_ode_sde_rng_next(uint64_t* state)
{
    uint64_t x;

    if (!state) return UINT64_C(0xD1B54A32D192ED03);
    x = (*state == 0u) ? UINT64_C(0xD1B54A32D192ED03) : *state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *state = x;
    return x * UINT64_C(2685821657736338717);
}

static double hala_ode_sde_rng_uniform01(uint64_t* state)
{
    const double scale = 1.0 / 9007199254740992.0;
    return ((double)(hala_ode_sde_rng_next(state) >> 11) + 0.5) * scale;
}

static double hala_ode_sde_rng_normal(uint64_t* state)
{
    double u1 = hala_ode_sde_rng_uniform01(state);
    double u2 = hala_ode_sde_rng_uniform01(state);

    if (u1 < 1e-15) u1 = 1e-15;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static hala_status_t hala_ode_sde_euler_maruyama_step(
    const hala_ode_system_t* sys,
    double                   t,
    const double*            y,
    int64_t                  n_vars,
    double                   h,
    double*                  drift_work,
    double*                  diffusion_work,
    double*                  y_out,
    uint64_t*                rng_state,
    hala_ode_stats_t*        stats)
{
    const double sqrt_h = sqrt(h);

    if (!sys || !sys->rhs || !sys->diffusion || !y || !drift_work ||
        !diffusion_work || !y_out || !rng_state || n_vars <= 0 || h <= 0.0) {
        return HALA_ERR_INVALID_ARG;
    }

    sys->rhs(t, y, drift_work, n_vars, sys->user_ctx);
    if (stats) stats->n_rhs_eval++;
    sys->diffusion(t, y, diffusion_work, n_vars, sys->user_ctx);

    for (int64_t i = 0; i < n_vars; i++) {
        const double xi = hala_ode_sde_rng_normal(rng_state);
        y_out[i] = y[i] + h * drift_work[i] + sqrt_h * diffusion_work[i] * xi;
    }

    return HALA_OK;
}

static hala_ode_sol_status_t solve_sde_euler_maruyama_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_sol_status_t solve_status = HALA_ODE_SUCCESS;
    hala_status_t status;
    double* y_curr = NULL;
    double* y_next = NULL;
    double* drift_work = NULL;
    double* diffusion_work = NULL;
    double t = ic->t0;
    double h = h0;
    const int64_t n_vars = sys->n_vars;
    const double final_tol = 1.0e-12 * HALA_MAX(1.0, fabs(t_end));
    uint64_t rng_state;

    if (!sys || !ic || !cfg || !traj || !sys->rhs || !sys->diffusion) {
        return HALA_ODE_INVALID_INPUT;
    }

    y_curr = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    y_next = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    drift_work = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    diffusion_work = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!y_curr || !y_next || !drift_work || !diffusion_work) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    memcpy(y_curr, ic->y0, (size_t)n_vars * sizeof(double));
    if (h <= 0.0) {
        const double span = HALA_MAX(t_end - ic->t0, 1e-6);
        h = HALA_MIN(0.01, HALA_MAX(1e-4, span / 256.0));
    }
    if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
    if (h <= 0.0 || !isfinite(h)) {
        solve_status = HALA_ODE_INVALID_INPUT;
        goto cleanup;
    }
    rng_state = cfg->stochastic_seed == 0u
        ? UINT64_C(0x9E3779B97F4A7C15)
        : cfg->stochastic_seed;

    status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }
    status = hala_ode_trajectory_set_step_metadata(traj, 0, NULL, n_vars, 0.0, 0.0);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    while (t < t_end - final_tol) {
        double remaining = t_end - t;

        if (stats && stats->n_accepted + stats->n_rejected >= cfg->max_steps) {
            solve_status = HALA_ODE_MAX_STEPS;
            break;
        }
        if (remaining <= final_tol) break;
        if (h > remaining) h = remaining;
        if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
        if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
        if (h > remaining) h = remaining;
        if (h <= 0.0 || !isfinite(h)) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }

        status = hala_ode_sde_euler_maruyama_step(
            sys, t, y_curr, n_vars, h, drift_work, diffusion_work, y_next, &rng_state, stats);
        if (status != HALA_OK) {
            solve_status = (status == HALA_ERR_INVALID_ARG)
                ? HALA_ODE_INVALID_INPUT
                : HALA_ODE_DIVERGED;
            break;
        }

        t += h;
        if (fabs(t_end - t) <= final_tol) t = t_end;
        memcpy(y_curr, y_next, (size_t)n_vars * sizeof(double));

        status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
        if (status != HALA_OK) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }
        status = hala_ode_trajectory_set_step_metadata(
            traj, traj->n_steps - 1, drift_work, n_vars, h, 0.0);
        if (status != HALA_OK) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }
        if (stats) stats->n_accepted++;
    }

cleanup:
    hala_free(y_curr);
    hala_free(y_next);
    hala_free(drift_work);
    hala_free(diffusion_work);
    return solve_status;
}

/* ── DOPRI5 adapter ───────────────────────────────────────────── */

static hala_ode_sol_status_t solve_dopri5_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_result_t res = hala_ode_dopri5(
        (hala_ode_func_t)sys->rhs, ic->y0, sys->n_vars,
        ic->t0, t_end, cfg->rtol, cfg->atol, sys->user_ctx);

    hala_ode_sol_status_t status = transfer_result_to_trajectory(
        &res, sys->n_vars, traj, stats);

    hala_ode_result_free(&res);
    return status;
}

static hala_ode_sol_status_t solve_high_order_explicit_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats,
    int32_t                  levels,
    int32_t                  order)
{
    hala_ode_explicit_extrap_workspace_t work;
    hala_ode_sol_status_t solve_status = HALA_ODE_SUCCESS;
    hala_status_t status;
    double* y_curr = NULL;
    double t = ic->t0;
    double h = h0;
    const int64_t n_vars = sys->n_vars;
    const double final_tol = 1.0e-12 * HALA_MAX(1.0, fabs(t_end));

    if (!sys || !ic || !cfg || !traj) return HALA_ODE_INVALID_INPUT;
    if (levels <= 0 || levels > HALA_EXPLICIT_EXTRAP_MAX_LEVELS || order <= 0) {
        return HALA_ODE_INVALID_INPUT;
    }

    memset(&work, 0, sizeof(work));

    y_curr = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!y_curr) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    status = hala_ode_explicit_extrap_workspace_init(&work, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    memcpy(y_curr, ic->y0, (size_t)n_vars * sizeof(double));
    if (h <= 0.0) h = estimate_initial_step(sys, ic, cfg, t_end);
    if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
    if (h <= 0.0 || !isfinite(h)) {
        solve_status = HALA_ODE_INVALID_INPUT;
        goto cleanup;
    }

    status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }
    status = hala_ode_trajectory_set_step_metadata(traj, 0, NULL, n_vars, 0.0, 0.0);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    while (t < t_end - final_tol) {
        double remaining = t_end - t;
        double err_norm;

        if (stats &&
            stats->n_accepted + stats->n_rejected >= cfg->max_steps) {
            solve_status = HALA_ODE_MAX_STEPS;
            break;
        }

        if (remaining <= final_tol) break;
        if (h > remaining) h = remaining;
        if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
        if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
        if (h > remaining) h = remaining;
        if (h <= 0.0 || !isfinite(h)) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }

        status = hala_ode_explicit_extrapolated_step(
            sys,
            t,
            y_curr,
            n_vars,
            h,
            levels,
            &work,
            stats);
        if (status != HALA_OK) {
            solve_status = (status == HALA_ERR_INVALID_ARG)
                ? HALA_ODE_INVALID_INPUT
                : HALA_ODE_DIVERGED;
            break;
        }

        err_norm = hala_ode_sdirk_weighted_error_norm(
            cfg,
            y_curr,
            work.candidate,
            work.err_est,
            n_vars);

        if (err_norm <= 1.0) {
            double accepted_h = h;

            t += h;
            if (fabs(t_end - t) <= final_tol) t = t_end;

            memcpy(y_curr, work.candidate, (size_t)n_vars * sizeof(double));
            status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
            if (status != HALA_OK) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
            status = hala_ode_trajectory_set_step_metadata(
                traj,
                traj->n_steps - 1,
                NULL,
                n_vars,
                accepted_h,
                err_norm);
            if (status != HALA_OK) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }

            if (stats) stats->n_accepted++;
            h = hala_ode_explicit_suggest_step(cfg, h, err_norm, order, true, t_end - t);
        } else {
            if (stats) stats->n_rejected++;
            h = hala_ode_explicit_suggest_step(cfg, h, err_norm, order, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
        }
    }

cleanup:
    hala_free(y_curr);
    hala_ode_explicit_extrap_workspace_release(&work);
    return solve_status;
}

static hala_ode_sol_status_t solve_dopri853_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    return solve_high_order_explicit_internal(
        sys, ic, cfg, t_end, h0, traj, stats, 4, 8);
}

static hala_ode_sol_status_t solve_verner65_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    return solve_high_order_explicit_internal(
        sys, ic, cfg, t_end, h0, traj, stats, 2, 6);
}

/* ── BDF adapter ──────────────────────────────────────────────── */

static hala_ode_sol_status_t solve_bdf_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_result_t res = hala_ode_bdf(
        (hala_ode_func_t)sys->rhs, ic->y0, sys->n_vars,
        ic->t0, t_end, cfg->rtol, cfg->atol, sys->user_ctx);

    hala_ode_sol_status_t status = transfer_result_to_trajectory(
        &res, sys->n_vars, traj, stats);

    hala_ode_result_free(&res);
    return status;
}

static hala_ode_sol_status_t solve_sdirk_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats);

static hala_ode_sol_status_t solve_radau_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    /* The legacy Radau kernel is still unstable for simple explicit systems.
     * Preserve the caller's implicit-stiff intent by routing those requests
     * through the shared SDIRK path instead of silently downgrading to an
     * explicit integrator. */
    if (sys->type == HALA_ODE_EXPLICIT &&
        sys->mass == NULL &&
        sys->jacobian == NULL) {
        double fallback_h0 = cfg->h0;
        if (fallback_h0 <= 0.0) {
            fallback_h0 = estimate_initial_step(sys, ic, cfg, t_end);
        }
        return solve_sdirk_internal(sys, ic, cfg, t_end, fallback_h0, traj, stats);
    }

    hala_ode_result_t res = hala_ode_radau(
        (hala_ode_func_t)sys->rhs, ic->y0, sys->n_vars,
        ic->t0, t_end, cfg->rtol, cfg->atol,
        (hala_ode_jac_fn_t)sys->jacobian, sys->user_ctx);

    if (res.status == 0 && res.t && res.y &&
        res.t->data && res.t->ndim == 1 && res.t->shape[0] > 1) {
        const double* t_data = (const double*)res.t->data;
        int64_t n_steps = res.t->shape[0];
        double reached_tol = 1e-9 * HALA_MAX(1.0, fabs(t_end));
        if (fabs(t_data[n_steps - 1] - t_end) <= reached_tol) {
            hala_ode_sol_status_t status = transfer_result_to_trajectory(
                &res, sys->n_vars, traj, stats);
            hala_ode_result_free(&res);
            if (status == HALA_ODE_SUCCESS) {
                return status;
            }
        }
    }

    if (stats) {
        stats->n_rhs_eval += res.n_eval;
    }
    hala_ode_result_free(&res);

    /* Fall back to a conservative implicit method if the current Radau
     * implementation cannot produce a complete trajectory. */
    return solve_bdf_internal(sys, ic, cfg, t_end, traj, stats);
}

static hala_ode_sol_status_t solve_sdirk_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_sdirk_workspace_t work;
    hala_ode_sol_status_t solve_status = HALA_ODE_SUCCESS;
    hala_status_t status;
    double* y_curr = NULL;
    double* y_next = NULL;
    double* y_embedded = NULL;
    double* err_est = NULL;
    double* k1 = NULL;
    double* k2 = NULL;
    double* rhs0 = NULL;
    double t = ic->t0;
    double h = h0;
    const int64_t n_vars = sys->n_vars;
    const double final_tol = 1.0e-12 * HALA_MAX(1.0, fabs(t_end));
    const bool has_algebraic_vars = hala_ode_ic_has_algebraic_vars(ic);

    if (!sys || !ic || !cfg || !traj) return HALA_ODE_INVALID_INPUT;

    /*
     * Invertible mass-matrix systems without algebraic variables can be
     * reduced to an explicit form M^{-1}f(t, y) while preserving their
     * semantics. Route that subset through a higher-order bridge instead of
     * forcing it through the low-order SDIRK fallback.
     */
    if (hala_ode_mass_matrix_bridge_applicable(sys, ic)) {
        return solve_mass_matrix_bridge_internal(sys, ic, cfg, t_end, traj, stats);
    }

    memset(&work, 0, sizeof(work));

    y_curr = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    y_next = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    y_embedded = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    err_est = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    k1 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    k2 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    rhs0 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!y_curr || !y_next || !y_embedded || !err_est || !k1 || !k2 || !rhs0) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    status = hala_ode_sdirk_workspace_init(&work, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    memcpy(y_curr, ic->y0, (size_t)n_vars * sizeof(double));
    if (has_algebraic_vars) {
        memcpy(k1, ic->yp0, (size_t)n_vars * sizeof(double));
    }

    if (h <= 0.0 || !isfinite(h)) {
        h = HALA_MIN((t_end - t) / 32.0, 1.0e-2);
    }
    if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
    if (h <= 0.0 || !isfinite(h)) {
        solve_status = HALA_ODE_INVALID_INPUT;
        goto cleanup;
    }

    status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }
    status = hala_ode_trajectory_set_step_metadata(traj, 0, NULL, n_vars, 0.0, 0.0);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    while (t < t_end - final_tol) {
        double remaining = t_end - t;
        double err_norm;
        hala_status_t stage_status;

        if (stats &&
            stats->n_accepted + stats->n_rejected >= cfg->max_steps) {
            solve_status = HALA_ODE_MAX_STEPS;
            break;
        }

        if (remaining <= final_tol) break;
        if (h > remaining) h = remaining;
        if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
        if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
        if (h > remaining) h = remaining;
        if (h <= 0.0 || !isfinite(h)) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }

        sys->rhs(t, y_curr, rhs0, n_vars, sys->user_ctx);
        if (stats) stats->n_rhs_eval++;

        if (sys->mass) {
            if (has_algebraic_vars) {
                /*
                 * Singular mass matrices with algebraic rows cannot form the
                 * explicit M^{-1}f predictor. Reuse the IC derivative guess
                 * and let the stage Newton system resolve the coupled
                 * differential/algebraic stage.
                 */
                if (t <= ic->t0 + final_tol) {
                    memcpy(k1, ic->yp0, (size_t)n_vars * sizeof(double));
                }
            } else {
                if (hala_ode_sdirk_fill_mass_matrix(sys, t, n_vars, work.mass) != HALA_OK) {
                    solve_status = HALA_ODE_INVALID_INPUT;
                    break;
                }
                memcpy(
                    work.matrix,
                    work.mass,
                    (size_t)n_vars * (size_t)n_vars * sizeof(double));
                if (hala_ode_lu_factor_dense(work.matrix, n_vars, work.pivot) != 0) {
                    solve_status = HALA_ODE_SINGULAR;
                    break;
                }
                if (stats) stats->n_lu_decomp++;
                memcpy(k1, rhs0, (size_t)n_vars * sizeof(double));
                hala_ode_lu_solve_dense(work.matrix, n_vars, work.pivot, k1);
            }
        } else {
            memcpy(k1, rhs0, (size_t)n_vars * sizeof(double));
        }

        stage_status = hala_ode_sdirk_stage_solve(
            sys,
            cfg,
            t + HALA_SDIRK_GAMMA * h,
            y_curr,
            HALA_SDIRK_GAMMA * h,
            k1,
            &work,
            stats);
        if (stage_status != HALA_OK) {
            if (stats) stats->n_rejected++;
            h = hala_ode_sdirk_suggest_step(cfg, h, HUGE_VAL, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = (stage_status == HALA_ERR_SINGULAR)
                    ? HALA_ODE_SINGULAR
                    : HALA_ODE_DIVERGED;
                break;
            }
            continue;
        }

        for (int64_t i = 0; i < n_vars; i++) {
            /*
             * Keep the second-stage base state disjoint from work.y_tmp.
             * hala_ode_sdirk_stage_solve uses work.y_tmp as finite-difference
             * scratch, so aliasing y_base with that buffer corrupts Newton
             * iterations for mass-matrix / DAE paths.
             */
            y_embedded[i] = y_curr[i] + h * HALA_SDIRK_A21 * k1[i];
        }
        memcpy(k2, k1, (size_t)n_vars * sizeof(double));

        stage_status = hala_ode_sdirk_stage_solve(
            sys,
            cfg,
            t + h,
            y_embedded,
            HALA_SDIRK_GAMMA * h,
            k2,
            &work,
            stats);
        if (stage_status != HALA_OK) {
            if (stats) stats->n_rejected++;
            h = hala_ode_sdirk_suggest_step(cfg, h, HUGE_VAL, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = (stage_status == HALA_ERR_SINGULAR)
                    ? HALA_ODE_SINGULAR
                    : HALA_ODE_DIVERGED;
                break;
            }
            continue;
        }

        for (int64_t i = 0; i < n_vars; i++) {
            y_next[i] = y_curr[i] + h * (HALA_SDIRK_A21 * k1[i] + HALA_SDIRK_GAMMA * k2[i]);
            y_embedded[i] = y_curr[i] + h * k2[i];
            err_est[i] = y_next[i] - y_embedded[i];
        }

        err_norm = hala_ode_sdirk_weighted_error_norm(cfg, y_curr, y_next, err_est, n_vars);
        if (err_norm <= 1.0) {
            double accepted_h = h;

            t += h;
            if (fabs(t_end - t) <= final_tol) t = t_end;

            memcpy(y_curr, y_next, (size_t)n_vars * sizeof(double));
            status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
            if (status != HALA_OK) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
            status = hala_ode_trajectory_set_step_metadata(
                traj,
                traj->n_steps - 1,
                NULL,
                n_vars,
                accepted_h,
                err_norm);
            if (status != HALA_OK) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }

            if (stats) stats->n_accepted++;
            h = hala_ode_sdirk_suggest_step(cfg, h, err_norm, true, t_end - t);
        } else {
            if (stats) stats->n_rejected++;
            h = hala_ode_sdirk_suggest_step(cfg, h, err_norm, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
        }
    }

cleanup:
    hala_free(y_curr);
    hala_free(y_next);
    hala_free(y_embedded);
    hala_free(err_est);
    hala_free(k1);
    hala_free(k2);
    hala_free(rhs0);
    hala_ode_sdirk_workspace_release(&work);
    return solve_status;
}

static hala_ode_sol_status_t solve_rosenbrock_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_sdirk_workspace_t work;
    hala_ode_sol_status_t solve_status = HALA_ODE_SUCCESS;
    hala_status_t status;
    double* y_curr = NULL;
    double* y_next = NULL;
    double* err_est = NULL;
    double* k1 = NULL;
    double* k2 = NULL;
    double* k3 = NULL;
    double* rhs0 = NULL;
    double* rhs_mid = NULL;
    double* time_derivative = NULL;
    double t = ic->t0;
    double h = h0;
    const int64_t n_vars = sys->n_vars;
    const double final_tol = 1.0e-12 * HALA_MAX(1.0, fabs(t_end));

    if (!sys || !ic || !cfg || !traj) return HALA_ODE_INVALID_INPUT;
    if (sys->mass != NULL) return HALA_ODE_INVALID_INPUT;

    memset(&work, 0, sizeof(work));

    y_curr = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    y_next = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    err_est = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    k1 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    k2 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    k3 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    rhs0 = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    rhs_mid = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    time_derivative = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!y_curr || !y_next || !err_est || !k1 || !k2 || !k3 ||
        !rhs0 || !rhs_mid || !time_derivative) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    status = hala_ode_sdirk_workspace_init(&work, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    memcpy(y_curr, ic->y0, (size_t)n_vars * sizeof(double));

    if (h <= 0.0 || !isfinite(h)) {
        h = HALA_MIN((t_end - t) / 32.0, 1.0e-2);
    }
    if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
    if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
    if (h <= 0.0 || !isfinite(h)) {
        solve_status = HALA_ODE_INVALID_INPUT;
        goto cleanup;
    }

    status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }
    status = hala_ode_trajectory_set_step_metadata(traj, 0, NULL, n_vars, 0.0, 0.0);
    if (status != HALA_OK) {
        solve_status = HALA_ODE_DIVERGED;
        goto cleanup;
    }

    while (t < t_end - final_tol) {
        double remaining = t_end - t;
        double err_norm;
        hala_status_t linear_status;

        if (stats &&
            stats->n_accepted + stats->n_rejected >= cfg->max_steps) {
            solve_status = HALA_ODE_MAX_STEPS;
            break;
        }

        if (remaining <= final_tol) break;
        if (h > remaining) h = remaining;
        if (cfg->h_min > 0.0 && h < cfg->h_min) h = cfg->h_min;
        if (cfg->h_max > 0.0 && cfg->h_max < HUGE_VAL && h > cfg->h_max) h = cfg->h_max;
        if (h > remaining) h = remaining;
        if (h <= 0.0 || !isfinite(h)) {
            solve_status = HALA_ODE_DIVERGED;
            break;
        }

        sys->rhs(t, y_curr, rhs0, n_vars, sys->user_ctx);
        if (stats) stats->n_rhs_eval++;

        if (hala_ode_rosenbrock_fill_time_derivative(
                sys,
                t,
                y_curr,
                rhs0,
                n_vars,
                time_derivative,
                work.rhs_tmp,
                stats) != HALA_OK) {
            solve_status = HALA_ODE_INVALID_INPUT;
            break;
        }

        linear_status = hala_ode_rosenbrock_prepare_linear_system(
            sys,
            t,
            y_curr,
            rhs0,
            h,
            &work,
            stats);
        if (linear_status != HALA_OK) {
            if (stats) stats->n_rejected++;
            h = hala_ode_rosenbrock_suggest_step(cfg, h, HUGE_VAL, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = (linear_status == HALA_ERR_SINGULAR)
                    ? HALA_ODE_SINGULAR
                    : HALA_ODE_DIVERGED;
                break;
            }
            continue;
        }

        for (int64_t i = 0; i < n_vars; i++) {
            work.rhs_tmp[i] = rhs0[i] + h * HALA_ROSENBROCK_D * time_derivative[i];
        }
        linear_status = hala_ode_rosenbrock_solve_linear_system(
            &work,
            work.rhs_tmp,
            k1,
            n_vars);
        if (linear_status != HALA_OK) {
            if (stats) stats->n_rejected++;
            h = hala_ode_rosenbrock_suggest_step(cfg, h, HUGE_VAL, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
            continue;
        }

        for (int64_t i = 0; i < n_vars; i++) {
            work.y_tmp[i] = y_curr[i] + 0.5 * h * k1[i];
        }
        sys->rhs(t + 0.5 * h, work.y_tmp, rhs_mid, n_vars, sys->user_ctx);
        if (stats) stats->n_rhs_eval++;

        for (int64_t i = 0; i < n_vars; i++) {
            work.rhs_tmp[i] = rhs_mid[i] - k1[i];
        }
        linear_status = hala_ode_rosenbrock_solve_linear_system(
            &work,
            work.rhs_tmp,
            k2,
            n_vars);
        if (linear_status != HALA_OK) {
            if (stats) stats->n_rejected++;
            h = hala_ode_rosenbrock_suggest_step(cfg, h, HUGE_VAL, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
            continue;
        }
        for (int64_t i = 0; i < n_vars; i++) {
            k2[i] += k1[i];
        }

        for (int64_t i = 0; i < n_vars; i++) {
            work.y_tmp[i] = y_curr[i] + h * k2[i];
        }
        sys->rhs(t + h, work.y_tmp, work.rhs_stage, n_vars, sys->user_ctx);
        if (stats) stats->n_rhs_eval++;

        for (int64_t i = 0; i < n_vars; i++) {
            work.rhs_tmp[i] = work.rhs_stage[i]
                - HALA_ROSENBROCK_E32 * (k2[i] - rhs_mid[i])
                - 2.0 * (k1[i] - rhs0[i])
                + h * HALA_ROSENBROCK_D * time_derivative[i];
        }
        linear_status = hala_ode_rosenbrock_solve_linear_system(
            &work,
            work.rhs_tmp,
            k3,
            n_vars);
        if (linear_status != HALA_OK) {
            if (stats) stats->n_rejected++;
            h = hala_ode_rosenbrock_suggest_step(cfg, h, HUGE_VAL, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
            continue;
        }

        for (int64_t i = 0; i < n_vars; i++) {
            y_next[i] = y_curr[i] + h * k2[i];
            err_est[i] = (h / 6.0) * (k1[i] - 2.0 * k2[i] + k3[i]);
        }

        err_norm = hala_ode_sdirk_weighted_error_norm(cfg, y_curr, y_next, err_est, n_vars);
        if (err_norm <= 1.0) {
            double accepted_h = h;

            t += h;
            if (fabs(t_end - t) <= final_tol) t = t_end;

            memcpy(y_curr, y_next, (size_t)n_vars * sizeof(double));
            status = hala_ode_trajectory_append(traj, t, y_curr, n_vars);
            if (status != HALA_OK) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
            status = hala_ode_trajectory_set_step_metadata(
                traj,
                traj->n_steps - 1,
                NULL,
                n_vars,
                accepted_h,
                err_norm);
            if (status != HALA_OK) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }

            if (stats) stats->n_accepted++;
            h = hala_ode_rosenbrock_suggest_step(cfg, h, err_norm, true, t_end - t);
        } else {
            if (stats) stats->n_rejected++;
            h = hala_ode_rosenbrock_suggest_step(cfg, h, err_norm, false, remaining);
            if (cfg->h_min > 0.0 && h <= cfg->h_min * (1.0 + 1.0e-12)) {
                solve_status = HALA_ODE_DIVERGED;
                break;
            }
        }
    }

cleanup:
    hala_free(y_curr);
    hala_free(y_next);
    hala_free(err_est);
    hala_free(k1);
    hala_free(k2);
    hala_free(k3);
    hala_free(rhs0);
    hala_free(rhs_mid);
    hala_free(time_derivative);
    hala_ode_sdirk_workspace_release(&work);
    return solve_status;
}

static hala_ode_sol_status_t solve_adams_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_result_t res = hala_ode_adams(
        (hala_ode_func_t)sys->rhs, ic->y0, sys->n_vars,
        ic->t0, t_end, cfg->rtol, cfg->atol, sys->user_ctx);

    hala_ode_sol_status_t status = transfer_result_to_trajectory(
        &res, sys->n_vars, traj, stats);

    hala_ode_result_free(&res);
    return status;
}

/* ══════════════════════════════════════════════════════════════════
 *  Helper: create a failed solution with a message
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    const hala_ode_system_t* system;
    double*                  matrix;
    double*                  rhs;
    int64_t*                 pivot;
    int64_t                  n_vars;
    hala_status_t            last_status;
} hala_ode_mass_explicit_ctx_t;

static void hala_ode_mass_explicit_fill_nan(double* out, int64_t n_vars)
{
    if (!out || n_vars <= 0) return;

    for (int64_t i = 0; i < n_vars; i++) {
        out[i] = NAN;
    }
}

static hala_status_t hala_ode_mass_explicit_ctx_init(
    hala_ode_mass_explicit_ctx_t* ctx,
    const hala_ode_system_t*      sys)
{
    if (!ctx || !sys || !sys->mass || sys->n_vars <= 0) return HALA_ERR_INVALID_ARG;

    memset(ctx, 0, sizeof(*ctx));
    ctx->system = sys;
    ctx->n_vars = sys->n_vars;
    ctx->matrix = (double*)hala_alloc((size_t)ctx->n_vars * (size_t)ctx->n_vars * sizeof(double));
    ctx->rhs = (double*)hala_alloc((size_t)ctx->n_vars * sizeof(double));
    ctx->pivot = (int64_t*)hala_alloc((size_t)ctx->n_vars * sizeof(int64_t));
    if (!ctx->matrix || !ctx->rhs || !ctx->pivot) {
        hala_free(ctx->matrix);
        hala_free(ctx->rhs);
        hala_free(ctx->pivot);
        memset(ctx, 0, sizeof(*ctx));
        return HALA_ERR_ALLOC;
    }

    ctx->last_status = HALA_OK;
    return HALA_OK;
}

static void hala_ode_mass_explicit_ctx_release(hala_ode_mass_explicit_ctx_t* ctx)
{
    if (!ctx) return;

    hala_free(ctx->matrix);
    hala_free(ctx->rhs);
    hala_free(ctx->pivot);
    memset(ctx, 0, sizeof(*ctx));
}

static void hala_ode_mass_explicit_rhs(
    double        t,
    const double* y,
    double*       dydt,
    int64_t       n,
    void*         user_ctx)
{
    hala_ode_mass_explicit_ctx_t* ctx = (hala_ode_mass_explicit_ctx_t*)user_ctx;

    if (!ctx || !ctx->system || !ctx->system->rhs || !ctx->system->mass ||
        !dydt || !y || n != ctx->n_vars) {
        if (ctx) ctx->last_status = HALA_ERR_INVALID_ARG;
        hala_ode_mass_explicit_fill_nan(dydt, n);
        return;
    }

    ctx->system->rhs(t, y, ctx->rhs, n, ctx->system->user_ctx);
    ctx->system->mass(t, ctx->matrix, n, ctx->system->user_ctx);
    if (hala_ode_lu_factor_dense(ctx->matrix, n, ctx->pivot) != 0) {
        ctx->last_status = HALA_ERR_SINGULAR;
        hala_ode_mass_explicit_fill_nan(dydt, n);
        return;
    }

    memcpy(dydt, ctx->rhs, (size_t)n * sizeof(double));
    hala_ode_lu_solve_dense(ctx->matrix, n, ctx->pivot, dydt);
    for (int64_t i = 0; i < n; i++) {
        if (!isfinite(dydt[i])) {
            ctx->last_status = HALA_ERR_CONVERGENCE;
            hala_ode_mass_explicit_fill_nan(dydt, n);
            return;
        }
    }

    ctx->last_status = HALA_OK;
}

static bool hala_ode_system_can_use_explicit_mass_equivalent(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic)
{
    hala_ode_mass_explicit_ctx_t probe;
    bool can_use = false;

    if (!sys || !ic || !sys->mass || !ic->algebraic_mask) return false;

    for (int64_t i = 0; i < ic->n_vars; i++) {
        if (ic->algebraic_mask[i]) {
            return false;
        }
    }

    if (hala_ode_mass_explicit_ctx_init(&probe, sys) != HALA_OK) {
        return false;
    }

    sys->mass(ic->t0, probe.matrix, sys->n_vars, sys->user_ctx);
    can_use = hala_ode_lu_factor_dense(probe.matrix, sys->n_vars, probe.pivot) == 0;

    hala_ode_mass_explicit_ctx_release(&probe);
    return can_use;
}

static hala_ode_sol_status_t solve_mass_equivalent_explicit_internal(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end,
    hala_ode_solver_type_t   solver,
    double                   h0,
    hala_ode_trajectory_t*   traj,
    hala_ode_stats_t*        stats)
{
    hala_ode_mass_explicit_ctx_t ctx;
    hala_ode_system_t transformed = {0};
    hala_ode_sol_status_t status;
    hala_status_t init_status;
    double explicit_h0 = h0;

    init_status = hala_ode_mass_explicit_ctx_init(&ctx, sys);
    if (init_status != HALA_OK) {
        return HALA_ODE_DIVERGED;
    }

    transformed = *sys;
    transformed.type = HALA_ODE_EXPLICIT;
    transformed.mass = NULL;
    transformed.jacobian = NULL;
    transformed.sparsity_pattern = NULL;
    transformed.rhs = hala_ode_mass_explicit_rhs;
    transformed.user_ctx = &ctx;

    if (explicit_h0 <= 0.0 || !isfinite(explicit_h0)) {
        explicit_h0 = estimate_initial_step(&transformed, ic, cfg, t_end);
    }

    switch (solver) {
    case HALA_SOLVER_RK4:
        status = solve_rk4_internal(&transformed, ic, cfg, t_end, explicit_h0, traj, stats);
        break;
    case HALA_SOLVER_DOPRI5:
        status = solve_dopri5_internal(&transformed, ic, cfg, t_end, traj, stats);
        break;
    case HALA_SOLVER_DOPRI853:
        status = solve_dopri853_internal(&transformed, ic, cfg, t_end, explicit_h0, traj, stats);
        break;
    case HALA_SOLVER_VERNER65:
        status = solve_verner65_internal(&transformed, ic, cfg, t_end, explicit_h0, traj, stats);
        break;
    case HALA_SOLVER_ADAMS:
        status = solve_adams_internal(&transformed, ic, cfg, t_end, traj, stats);
        break;
    default:
        status = HALA_ODE_INVALID_INPUT;
        break;
    }

    if (ctx.last_status != HALA_OK) {
        if (ctx.last_status == HALA_ERR_SINGULAR) {
            status = HALA_ODE_SINGULAR;
        } else if (ctx.last_status == HALA_ERR_INVALID_ARG) {
            status = HALA_ODE_INVALID_INPUT;
        } else {
            status = HALA_ODE_DIVERGED;
        }
    }

    hala_ode_mass_explicit_ctx_release(&ctx);
    return status;
}

static hala_ode_solution_t* make_error_solution(
    hala_ode_sol_status_t    status,
    const char*              msg,
    const hala_ode_system_t* sys,
    const hala_ode_config_t* cfg)
{
    hala_ode_solution_t* sol = (hala_ode_solution_t*)hala_calloc(1, sizeof(*sol));
    if (!sol) return NULL;

    sol->status = status;
    sol->resolved_solver = cfg ? cfg->solver : HALA_SOLVER_AUTO;
    sol->system = sys;
    sol->config = cfg;

    if (msg) {
        size_t len = strlen(msg);
        if (len >= HALA_ODE_MAX_MSG) len = HALA_ODE_MAX_MSG - 1;
        memcpy(sol->message, msg, len);
        sol->message[len] = '\0';
    }

    return sol;
}

static hala_ode_sol_status_t hala_ode_ic_validation_to_solution_status(
    hala_status_t status)
{
    switch (status) {
    case HALA_OK:
        return HALA_ODE_SUCCESS;
    case HALA_ERR_ALLOC:
        return HALA_ODE_DIVERGED;
    case HALA_ERR_NULL_PTR:
    case HALA_ERR_SHAPE:
    case HALA_ERR_CONVERGENCE:
    case HALA_ERR_INVALID_ARG:
    default:
        return HALA_ODE_INVALID_INPUT;
    }
}

static const char* hala_ode_ic_validation_message(hala_status_t status)
{
    switch (status) {
    case HALA_ERR_NULL_PTR:
        return "initial condition object is incomplete";
    case HALA_ERR_SHAPE:
        return "initial condition shape does not match system";
    case HALA_ERR_INVALID_ARG:
        return "initial conditions contain invalid values";
    case HALA_ERR_CONVERGENCE:
        return "initial conditions are inconsistent with DAE constraints";
    case HALA_ERR_ALLOC:
        return "failed to validate initial conditions";
    case HALA_OK:
    default:
        return "initial conditions failed validation";
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  Unified solve entry point
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_ode_solution_t* hala_ode_solve(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end)
{
    /* ── (a) Parameter validation ─────────────────────────────── */

    if (!sys)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "sys is NULL", NULL, NULL);

    if (!ic)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "ic is NULL", sys, cfg);

    if (!cfg)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "cfg is NULL", sys, NULL);

    if (!sys->rhs)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "sys->rhs is NULL", sys, cfg);

    if (sys->n_vars <= 0 || sys->n_vars > HALA_ODE_MAX_VARS)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "n_vars out of range", sys, cfg);

    if (!hala_ode_system_type_supported_for_unified_solve(sys->type))
        return make_error_solution(
            HALA_ODE_INVALID_INPUT,
            hala_ode_system_type_not_implemented_message(sys->type),
            sys,
            cfg);

    if (!ic->y0)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "ic->y0 is NULL", sys, cfg);

    if (ic->n_vars != sys->n_vars)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "ic->n_vars != sys->n_vars", sys, cfg);

    {
        /*
         * DAE and mass-matrix workflows require formal IC validation before
         * solver dispatch so the unified runtime honors the plan's
         * "system modeling and initial-boundary confirmation" gate.
         */
        hala_status_t ic_status = hala_ode_ic_validate((hala_ode_ic_t*)ic, sys);
        if (ic_status != HALA_OK) {
            return make_error_solution(
                hala_ode_ic_validation_to_solution_status(ic_status),
                hala_ode_ic_validation_message(ic_status),
                sys,
                cfg);
        }
    }

    if (t_end <= ic->t0)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "t_end <= t0", sys, cfg);

    if (cfg->rtol <= 0.0 || cfg->atol <= 0.0)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "tolerances must be positive", sys, cfg);

    if (validate_requested_output_times(cfg, ic->t0, t_end) != HALA_OK)
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "t_eval must be sorted and lie within [t0, t_end]", sys, cfg);

    int64_t n = sys->n_vars;

    /* ── (b) Auto-select solver ───────────────────────────────── */

    const hala_ode_solver_type_t requested_solver = cfg->solver;
    const bool can_use_explicit_mass_equivalent =
        hala_ode_system_can_use_explicit_mass_equivalent(sys, ic);
    const bool explicit_solver_requested =
        requested_solver == HALA_SOLVER_RK4 ||
        requested_solver == HALA_SOLVER_DOPRI5 ||
        requested_solver == HALA_SOLVER_DOPRI853 ||
        requested_solver == HALA_SOLVER_VERNER65 ||
        requested_solver == HALA_SOLVER_ADAMS;
    hala_ode_solver_type_t solver = requested_solver;
    hala_ode_solver_type_t dispatch_solver;

    if (solver == HALA_SOLVER_AUTO) {
        solver = (sys->type == HALA_ODE_HAMILTONIAN)
            ? HALA_SOLVER_RK4
            : can_use_explicit_mass_equivalent
            ? HALA_SOLVER_DOPRI5
            : auto_select_solver(sys);
    }
    dispatch_solver = resolve_solver_dispatch(sys, solver);
    if (can_use_explicit_mass_equivalent &&
        (requested_solver == HALA_SOLVER_AUTO || explicit_solver_requested)) {
        dispatch_solver = (requested_solver == HALA_SOLVER_AUTO)
            ? HALA_SOLVER_DOPRI5
            : requested_solver;
    }

    /* Validate that we have an implementation for the chosen solver */
    switch (dispatch_solver) {
    case HALA_SOLVER_RK4:
    case HALA_SOLVER_DOPRI5:
    case HALA_SOLVER_DOPRI853:
    case HALA_SOLVER_VERNER65:
    case HALA_SOLVER_BDF:
    case HALA_SOLVER_RADAU:
    case HALA_SOLVER_SDIRK:
    case HALA_SOLVER_ROSENBROCK:
    case HALA_SOLVER_ADAMS:
        break; /* supported */
    default:
        return make_error_solution(HALA_ODE_INVALID_INPUT,
            "unknown solver type", sys, cfg);
    }

    if (sys->type == HALA_ODE_HAMILTONIAN &&
        !(dispatch_solver == HALA_SOLVER_RK4 ||
          dispatch_solver == HALA_SOLVER_DOPRI5 ||
          dispatch_solver == HALA_SOLVER_DOPRI853 ||
          dispatch_solver == HALA_SOLVER_VERNER65 ||
          dispatch_solver == HALA_SOLVER_ADAMS)) {
        return make_error_solution(
            HALA_ODE_INVALID_INPUT,
            "Hamiltonian systems currently support explicit solver profiles only",
            sys,
            cfg);
    }

    if (sys->type == HALA_ODE_SDE) {
        if (!sys->diffusion) {
            return make_error_solution(
                HALA_ODE_INVALID_INPUT,
                "stochastic systems require a diffusion callback",
                sys,
                cfg);
        }
        if (!(dispatch_solver == HALA_SOLVER_RK4 ||
              dispatch_solver == HALA_SOLVER_DOPRI5 ||
              dispatch_solver == HALA_SOLVER_DOPRI853 ||
              dispatch_solver == HALA_SOLVER_VERNER65 ||
              dispatch_solver == HALA_SOLVER_ADAMS)) {
            return make_error_solution(
                HALA_ODE_INVALID_INPUT,
                "stochastic systems currently support explicit solver profiles only",
                sys,
                cfg);
        }
    }

    /* ── (c) Estimate initial step size ───────────────────────── */

    double h0 = cfg->h0;
    if (h0 <= 0.0) {
        h0 = estimate_initial_step(sys, ic, cfg, t_end);
    }

    /* ── (d) Create trajectory ────────────────────────────────── */

    int64_t init_cap = cfg->max_steps > 0
        ? HALA_MIN(cfg->max_steps, (int64_t)4096)
        : 4096;

    hala_ode_trajectory_t* traj = hala_ode_trajectory_create(n, init_cap);
    if (!traj)
        return make_error_solution(HALA_ODE_DIVERGED,
            "failed to allocate trajectory", sys, cfg);

    /* ── (e) Record start time ────────────────────────────────── */

    hala_ode_stats_t stats;
    memset(&stats, 0, sizeof(stats));
    double t_start_ms = get_time_ms();

    /* ── (f) Dispatch to solver kernel ────────────────────────── */

    hala_ode_sol_status_t sol_status;
    const bool use_mass_explicit_equivalent =
        can_use_explicit_mass_equivalent &&
        (dispatch_solver == HALA_SOLVER_RK4 ||
         dispatch_solver == HALA_SOLVER_DOPRI5 ||
         dispatch_solver == HALA_SOLVER_DOPRI853 ||
         dispatch_solver == HALA_SOLVER_VERNER65 ||
         dispatch_solver == HALA_SOLVER_ADAMS);

    if (use_mass_explicit_equivalent) {
        sol_status = solve_mass_equivalent_explicit_internal(
            sys, ic, cfg, t_end, dispatch_solver, h0, traj, &stats);
    } else if (sys->type == HALA_ODE_SDE) {
        sol_status = solve_sde_euler_maruyama_internal(
            sys, ic, cfg, t_end, h0, traj, &stats);
    } else if (sys->type == HALA_ODE_HAMILTONIAN) {
        sol_status = solve_hamiltonian_symplectic_internal(
            sys, ic, cfg, t_end, h0, traj, &stats);
    } else {
        switch (dispatch_solver) {
        case HALA_SOLVER_RK4:
            sol_status = solve_rk4_internal(sys, ic, cfg, t_end, h0, traj, &stats);
            break;
        case HALA_SOLVER_DOPRI5:
            sol_status = solve_dopri5_internal(sys, ic, cfg, t_end, traj, &stats);
            break;
        case HALA_SOLVER_DOPRI853:
            sol_status = solve_dopri853_internal(sys, ic, cfg, t_end, h0, traj, &stats);
            break;
        case HALA_SOLVER_VERNER65:
            sol_status = solve_verner65_internal(sys, ic, cfg, t_end, h0, traj, &stats);
            break;
        case HALA_SOLVER_BDF:
            sol_status = solve_bdf_internal(sys, ic, cfg, t_end, traj, &stats);
            break;
        case HALA_SOLVER_RADAU:
            sol_status = solve_radau_internal(sys, ic, cfg, t_end, traj, &stats);
            break;
        case HALA_SOLVER_SDIRK:
            sol_status = solve_sdirk_internal(sys, ic, cfg, t_end, h0, traj, &stats);
            break;
        case HALA_SOLVER_ROSENBROCK:
            sol_status = solve_rosenbrock_internal(sys, ic, cfg, t_end, h0, traj, &stats);
            break;
        case HALA_SOLVER_ADAMS:
            sol_status = solve_adams_internal(sys, ic, cfg, t_end, traj, &stats);
            break;
        default:
            /* Should not reach here due to earlier validation */
            hala_ode_trajectory_destroy(traj);
            return make_error_solution(HALA_ODE_INVALID_INPUT,
                "internal: unhandled solver", sys, cfg);
        }
    }

    /* ── (g) Record end time ──────────────────────────────────── */

    double t_end_ms = get_time_ms();
    stats.wall_time_ms = t_end_ms - t_start_ms;

    /* ── (h) Finalize trajectory ──────────────────────────────── */

    if (traj->n_steps > 0) {
        if (hala_ode_trajectory_finalize(traj) != HALA_OK) {
            hala_ode_trajectory_destroy(traj);
            return make_error_solution(HALA_ODE_DIVERGED,
                "failed to finalize trajectory", sys, cfg);
        }
        if (enrich_trajectory_runtime_metadata(traj, sys) != HALA_OK) {
            hala_ode_trajectory_destroy(traj);
            return make_error_solution(HALA_ODE_DIVERGED,
                "failed to enrich trajectory metadata", sys, cfg);
        }
    }

    /* ── (i) Create solution object ───────────────────────────── */

    hala_ode_solution_t* sol = (hala_ode_solution_t*)hala_calloc(1, sizeof(*sol));
    if (!sol) {
        hala_ode_trajectory_destroy(traj);
        return NULL;
    }

    /* ── (j) Fill solution fields ─────────────────────────────── */

    sol->status  = sol_status;
    sol->system  = sys;
    sol->config  = cfg;
    sol->stats   = stats;
    sol->resolved_solver = dispatch_solver;

    /* Transfer finalized trajectory arrays into the embedded archive. */
    sol->trajectory = *traj;

    /* Detach public array ownership before freeing the raw trajectory. */
    traj->t_data = NULL;
    traj->y_data = NULL;
    traj->dydt_data = NULL;
    traj->h_data = NULL;
    traj->err_data = NULL;
    traj->dense_coeffs = NULL;
    traj->n_steps = 0;
    traj->capacity = 0;
    hala_ode_trajectory_destroy(traj);

    sol->events = NULL;
    sol->n_events_found = 0;

    if (postprocess_solution_events(sol) != HALA_OK) {
        hala_ode_solution_destroy(sol);
        return make_error_solution(HALA_ODE_DIVERGED,
            "failed to finalize event archive", sys, cfg);
    }

    if (cfg->n_t_eval > 0 &&
        sol->trajectory.n_steps > 0 &&
        postprocess_requested_output_times(sol) != HALA_OK) {
        hala_ode_solution_destroy(sol);
        return make_error_solution(HALA_ODE_DIVERGED,
            "failed to finalize requested output times", sys, cfg);
    }

    sol->stats.peak_memory_bytes = estimate_solution_archive_bytes(sol);

    /* Status message */
    switch (sol->status) {
    case HALA_ODE_SUCCESS:
        strncpy(sol->message, "Integration completed successfully",
                HALA_ODE_MAX_MSG - 1);
        break;
    case HALA_ODE_MAX_STEPS:
        strncpy(sol->message, "Maximum number of steps exceeded",
                HALA_ODE_MAX_MSG - 1);
        break;
    case HALA_ODE_STIFF_DETECTED:
        strncpy(sol->message, "Stiffness detected, consider BDF solver",
                HALA_ODE_MAX_MSG - 1);
        break;
    case HALA_ODE_SINGULAR:
        strncpy(sol->message, "Singular Jacobian encountered",
                HALA_ODE_MAX_MSG - 1);
        break;
    case HALA_ODE_EVENT_TERMINAL:
        strncpy(sol->message, "Terminal event triggered",
                HALA_ODE_MAX_MSG - 1);
        break;
    case HALA_ODE_DIVERGED:
        strncpy(sol->message, "Solution diverged",
                HALA_ODE_MAX_MSG - 1);
        break;
    case HALA_ODE_INVALID_INPUT:
        strncpy(sol->message, "Invalid input parameters",
                HALA_ODE_MAX_MSG - 1);
        break;
    }
    sol->message[HALA_ODE_MAX_MSG - 1] = '\0';

    /* ── (k) Return solution ──────────────────────────────────── */

    return sol;
}


