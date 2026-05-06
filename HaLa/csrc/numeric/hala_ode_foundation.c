#define HALA_BUILDING
#include "../include/hala_ode_system.h"
#include "../include/hala_memory.h"

#include <math.h>
#include <string.h>

static double s_fabs(double x) {
    return x < 0.0 ? -x : x;
}

static double s_fmax(double a, double b) {
    return a > b ? a : b;
}

static double s_clamp(double x, double lo, double hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static void s_copy_name(char* dst, size_t dst_size, const char* src) {
    if (!dst || dst_size == 0) return;
    dst[0] = '\0';
    if (!src) return;
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

typedef struct hala_ode_event_hook_binding_node {
    const hala_ode_system_t* sys;
    hala_ode_event_hook_t*   hooks;
    int32_t                  n_hooks;
    struct hala_ode_event_hook_binding_node* next;
} hala_ode_event_hook_binding_node_t;

static hala_ode_event_hook_binding_node_t* s_event_hook_bindings = NULL;

static double s_disabled_event_noop(double t, const double* y, int64_t n, void* ctx) {
    (void)t;
    (void)y;
    (void)n;
    (void)ctx;
    return 1.0;
}

static hala_ode_event_hook_binding_node_t* s_find_binding_node(
    const hala_ode_system_t*             sys,
    hala_ode_event_hook_binding_node_t** prev_out) {
    hala_ode_event_hook_binding_node_t* prev = NULL;
    hala_ode_event_hook_binding_node_t* node = s_event_hook_bindings;

    while (node) {
        if (node->sys == sys) {
            if (prev_out) *prev_out = prev;
            return node;
        }
        prev = node;
        node = node->next;
    }

    if (prev_out) *prev_out = prev;
    return NULL;
}

static void s_remove_binding_node(
    hala_ode_event_hook_binding_node_t* prev,
    hala_ode_event_hook_binding_node_t* node) {
    if (!node) return;

    if (prev) {
        prev->next = node->next;
    } else {
        s_event_hook_bindings = node->next;
    }

    hala_free(node->hooks);
    hala_free(node);
}
/*
 * The shared stepper-asset and system-object export surface is owned by
 * csrc/ode/ode_system.c. Keep only the event-hook and error-control helpers in
 * this numeric companion so the unified hala_c link does not collide on
 * duplicate exports.
 */

HALA_EXPORT hala_status_t hala_ode_event_hook_init(
    hala_ode_event_hook_t*   hook,
    const char*              name,
    hala_ode_event_fn        evaluate,
    hala_ode_event_action_fn on_trigger,
    void*                    user_ctx,
    int32_t                  direction,
    bool                     terminal) {
    if (!hook) return HALA_ERR_NULL_PTR;
    if (!evaluate) return HALA_ERR_INVALID_ARG;
    if (direction < -1 || direction > 1) return HALA_ERR_INVALID_ARG;

    memset(hook, 0, sizeof(*hook));
    hook->evaluate = evaluate;
    hook->on_trigger = on_trigger;
    hook->user_ctx = user_ctx;
    hook->direction = direction;
    hook->terminal = terminal;
    hook->enabled = true;
    s_copy_name(hook->name, sizeof(hook->name), name);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_event_hook_fire(
    const hala_ode_event_hook_t*   hook,
    const hala_ode_event_record_t* record,
    int64_t                        n_vars) {
    int64_t safe_n_vars;

    if (!hook || !record) return HALA_ERR_NULL_PTR;
    if (!hook->enabled || !hook->on_trigger) return HALA_OK;

    safe_n_vars = record->captured_n_vars;
    if (safe_n_vars <= 0 || safe_n_vars > HALA_ODE_EVENT_SNAP_DIM) {
        safe_n_vars = n_vars;
        if (safe_n_vars > HALA_ODE_EVENT_SNAP_DIM) {
            safe_n_vars = HALA_ODE_EVENT_SNAP_DIM;
        }
    }
    if (safe_n_vars < 0) return HALA_ERR_INVALID_ARG;

    return hook->on_trigger(record, safe_n_vars, hook->user_ctx);
}

HALA_EXPORT hala_status_t hala_ode_system_bind_event_hooks(
    hala_ode_system_t*           sys,
    const hala_ode_event_hook_t* hooks,
    int32_t                      n_hooks) {
    hala_ode_event_hook_binding_node_t* node;
    hala_ode_event_hook_t* hook_copy;

    if (!sys) return HALA_ERR_NULL_PTR;
    if (n_hooks < 0 || n_hooks > HALA_ODE_MAX_EVENTS) return HALA_ERR_INVALID_ARG;
    if (n_hooks > 0 && !hooks) return HALA_ERR_NULL_PTR;

    hala_ode_system_clear_bound_event_hooks(sys);
    hala_free(sys->events);
    sys->events = (hala_ode_event_fn*)0;
    sys->n_events = 0;

    if (n_hooks == 0) return HALA_OK;

    hook_copy = (hala_ode_event_hook_t*)hala_alloc((size_t)n_hooks * sizeof(*hook_copy));
    node = (hala_ode_event_hook_binding_node_t*)hala_calloc(1u, sizeof(*node));
    sys->events = (hala_ode_event_fn*)hala_alloc((size_t)n_hooks * sizeof(hala_ode_event_fn));
    if (!hook_copy || !node || !sys->events) {
        hala_free(hook_copy);
        hala_free(node);
        hala_free(sys->events);
        sys->events = (hala_ode_event_fn*)0;
        return HALA_ERR_ALLOC;
    }

    memcpy(hook_copy, hooks, (size_t)n_hooks * sizeof(*hook_copy));
    node->sys = sys;
    node->hooks = hook_copy;
    node->n_hooks = n_hooks;
    node->next = s_event_hook_bindings;
    s_event_hook_bindings = node;

    for (int32_t i = 0; i < n_hooks; i++) {
        if (!hooks[i].evaluate) {
            hala_ode_system_clear_bound_event_hooks(sys);
            hala_free(sys->events);
            sys->events = (hala_ode_event_fn*)0;
            return HALA_ERR_INVALID_ARG;
        }
        sys->events[i] = hooks[i].enabled ? hooks[i].evaluate : s_disabled_event_noop;
    }

    sys->n_events = n_hooks;
    return HALA_OK;
}

HALA_EXPORT void hala_ode_system_clear_bound_event_hooks(
    hala_ode_system_t* sys) {
    hala_ode_event_hook_binding_node_t* prev = NULL;
    hala_ode_event_hook_binding_node_t* node;

    if (!sys) return;

    node = s_find_binding_node(sys, &prev);
    if (!node) return;
    s_remove_binding_node(prev, node);
}

HALA_EXPORT const hala_ode_event_hook_t* hala_ode_system_bound_event_hooks(
    const hala_ode_system_t* sys,
    int32_t*                 n_hooks) {
    hala_ode_event_hook_binding_node_t* node;

    if (n_hooks) *n_hooks = 0;
    if (!sys) return NULL;

    node = s_find_binding_node(sys, NULL);
    if (!node) return NULL;

    if (n_hooks) *n_hooks = node->n_hooks;
    return node->hooks;
}

HALA_EXPORT hala_status_t hala_ode_system_fire_bound_event_hooks(
    const hala_ode_system_t*       sys,
    const hala_ode_event_record_t* records,
    int32_t                        n_records,
    int64_t                        n_vars) {
    const hala_ode_event_hook_t* hooks;
    int32_t n_hooks = 0;

    if (!sys) return HALA_ERR_NULL_PTR;
    if (n_records < 0) return HALA_ERR_INVALID_ARG;
    if (n_records > 0 && !records) return HALA_ERR_NULL_PTR;
    if (n_vars <= 0) return HALA_ERR_INVALID_ARG;

    hooks = hala_ode_system_bound_event_hooks(sys, &n_hooks);
    if (!hooks || n_hooks <= 0 || n_records == 0) return HALA_OK;

    for (int32_t i = 0; i < n_records; i++) {
        int32_t event_idx = records[i].event_idx;
        hala_status_t status;

        if (event_idx < 0 || event_idx >= n_hooks) continue;
        status = hala_ode_event_hook_fire(&hooks[event_idx], &records[i], n_vars);
        if (status != HALA_OK) return status;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_event_hooks_apply_config(
    const hala_ode_event_hook_t* hooks,
    int32_t                      n_hooks,
    hala_ode_config_t*           cfg) {
    if (!cfg) return HALA_ERR_NULL_PTR;
    if (n_hooks < 0 || n_hooks > HALA_ODE_MAX_EVENTS) return HALA_ERR_INVALID_ARG;
    if (n_hooks > 0 && !hooks) return HALA_ERR_NULL_PTR;

    for (int32_t i = 0; i < HALA_ODE_MAX_EVENTS; i++) {
        cfg->event_terminal[i] = false;
        cfg->event_direction[i] = 0;
    }

    for (int32_t i = 0; i < n_hooks; i++) {
        if (hooks[i].direction < -1 || hooks[i].direction > 1) return HALA_ERR_INVALID_ARG;
        if (!hooks[i].enabled) continue;
        cfg->event_terminal[i] = hooks[i].terminal;
        cfg->event_direction[i] = hooks[i].direction;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ode_error_control_init(
    hala_ode_error_control_record_t* rec,
    const hala_ode_config_t*         cfg,
    int64_t                          n_vars) {
    if (!rec || !cfg) return HALA_ERR_NULL_PTR;
    if (n_vars <= 0) return HALA_ERR_INVALID_ARG;
    if (cfg->rtol < 0.0 || cfg->atol < 0.0) return HALA_ERR_INVALID_ARG;

    memset(rec, 0, sizeof(*rec));
    rec->n_vars = n_vars;
    rec->rtol = cfg->rtol;
    rec->atol = cfg->atol;
    rec->rtol_vec = (const double*)cfg->rtol_vec;
    rec->atol_vec = (const double*)cfg->atol_vec;
    rec->worst_component_index = -1;
    rec->safety = 0.9;
    return HALA_OK;
}

HALA_EXPORT double hala_ode_error_control_norm(
    hala_ode_error_control_record_t* rec,
    const double*                    y_curr,
    const double*                    y_next,
    const double*                    err) {
    if (!rec || !y_curr || !y_next || !err || rec->n_vars <= 0) return HUGE_VAL;

    double sum_sq = 0.0;
    rec->worst_component_ratio = 0.0;
    rec->worst_component_index = -1;

    for (int64_t i = 0; i < rec->n_vars; i++) {
        double rtol_i = rec->rtol_vec ? rec->rtol_vec[i] : rec->rtol;
        double atol_i = rec->atol_vec ? rec->atol_vec[i] : rec->atol;
        double scale = atol_i + rtol_i * s_fmax(s_fabs(y_curr[i]), s_fabs(y_next[i]));
        double ratio;

        if (scale <= 0.0) scale = 1.0;
        ratio = s_fabs(err[i]) / scale;
        sum_sq += ratio * ratio;

        if (ratio > rec->worst_component_ratio) {
            rec->worst_component_ratio = ratio;
            rec->worst_component_index = i;
        }
    }

    rec->last_error_norm = sqrt(sum_sq / (double)rec->n_vars);
    return rec->last_error_norm;
}

HALA_EXPORT double hala_ode_error_control_suggest_step(
    hala_ode_error_control_record_t* rec,
    int32_t                          method_order,
    double                           h_current,
    bool                             accepted) {
    double factor;

    if (!rec || method_order < 1 || h_current <= 0.0) return 0.0;

    if (rec->last_error_norm <= 0.0) {
        factor = 5.0;
    } else {
        double exponent = -1.0 / ((double)method_order + 1.0);
        factor = rec->safety * pow(rec->last_error_norm, exponent);
    }

    factor = s_clamp(factor, 0.2, 5.0);
    if (!accepted && factor > 1.0) factor = 1.0;

    rec->last_step = h_current;
    rec->proposed_step = h_current * factor;
    return rec->proposed_step;
}

HALA_EXPORT void hala_ode_error_control_accept(
    hala_ode_error_control_record_t* rec,
    double                           h_next) {
    if (!rec) return;
    rec->accepted_steps++;
    rec->last_step = h_next;
    rec->proposed_step = h_next;
}

HALA_EXPORT void hala_ode_error_control_reject(
    hala_ode_error_control_record_t* rec,
    double                           h_next) {
    if (!rec) return;
    rec->rejected_steps++;
    rec->proposed_step = h_next;
}
