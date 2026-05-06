/**
 * ode_event.c - Event detection and discrete jump handling for ODE solvers
 *
 * Implements zero-crossing event detection with Brent's method for precise
 * root location, directional filtering, and terminal event support.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"

#include <string.h>
#include <math.h>
#include <float.h>

/* ═══════════════════════════════════════════════════════════════════
 *  Event Detector Object
 * ═══════════════════════════════════════════════════════════════════ */

struct hala_ode_event_detector {
    const hala_ode_system_t*  sys;
    const hala_ode_config_t*  cfg;
    double*                   g_prev;           /* Event values at previous step [n_events] */
    double*                   g_curr;           /* Event values at current step  [n_events] */
    hala_ode_event_record_t*  records;          /* Detected event records                   */
    int32_t                   n_records;
    int32_t                   records_capacity;
    bool                      initialized;
};

#define EVENT_RECORDS_INIT_CAP  16
#define BRENT_MAX_ITER          100
#define BRENT_TOL               1.0e-12

static const char HALA_ODE_ROOT_LOCATION_RECORD_VERSION_TAG[] =
    "hala.ode.root-location-record.v1";
static const char HALA_ODE_JUMP_STATE_PACKAGE_VERSION_TAG[] =
    "hala.ode.jump-state-package.v1";
static const char HALA_ODE_EVENT_INTERPOLATION_MODE[] = "linear_state_interp";

typedef struct {
    double t_left;
    double t_right;
    double g_left;
    double g_right;
    double g_at_root;
    int32_t iterations;
    double tolerance;
    hala_ode_event_locate_method_t method;
    bool converged;
} hala_ode_event_locate_summary_t;

static void hala_ode_event_copy_text(char* dst, size_t dst_size, const char* src)
{
    size_t len;

    if (!dst || dst_size == 0) return;

    if (!src) {
        dst[0] = '\0';
        return;
    }

    len = strlen(src);
    if (len >= dst_size) len = dst_size - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static int32_t hala_ode_event_count_enabled(
    const hala_ode_event_hook_t* hooks,
    int32_t                      n_hooks)
{
    int32_t n_enabled = 0;

    if (!hooks || n_hooks <= 0) return 0;

    for (int32_t i = 0; i < n_hooks; i++) {
        if (hooks[i].enabled) n_enabled++;
    }

    return n_enabled;
}

static int hala_ode_event_is_zero(double value)
{
    return fabs(value) <= BRENT_TOL;
}

static int32_t hala_ode_event_cross_direction(double g_prev, double g_curr)
{
    if (g_curr > g_prev) return 1;
    if (g_curr < g_prev) return -1;
    return 0;
}


/* ═══════════════════════════════════════════════════════════════════
 *  Internal: Linear interpolation of state at intermediate time
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Linearly interpolate y at time t in [t_prev, t_curr].
 *   y(t) = y_prev + (t - t_prev) / (t_curr - t_prev) * (y_curr - y_prev)
 */
static void lerp_state(
    const double* y_prev, const double* y_curr,
    double t_prev, double t_curr, double t,
    double* y_out, int64_t n)
{
    double alpha = (t - t_prev) / (t_curr - t_prev);
    for (int64_t i = 0; i < n; i++) {
        y_out[i] = y_prev[i] + alpha * (y_curr[i] - y_prev[i]);
    }
}


/* ═══════════════════════════════════════════════════════════════════
 *  Internal: Brent's root-finding method
 * ═══════════════════════════════════════════════════════════════════
 *
 * Finds t* in [t_a, t_b] such that event_fn(t*, y(t*)) = 0.
 * Combines bisection, secant, and inverse quadratic interpolation.
 * State at intermediate times is obtained via linear interpolation.
 *
 * Returns the root t*, and writes the interpolated state into y_at_root.
 */
static double brent_root(
    hala_ode_event_fn event_fn,
    int64_t           n_vars,
    const double*     y_prev,
    const double*     y_curr,
    double            t_a,
    double            t_b,
    double            g_a,
    double            g_b,
    void*             ctx,
    double            tol,
    double*           y_at_root,
    hala_ode_event_locate_summary_t* summary)
{
    /* Brent's method variables */
    double a  = t_a,  fa = g_a;
    double b  = t_b,  fb = g_b;
    double c  = a,    fc = fa;
    double d  = b - a;
    double e  = d;
    int32_t iterations = 0;

    if (summary) {
        memset(summary, 0, sizeof(*summary));
        summary->t_left = t_a;
        summary->t_right = t_b;
        summary->g_left = g_a;
        summary->g_right = g_b;
        summary->tolerance = tol;
        summary->method = HALA_ODE_EVENT_LOCATE_BRENT;
        summary->converged = false;
    }

    /* Workspace for interpolated state */
    double* y_tmp = (double*)hala_alloc((size_t)n_vars * sizeof(double));
    if (!y_tmp) {
        /* Fallback: return midpoint */
        double mid = 0.5 * (t_a + t_b);
        lerp_state(y_prev, y_curr, t_a, t_b, mid, y_at_root, n_vars);
        if (summary) {
            summary->g_at_root = event_fn(mid, y_at_root, n_vars, ctx);
            summary->iterations = 0;
            summary->method = HALA_ODE_EVENT_LOCATE_MIDPOINT_FALLBACK;
            summary->converged = false;
        }
        return mid;
    }

    /* Ensure |f(b)| <= |f(a)| so b is the best guess */
    if (fabs(fa) < fabs(fb)) {
        /* swap a <-> b */
        double tmp;
        tmp = a;  a = b;  b = tmp;
        tmp = fa; fa = fb; fb = tmp;
        c = a; fc = fa;
    }

    for (int iter = 0; iter < BRENT_MAX_ITER; iter++) {
        iterations = iter + 1;
        /* Convergence check: |b - a| is small enough */
        double tol1 = 4.0 * DBL_EPSILON * fabs(b) + tol;
        double m    = 0.5 * (c - b);

        if (fabs(m) <= tol1 || fb == 0.0) {
            if (summary) summary->converged = true;
            break;  /* converged */
        }

        /* Decide between interpolation and bisection */
        if (fabs(e) >= tol1 && fabs(fa) > fabs(fb)) {
            double s, p, q, r;

            if (a == c) {
                /* Secant method (two distinct points) */
                s = fb / fa;
                p = 2.0 * m * s;
                q = 1.0 - s;
            } else {
                /* Inverse quadratic interpolation (three distinct points) */
                q = fa / fc;
                r = fb / fc;
                s = fb / fa;
                p = s * (2.0 * m * q * (q - r) - (b - a) * (r - 1.0));
                q = (q - 1.0) * (r - 1.0) * (s - 1.0);
            }

            /* Ensure p/q has correct sign */
            if (p > 0.0) {
                q = -q;
            } else {
                p = -p;
            }

            /* Accept interpolation step only if it stays within bounds
             * and is smaller than half the previous step */
            if (2.0 * p < 3.0 * m * q - fabs(tol1 * q) &&
                2.0 * p < fabs(e * q))
            {
                e = d;
                d = p / q;
            } else {
                /* Bisection */
                d = m;
                e = m;
            }
        } else {
            /* Bisection */
            d = m;
            e = m;
        }

        /* Update a (previous best) */
        a  = b;
        fa = fb;

        /* Compute new b */
        if (fabs(d) > tol1) {
            b += d;
        } else {
            b += (m > 0.0) ? tol1 : -tol1;
        }

        /* Evaluate event function at new b */
        lerp_state(y_prev, y_curr, t_a, t_b, b, y_tmp, n_vars);
        fb = event_fn(b, y_tmp, n_vars, ctx);

        /* Maintain bracket: c and b must have opposite signs */
        if ((fb > 0.0 && fc > 0.0) || (fb < 0.0 && fc < 0.0)) {
            c  = a;
            fc = fa;
            d  = b - a;
            e  = d;
        }

        /* Keep |f(b)| <= |f(c)| */
        if (fabs(fc) < fabs(fb)) {
            a  = b;   fa = fb;
            b  = c;   fb = fc;
            c  = a;   fc = fa;
        }
    }

    /* b is the best root approximation */
    lerp_state(y_prev, y_curr, t_a, t_b, b, y_at_root, n_vars);
    if (summary) {
        summary->g_at_root = event_fn(b, y_at_root, n_vars, ctx);
        summary->iterations = iterations;
    }
    hala_free(y_tmp);
    return b;
}


/* ═══════════════════════════════════════════════════════════════════
 *  Event Record Management
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Add an event record, growing the buffer if needed.
 * Returns HALA_OK on success, HALA_ERR_ALLOC on allocation failure.
 */
static hala_status_t hala_ode_event_record_add(
    hala_ode_event_detector_t* det,
    double                     t_event,
    const double*              y_event,
    int64_t                    n_vars,
    int32_t                    event_idx,
    int32_t                    direction,
    bool                       is_terminal,
    const hala_ode_event_locate_summary_t* locate)
{
    if (!det) return HALA_ERR_NULL_PTR;

    /* Grow if at capacity */
    if (det->n_records >= det->records_capacity) {
        int32_t new_cap = det->records_capacity * 2;
        if (new_cap < EVENT_RECORDS_INIT_CAP) new_cap = EVENT_RECORDS_INIT_CAP;

        hala_ode_event_record_t* tmp = (hala_ode_event_record_t*)hala_realloc(
            det->records, (size_t)new_cap * sizeof(hala_ode_event_record_t));
        if (!tmp) return HALA_ERR_ALLOC;

        det->records          = tmp;
        det->records_capacity = new_cap;
    }

    hala_ode_event_record_t* rec = &det->records[det->n_records];
    rec->t_event     = t_event;
    rec->event_idx   = event_idx;
    rec->direction   = direction;
    rec->is_terminal = is_terminal;
    rec->bracket_t_left = locate ? locate->t_left : t_event;
    rec->bracket_t_right = locate ? locate->t_right : t_event;
    rec->bracket_g_left = locate ? locate->g_left : 0.0;
    rec->bracket_g_right = locate ? locate->g_right : 0.0;
    rec->g_event = locate ? locate->g_at_root : 0.0;
    rec->locate_iterations = locate ? locate->iterations : 0;
    rec->locate_tolerance = locate ? locate->tolerance : BRENT_TOL;
    rec->locate_method = locate ? (int32_t)locate->method : (int32_t)HALA_ODE_EVENT_LOCATE_ENDPOINT;
    rec->locate_converged = locate ? locate->converged : false;

    /* Snapshot state (capped to HALA_ODE_EVENT_SNAP_DIM) */
    int64_t snap_n = n_vars < HALA_ODE_EVENT_SNAP_DIM ? n_vars : HALA_ODE_EVENT_SNAP_DIM;
    rec->captured_n_vars = snap_n;
    memcpy(rec->y_event, y_event, (size_t)snap_n * sizeof(double));
    /* Zero remaining entries if state is smaller than snap buffer */
    if (snap_n < HALA_ODE_EVENT_SNAP_DIM) {
        memset(rec->y_event + snap_n, 0,
               (size_t)(HALA_ODE_EVENT_SNAP_DIM - snap_n) * sizeof(double));
    }

    det->n_records++;
    return HALA_OK;
}


/* ═══════════════════════════════════════════════════════════════════
 *  Public API: Lifecycle
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_ode_event_detector_t* hala_ode_event_detector_create(
    const hala_ode_system_t* sys,
    const hala_ode_config_t* cfg)
{
    if (!sys || !cfg)       return NULL;
    if (sys->n_events <= 0) return NULL;
    if (!sys->events)       return NULL;

    hala_ode_event_detector_t* det =
        (hala_ode_event_detector_t*)hala_calloc(1, sizeof(*det));
    if (!det) return NULL;

    det->sys = sys;
    det->cfg = cfg;

    size_t ev_bytes = (size_t)sys->n_events * sizeof(double);

    det->g_prev = (double*)hala_alloc(ev_bytes);
    det->g_curr = (double*)hala_alloc(ev_bytes);
    if (!det->g_prev || !det->g_curr) {
        hala_free(det->g_prev);
        hala_free(det->g_curr);
        hala_free(det);
        return NULL;
    }

    memset(det->g_prev, 0, ev_bytes);
    memset(det->g_curr, 0, ev_bytes);

    /* Pre-allocate event record buffer */
    det->records_capacity = EVENT_RECORDS_INIT_CAP;
    det->records = (hala_ode_event_record_t*)hala_alloc(
        (size_t)det->records_capacity * sizeof(hala_ode_event_record_t));
    if (!det->records) {
        hala_free(det->g_prev);
        hala_free(det->g_curr);
        hala_free(det);
        return NULL;
    }

    det->n_records   = 0;
    det->initialized = false;
    return det;
}

HALA_EXPORT void hala_ode_event_detector_destroy(hala_ode_event_detector_t* det)
{
    if (!det) return;

    hala_free(det->g_prev);
    hala_free(det->g_curr);
    hala_free(det->records);

    memset(det, 0, sizeof(*det));
    hala_free(det);
}


/* ═══════════════════════════════════════════════════════════════════
 *  Public API: Initialize at t0
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_ode_event_detector_init(
    hala_ode_event_detector_t* det,
    double                     t0,
    const double*              y0)
{
    if (!det)       return HALA_ERR_NULL_PTR;
    if (!y0)        return HALA_ERR_NULL_PTR;
    if (!det->sys)  return HALA_ERR_NULL_PTR;

    const hala_ode_system_t* sys = det->sys;

    /* Evaluate every event function at (t0, y0) and store in g_prev */
    for (int32_t i = 0; i < sys->n_events; i++) {
        det->g_prev[i] = sys->events[i](t0, y0, sys->n_vars, sys->user_ctx);
    }

    det->n_records   = 0;
    det->initialized = true;
    return HALA_OK;
}


/* ═══════════════════════════════════════════════════════════════════
 *  Public API: Check for events in the current step
 * ═══════════════════════════════════════════════════════════════════
 *
 * Scans all event functions for sign changes between t_prev and t_curr.
 * For each detected zero-crossing that satisfies the direction constraint,
 * Brent's method is used to locate the precise event time.
 *
 * Returns true if a terminal event was detected (integration should stop).
 */

HALA_EXPORT bool hala_ode_event_detector_check(
    hala_ode_event_detector_t* det,
    double                     t_prev,
    const double*              y_prev,
    double                     t_curr,
    const double*              y_curr)
{
    if (!det || !y_prev || !y_curr) return false;
    if (!det->initialized)          return false;

    const hala_ode_system_t* sys = det->sys;
    const hala_ode_config_t* cfg = det->cfg;
    int64_t n = sys->n_vars;
    bool    terminal_hit = false;

    /* Workspace for root state */
    double* y_root = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!y_root) return false;

    for (int32_t i = 0; i < sys->n_events; i++) {
        /* (a) Evaluate g_i at current step end */
        det->g_curr[i] = sys->events[i](t_curr, y_curr, n, sys->user_ctx);

        double gp = det->g_prev[i];
        double gc = det->g_curr[i];
        int32_t dir_filter;
        int32_t cross_dir;
        bool is_term;
        hala_ode_event_locate_summary_t locate;

        memset(&locate, 0, sizeof(locate));
        locate.t_left = t_prev;
        locate.t_right = t_curr;
        locate.g_left = gp;
        locate.g_right = gc;
        locate.tolerance = BRENT_TOL;

        if (hala_ode_event_is_zero(gp) && hala_ode_event_is_zero(gc)) continue;

        dir_filter = cfg->event_direction[i];
        is_term = cfg->event_terminal[i];

        if (hala_ode_event_is_zero(gc)) {
            cross_dir = hala_ode_event_cross_direction(gp, gc);
            if (cross_dir == 0 || dir_filter == 0 || dir_filter == cross_dir) {
                locate.g_at_root = gc;
                locate.iterations = 0;
                locate.method = HALA_ODE_EVENT_LOCATE_ENDPOINT;
                locate.converged = true;
                if (hala_ode_event_record_add(det, t_curr, y_curr, n, i, cross_dir, is_term, &locate)
                    == HALA_OK && is_term) {
                    terminal_hit = true;
                }
            }
            continue;
        }

        if (hala_ode_event_is_zero(gp) || gp * gc > 0.0) continue;

        /* (c) Determine crossing direction: +1 if rising (neg->pos), -1 if falling */
        cross_dir = hala_ode_event_cross_direction(gp, gc);
        if (dir_filter != 0 && dir_filter != cross_dir) continue;

        /* (e) Precise location via Brent's method */
        double t_event = brent_root(
            sys->events[i], n,
            y_prev, y_curr,
            t_prev, t_curr,
            gp, gc,
            sys->user_ctx,
            BRENT_TOL,
            y_root,
            &locate);

        /* (f) Record the event */
        if (hala_ode_event_record_add(det, t_event, y_root, n, i, cross_dir, is_term, &locate)
            == HALA_OK && is_term) {
            terminal_hit = true;
        }
    }

    hala_free(y_root);
    return terminal_hit;
}


/* ═══════════════════════════════════════════════════════════════════
 *  Public API: Update (advance g_prev <- g_curr for next step)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT void hala_ode_event_detector_update(hala_ode_event_detector_t* det)
{
    if (!det || !det->sys) return;

    memcpy(det->g_prev, det->g_curr,
           (size_t)det->sys->n_events * sizeof(double));
}


/* ═══════════════════════════════════════════════════════════════════
 *  Public API: Accessors
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT int32_t hala_ode_event_detector_num_records(
    const hala_ode_event_detector_t* det)
{
    return det ? det->n_records : 0;
}

HALA_EXPORT const hala_ode_event_record_t* hala_ode_event_detector_get_records(
    const hala_ode_event_detector_t* det)
{
    return det ? det->records : NULL;
}

/**
 * Copy all detected event records into a caller-supplied buffer.
 * Returns the number of records copied, or -1 on error.
 */
HALA_EXPORT int32_t hala_ode_event_detector_copy_records(
    const hala_ode_event_detector_t* det,
    hala_ode_event_record_t*         out_buf,
    int32_t                          buf_capacity)
{
    if (!det || !out_buf) return -1;
    if (buf_capacity <= 0) return -1;

    int32_t n_copy = det->n_records < buf_capacity ? det->n_records : buf_capacity;
    memcpy(out_buf, det->records, (size_t)n_copy * sizeof(hala_ode_event_record_t));
    return n_copy;
}

/**
 * Reset the detector: clear all recorded events but keep the detector alive.
 * g_prev values are preserved so detection continues seamlessly.
 */
HALA_EXPORT void hala_ode_event_detector_reset(hala_ode_event_detector_t* det)
{
    if (!det) return;
    det->n_records = 0;
}

HALA_EXPORT void hala_ode_event_audit_report_reset(
    hala_ode_event_audit_report_t* report)
{
    if (!report) return;

    if (report->event_times) hala_array_decref(report->event_times);
    if (report->event_indices) hala_array_decref(report->event_indices);
    if (report->event_directions) hala_array_decref(report->event_directions);
    if (report->terminal_flags) hala_array_decref(report->terminal_flags);
    if (report->state_before) hala_array_decref(report->state_before);
    if (report->state_at_event) hala_array_decref(report->state_at_event);
    if (report->state_after) hala_array_decref(report->state_after);

    memset(report, 0, sizeof(*report));
    report->first_terminal_index = -1;
}

HALA_EXPORT hala_status_t hala_ode_event_audit_report_build(
    hala_ode_event_audit_report_t* report,
    const hala_ode_solution_t*     sol)
{
    const double* t_data;
    const double* y_data;
    int64_t n_steps;
    int64_t n_vars;
    double* event_times = NULL;
    int32_t* event_indices = NULL;
    int32_t* event_directions = NULL;
    uint8_t* terminal_flags = NULL;
    double* state_before = NULL;
    double* state_at_event = NULL;
    double* state_after = NULL;
    int64_t event_shape[1];
    int64_t state_shape[2];

    if (!report) return HALA_ERR_NULL_PTR;
    hala_ode_event_audit_report_reset(report);

    if (!sol || !sol->system) return HALA_ERR_NULL_PTR;
    if (sol->n_events_found < 0) return HALA_ERR_INVALID_ARG;
    if (sol->n_events_found == 0) return HALA_OK;
    if (!sol->events) return HALA_ERR_NULL_PTR;
    if (!sol->trajectory.t_data || !sol->trajectory.y_data) return HALA_ERR_INVALID_ARG;
    if (!sol->trajectory.t_data->data || !sol->trajectory.y_data->data) return HALA_ERR_INVALID_ARG;

    n_steps = sol->trajectory.n_steps;
    n_vars = sol->system->n_vars;
    t_data = (const double*)sol->trajectory.t_data->data;
    y_data = (const double*)sol->trajectory.y_data->data;
    if (n_steps <= 0 || n_vars <= 0) return HALA_ERR_INVALID_ARG;

    event_times = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    event_indices = (int32_t*)hala_calloc((size_t)sol->n_events_found, sizeof(int32_t));
    event_directions = (int32_t*)hala_calloc((size_t)sol->n_events_found, sizeof(int32_t));
    terminal_flags = (uint8_t*)hala_calloc((size_t)sol->n_events_found, sizeof(uint8_t));
    state_before = (double*)hala_calloc((size_t)sol->n_events_found * (size_t)n_vars, sizeof(double));
    state_at_event = (double*)hala_calloc((size_t)sol->n_events_found * (size_t)n_vars, sizeof(double));
    state_after = (double*)hala_calloc((size_t)sol->n_events_found * (size_t)n_vars, sizeof(double));
    if (!event_times || !event_indices || !event_directions || !terminal_flags ||
        !state_before || !state_at_event || !state_after) {
        hala_free(event_times);
        hala_free(event_indices);
        hala_free(event_directions);
        hala_free(terminal_flags);
        hala_free(state_before);
        hala_free(state_at_event);
        hala_free(state_after);
        hala_ode_event_audit_report_reset(report);
        return HALA_ERR_ALLOC;
    }

    for (int32_t i = 0; i < sol->n_events_found; i++) {
        const hala_ode_event_record_t* event_rec = &sol->events[i];
        double event_tol;
        int64_t insert_idx = 0;
        int64_t pre_idx = 0;
        int64_t post_idx = 0;
        double* event_state_row = state_at_event + (size_t)i * (size_t)n_vars;
        hala_status_t interp_status;

        event_tol = 1.0e-9 * (fabs(event_rec->t_event) > 1.0 ? fabs(event_rec->t_event) : 1.0);
        while (insert_idx < n_steps && t_data[insert_idx] < event_rec->t_event - event_tol) {
            insert_idx++;
        }

        pre_idx = insert_idx > 0 ? insert_idx - 1 : 0;
        if (insert_idx < n_steps && fabs(t_data[insert_idx] - event_rec->t_event) <= event_tol) {
            post_idx = insert_idx;
        } else if (insert_idx < n_steps) {
            post_idx = insert_idx;
        } else {
            post_idx = n_steps - 1;
        }

        interp_status = hala_ode_trajectory_get_state_at(
            &sol->trajectory,
            event_rec->t_event,
            event_state_row,
            n_vars);
        if (interp_status != HALA_OK) {
            hala_free(event_times);
            hala_free(event_indices);
            hala_free(event_directions);
            hala_free(terminal_flags);
            hala_free(state_before);
            hala_free(state_at_event);
            hala_free(state_after);
            hala_ode_event_audit_report_reset(report);
            return interp_status;
        }

        event_times[i] = event_rec->t_event;
        event_indices[i] = event_rec->event_idx;
        event_directions[i] = event_rec->direction;
        terminal_flags[i] = event_rec->is_terminal ? 1u : 0u;
        memcpy(
            state_before + (size_t)i * (size_t)n_vars,
            y_data + pre_idx * n_vars,
            (size_t)n_vars * sizeof(double));
        memcpy(
            state_after + (size_t)i * (size_t)n_vars,
            y_data + post_idx * n_vars,
            (size_t)n_vars * sizeof(double));

        if (i == 0 || event_rec->t_event < report->first_event_time) {
            report->first_event_time = event_rec->t_event;
        }
        if (i == 0 || event_rec->t_event > report->last_event_time) {
            report->last_event_time = event_rec->t_event;
        }

        if (event_rec->is_terminal) {
            report->terminal_event_count++;
            if (report->first_terminal_index < 0) {
                report->first_terminal_index = i;
            }
            report->has_terminal_event = true;
        }
    }

    event_shape[0] = sol->n_events_found;
    state_shape[0] = sol->n_events_found;
    state_shape[1] = n_vars;

    report->event_times = hala_array_from_data(event_times, 1, event_shape, HALA_F64);
    report->event_indices = hala_array_from_data(event_indices, 1, event_shape, HALA_I32);
    report->event_directions = hala_array_from_data(event_directions, 1, event_shape, HALA_I32);
    report->terminal_flags = hala_array_from_data(terminal_flags, 1, event_shape, HALA_U8);
    report->state_before = hala_array_from_data(state_before, 2, state_shape, HALA_F64);
    report->state_at_event = hala_array_from_data(state_at_event, 2, state_shape, HALA_F64);
    report->state_after = hala_array_from_data(state_after, 2, state_shape, HALA_F64);

    hala_free(event_times);
    hala_free(event_indices);
    hala_free(event_directions);
    hala_free(terminal_flags);
    hala_free(state_before);
    hala_free(state_at_event);
    hala_free(state_after);

    if (!report->event_times || !report->event_indices || !report->event_directions ||
        !report->terminal_flags || !report->state_before ||
        !report->state_at_event || !report->state_after) {
        hala_ode_event_audit_report_reset(report);
        return HALA_ERR_ALLOC;
    }

    report->n_events = sol->n_events_found;
    report->n_vars = n_vars;
    return HALA_OK;
}

static void hala_ode_event_hold_array_ref(hala_array_t** dst, hala_array_t* src)
{
    if (!dst) return;
    *dst = NULL;
    if (!src) return;
    hala_array_incref(src);
    *dst = src;
}

HALA_EXPORT void hala_ode_root_location_record_reset(
    hala_ode_root_location_record_t* record)
{
    if (!record) return;

    if (record->event_times) hala_array_decref(record->event_times);
    if (record->event_indices) hala_array_decref(record->event_indices);
    if (record->event_directions) hala_array_decref(record->event_directions);
    if (record->terminal_flags) hala_array_decref(record->terminal_flags);
    if (record->bracket_t_left) hala_array_decref(record->bracket_t_left);
    if (record->bracket_t_right) hala_array_decref(record->bracket_t_right);
    if (record->bracket_g_left) hala_array_decref(record->bracket_g_left);
    if (record->bracket_g_right) hala_array_decref(record->bracket_g_right);
    if (record->root_residuals) hala_array_decref(record->root_residuals);
    if (record->locate_iterations) hala_array_decref(record->locate_iterations);
    if (record->locate_tolerances) hala_array_decref(record->locate_tolerances);
    if (record->locate_methods) hala_array_decref(record->locate_methods);
    if (record->converged_flags) hala_array_decref(record->converged_flags);

    memset(record, 0, sizeof(*record));
    record->first_terminal_index = -1;
}

HALA_EXPORT hala_status_t hala_ode_root_location_record_build(
    hala_ode_root_location_record_t* record,
    const hala_ode_solution_t*       sol)
{
    double* event_times = NULL;
    int32_t* event_indices = NULL;
    int32_t* event_directions = NULL;
    uint8_t* terminal_flags = NULL;
    double* bracket_t_left = NULL;
    double* bracket_t_right = NULL;
    double* bracket_g_left = NULL;
    double* bracket_g_right = NULL;
    double* root_residuals = NULL;
    int32_t* locate_iterations = NULL;
    double* locate_tolerances = NULL;
    int32_t* locate_methods = NULL;
    uint8_t* converged_flags = NULL;
    int64_t event_shape[1];

    if (!record) return HALA_ERR_NULL_PTR;
    hala_ode_root_location_record_reset(record);

    if (!sol || !sol->system) return HALA_ERR_NULL_PTR;
    if (sol->n_events_found < 0) return HALA_ERR_INVALID_ARG;
    if (sol->n_events_found == 0) return HALA_OK;
    if (!sol->events) return HALA_ERR_NULL_PTR;

    event_times = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    event_indices = (int32_t*)hala_calloc((size_t)sol->n_events_found, sizeof(int32_t));
    event_directions = (int32_t*)hala_calloc((size_t)sol->n_events_found, sizeof(int32_t));
    terminal_flags = (uint8_t*)hala_calloc((size_t)sol->n_events_found, sizeof(uint8_t));
    bracket_t_left = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    bracket_t_right = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    bracket_g_left = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    bracket_g_right = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    root_residuals = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    locate_iterations = (int32_t*)hala_calloc((size_t)sol->n_events_found, sizeof(int32_t));
    locate_tolerances = (double*)hala_calloc((size_t)sol->n_events_found, sizeof(double));
    locate_methods = (int32_t*)hala_calloc((size_t)sol->n_events_found, sizeof(int32_t));
    converged_flags = (uint8_t*)hala_calloc((size_t)sol->n_events_found, sizeof(uint8_t));
    if (!event_times || !event_indices || !event_directions || !terminal_flags ||
        !bracket_t_left || !bracket_t_right || !bracket_g_left || !bracket_g_right ||
        !root_residuals || !locate_iterations || !locate_tolerances ||
        !locate_methods || !converged_flags) {
        hala_free(event_times);
        hala_free(event_indices);
        hala_free(event_directions);
        hala_free(terminal_flags);
        hala_free(bracket_t_left);
        hala_free(bracket_t_right);
        hala_free(bracket_g_left);
        hala_free(bracket_g_right);
        hala_free(root_residuals);
        hala_free(locate_iterations);
        hala_free(locate_tolerances);
        hala_free(locate_methods);
        hala_free(converged_flags);
        return HALA_ERR_ALLOC;
    }

    for (int32_t i = 0; i < sol->n_events_found; i++) {
        const hala_ode_event_record_t* event_rec = &sol->events[i];

        event_times[i] = event_rec->t_event;
        event_indices[i] = event_rec->event_idx;
        event_directions[i] = event_rec->direction;
        terminal_flags[i] = event_rec->is_terminal ? 1u : 0u;
        bracket_t_left[i] = event_rec->bracket_t_left;
        bracket_t_right[i] = event_rec->bracket_t_right;
        bracket_g_left[i] = event_rec->bracket_g_left;
        bracket_g_right[i] = event_rec->bracket_g_right;
        root_residuals[i] = event_rec->g_event;
        locate_iterations[i] = event_rec->locate_iterations;
        locate_tolerances[i] = event_rec->locate_tolerance;
        locate_methods[i] = event_rec->locate_method;
        converged_flags[i] = event_rec->locate_converged ? 1u : 0u;

        if (i == 0 || event_rec->t_event < record->first_event_time) {
            record->first_event_time = event_rec->t_event;
        }
        if (i == 0 || event_rec->t_event > record->last_event_time) {
            record->last_event_time = event_rec->t_event;
        }
        if (event_rec->is_terminal) {
            record->terminal_record_count++;
            if (record->first_terminal_index < 0) {
                record->first_terminal_index = i;
            }
            record->has_terminal_event = true;
        }
        if (event_rec->locate_converged) {
            record->converged_record_count++;
        }
    }

    event_shape[0] = sol->n_events_found;
    record->event_times = hala_array_from_data(event_times, 1, event_shape, HALA_F64);
    record->event_indices = hala_array_from_data(event_indices, 1, event_shape, HALA_I32);
    record->event_directions = hala_array_from_data(event_directions, 1, event_shape, HALA_I32);
    record->terminal_flags = hala_array_from_data(terminal_flags, 1, event_shape, HALA_U8);
    record->bracket_t_left = hala_array_from_data(bracket_t_left, 1, event_shape, HALA_F64);
    record->bracket_t_right = hala_array_from_data(bracket_t_right, 1, event_shape, HALA_F64);
    record->bracket_g_left = hala_array_from_data(bracket_g_left, 1, event_shape, HALA_F64);
    record->bracket_g_right = hala_array_from_data(bracket_g_right, 1, event_shape, HALA_F64);
    record->root_residuals = hala_array_from_data(root_residuals, 1, event_shape, HALA_F64);
    record->locate_iterations = hala_array_from_data(locate_iterations, 1, event_shape, HALA_I32);
    record->locate_tolerances = hala_array_from_data(locate_tolerances, 1, event_shape, HALA_F64);
    record->locate_methods = hala_array_from_data(locate_methods, 1, event_shape, HALA_I32);
    record->converged_flags = hala_array_from_data(converged_flags, 1, event_shape, HALA_U8);

    hala_free(event_times);
    hala_free(event_indices);
    hala_free(event_directions);
    hala_free(terminal_flags);
    hala_free(bracket_t_left);
    hala_free(bracket_t_right);
    hala_free(bracket_g_left);
    hala_free(bracket_g_right);
    hala_free(root_residuals);
    hala_free(locate_iterations);
    hala_free(locate_tolerances);
    hala_free(locate_methods);
    hala_free(converged_flags);

    if (!record->event_times || !record->event_indices || !record->event_directions ||
        !record->terminal_flags || !record->bracket_t_left || !record->bracket_t_right ||
        !record->bracket_g_left || !record->bracket_g_right || !record->root_residuals ||
        !record->locate_iterations || !record->locate_tolerances ||
        !record->locate_methods || !record->converged_flags) {
        hala_ode_root_location_record_reset(record);
        return HALA_ERR_ALLOC;
    }

    record->n_records = sol->n_events_found;
    record->all_records_converged =
        record->converged_record_count == record->n_records;
    record->max_locate_iterations = BRENT_MAX_ITER;
    hala_ode_event_copy_text(
        record->interpolation_mode,
        sizeof(record->interpolation_mode),
        HALA_ODE_EVENT_INTERPOLATION_MODE);
    hala_ode_event_copy_text(
        record->system_name,
        sizeof(record->system_name),
        sol->system->name[0] ? sol->system->name : "unnamed_system");
    hala_ode_event_copy_text(
        record->version_tag,
        sizeof(record->version_tag),
        HALA_ODE_ROOT_LOCATION_RECORD_VERSION_TAG);
    return HALA_OK;
}

HALA_EXPORT void hala_ode_jump_state_package_reset(
    hala_ode_jump_state_package_t* package)
{
    if (!package) return;

    if (package->event_times) hala_array_decref(package->event_times);
    if (package->event_indices) hala_array_decref(package->event_indices);
    if (package->event_directions) hala_array_decref(package->event_directions);
    if (package->terminal_flags) hala_array_decref(package->terminal_flags);
    if (package->state_before) hala_array_decref(package->state_before);
    if (package->state_at_event) hala_array_decref(package->state_at_event);
    if (package->state_after) hala_array_decref(package->state_after);

    memset(package, 0, sizeof(*package));
    package->first_terminal_index = -1;
}

HALA_EXPORT hala_status_t hala_ode_jump_state_package_build(
    hala_ode_jump_state_package_t* package,
    const hala_ode_solution_t*     sol)
{
    hala_ode_event_audit_report_t audit;
    hala_status_t status;

    if (!package) return HALA_ERR_NULL_PTR;
    hala_ode_jump_state_package_reset(package);
    memset(&audit, 0, sizeof(audit));

    status = hala_ode_event_audit_report_build(&audit, sol);
    if (status != HALA_OK) return status;

    package->n_events = audit.n_events;
    package->n_vars = audit.n_vars;
    package->first_terminal_index = audit.first_terminal_index;
    package->first_event_time = audit.first_event_time;
    package->last_event_time = audit.last_event_time;
    package->has_terminal_event = audit.has_terminal_event;
    hala_ode_event_copy_text(
        package->system_name,
        sizeof(package->system_name),
        sol->system->name[0] ? sol->system->name : "unnamed_system");
    hala_ode_event_copy_text(
        package->version_tag,
        sizeof(package->version_tag),
        HALA_ODE_JUMP_STATE_PACKAGE_VERSION_TAG);

    hala_ode_event_hold_array_ref(&package->event_times, audit.event_times);
    hala_ode_event_hold_array_ref(&package->event_indices, audit.event_indices);
    hala_ode_event_hold_array_ref(&package->event_directions, audit.event_directions);
    hala_ode_event_hold_array_ref(&package->terminal_flags, audit.terminal_flags);
    hala_ode_event_hold_array_ref(&package->state_before, audit.state_before);
    hala_ode_event_hold_array_ref(&package->state_at_event, audit.state_at_event);
    hala_ode_event_hold_array_ref(&package->state_after, audit.state_after);

    hala_ode_event_audit_report_reset(&audit);
    return HALA_OK;
}

/**
 * Standalone event location utility (exposed for testing / external use).
 * Locates the zero-crossing of event_fn in [t_a, t_b] using Brent's method.
 * y_prev/y_curr are the states at t_a/t_b; linear interpolation is used
 * for intermediate evaluations.
 *
 * Returns the event time and writes the interpolated state to y_out.
 */
HALA_EXPORT double hala_ode_event_locate(
    hala_ode_event_fn event_fn,
    int64_t           n_vars,
    const double*     y_prev,
    const double*     y_curr,
    double            t_a,
    double            t_b,
    void*             ctx,
    double*           y_out)
{
    if (!event_fn || !y_prev || !y_curr || !y_out || n_vars <= 0) {
        return 0.5 * (t_a + t_b);  /* degenerate fallback */
    }

    double g_a = event_fn(t_a, y_prev, n_vars, ctx);
    double g_b = event_fn(t_b, y_curr, n_vars, ctx);

    /* No sign change — return endpoint with smaller |g| */
    if (g_a * g_b >= 0.0) {
        if (fabs(g_a) <= fabs(g_b)) {
            memcpy(y_out, y_prev, (size_t)n_vars * sizeof(double));
            return t_a;
        } else {
            memcpy(y_out, y_curr, (size_t)n_vars * sizeof(double));
            return t_b;
        }
    }

    return brent_root(event_fn, n_vars, y_prev, y_curr,
                      t_a, t_b, g_a, g_b, ctx, BRENT_TOL, y_out, NULL);
}
