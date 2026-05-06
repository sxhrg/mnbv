/**
 * ode_config.c - ODE solver configuration, trajectory recording, and solution archive
 *
 * Performance-critical trajectory append uses raw double buffers with 2x growth.
 * hala_array_t objects are only created at finalization time.
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"
#include "../include/hala_runtime.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

/* ================================================================== */
/*  Internal trajectory implementation (raw buffers for hot path)      */
/* ================================================================== */

/**
 * Internal wrapper around hala_ode_trajectory_t.
 * The public struct is the first member so that a hala_ode_trajectory_t*
 * can be safely cast to/from trajectory_impl_t*.
 */
typedef struct {
    hala_ode_trajectory_t pub;      /* Public part — MUST be first member */
    double*  t_buf;
    double*  y_buf;                 /* [capacity * n_vars] */
    double*  dydt_buf;
    double*  h_buf;
    double*  err_buf;
    int64_t  buf_capacity;
    int64_t  n_vars_internal;
    bool     has_dydt_samples;
    bool     has_step_sizes;
    bool     has_error_estimates;
} trajectory_impl_t;

/* ================================================================== */
/*  1. Config: default / destroy / setters                             */
/* ================================================================== */

HALA_EXPORT hala_ode_config_t* hala_ode_config_default(hala_ode_solver_type_t solver)
{
    hala_ode_config_t* cfg = (hala_ode_config_t*)hala_calloc(1u, sizeof(*cfg));
    if (!cfg) return NULL;

    cfg->solver              = solver;
    cfg->rtol                = 1e-6;
    cfg->atol                = 1e-9;
    cfg->atol_vec            = NULL;
    cfg->rtol_vec            = NULL;
    cfg->max_steps           = 500000;
    cfg->h0                  = 0.0;       /* auto */
    cfg->h_min               = 1e-14;
    cfg->h_max               = HUGE_VAL;
    cfg->t_eval              = NULL;
    cfg->n_t_eval            = 0;
    cfg->dense_output        = false;
    cfg->jac_lower_bw        = 0;
    cfg->jac_upper_bw        = 0;
    cfg->max_newton_iter     = 10;
    cfg->newton_tol          = 1e-8;
    cfg->use_fd_jacobian     = true;
    cfg->stochastic_seed     = UINT64_C(0x9E3779B97F4A7C15);
    cfg->checkpoint_interval = 0;

    /* Zero-init event arrays (already zeroed by calloc, but be explicit) */
    memset(cfg->event_terminal,  0, sizeof(cfg->event_terminal));
    memset(cfg->event_direction, 0, sizeof(cfg->event_direction));

    return cfg;
}

HALA_EXPORT void hala_ode_config_destroy(hala_ode_config_t* cfg)
{
    if (!cfg) return;
    hala_free(cfg->atol_vec);
    hala_free(cfg->rtol_vec);
    hala_free(cfg->t_eval);
    hala_free(cfg);
}

HALA_EXPORT hala_status_t hala_ode_config_set_tolerances(
    hala_ode_config_t* cfg, double rtol, double atol)
{
    if (!cfg)                       return HALA_ERR_NULL_PTR;
    if (rtol <= 0.0 || atol <= 0.0) return HALA_ERR_INVALID_ARG;

    cfg->rtol = rtol;
    cfg->atol = atol;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_config_set_step_limits(
    hala_ode_config_t* cfg, double h0, double h_min, double h_max)
{
    if (!cfg)           return HALA_ERR_NULL_PTR;
    if (h_min < 0.0)   return HALA_ERR_INVALID_ARG;
    if (h_max <= 0.0)   return HALA_ERR_INVALID_ARG;
    if (h_min > h_max)  return HALA_ERR_INVALID_ARG;

    cfg->h0    = h0;
    cfg->h_min = h_min;
    cfg->h_max = h_max;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_config_set_stochastic_seed(
    hala_ode_config_t* cfg, uint64_t seed)
{
    if (!cfg) return HALA_ERR_NULL_PTR;
    if (seed == 0u) return HALA_ERR_INVALID_ARG;

    cfg->stochastic_seed = seed;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_config_set_output_times(
    hala_ode_config_t* cfg, const double* times, int64_t n)
{
    if (!cfg)             return HALA_ERR_NULL_PTR;
    if (n > 0 && !times)  return HALA_ERR_NULL_PTR;

    hala_free(cfg->t_eval);
    cfg->t_eval   = NULL;
    cfg->n_t_eval = 0;

    if (n <= 0) return HALA_OK;

    cfg->t_eval = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!cfg->t_eval) return HALA_ERR_ALLOC;

    memcpy(cfg->t_eval, times, (size_t)n * sizeof(double));
    cfg->n_t_eval = n;
    return HALA_OK;
}

/* ================================================================== */
/*  2. Trajectory: create / destroy                                    */
/* ================================================================== */

HALA_EXPORT hala_ode_trajectory_t* hala_ode_trajectory_create(
    int64_t n_vars, int64_t initial_capacity)
{
    if (n_vars <= 0 || initial_capacity <= 0) return NULL;

    trajectory_impl_t* impl = (trajectory_impl_t*)hala_calloc(1u, sizeof(*impl));
    if (!impl) return NULL;

    impl->n_vars_internal = n_vars;
    impl->buf_capacity    = initial_capacity;
    impl->pub.n_steps     = 0;
    impl->pub.capacity    = initial_capacity;
    impl->has_dydt_samples = false;
    impl->has_step_sizes = false;
    impl->has_error_estimates = false;

    /* Core buffers */
    impl->t_buf = (double*)hala_alloc((size_t)initial_capacity * sizeof(double));
    impl->y_buf = (double*)hala_alloc((size_t)initial_capacity * (size_t)n_vars * sizeof(double));
    if (!impl->t_buf || !impl->y_buf) goto fail;

    /* Derivative and step-info buffers (always allocated — we store everything) */
    impl->dydt_buf = (double*)hala_alloc((size_t)initial_capacity * (size_t)n_vars * sizeof(double));
    impl->h_buf    = (double*)hala_alloc((size_t)initial_capacity * sizeof(double));
    impl->err_buf  = (double*)hala_alloc((size_t)initial_capacity * sizeof(double));
    if (!impl->dydt_buf || !impl->h_buf || !impl->err_buf) goto fail;

    return &impl->pub;

fail:
    hala_free(impl->t_buf);
    hala_free(impl->y_buf);
    hala_free(impl->dydt_buf);
    hala_free(impl->h_buf);
    hala_free(impl->err_buf);
    hala_free(impl);
    return NULL;
}

HALA_EXPORT void hala_ode_trajectory_destroy(hala_ode_trajectory_t* traj)
{
    if (!traj) return;

    trajectory_impl_t* impl = (trajectory_impl_t*)traj;

    /* Free raw buffers */
    hala_free(impl->t_buf);
    hala_free(impl->y_buf);
    hala_free(impl->dydt_buf);
    hala_free(impl->h_buf);
    hala_free(impl->err_buf);

    /* Free finalized hala_array_t objects */
    if (traj->t_data)        hala_array_decref(traj->t_data);
    if (traj->y_data)        hala_array_decref(traj->y_data);
    if (traj->dydt_data)     hala_array_decref(traj->dydt_data);
    if (traj->h_data)        hala_array_decref(traj->h_data);
    if (traj->err_data)      hala_array_decref(traj->err_data);
    if (traj->dense_coeffs)  hala_array_decref(traj->dense_coeffs);

    hala_free(impl);
}

/* ================================================================== */
/*  3. Trajectory: append (hot path)                                   */
/* ================================================================== */

/**
 * Grow a raw buffer by 2x.  Returns new pointer or NULL on failure.
 * On failure the original buffer is NOT freed (caller still owns it).
 */
static double* grow_buf(double* old, int64_t new_cap, int64_t elem_stride)
{
    size_t new_bytes = (size_t)new_cap * (size_t)elem_stride * sizeof(double);
    return (double*)hala_realloc(old, new_bytes);
}

HALA_EXPORT hala_status_t hala_ode_trajectory_append(
    hala_ode_trajectory_t* traj, double t, const double* y, int64_t n_vars)
{
    if (!traj || !y) return HALA_ERR_NULL_PTR;

    trajectory_impl_t* impl = (trajectory_impl_t*)traj;

    if (n_vars != impl->n_vars_internal) return HALA_ERR_INVALID_ARG;

    /* ── Grow if needed (2x strategy) ─────────────────────────── */
    if (traj->n_steps >= impl->buf_capacity) {
        int64_t new_cap = impl->buf_capacity * 2;
        if (new_cap < 64) new_cap = 64;

        double* new_t = grow_buf(impl->t_buf, new_cap, 1);
        double* new_y = grow_buf(impl->y_buf, new_cap, n_vars);
        if (!new_t || !new_y) {
            if (new_t) impl->t_buf = new_t;
            if (new_y) impl->y_buf = new_y;
            return HALA_ERR_ALLOC;
        }
        impl->t_buf = new_t;
        impl->y_buf = new_y;

        if (impl->dydt_buf) {
            double* new_d = grow_buf(impl->dydt_buf, new_cap, n_vars);
            if (!new_d) return HALA_ERR_ALLOC;
            impl->dydt_buf = new_d;
        }
        if (impl->h_buf) {
            double* new_h = grow_buf(impl->h_buf, new_cap, 1);
            if (!new_h) return HALA_ERR_ALLOC;
            impl->h_buf = new_h;
        }
        if (impl->err_buf) {
            double* new_e = grow_buf(impl->err_buf, new_cap, 1);
            if (!new_e) return HALA_ERR_ALLOC;
            impl->err_buf = new_e;
        }

        impl->buf_capacity = new_cap;
        traj->capacity     = new_cap;
    }

    /* ── Write data ───────────────────────────────────────────── */
    int64_t idx = traj->n_steps;

    impl->t_buf[idx] = t;
    memcpy(impl->y_buf + idx * n_vars, y, (size_t)n_vars * sizeof(double));

    /* Zero-fill optional buffers for this step (actual values set by solver) */
    if (impl->dydt_buf) {
        memset(impl->dydt_buf + idx * n_vars, 0, (size_t)n_vars * sizeof(double));
    }
    if (impl->h_buf)   impl->h_buf[idx]   = 0.0;
    if (impl->err_buf) impl->err_buf[idx]  = 0.0;

    traj->n_steps++;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_trajectory_set_step_metadata(
    hala_ode_trajectory_t* traj,
    int64_t                step_index,
    const double*          dydt,
    int64_t                n_vars,
    double                 h_value,
    double                 err_value)
{
    trajectory_impl_t* impl;

    if (!traj) return HALA_ERR_NULL_PTR;
    if (step_index < 0 || step_index >= traj->n_steps) return HALA_ERR_INDEX;
    if (!isfinite(h_value) || h_value < 0.0) return HALA_ERR_INVALID_ARG;
    if (!isfinite(err_value) || err_value < 0.0) return HALA_ERR_INVALID_ARG;
    if (traj->t_data || traj->y_data) return HALA_ERR_STATE;

    impl = (trajectory_impl_t*)traj;
    if (n_vars != impl->n_vars_internal) return HALA_ERR_INVALID_ARG;

    if (dydt) {
        if (!impl->dydt_buf) return HALA_ERR_STATE;
        memcpy(
            impl->dydt_buf + step_index * n_vars,
            dydt,
            (size_t)n_vars * sizeof(double));
        impl->has_dydt_samples = true;
    }

    if (!impl->h_buf || !impl->err_buf) return HALA_ERR_STATE;
    impl->h_buf[step_index] = h_value;
    impl->err_buf[step_index] = err_value;
    impl->has_step_sizes = true;
    impl->has_error_estimates = true;
    return HALA_OK;
}

/* ================================================================== */
/*  4. Trajectory: finalize (convert raw buffers to hala_array_t)      */
/* ================================================================== */

HALA_EXPORT hala_status_t hala_ode_trajectory_finalize(hala_ode_trajectory_t* traj)
{
    if (!traj) return HALA_ERR_NULL_PTR;
    if (traj->n_steps == 0) return HALA_OK;

    trajectory_impl_t* impl = (trajectory_impl_t*)traj;
    int64_t ns = traj->n_steps;
    int64_t nv = impl->n_vars_internal;

    /* Release any previous finalized arrays */
    if (traj->t_data)    { hala_array_decref(traj->t_data);    traj->t_data    = NULL; }
    if (traj->y_data)    { hala_array_decref(traj->y_data);    traj->y_data    = NULL; }
    if (traj->dydt_data) { hala_array_decref(traj->dydt_data); traj->dydt_data = NULL; }
    if (traj->h_data)    { hala_array_decref(traj->h_data);    traj->h_data    = NULL; }
    if (traj->err_data)  { hala_array_decref(traj->err_data);  traj->err_data  = NULL; }

    /* t_data: [n_steps] */
    {
        int64_t shape[1] = { ns };
        traj->t_data = hala_array_from_data(impl->t_buf, 1, shape, HALA_F64);
        if (!traj->t_data) return HALA_ERR_ALLOC;
    }

    /* y_data: [n_steps, n_vars] */
    {
        int64_t shape[2] = { ns, nv };
        traj->y_data = hala_array_from_data(impl->y_buf, 2, shape, HALA_F64);
        if (!traj->y_data) goto fail;
    }

    /* dydt_data: [n_steps, n_vars] */
    if (impl->has_dydt_samples && impl->dydt_buf) {
        int64_t shape[2] = { ns, nv };
        traj->dydt_data = hala_array_from_data(impl->dydt_buf, 2, shape, HALA_F64);
        if (!traj->dydt_data) goto fail;
    }

    /* h_data: [n_steps] */
    if (impl->has_step_sizes && impl->h_buf) {
        int64_t shape[1] = { ns };
        traj->h_data = hala_array_from_data(impl->h_buf, 1, shape, HALA_F64);
        if (!traj->h_data) goto fail;
    }

    /* err_data: [n_steps] */
    if (impl->has_error_estimates && impl->err_buf) {
        int64_t shape[1] = { ns };
        traj->err_data = hala_array_from_data(impl->err_buf, 1, shape, HALA_F64);
        if (!traj->err_data) goto fail;
    }

    /* Trim raw buffers to exact size to reclaim memory */
    {
        size_t t_bytes = (size_t)ns * sizeof(double);
        size_t y_bytes = (size_t)ns * (size_t)nv * sizeof(double);

        double* t_trim = (double*)hala_realloc(impl->t_buf, t_bytes);
        double* y_trim = (double*)hala_realloc(impl->y_buf, y_bytes);
        if (t_trim) impl->t_buf = t_trim;
        if (y_trim) impl->y_buf = y_trim;

        if (impl->dydt_buf) {
            double* d_trim = (double*)hala_realloc(impl->dydt_buf, y_bytes);
            if (d_trim) impl->dydt_buf = d_trim;
        }
        if (impl->h_buf) {
            double* h_trim = (double*)hala_realloc(impl->h_buf, t_bytes);
            if (h_trim) impl->h_buf = h_trim;
        }
        if (impl->err_buf) {
            double* e_trim = (double*)hala_realloc(impl->err_buf, t_bytes);
            if (e_trim) impl->err_buf = e_trim;
        }

        impl->buf_capacity = ns;
        traj->capacity     = ns;
    }

    return HALA_OK;

fail:
    /* Clean up any arrays that were successfully created */
    if (traj->t_data)    { hala_array_decref(traj->t_data);    traj->t_data    = NULL; }
    if (traj->y_data)    { hala_array_decref(traj->y_data);    traj->y_data    = NULL; }
    if (traj->dydt_data) { hala_array_decref(traj->dydt_data); traj->dydt_data = NULL; }
    if (traj->h_data)    { hala_array_decref(traj->h_data);    traj->h_data    = NULL; }
    if (traj->err_data)  { hala_array_decref(traj->err_data);  traj->err_data  = NULL; }
    return HALA_ERR_ALLOC;
}

/* ================================================================== */
/*  5. Trajectory: interpolation at arbitrary time                     */
/* ================================================================== */

/**
 * Cubic Hermite interpolation between two points.
 *   p(s) where s in [0,1] maps t in [t0, t1]
 */
static void hermite_interp(
    double s, int64_t n,
    const double* y0, const double* y1,
    const double* dy0, const double* dy1,
    double dt, double* out)
{
    double s2 = s * s;
    double s3 = s2 * s;
    double h00 =  2.0*s3 - 3.0*s2 + 1.0;
    double h10 =      s3 - 2.0*s2 + s;
    double h01 = -2.0*s3 + 3.0*s2;
    double h11 =      s3 -     s2;

    for (int64_t i = 0; i < n; i++) {
        out[i] = h00 * y0[i]
               + h10 * dt * dy0[i]
               + h01 * y1[i]
               + h11 * dt * dy1[i];
    }
}

static void dense_coeff_interp(
    double        s,
    int64_t       n,
    const double* coeffs,
    double*       out)
{
    double s2 = s * s;
    double s3 = s2 * s;

    for (int64_t i = 0; i < n; i++) {
        const double* coeff = coeffs + i * 4;
        out[i] = coeff[0]
               + coeff[1] * s
               + coeff[2] * s2
               + coeff[3] * s3;
    }
}

/**
 * Linear interpolation fallback.
 */
static void linear_interp(
    double s, int64_t n,
    const double* y0, const double* y1,
    double* out)
{
    for (int64_t i = 0; i < n; i++) {
        out[i] = y0[i] + s * (y1[i] - y0[i]);
    }
}

/**
 * Binary search: find largest index k such that t_buf[k] <= t.
 * Returns -1 if t < t_buf[0].
 */
static int64_t bisect_left(const double* t_buf, int64_t n, double t)
{
    int64_t lo = 0, hi = n - 1;
    if (t < t_buf[0])      return -1;
    if (t >= t_buf[n - 1]) return n - 1;

    while (lo < hi) {
        int64_t mid = lo + (hi - lo + 1) / 2;
        if (t_buf[mid] <= t)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

static hala_status_t interpolate_from_samples(
    const double* t_buf,
    const double* y_buf,
    const double* dydt_buf,
    int64_t ns,
    int64_t nv,
    double t,
    double* y_out)
{
    if (!t_buf || !y_buf || !y_out) return HALA_ERR_NULL_PTR;
    if (ns <= 0 || nv <= 0) return HALA_ERR_INVALID_ARG;

    if (t <= t_buf[0]) {
        memcpy(y_out, y_buf, (size_t)nv * sizeof(double));
        return HALA_OK;
    }
    if (t >= t_buf[ns - 1]) {
        memcpy(y_out, y_buf + (ns - 1) * nv, (size_t)nv * sizeof(double));
        return HALA_OK;
    }

    {
        int64_t k = bisect_left(t_buf, ns, t);
        double t0;
        double t1;
        double dt;
        double s;
        const double* y0;
        const double* y1;

        if (k < 0) k = 0;
        if (k >= ns - 1) k = ns - 2;

        t0 = t_buf[k];
        t1 = t_buf[k + 1];
        dt = t1 - t0;
        if (dt <= 0.0) {
            memcpy(y_out, y_buf + k * nv, (size_t)nv * sizeof(double));
            return HALA_OK;
        }

        s = (t - t0) / dt;
        y0 = y_buf + k * nv;
        y1 = y_buf + (k + 1) * nv;

        if (dydt_buf) {
            const double* dy0 = dydt_buf + k * nv;
            const double* dy1 = dydt_buf + (k + 1) * nv;
            hermite_interp(s, nv, y0, y1, dy0, dy1, dt, y_out);
        } else {
            linear_interp(s, nv, y0, y1, y_out);
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_trajectory_get_state_at(
    const hala_ode_trajectory_t* traj, double t,
    double* y_out, int64_t n_vars)
{
    if (!traj || !y_out)     return HALA_ERR_NULL_PTR;
    if (traj->n_steps == 0)  return HALA_ERR_INVALID_ARG;

    if (traj->t_data && traj->y_data) {
        const double* dydt_data = NULL;

        if (!traj->t_data->data || !traj->y_data->data) return HALA_ERR_INVALID_ARG;
        if (traj->t_data->ndim != 1 || traj->y_data->ndim != 2) return HALA_ERR_SHAPE;
        if (traj->t_data->shape[0] != traj->n_steps) return HALA_ERR_SHAPE;
        if (traj->y_data->shape[0] != traj->n_steps) return HALA_ERR_SHAPE;
        if (n_vars <= 0 || traj->y_data->shape[1] != n_vars) return HALA_ERR_INVALID_ARG;

        if (traj->dense_coeffs &&
            traj->dense_coeffs->data &&
            traj->dense_coeffs->ndim == 3 &&
            traj->n_steps > 1 &&
            traj->dense_coeffs->shape[0] == traj->n_steps - 1 &&
            traj->dense_coeffs->shape[1] == n_vars &&
            traj->dense_coeffs->shape[2] == 4) {
            const double* t_buf = (const double*)traj->t_data->data;
            const double* y_buf = (const double*)traj->y_data->data;
            const double* coeff_buf = (const double*)traj->dense_coeffs->data;
            int64_t k;
            double t0;
            double t1;
            double dt;
            double s;

            if (t <= t_buf[0]) {
                memcpy(y_out, y_buf, (size_t)n_vars * sizeof(double));
                return HALA_OK;
            }
            if (t >= t_buf[traj->n_steps - 1]) {
                memcpy(y_out, y_buf + (traj->n_steps - 1) * n_vars, (size_t)n_vars * sizeof(double));
                return HALA_OK;
            }

            k = bisect_left(t_buf, traj->n_steps, t);
            if (k < 0) k = 0;
            if (k >= traj->n_steps - 1) k = traj->n_steps - 2;

            t0 = t_buf[k];
            t1 = t_buf[k + 1];
            dt = t1 - t0;
            if (dt <= 0.0) {
                memcpy(y_out, y_buf + k * n_vars, (size_t)n_vars * sizeof(double));
                return HALA_OK;
            }

            s = (t - t0) / dt;
            dense_coeff_interp(s, n_vars, coeff_buf + (size_t)k * (size_t)n_vars * 4u, y_out);
            return HALA_OK;
        }

        if (traj->dydt_data &&
            traj->dydt_data->data &&
            traj->dydt_data->ndim == 2 &&
            traj->dydt_data->shape[0] == traj->n_steps &&
            traj->dydt_data->shape[1] == n_vars) {
            dydt_data = (const double*)traj->dydt_data->data;
        }

        return interpolate_from_samples(
            (const double*)traj->t_data->data,
            (const double*)traj->y_data->data,
            dydt_data,
            traj->n_steps,
            n_vars,
            t,
            y_out);
    }

    {
        const trajectory_impl_t* impl = (const trajectory_impl_t*)traj;

        if (n_vars != impl->n_vars_internal) return HALA_ERR_INVALID_ARG;

        return interpolate_from_samples(
            impl->t_buf,
            impl->y_buf,
            impl->has_dydt_samples ? impl->dydt_buf : NULL,
            traj->n_steps,
            impl->n_vars_internal,
            t,
            y_out);
    }
}

/* ================================================================== */
/*  6. Solution archive: create / destroy / interpolate                */
/* ================================================================== */

HALA_EXPORT hala_ode_solution_t* hala_ode_solution_create(void)
{
    hala_ode_solution_t* sol = (hala_ode_solution_t*)hala_calloc(1u, sizeof(*sol));
    if (!sol) return NULL;

    sol->status        = HALA_ODE_SUCCESS;
    sol->events        = NULL;
    sol->n_events_found = 0;
    sol->resolved_solver = HALA_SOLVER_AUTO;
    sol->system        = NULL;
    sol->config        = NULL;
    sol->message[0]    = '\0';

    /* trajectory is inline (not a pointer), already zeroed by calloc */

    return sol;
}

HALA_EXPORT void hala_ode_solution_destroy(hala_ode_solution_t* sol)
{
    if (!sol) return;

    /* Free event records */
    hala_free(sol->events);

    /* Destroy trajectory contents (inline struct, not a pointer).
     * The trajectory's hala_array_t fields need to be released.
     * Note: the trajectory in hala_ode_solution_t is embedded, not a pointer,
     * so we free its contents but not the struct itself. */
    hala_ode_trajectory_t* traj = &sol->trajectory;
    if (traj->t_data)        hala_array_decref(traj->t_data);
    if (traj->y_data)        hala_array_decref(traj->y_data);
    if (traj->dydt_data)     hala_array_decref(traj->dydt_data);
    if (traj->h_data)        hala_array_decref(traj->h_data);
    if (traj->err_data)      hala_array_decref(traj->err_data);
    if (traj->dense_coeffs)  hala_array_decref(traj->dense_coeffs);

    hala_free(sol);
}

HALA_EXPORT hala_status_t hala_ode_solution_interpolate(
    const hala_ode_solution_t* sol, double t,
    double* y_out, int64_t n_vars)
{
    if (!sol) return HALA_ERR_NULL_PTR;
    return hala_ode_trajectory_get_state_at(&sol->trajectory, t, y_out, n_vars);
}
