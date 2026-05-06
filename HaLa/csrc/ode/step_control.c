/**
 * step_control.c - Professional adaptive step-size controllers for ODE solvers
 *
 * Implements Standard, PI, PID, H211b, H312b, and Gustafsson controllers
 * matching MATLAB/SUNDIALS quality. Includes weighted error norm computation
 * and per-component tolerance strategies.
 *
 * References:
 *   - Gustafsson (1991): "Control theoretic techniques for stepsize selection"
 *   - Soderlind (2002): "Automatic control and adaptive time-stepping"
 *   - Hairer, Norsett, Wanner: "Solving ODEs I/II"
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

/* ================================================================== */
/*  Step controller type enumeration                                   */
/* ================================================================== */

typedef enum {
    HALA_STEP_CTRL_STANDARD   = 0,  /* Standard err^(-1/(p+1)) control     */
    HALA_STEP_CTRL_PI         = 1,  /* PI controller                       */
    HALA_STEP_CTRL_PID        = 2,  /* PID controller                      */
    HALA_STEP_CTRL_H211       = 3,  /* H211b predictive controller         */
    HALA_STEP_CTRL_H312       = 4,  /* H312b predictive controller         */
    HALA_STEP_CTRL_GUSTAFSSON = 5   /* Gustafsson controller               */
} hala_step_ctrl_type_t;

/* ================================================================== */
/*  Step controller object                                             */
/* ================================================================== */

typedef struct {
    hala_step_ctrl_type_t type;
    int32_t order;              /* Method order p                          */
    double  safety;             /* Safety factor (default 0.9)             */
    double  fac_min;            /* Minimum step factor (default 0.2)       */
    double  fac_max;            /* Maximum step factor (default 6.0)       */
    double  fac_max_reject;     /* Max factor after rejection (default 1.0)*/
    double  beta;               /* PI controller I-gain                    */
    double  alpha;              /* PI controller P-gain                    */
    double  gamma;              /* PID controller D-gain                   */

    /* History state */
    double  err_prev;           /* Previous step error                     */
    double  err_prev2;          /* Error two steps ago                     */
    double  h_prev;             /* Previous step size                      */
    double  h_prev2;            /* Step size two steps ago                 */
    bool    last_rejected;      /* Was the last step rejected?             */
    int64_t n_accepted;         /* Cumulative accepted steps               */
    int64_t n_rejected;         /* Cumulative rejected steps               */

    /* Rejection tracking */
    double* reject_history;     /* Recent rejection error history           */
    int32_t reject_count;       /* Consecutive rejection count              */
    int32_t max_reject;         /* Max consecutive rejections (default 10)  */
} hala_step_controller_t;

/* ================================================================== */
/*  Tolerance strategy                                                 */
/* ================================================================== */

typedef struct {
    double   rtol;              /* Scalar relative tolerance               */
    double   atol;              /* Scalar absolute tolerance               */
    double*  rtol_vec;          /* Per-component rtol (optional)           */
    double*  atol_vec;          /* Per-component atol (optional)           */
    int64_t  n_vars;            /* Number of variables                     */
    bool     use_vector_tol;    /* Whether vector tolerances are active    */
} hala_ode_tolerance_t;

/* ================================================================== */
/*  Internal helpers                                                    */
/* ================================================================== */

/** Clamp a double to [lo, hi]. */
static double clamp_d(double x, double lo, double hi)
{
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

/** Safe power: handles err==0 gracefully. */
static double safe_pow(double base, double exp)
{
    if (base <= 0.0) return 0.0;
    return pow(base, exp);
}

/* ================================================================== */
/*  1. hala_step_controller_create                                     */
/* ================================================================== */

HALA_EXPORT hala_step_controller_t* hala_step_controller_create(
    hala_step_ctrl_type_t type,
    int32_t order)
{
    if (order < 1) return NULL;

    hala_step_controller_t* ctrl =
        (hala_step_controller_t*)hala_calloc(1, sizeof(*ctrl));
    if (!ctrl) return NULL;

    ctrl->type  = type;
    ctrl->order = order;

    /* Sensible defaults */
    ctrl->safety         = 0.9;
    ctrl->fac_min        = 0.2;
    ctrl->fac_max        = 6.0;
    ctrl->fac_max_reject = 1.0;
    ctrl->max_reject     = 10;

    /* Initialize history to neutral values */
    ctrl->err_prev      = 1.0;
    ctrl->err_prev2     = 1.0;
    ctrl->h_prev        = 0.0;
    ctrl->h_prev2       = 0.0;
    ctrl->last_rejected = false;
    ctrl->n_accepted    = 0;
    ctrl->n_rejected    = 0;
    ctrl->reject_count  = 0;

    /* Allocate rejection history ring buffer */
    ctrl->reject_history = (double*)hala_calloc((size_t)ctrl->max_reject, sizeof(double));
    if (!ctrl->reject_history) {
        hala_free(ctrl);
        return NULL;
    }

    /* Set controller gains based on type and order */
    double p1 = (double)(order + 1);

    switch (type) {
    case HALA_STEP_CTRL_STANDARD:
        ctrl->alpha = 1.0 / p1;
        ctrl->beta  = 0.0;
        ctrl->gamma = 0.0;
        break;

    case HALA_STEP_CTRL_PI:
        /* Gustafsson recommended values */
        ctrl->alpha = 0.7 / p1;
        ctrl->beta  = 0.4 / p1;
        ctrl->gamma = 0.0;
        break;

    case HALA_STEP_CTRL_PID:
        /* Kennedy-Carpenter PID tuning */
        ctrl->alpha = 0.49 / p1;
        ctrl->beta  = 0.34 / p1;
        ctrl->gamma = 0.10 / p1;
        break;

    case HALA_STEP_CTRL_H211:
        /* Soderlind H211b controller */
        ctrl->alpha = 1.0 / (4.0 * p1);
        ctrl->beta  = 1.0 / (4.0 * p1);
        ctrl->gamma = 0.0;
        break;

    case HALA_STEP_CTRL_H312:
        /* Soderlind H312b controller */
        ctrl->alpha = 1.0 / (6.0 * p1);
        ctrl->beta  = 1.0 / (6.0 * p1);
        ctrl->gamma = 0.0;
        break;

    case HALA_STEP_CTRL_GUSTAFSSON:
        /* Gustafsson controller: uses standard exponent for base,
         * with adaptive correction from error ratio */
        ctrl->alpha = 0.7 / p1;
        ctrl->beta  = 0.4 / p1;
        ctrl->gamma = 0.0;
        break;

    default:
        /* Unknown type — fall back to standard */
        ctrl->alpha = 1.0 / p1;
        ctrl->beta  = 0.0;
        ctrl->gamma = 0.0;
        break;
    }

    return ctrl;
}

/* ================================================================== */
/*  2. hala_step_controller_destroy                                    */
/* ================================================================== */

HALA_EXPORT void hala_step_controller_destroy(hala_step_controller_t* ctrl)
{
    if (!ctrl) return;
    hala_free(ctrl->reject_history);
    memset(ctrl, 0, sizeof(*ctrl));
    hala_free(ctrl);
}

/* ================================================================== */
/*  3. hala_step_controller_propose                                    */
/* ================================================================== */

HALA_EXPORT double hala_step_controller_propose(
    hala_step_controller_t* ctrl,
    double h_current,
    double err,
    bool   accepted)
{
    if (!ctrl) return h_current;
    if (h_current <= 0.0) return h_current;

    /* Guard against degenerate error values */
    if (err <= 0.0) err = 1.0e-10;
    if (!isfinite(err)) err = 1.0e6;

    double h_new = h_current;
    double p1    = (double)(ctrl->order + 1);

    switch (ctrl->type) {

    /* ── Standard controller ──────────────────────────────────── */
    case HALA_STEP_CTRL_STANDARD:
    {
        /*  h_new = h * safety * err^(-alpha)  */
        h_new = h_current * ctrl->safety * safe_pow(err, -ctrl->alpha);
        break;
    }

    /* ── PI controller ────────────────────────────────────────── */
    case HALA_STEP_CTRL_PI:
    {
        /*  h_new = h * safety * err^(-alpha) * err_prev^(beta)  */
        if (ctrl->n_accepted == 0) {
            /* First step: fall back to standard */
            h_new = h_current * ctrl->safety * safe_pow(err, -1.0 / p1);
        } else {
            h_new = h_current * ctrl->safety
                  * safe_pow(err, -ctrl->alpha)
                  * safe_pow(ctrl->err_prev, ctrl->beta);
        }
        break;
    }

    /* ── PID controller ───────────────────────────────────────── */
    case HALA_STEP_CTRL_PID:
    {
        /*  h_new = h * safety * err^(-alpha) * err_prev^(beta) * err_prev2^(-gamma)  */
        if (ctrl->n_accepted < 2) {
            /* Not enough history: degrade gracefully */
            if (ctrl->n_accepted == 0) {
                h_new = h_current * ctrl->safety * safe_pow(err, -1.0 / p1);
            } else {
                /* One step of history: use PI */
                h_new = h_current * ctrl->safety
                      * safe_pow(err, -ctrl->alpha)
                      * safe_pow(ctrl->err_prev, ctrl->beta);
            }
        } else {
            h_new = h_current * ctrl->safety
                  * safe_pow(err, -ctrl->alpha)
                  * safe_pow(ctrl->err_prev, ctrl->beta)
                  * safe_pow(ctrl->err_prev2, -ctrl->gamma);
        }
        break;
    }

    /* ── H211b predictive controller ──────────────────────────── */
    case HALA_STEP_CTRL_H211:
    {
        /*  h_new = h * (h/h_prev)^alpha * err^(-alpha) * err_prev^(alpha)  */
        if (ctrl->n_accepted == 0 || ctrl->h_prev <= 0.0) {
            h_new = h_current * ctrl->safety * safe_pow(err, -1.0 / p1);
        } else {
            double h_ratio = h_current / ctrl->h_prev;
            h_new = h_current
                  * safe_pow(h_ratio, ctrl->alpha)
                  * safe_pow(err, -ctrl->alpha)
                  * safe_pow(ctrl->err_prev, ctrl->alpha);
        }
        break;
    }

    /* ── H312b predictive controller ──────────────────────────── */
    case HALA_STEP_CTRL_H312:
    {
        /*  H312b uses two previous step ratios and errors.
         *  h_new = h * (h/h_prev)^alpha * (h_prev/h_prev2)^alpha
         *        * err^(-alpha) * err_prev^(2*alpha) * err_prev2^(-alpha)
         */
        if (ctrl->n_accepted < 2 || ctrl->h_prev <= 0.0 || ctrl->h_prev2 <= 0.0) {
            /* Degrade to H211b or standard */
            if (ctrl->n_accepted >= 1 && ctrl->h_prev > 0.0) {
                double h_ratio = h_current / ctrl->h_prev;
                h_new = h_current
                      * safe_pow(h_ratio, ctrl->alpha)
                      * safe_pow(err, -ctrl->alpha)
                      * safe_pow(ctrl->err_prev, ctrl->alpha);
            } else {
                h_new = h_current * ctrl->safety * safe_pow(err, -1.0 / p1);
            }
        } else {
            double hr1 = h_current / ctrl->h_prev;
            double hr2 = ctrl->h_prev / ctrl->h_prev2;
            h_new = h_current
                  * safe_pow(hr1, ctrl->alpha)
                  * safe_pow(hr2, ctrl->alpha)
                  * safe_pow(err, -ctrl->alpha)
                  * safe_pow(ctrl->err_prev, 2.0 * ctrl->alpha)
                  * safe_pow(ctrl->err_prev2, -ctrl->alpha);
        }
        break;
    }

    /* ── Gustafsson controller ────────────────────────────────── */
    case HALA_STEP_CTRL_GUSTAFSSON:
    {
        if (ctrl->last_rejected) {
            /* After rejection: conservative step */
            double fac = ctrl->safety * safe_pow(err, -1.0 / p1);
            if (fac > 1.0) fac = 1.0;
            h_new = h_current * fac;
        } else if (ctrl->n_accepted == 0) {
            /* First step: standard */
            h_new = h_current * ctrl->safety * safe_pow(err, -1.0 / p1);
        } else {
            /* Normal operation:
             * h_new = h * safety * err^(-alpha) * (err/err_prev)^(-beta) */
            double err_ratio = err / ctrl->err_prev;
            h_new = h_current * ctrl->safety
                  * safe_pow(err, -ctrl->alpha)
                  * safe_pow(err_ratio, -ctrl->beta);
        }
        break;
    }

    default:
        h_new = h_current * ctrl->safety * safe_pow(err, -1.0 / p1);
        break;
    }

    /* ── Apply factor limits ──────────────────────────────────── */
    double fac_lo = ctrl->fac_min;
    double fac_hi = ctrl->fac_max;

    /* After rejection, limit growth more aggressively */
    if (!accepted || ctrl->last_rejected) {
        fac_hi = ctrl->fac_max_reject;
    }

    h_new = clamp_d(h_new, h_current * fac_lo, h_current * fac_hi);

    /* Ensure h_new is positive and finite */
    if (!isfinite(h_new) || h_new <= 0.0) {
        h_new = h_current * ctrl->fac_min;
    }

    /* ── Update history state ─────────────────────────────────── */
    if (accepted) {
        ctrl->err_prev2 = ctrl->err_prev;
        ctrl->err_prev  = err;
        ctrl->h_prev2   = ctrl->h_prev;
        ctrl->h_prev    = h_current;
    }

    return h_new;
}

/* ================================================================== */
/*  4. hala_step_controller_accept                                     */
/* ================================================================== */

HALA_EXPORT void hala_step_controller_accept(hala_step_controller_t* ctrl)
{
    if (!ctrl) return;

    ctrl->n_accepted++;
    ctrl->last_rejected = false;
    ctrl->reject_count  = 0;
}

/* ================================================================== */
/*  5. hala_step_controller_reject                                     */
/* ================================================================== */

HALA_EXPORT void hala_step_controller_reject(
    hala_step_controller_t* ctrl,
    double err)
{
    if (!ctrl) return;

    ctrl->n_rejected++;
    ctrl->last_rejected = true;

    /* Record in rejection history ring */
    if (ctrl->reject_history && ctrl->reject_count < ctrl->max_reject) {
        ctrl->reject_history[ctrl->reject_count] = err;
    }
    ctrl->reject_count++;
}

/* ================================================================== */
/*  6. hala_step_controller_reset                                      */
/* ================================================================== */

HALA_EXPORT void hala_step_controller_reset(hala_step_controller_t* ctrl)
{
    if (!ctrl) return;

    ctrl->err_prev      = 1.0;
    ctrl->err_prev2     = 1.0;
    ctrl->h_prev        = 0.0;
    ctrl->h_prev2       = 0.0;
    ctrl->last_rejected = false;
    ctrl->n_accepted    = 0;
    ctrl->n_rejected    = 0;
    ctrl->reject_count  = 0;

    if (ctrl->reject_history) {
        memset(ctrl->reject_history, 0,
               (size_t)ctrl->max_reject * sizeof(double));
    }
}

/* ================================================================== */
/*  7. hala_ode_error_norm — weighted RMS error norm                    */
/* ================================================================== */

HALA_EXPORT double hala_ode_error_norm(
    const double* err_vec,
    const double* y,
    const double* y_new,
    int64_t n,
    double rtol,
    double atol)
{
    if (!err_vec || !y || !y_new || n <= 0) return 0.0;
    if (rtol < 0.0) rtol = 0.0;
    if (atol < 0.0) atol = 0.0;

    /*
     * Weighted RMS norm:
     *   sqrt( (1/n) * sum_i ( err_i / (atol + rtol * max(|y_i|, |y_new_i|)) )^2 )
     */
    double sum = 0.0;

    for (int64_t i = 0; i < n; i++) {
        double y_abs     = fabs(y[i]);
        double y_new_abs = fabs(y_new[i]);
        double y_max     = (y_abs > y_new_abs) ? y_abs : y_new_abs;
        double sc        = atol + rtol * y_max;

        /* Guard against zero scale */
        if (sc <= 0.0) sc = 1.0;

        double ratio = err_vec[i] / sc;
        sum += ratio * ratio;
    }

    return sqrt(sum / (double)n);
}

/* ================================================================== */
/*  8. Tolerance strategy — create                                     */
/* ================================================================== */

HALA_EXPORT hala_ode_tolerance_t* hala_ode_tolerance_create(
    int64_t n_vars,
    double  rtol,
    double  atol)
{
    if (n_vars <= 0) return NULL;
    if (rtol < 0.0 || atol < 0.0) return NULL;

    hala_ode_tolerance_t* tol =
        (hala_ode_tolerance_t*)hala_calloc(1, sizeof(*tol));
    if (!tol) return NULL;

    tol->rtol           = rtol;
    tol->atol           = atol;
    tol->rtol_vec       = NULL;
    tol->atol_vec       = NULL;
    tol->n_vars         = n_vars;
    tol->use_vector_tol = false;

    return tol;
}

/* ================================================================== */
/*  9. Tolerance strategy — destroy                                    */
/* ================================================================== */

HALA_EXPORT void hala_ode_tolerance_destroy(hala_ode_tolerance_t* tol)
{
    if (!tol) return;
    hala_free(tol->rtol_vec);
    hala_free(tol->atol_vec);
    memset(tol, 0, sizeof(*tol));
    hala_free(tol);
}

/* ================================================================== */
/*  10. Tolerance strategy — set per-component tolerances               */
/* ================================================================== */

HALA_EXPORT hala_status_t hala_ode_tolerance_set_vector(
    hala_ode_tolerance_t* tol,
    const double* rtol_vec,
    const double* atol_vec,
    int64_t n)
{
    if (!tol) return HALA_ERR_NULL_PTR;
    if (n != tol->n_vars) return HALA_ERR_SHAPE;
    if (!rtol_vec && !atol_vec) return HALA_ERR_INVALID_ARG;

    size_t bytes = (size_t)n * sizeof(double);

    /* Set per-component rtol */
    if (rtol_vec) {
        double* new_rtol_vec;
        /* Validate: all entries must be non-negative */
        for (int64_t i = 0; i < n; i++) {
            if (rtol_vec[i] < 0.0) return HALA_ERR_INVALID_ARG;
        }

        new_rtol_vec = (double*)hala_alloc(bytes);
        if (!new_rtol_vec) return HALA_ERR_ALLOC;
        memcpy(new_rtol_vec, rtol_vec, bytes);
        hala_free(tol->rtol_vec);
        tol->rtol_vec = new_rtol_vec;
    }

    /* Set per-component atol */
    if (atol_vec) {
        double* new_atol_vec;
        for (int64_t i = 0; i < n; i++) {
            if (atol_vec[i] < 0.0) return HALA_ERR_INVALID_ARG;
        }

        new_atol_vec = (double*)hala_alloc(bytes);
        if (!new_atol_vec) return HALA_ERR_ALLOC;
        memcpy(new_atol_vec, atol_vec, bytes);
        hala_free(tol->atol_vec);
        tol->atol_vec = new_atol_vec;
    }

    tol->use_vector_tol = (tol->rtol_vec != NULL || tol->atol_vec != NULL);
    return HALA_OK;
}

/* ================================================================== */
/*  11. Tolerance strategy — weighted norm                              */
/* ================================================================== */

HALA_EXPORT double hala_ode_tolerance_weighted_norm(
    const hala_ode_tolerance_t* tol,
    const double* err_vec,
    const double* y_ref,
    int64_t n)
{
    if (!tol || !err_vec || !y_ref || n <= 0) return 0.0;
    if (n != tol->n_vars) return 0.0;

    /*
     * Weighted RMS norm with per-component or scalar tolerances:
     *   sqrt( (1/n) * sum_i ( err_i / sc_i )^2 )
     *
     * where sc_i = atol_i + rtol_i * |y_ref_i|
     */
    double sum = 0.0;

    if (tol->use_vector_tol) {
        /* Per-component tolerances */
        for (int64_t i = 0; i < n; i++) {
            double rt = tol->rtol_vec ? tol->rtol_vec[i] : tol->rtol;
            double at = tol->atol_vec ? tol->atol_vec[i] : tol->atol;
            double sc = at + rt * fabs(y_ref[i]);
            if (sc <= 0.0) sc = 1.0;

            double ratio = err_vec[i] / sc;
            sum += ratio * ratio;
        }
    } else {
        /* Scalar tolerances */
        for (int64_t i = 0; i < n; i++) {
            double sc = tol->atol + tol->rtol * fabs(y_ref[i]);
            if (sc <= 0.0) sc = 1.0;

            double ratio = err_vec[i] / sc;
            sum += ratio * ratio;
        }
    }

    return sqrt(sum / (double)n);
}

/* ================================================================== */
/*  12. Convenience: check if step should be accepted                   */
/* ================================================================== */

/**
 * Evaluate whether a step should be accepted and compute the proposed
 * next step size in one call. This is the typical integration-loop API.
 *
 * Returns true if the step is accepted (err <= 1.0).
 * *h_new is always set to the proposed next step size.
 */
HALA_EXPORT bool hala_step_controller_evaluate(
    hala_step_controller_t* ctrl,
    double  h_current,
    double  err,
    double* h_new)
{
    if (!ctrl || !h_new) {
        if (h_new) *h_new = h_current;
        return false;
    }

    bool accepted = (err <= 1.0);

    *h_new = hala_step_controller_propose(ctrl, h_current, err, accepted);

    if (accepted) {
        hala_step_controller_accept(ctrl);
    } else {
        hala_step_controller_reject(ctrl, err);
    }

    return accepted;
}

/* ================================================================== */
/*  13. Query: has controller hit max consecutive rejections?           */
/* ================================================================== */

HALA_EXPORT bool hala_step_controller_max_rejects_reached(
    const hala_step_controller_t* ctrl)
{
    if (!ctrl) return true;
    return ctrl->reject_count >= ctrl->max_reject;
}

/* ================================================================== */
/*  14. Accessors for tuning controller parameters                     */
/* ================================================================== */

HALA_EXPORT hala_status_t hala_step_controller_set_safety(
    hala_step_controller_t* ctrl,
    double safety)
{
    if (!ctrl) return HALA_ERR_NULL_PTR;
    if (safety <= 0.0 || safety > 1.0) return HALA_ERR_INVALID_ARG;
    ctrl->safety = safety;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_step_controller_set_factor_limits(
    hala_step_controller_t* ctrl,
    double fac_min,
    double fac_max,
    double fac_max_reject)
{
    if (!ctrl) return HALA_ERR_NULL_PTR;
    if (fac_min <= 0.0 || fac_min >= 1.0) return HALA_ERR_INVALID_ARG;
    if (fac_max <= 1.0) return HALA_ERR_INVALID_ARG;
    if (fac_max_reject <= 0.0) return HALA_ERR_INVALID_ARG;

    ctrl->fac_min        = fac_min;
    ctrl->fac_max        = fac_max;
    ctrl->fac_max_reject = fac_max_reject;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_step_controller_set_gains(
    hala_step_controller_t* ctrl,
    double alpha,
    double beta,
    double gamma)
{
    if (!ctrl) return HALA_ERR_NULL_PTR;
    /* Allow zero gains but not negative */
    if (alpha < 0.0 || beta < 0.0 || gamma < 0.0) return HALA_ERR_INVALID_ARG;

    ctrl->alpha = alpha;
    ctrl->beta  = beta;
    ctrl->gamma = gamma;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_step_controller_set_max_reject(
    hala_step_controller_t* ctrl,
    int32_t max_reject)
{
    if (!ctrl) return HALA_ERR_NULL_PTR;
    if (max_reject < 1) return HALA_ERR_INVALID_ARG;

    /* Reallocate rejection history if needed */
    if (max_reject != ctrl->max_reject) {
        double* new_hist = (double*)hala_calloc((size_t)max_reject, sizeof(double));
        if (!new_hist) return HALA_ERR_ALLOC;

        /* Copy existing entries that fit */
        int32_t copy_n = (ctrl->reject_count < max_reject)
                       ? ctrl->reject_count : max_reject;
        if (copy_n > ctrl->max_reject) copy_n = ctrl->max_reject;
        if (copy_n > 0 && ctrl->reject_history) {
            memcpy(new_hist, ctrl->reject_history,
                   (size_t)copy_n * sizeof(double));
        }

        hala_free(ctrl->reject_history);
        ctrl->reject_history = new_hist;
        ctrl->max_reject     = max_reject;
    }

    return HALA_OK;
}

/* ================================================================== */
/*  15. Statistics query                                                */
/* ================================================================== */

HALA_EXPORT void hala_step_controller_get_stats(
    const hala_step_controller_t* ctrl,
    int64_t* n_accepted,
    int64_t* n_rejected)
{
    if (!ctrl) {
        if (n_accepted) *n_accepted = 0;
        if (n_rejected) *n_rejected = 0;
        return;
    }
    if (n_accepted) *n_accepted = ctrl->n_accepted;
    if (n_rejected) *n_rejected = ctrl->n_rejected;
}
