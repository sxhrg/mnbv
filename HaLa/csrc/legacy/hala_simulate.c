/******************************************************************************
 * hala_simulate.c
 *
 * Comprehensive simulation library for the HaLa scientific computing project.
 * Pure C, no external dependencies beyond math.h / stdlib.h / string.h.
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ========================================================================== */
/*  LIMITS AND CONSTANTS                                                      */
/* ========================================================================== */

#define HALA_SIM_MAX_EVENTS      4096
#define HALA_SIM_MAX_COLLECTORS  32
#define HALA_SIM_MAX_VALUES      100000
#define HALA_SIM_MAX_QUEUE       1024
#define HALA_SIM_MAX_PLACES      64
#define HALA_SIM_MAX_TRANSITIONS 64
#define HALA_SIM_MAX_ARCS        128
#define HALA_SIM_MAX_STATES_SM   64
#define HALA_SIM_MAX_TRANS_SM    128
#define HALA_SIM_MAX_HISTORY     10000
#define HALA_SIM_MAX_BLOCKS      64
#define HALA_SIM_MAX_CONNECTIONS 128
#define HALA_SIM_MAX_PORTS       8
#define HALA_SIM_MAX_SIGNALS     256
#define HALA_SIM_MAX_SAMPLES     100000
#define HALA_SIM_MAX_DIM         25
#define HALA_SIM_MAX_ODE_DIM     64
#define HALA_SIM_MAX_STEPS       1000000
#define HALA_SIM_MAX_COMPONENTS  32
#define HALA_SIM_MAX_NODES       64
#define HALA_SIM_MAX_NODE_PORTS  16
#define HALA_SIM_MAX_GRID        128
#define HALA_SIM_EPS             1e-12

/* ========================================================================== */
/*  INTERNAL RNG (xorshift64)                                                 */
/* ========================================================================== */

static unsigned long long hala_sim_rng_state = 88172645463325252ULL;

void hala_sim_seed(unsigned long long s) {
    if (s == 0) s = 88172645463325252ULL;
    hala_sim_rng_state = s;
}

static unsigned long long hala_sim_xorshift64(void) {
    unsigned long long x = hala_sim_rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    hala_sim_rng_state = x;
    return x;
}

static double hala_sim_rand_uniform(void) {
    return (hala_sim_xorshift64() >> 11) * (1.0 / 9007199254740992.0);
}

static double hala_sim_rand_exponential(double rate) {
    double u = hala_sim_rand_uniform();
    if (u < 1e-300) u = 1e-300;
    return -log(u) / rate;
}

static double hala_sim_rand_normal(void) {
    double u1 = hala_sim_rand_uniform();
    double u2 = hala_sim_rand_uniform();
    if (u1 < 1e-300) u1 = 1e-300;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static double hala_sim_rand_normal_params(double mean, double std) {
    return mean + std * hala_sim_rand_normal();
}

static double hala_sim_rand_uniform_range(double lo, double hi) {
    return lo + (hi - lo) * hala_sim_rand_uniform();
}

static int hala_sim_rand_int(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + (int)(hala_sim_rand_uniform() * (hi - lo));
}

/* ========================================================================== */
/*  STATISTICAL COLLECTOR (Welford's algorithm)                               */
/* ========================================================================== */

typedef struct {
    char name[64];
    int n;
    double mean;
    double M2;
    double min_val;
    double max_val;
    double values[HALA_SIM_MAX_VALUES];
    int store_values;
} HalaSimStatCollector;

void hala_sim_stat_init(HalaSimStatCollector *sc, const char *name, int store) {
    memset(sc, 0, sizeof(*sc));
    if (name) strncpy(sc->name, name, 63);
    sc->min_val = 1e308;
    sc->max_val = -1e308;
    sc->store_values = store;
}

void hala_sim_stat_record(HalaSimStatCollector *sc, double x) {
    sc->n++;
    double delta = x - sc->mean;
    sc->mean += delta / sc->n;
    double delta2 = x - sc->mean;
    sc->M2 += delta * delta2;
    if (x < sc->min_val) sc->min_val = x;
    if (x > sc->max_val) sc->max_val = x;
    if (sc->store_values && sc->n <= HALA_SIM_MAX_VALUES) {
        sc->values[sc->n - 1] = x;
    }
}

double hala_sim_stat_mean(const HalaSimStatCollector *sc) {
    return sc->n > 0 ? sc->mean : 0.0;
}

double hala_sim_stat_variance(const HalaSimStatCollector *sc) {
    if (sc->n < 2) return 0.0;
    return sc->M2 / (sc->n - 1);
}

double hala_sim_stat_std(const HalaSimStatCollector *sc) {
    return sqrt(hala_sim_stat_variance(sc));
}

double hala_sim_stat_min(const HalaSimStatCollector *sc) {
    return sc->n > 0 ? sc->min_val : 0.0;
}

double hala_sim_stat_max(const HalaSimStatCollector *sc) {
    return sc->n > 0 ? sc->max_val : 0.0;
}

void hala_sim_stat_confidence_interval(const HalaSimStatCollector *sc,
                                       double confidence,
                                       double *lower, double *upper) {
    if (sc->n < 2) { *lower = sc->mean; *upper = sc->mean; return; }
    double z;
    if (fabs(confidence - 0.90) < 0.001) z = 1.645;
    else if (fabs(confidence - 0.95) < 0.001) z = 1.960;
    else if (fabs(confidence - 0.99) < 0.001) z = 2.576;
    else {
        double p = (1.0 + confidence) / 2.0;
        double t = sqrt(-2.0 * log(1.0 - p));
        z = t - (2.515517 + 0.802853*t + 0.010328*t*t) /
                (1.0 + 1.432788*t + 0.189269*t*t + 0.001308*t*t*t);
    }
    double se = hala_sim_stat_std(sc) / sqrt((double)sc->n);
    *lower = sc->mean - z * se;
    *upper = sc->mean + z * se;
}

void hala_sim_stat_reset(HalaSimStatCollector *sc) {
    char name[64]; int store = sc->store_values;
    strncpy(name, sc->name, 63); name[63] = '\0';
    hala_sim_stat_init(sc, name, store);
}

/* ========================================================================== */
/*  DISCRETE-EVENT SIMULATION ENGINE                                          */
/* ========================================================================== */

typedef void (*HalaSimEventHandler)(void *ctx, double time, int event_type, void *data);

typedef struct {
    double time;
    int event_type;
    void *data;
    int priority;
} HalaSimEvent;

typedef struct {
    HalaSimEvent events[HALA_SIM_MAX_EVENTS];
    int n_events;
    double current_time;
    double end_time;
    int running;
    HalaSimEventHandler handler;
    void *handler_ctx;
    HalaSimStatCollector collectors[HALA_SIM_MAX_COLLECTORS];
    int n_collectors;
} HalaSimDES;

void hala_sim_des_init(HalaSimDES *des, double end_time,
                       HalaSimEventHandler handler, void *ctx) {
    memset(des, 0, sizeof(*des));
    des->end_time = end_time;
    des->handler = handler;
    des->handler_ctx = ctx;
}

static void hala_sim_des_heap_up(HalaSimDES *des, int i) {
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (des->events[parent].time > des->events[i].time ||
            (des->events[parent].time == des->events[i].time &&
             des->events[parent].priority > des->events[i].priority)) {
            HalaSimEvent tmp = des->events[parent];
            des->events[parent] = des->events[i];
            des->events[i] = tmp;
            i = parent;
        } else break;
    }
}

static void hala_sim_des_heap_down(HalaSimDES *des, int i) {
    int n = des->n_events;
    while (1) {
        int smallest = i, left = 2*i+1, right = 2*i+2;
        if (left < n && (des->events[left].time < des->events[smallest].time ||
            (des->events[left].time == des->events[smallest].time &&
             des->events[left].priority < des->events[smallest].priority)))
            smallest = left;
        if (right < n && (des->events[right].time < des->events[smallest].time ||
            (des->events[right].time == des->events[smallest].time &&
             des->events[right].priority < des->events[smallest].priority)))
            smallest = right;
        if (smallest != i) {
            HalaSimEvent tmp = des->events[smallest];
            des->events[smallest] = des->events[i];
            des->events[i] = tmp;
            i = smallest;
        } else break;
    }
}

int hala_sim_des_schedule(HalaSimDES *des, double time, int event_type,
                          void *data, int priority) {
    if (des->n_events >= HALA_SIM_MAX_EVENTS) return -1;
    if (time < des->current_time) return -1;
    int i = des->n_events++;
    des->events[i].time = time;
    des->events[i].event_type = event_type;
    des->events[i].data = data;
    des->events[i].priority = priority;
    hala_sim_des_heap_up(des, i);
    return 0;
}

int hala_sim_des_run(HalaSimDES *des) {
    des->running = 1;
    int processed = 0;
    while (des->n_events > 0 && des->running) {
        HalaSimEvent ev = des->events[0];
        if (ev.time > des->end_time) break;
        des->events[0] = des->events[--des->n_events];
        if (des->n_events > 0) hala_sim_des_heap_down(des, 0);
        des->current_time = ev.time;
        if (des->handler) des->handler(des->handler_ctx, ev.time, ev.event_type, ev.data);
        processed++;
    }
    des->running = 0;
    return processed;
}

void hala_sim_des_stop(HalaSimDES *des) { des->running = 0; }
double hala_sim_des_now(const HalaSimDES *des) { return des->current_time; }

/* ========================================================================== */
/*  RESOURCE (for queuing models)                                             */
/* ========================================================================== */

typedef struct {
    char name[64];
    int capacity;
    int in_use;
    int queue_len;
    double queue_times[HALA_SIM_MAX_QUEUE];
    HalaSimStatCollector wait_stat;
    HalaSimStatCollector util_stat;
} HalaSimResource;

void hala_sim_resource_init(HalaSimResource *r, const char *name, int capacity) {
    memset(r, 0, sizeof(*r));
    if (name) strncpy(r->name, name, 63);
    r->capacity = capacity;
    hala_sim_stat_init(&r->wait_stat, "wait", 0);
    hala_sim_stat_init(&r->util_stat, "util", 0);
}

int hala_sim_resource_request(HalaSimResource *r, double now) {
    if (r->in_use < r->capacity) {
        r->in_use++;
        hala_sim_stat_record(&r->wait_stat, 0.0);
        return 1;
    }
    if (r->queue_len < HALA_SIM_MAX_QUEUE) {
        r->queue_times[r->queue_len++] = now;
    }
    return 0;
}

double hala_sim_resource_release(HalaSimResource *r, double now) {
    if (r->in_use > 0) r->in_use--;
    hala_sim_stat_record(&r->util_stat, (double)r->in_use / r->capacity);
    if (r->queue_len > 0) {
        double wait = now - r->queue_times[0];
        hala_sim_stat_record(&r->wait_stat, wait);
        for (int i = 1; i < r->queue_len; i++)
            r->queue_times[i-1] = r->queue_times[i];
        r->queue_len--;
        r->in_use++;
        return wait;
    }
    return 0.0;
}

/* ========================================================================== */
/*  M/M/1 QUEUE SIMULATION                                                   */
/* ========================================================================== */

typedef struct {
    double arrival_rate;
    double service_rate;
    double avg_wait;
    double avg_queue_len;
    double utilization;
    int total_served;
} HalaSimMM1Result;

void hala_sim_mm1(double arrival_rate, double service_rate,
                  double sim_time, HalaSimMM1Result *result) {
    memset(result, 0, sizeof(*result));
    result->arrival_rate = arrival_rate;
    result->service_rate = service_rate;

    double t = 0.0, next_arrival = hala_sim_rand_exponential(arrival_rate);
    double server_free_at = 0.0;
    double total_wait = 0.0, total_queue = 0.0;
    int n_served = 0, queue_len = 0;
    double last_event = 0.0;

    while (t < sim_time) {
        t = next_arrival;
        if (t >= sim_time) break;
        next_arrival = t + hala_sim_rand_exponential(arrival_rate);
        double wait = 0.0;
        if (server_free_at > t) {
            wait = server_free_at - t;
            queue_len++;
        }
        total_wait += wait;
        double service = hala_sim_rand_exponential(service_rate);
        double start = t + wait;
        server_free_at = start + service;
        total_queue += queue_len * (t - last_event);
        last_event = t;
        if (queue_len > 0) queue_len--;
        n_served++;
    }
    result->total_served = n_served;
    result->avg_wait = n_served > 0 ? total_wait / n_served : 0.0;
    result->avg_queue_len = sim_time > 0 ? total_queue / sim_time : 0.0;
    result->utilization = arrival_rate / service_rate;
}

/* ========================================================================== */
/*  M/M/c QUEUE SIMULATION                                                   */
/* ========================================================================== */

typedef struct {
    double arrival_rate;
    double service_rate;
    int servers;
    double avg_wait;
    double avg_system_time;
    double utilization;
    int total_served;
} HalaSimMMcResult;

void hala_sim_mmc(double arrival_rate, double service_rate, int c,
                  double sim_time, HalaSimMMcResult *result) {
    memset(result, 0, sizeof(*result));
    result->arrival_rate = arrival_rate;
    result->service_rate = service_rate;
    result->servers = c;

    double *server_free = (double *)calloc(c, sizeof(double));
    if (!server_free) return;

    double t = 0.0, total_wait = 0.0, total_system = 0.0;
    int n_served = 0;

    while (t < sim_time) {
        t += hala_sim_rand_exponential(arrival_rate);
        if (t >= sim_time) break;
        int best = 0;
        for (int i = 1; i < c; i++)
            if (server_free[i] < server_free[best]) best = i;
        double wait = server_free[best] > t ? server_free[best] - t : 0.0;
        double service = hala_sim_rand_exponential(service_rate);
        server_free[best] = t + wait + service;
        total_wait += wait;
        total_system += wait + service;
        n_served++;
    }
    free(server_free);
    result->total_served = n_served;
    result->avg_wait = n_served > 0 ? total_wait / n_served : 0.0;
    result->avg_system_time = n_served > 0 ? total_system / n_served : 0.0;
    result->utilization = arrival_rate / (c * service_rate);
}

/* ========================================================================== */
/*  PETRI NET                                                                 */
/* ========================================================================== */

typedef enum { HALA_PETRI_INPUT, HALA_PETRI_OUTPUT, HALA_PETRI_INHIBITOR } HalaPetriArcType;

typedef struct {
    int from, to, weight;
    HalaPetriArcType type;
} HalaPetriArc;

typedef struct {
    int tokens[HALA_SIM_MAX_PLACES];
    int n_places;
    int n_transitions;
    HalaPetriArc arcs[HALA_SIM_MAX_ARCS];
    int n_arcs;
    int history[HALA_SIM_MAX_HISTORY];
    int history_len;
} HalaPetriNet;

void hala_sim_petri_init(HalaPetriNet *pn, int n_places, int n_transitions) {
    memset(pn, 0, sizeof(*pn));
    pn->n_places = n_places < HALA_SIM_MAX_PLACES ? n_places : HALA_SIM_MAX_PLACES;
    pn->n_transitions = n_transitions < HALA_SIM_MAX_TRANSITIONS ? n_transitions : HALA_SIM_MAX_TRANSITIONS;
}

void hala_sim_petri_set_tokens(HalaPetriNet *pn, int place, int tokens) {
    if (place >= 0 && place < pn->n_places) pn->tokens[place] = tokens;
}

int hala_sim_petri_add_arc(HalaPetriNet *pn, int from, int to, int weight, HalaPetriArcType type) {
    if (pn->n_arcs >= HALA_SIM_MAX_ARCS) return -1;
    pn->arcs[pn->n_arcs].from = from;
    pn->arcs[pn->n_arcs].to = to;
    pn->arcs[pn->n_arcs].weight = weight;
    pn->arcs[pn->n_arcs].type = type;
    pn->n_arcs++;
    return 0;
}

static int hala_sim_petri_enabled(const HalaPetriNet *pn, int trans) {
    for (int i = 0; i < pn->n_arcs; i++) {
        const HalaPetriArc *a = &pn->arcs[i];
        if (a->type == HALA_PETRI_INPUT && a->to == trans) {
            if (pn->tokens[a->from] < a->weight) return 0;
        }
        if (a->type == HALA_PETRI_INHIBITOR && a->to == trans) {
            if (pn->tokens[a->from] >= a->weight) return 0;
        }
    }
    return 1;
}

int hala_sim_petri_fire(HalaPetriNet *pn, int trans) {
    if (!hala_sim_petri_enabled(pn, trans)) return 0;
    for (int i = 0; i < pn->n_arcs; i++) {
        HalaPetriArc *a = &pn->arcs[i];
        if (a->type == HALA_PETRI_INPUT && a->to == trans)
            pn->tokens[a->from] -= a->weight;
        if (a->type == HALA_PETRI_OUTPUT && a->from == trans)
            pn->tokens[a->to] += a->weight;
    }
    if (pn->history_len < HALA_SIM_MAX_HISTORY)
        pn->history[pn->history_len++] = trans;
    return 1;
}

int hala_sim_petri_step(HalaPetriNet *pn) {
    int enabled[HALA_SIM_MAX_TRANSITIONS], n_enabled = 0;
    for (int t = 0; t < pn->n_transitions; t++) {
        if (hala_sim_petri_enabled(pn, t)) enabled[n_enabled++] = t;
    }
    if (n_enabled == 0) return -1;
    int chosen = enabled[hala_sim_rand_int(0, n_enabled)];
    hala_sim_petri_fire(pn, chosen);
    return chosen;
}

int hala_sim_petri_run(HalaPetriNet *pn, int max_steps) {
    int steps = 0;
    while (steps < max_steps) {
        if (hala_sim_petri_step(pn) < 0) break;
        steps++;
    }
    return steps;
}

/* ========================================================================== */
/*  FINITE STATE MACHINE                                                      */
/* ========================================================================== */

typedef void (*HalaSimSMAction)(void *ctx, int from_state, int to_state, int event);
typedef int (*HalaSimSMGuard)(void *ctx, int from_state, int event);

typedef struct {
    int from_state, to_state, event;
    HalaSimSMAction action;
    HalaSimSMGuard guard;
} HalaSimSMTransition;

typedef struct {
    int current_state;
    int n_states;
    HalaSimSMTransition transitions[HALA_SIM_MAX_TRANS_SM];
    int n_transitions;
    int history[HALA_SIM_MAX_HISTORY];
    int history_len;
    void *ctx;
} HalaSimStateMachine;

void hala_sim_sm_init(HalaSimStateMachine *sm, int n_states, int initial, void *ctx) {
    memset(sm, 0, sizeof(*sm));
    sm->n_states = n_states;
    sm->current_state = initial;
    sm->ctx = ctx;
}

int hala_sim_sm_add_transition(HalaSimStateMachine *sm, int from, int to, int event,
                               HalaSimSMAction action, HalaSimSMGuard guard) {
    if (sm->n_transitions >= HALA_SIM_MAX_TRANS_SM) return -1;
    HalaSimSMTransition *t = &sm->transitions[sm->n_transitions++];
    t->from_state = from; t->to_state = to; t->event = event;
    t->action = action; t->guard = guard;
    return 0;
}

int hala_sim_sm_process(HalaSimStateMachine *sm, int event) {
    for (int i = 0; i < sm->n_transitions; i++) {
        HalaSimSMTransition *t = &sm->transitions[i];
        if (t->from_state == sm->current_state && t->event == event) {
            if (t->guard && !t->guard(sm->ctx, sm->current_state, event)) continue;
            int old = sm->current_state;
            sm->current_state = t->to_state;
            if (t->action) t->action(sm->ctx, old, t->to_state, event);
            if (sm->history_len < HALA_SIM_MAX_HISTORY)
                sm->history[sm->history_len++] = t->to_state;
            return t->to_state;
        }
    }
    return -1;
}

/* ========================================================================== */
/*  ODE SOLVERS                                                               */
/* ========================================================================== */

typedef void (*HalaSimODEFunc)(double t, const double *y, double *dydt,
                               int dim, void *params);

typedef struct {
    double t[HALA_SIM_MAX_STEPS];
    double y[HALA_SIM_MAX_STEPS][HALA_SIM_MAX_ODE_DIM];
    int n_steps;
    int dim;
} HalaSimODEResult;

void hala_sim_ode_euler(HalaSimODEFunc f, double t0, double tf, double dt,
                        const double *y0, int dim, void *params,
                        HalaSimODEResult *result) {
    result->dim = dim;
    result->n_steps = 0;
    double t = t0;
    double y[HALA_SIM_MAX_ODE_DIM], dydt[HALA_SIM_MAX_ODE_DIM];
    memcpy(y, y0, dim * sizeof(double));

    while (t <= tf + HALA_SIM_EPS && result->n_steps < HALA_SIM_MAX_STEPS) {
        result->t[result->n_steps] = t;
        memcpy(result->y[result->n_steps], y, dim * sizeof(double));
        result->n_steps++;
        f(t, y, dydt, dim, params);
        for (int i = 0; i < dim; i++) y[i] += dt * dydt[i];
        t += dt;
    }
}

void hala_sim_ode_rk4(HalaSimODEFunc f, double t0, double tf, double dt,
                      const double *y0, int dim, void *params,
                      HalaSimODEResult *result) {
    result->dim = dim;
    result->n_steps = 0;
    double t = t0;
    double y[HALA_SIM_MAX_ODE_DIM];
    double k1[HALA_SIM_MAX_ODE_DIM], k2[HALA_SIM_MAX_ODE_DIM];
    double k3[HALA_SIM_MAX_ODE_DIM], k4[HALA_SIM_MAX_ODE_DIM];
    double tmp[HALA_SIM_MAX_ODE_DIM];
    memcpy(y, y0, dim * sizeof(double));

    while (t <= tf + HALA_SIM_EPS && result->n_steps < HALA_SIM_MAX_STEPS) {
        result->t[result->n_steps] = t;
        memcpy(result->y[result->n_steps], y, dim * sizeof(double));
        result->n_steps++;

        f(t, y, k1, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + 0.5*dt*k1[i];
        f(t + 0.5*dt, tmp, k2, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + 0.5*dt*k2[i];
        f(t + 0.5*dt, tmp, k3, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + dt*k3[i];
        f(t + dt, tmp, k4, dim, params);

        for (int i = 0; i < dim; i++)
            y[i] += dt * (k1[i] + 2.0*k2[i] + 2.0*k3[i] + k4[i]) / 6.0;
        t += dt;
    }
}

/* RK45 Dormand-Prince adaptive step */
void hala_sim_ode_rk45(HalaSimODEFunc f, double t0, double tf,
                       double dt_init, double atol, double rtol,
                       const double *y0, int dim, void *params,
                       HalaSimODEResult *result) {
    result->dim = dim;
    result->n_steps = 0;
    double t = t0, dt = dt_init;
    double y[HALA_SIM_MAX_ODE_DIM];
    double k1[HALA_SIM_MAX_ODE_DIM], k2[HALA_SIM_MAX_ODE_DIM];
    double k3[HALA_SIM_MAX_ODE_DIM], k4[HALA_SIM_MAX_ODE_DIM];
    double k5[HALA_SIM_MAX_ODE_DIM], k6[HALA_SIM_MAX_ODE_DIM];
    double y4[HALA_SIM_MAX_ODE_DIM], y5[HALA_SIM_MAX_ODE_DIM];
    double tmp[HALA_SIM_MAX_ODE_DIM];
    memcpy(y, y0, dim * sizeof(double));

    /* Dormand-Prince coefficients */
    static const double a2=1.0/5, a3=3.0/10, a4=4.0/5, a5=8.0/9;
    static const double b21=1.0/5;
    static const double b31=3.0/40, b32=9.0/40;
    static const double b41=44.0/45, b42=-56.0/15, b43=32.0/9;
    static const double b51=19372.0/6561, b52=-25360.0/2187, b53=64448.0/6561, b54=-212.0/729;
    static const double b61=9017.0/3168, b62=-355.0/33, b63=46732.0/5247, b64=49.0/176, b65=-5103.0/18656;
    static const double c1=35.0/384, c3=500.0/1113, c4=125.0/192, c5=-2187.0/6784, c6=11.0/84;
    static const double e1=71.0/57600, e3=-71.0/16695, e4=71.0/1920, e5=-17253.0/339200, e6=22.0/525, e7=-1.0/40;

    while (t < tf - HALA_SIM_EPS && result->n_steps < HALA_SIM_MAX_STEPS) {
        if (t + dt > tf) dt = tf - t;
        result->t[result->n_steps] = t;
        memcpy(result->y[result->n_steps], y, dim * sizeof(double));
        result->n_steps++;

        f(t, y, k1, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + dt*b21*k1[i];
        f(t+a2*dt, tmp, k2, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + dt*(b31*k1[i]+b32*k2[i]);
        f(t+a3*dt, tmp, k3, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + dt*(b41*k1[i]+b42*k2[i]+b43*k3[i]);
        f(t+a4*dt, tmp, k4, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + dt*(b51*k1[i]+b52*k2[i]+b53*k3[i]+b54*k4[i]);
        f(t+a5*dt, tmp, k5, dim, params);
        for (int i = 0; i < dim; i++) tmp[i] = y[i] + dt*(b61*k1[i]+b62*k2[i]+b63*k3[i]+b64*k4[i]+b65*k5[i]);
        f(t+dt, tmp, k6, dim, params);

        for (int i = 0; i < dim; i++)
            y5[i] = y[i] + dt*(c1*k1[i]+c3*k3[i]+c4*k4[i]+c5*k5[i]+c6*k6[i]);

        /* Error estimate */
        double err = 0.0;
        for (int i = 0; i < dim; i++) {
            double sc = atol + rtol * fabs(y5[i]);
            double ei = dt*(e1*k1[i]+e3*k3[i]+e4*k4[i]+e5*k5[i]+e6*k6[i]+e7*k6[i]);
            err += (ei/sc)*(ei/sc);
        }
        err = sqrt(err / dim);

        if (err <= 1.0) {
            t += dt;
            memcpy(y, y5, dim * sizeof(double));
            dt *= fmin(5.0, fmax(0.2, 0.9 * pow(err, -0.2)));
        } else {
            dt *= fmax(0.2, 0.9 * pow(err, -0.25));
        }
    }
    if (result->n_steps < HALA_SIM_MAX_STEPS) {
        result->t[result->n_steps] = t;
        memcpy(result->y[result->n_steps], y, dim * sizeof(double));
        result->n_steps++;
    }
}

/* ========================================================================== */
/*  MONTE CARLO INTEGRATION                                                   */
/* ========================================================================== */

typedef double (*HalaSimMCFunc)(const double *x, int dim, void *params);

typedef struct {
    double estimate;
    double variance;
    double std_error;
    int n_samples;
} HalaSimMCResult;

void hala_sim_mc_integrate(HalaSimMCFunc f, const double *lo, const double *hi,
                           int dim, int n_samples, void *params,
                           HalaSimMCResult *result) {
    double sum = 0.0, sum2 = 0.0;
    double volume = 1.0;
    double x[HALA_SIM_MAX_DIM];
    for (int d = 0; d < dim; d++) volume *= (hi[d] - lo[d]);

    for (int i = 0; i < n_samples; i++) {
        for (int d = 0; d < dim; d++)
            x[d] = hala_sim_rand_uniform_range(lo[d], hi[d]);
        double val = f(x, dim, params);
        sum += val;
        sum2 += val * val;
    }
    double mean = sum / n_samples;
    double var = (sum2 / n_samples - mean * mean) / (n_samples - 1);
    result->estimate = volume * mean;
    result->variance = volume * volume * var;
    result->std_error = volume * sqrt(var);
    result->n_samples = n_samples;
}

/* Importance sampling */
typedef double (*HalaSimMCProposal)(double *x, int dim, void *params);

void hala_sim_mc_importance(HalaSimMCFunc f, HalaSimMCProposal proposal,
                            int dim, int n_samples, void *params,
                            HalaSimMCResult *result) {
    double sum = 0.0, sum2 = 0.0;
    double x[HALA_SIM_MAX_DIM];
    for (int i = 0; i < n_samples; i++) {
        double q = proposal(x, dim, params);
        if (q > HALA_SIM_EPS) {
            double val = f(x, dim, params) / q;
            sum += val;
            sum2 += val * val;
        }
    }
    double mean = sum / n_samples;
    double var = (sum2 / n_samples - mean * mean) / (n_samples - 1);
    result->estimate = mean;
    result->variance = var;
    result->std_error = sqrt(var);
    result->n_samples = n_samples;
}

/* Stratified sampling */
void hala_sim_mc_stratified(HalaSimMCFunc f, const double *lo, const double *hi,
                            int dim, int strata_per_dim, void *params,
                            HalaSimMCResult *result) {
    if (dim > HALA_SIM_MAX_DIM) return;
    double volume = 1.0;
    for (int d = 0; d < dim; d++) volume *= (hi[d] - lo[d]);

    int total_strata = 1;
    for (int d = 0; d < dim; d++) total_strata *= strata_per_dim;

    double sum = 0.0, sum2 = 0.0;
    double x[HALA_SIM_MAX_DIM];
    int idx[HALA_SIM_MAX_DIM];

    for (int s = 0; s < total_strata; s++) {
        int tmp = s;
        for (int d = dim - 1; d >= 0; d--) {
            idx[d] = tmp % strata_per_dim;
            tmp /= strata_per_dim;
        }
        for (int d = 0; d < dim; d++) {
            double cell_lo = lo[d] + (hi[d]-lo[d]) * idx[d] / strata_per_dim;
            double cell_hi = lo[d] + (hi[d]-lo[d]) * (idx[d]+1) / strata_per_dim;
            x[d] = hala_sim_rand_uniform_range(cell_lo, cell_hi);
        }
        double val = f(x, dim, params);
        sum += val;
        sum2 += val * val;
    }
    double mean = sum / total_strata;
    double var = (sum2 / total_strata - mean*mean) / (total_strata - 1);
    result->estimate = volume * mean;
    result->variance = volume * volume * var;
    result->std_error = volume * sqrt(fmax(0.0, var));
    result->n_samples = total_strata;
}

/* Latin Hypercube Sampling */
void hala_sim_mc_latin_hypercube(HalaSimMCFunc f, const double *lo, const double *hi,
                                 int dim, int n_samples, void *params,
                                 HalaSimMCResult *result) {
    double sum = 0.0, sum2 = 0.0;
    double x[HALA_SIM_MAX_DIM];
    int *perm = (int *)malloc(n_samples * dim * sizeof(int));
    if (!perm) return;

    for (int d = 0; d < dim; d++) {
        for (int i = 0; i < n_samples; i++) perm[d*n_samples + i] = i;
        /* Fisher-Yates shuffle */
        for (int i = n_samples - 1; i > 0; i--) {
            int j = hala_sim_rand_int(0, i + 1);
            int tmp = perm[d*n_samples + i];
            perm[d*n_samples + i] = perm[d*n_samples + j];
            perm[d*n_samples + j] = tmp;
        }
    }

    for (int i = 0; i < n_samples; i++) {
        for (int d = 0; d < dim; d++) {
            double u = (perm[d*n_samples + i] + hala_sim_rand_uniform()) / n_samples;
            x[d] = lo[d] + (hi[d] - lo[d]) * u;
        }
        double val = f(x, dim, params);
        sum += val;
        sum2 += val * val;
    }
    free(perm);

    double mean = sum / n_samples;
    double var = (sum2 / n_samples - mean*mean) / (n_samples - 1);
    double volume = 1.0;
    for (int d = 0; d < dim; d++) volume *= (hi[d] - lo[d]);
    result->estimate = volume * mean;
    result->variance = volume * volume * var;
    result->std_error = volume * sqrt(fmax(0.0, var));
    result->n_samples = n_samples;
}

/* Halton quasi-random sequence */
static double hala_sim_halton(int index, int base) {
    double result = 0.0, f = 1.0 / base;
    int i = index;
    while (i > 0) {
        result += f * (i % base);
        i /= base;
        f /= base;
    }
    return result;
}

void hala_sim_mc_quasi_halton(HalaSimMCFunc f, const double *lo, const double *hi,
                              int dim, int n_samples, void *params,
                              HalaSimMCResult *result) {
    static const int primes[] = {2,3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71,73,79,83,89,97};
    if (dim > HALA_SIM_MAX_DIM) return;
    double sum = 0.0, sum2 = 0.0;
    double x[HALA_SIM_MAX_DIM];
    double volume = 1.0;
    for (int d = 0; d < dim; d++) volume *= (hi[d] - lo[d]);

    for (int i = 1; i <= n_samples; i++) {
        for (int d = 0; d < dim; d++)
            x[d] = lo[d] + (hi[d] - lo[d]) * hala_sim_halton(i, primes[d]);
        double val = f(x, dim, params);
        sum += val;
        sum2 += val * val;
    }
    double mean = sum / n_samples;
    double var = (sum2 / n_samples - mean*mean) / (n_samples - 1);
    result->estimate = volume * mean;
    result->variance = volume * volume * var;
    result->std_error = volume * sqrt(fmax(0.0, var));
    result->n_samples = n_samples;
}

/* ========================================================================== */
/*  MCMC: METROPOLIS-HASTINGS                                                 */
/* ========================================================================== */

typedef double (*HalaSimLogPDF)(const double *x, int dim, void *params);

typedef struct {
    double samples[HALA_SIM_MAX_SAMPLES][HALA_SIM_MAX_DIM];
    int n_samples;
    int dim;
    int accepted;
    int total;
    double acceptance_rate;
} HalaSimMCMCResult;

void hala_sim_mcmc_metropolis(HalaSimLogPDF log_pdf, const double *x0,
                              const double *proposal_std, int dim,
                              int n_samples, int burn_in, void *params,
                              HalaSimMCMCResult *result) {
    result->dim = dim;
    result->n_samples = 0;
    result->accepted = 0;
    result->total = 0;

    double x[HALA_SIM_MAX_DIM], xp[HALA_SIM_MAX_DIM];
    memcpy(x, x0, dim * sizeof(double));
    double log_px = log_pdf(x, dim, params);

    int total_iter = n_samples + burn_in;
    for (int i = 0; i < total_iter && result->n_samples < HALA_SIM_MAX_SAMPLES; i++) {
        for (int d = 0; d < dim; d++)
            xp[d] = x[d] + hala_sim_rand_normal() * proposal_std[d];
        double log_pxp = log_pdf(xp, dim, params);
        double log_alpha = log_pxp - log_px;
        result->total++;

        if (log_alpha >= 0.0 || log(hala_sim_rand_uniform()) < log_alpha) {
            memcpy(x, xp, dim * sizeof(double));
            log_px = log_pxp;
            result->accepted++;
        }
        if (i >= burn_in && result->n_samples < HALA_SIM_MAX_SAMPLES) {
            memcpy(result->samples[result->n_samples], x, dim * sizeof(double));
            result->n_samples++;
        }
    }
    result->acceptance_rate = result->total > 0 ?
        (double)result->accepted / result->total : 0.0;
}

/* ========================================================================== */
/*  SIMULATED ANNEALING                                                       */
/* ========================================================================== */

typedef double (*HalaSimSAEnergy)(const double *x, int dim, void *params);
typedef void (*HalaSimSANeighbor)(const double *x, double *xn, int dim,
                                  double temp, void *params);

typedef struct {
    double best_x[HALA_SIM_MAX_DIM];
    double best_energy;
    int dim;
    int iterations;
    double final_temp;
} HalaSimSAResult;

void hala_sim_sa(HalaSimSAEnergy energy, HalaSimSANeighbor neighbor,
                 const double *x0, int dim, double temp_init, double temp_min,
                 double cooling_rate, int max_iter, void *params,
                 HalaSimSAResult *result) {
    result->dim = dim;
    double x[HALA_SIM_MAX_DIM], xn[HALA_SIM_MAX_DIM];
    memcpy(x, x0, dim * sizeof(double));
    double ex = energy(x, dim, params);
    memcpy(result->best_x, x, dim * sizeof(double));
    result->best_energy = ex;

    double temp = temp_init;
    int iter = 0;
    while (temp > temp_min && iter < max_iter) {
        neighbor(x, xn, dim, temp, params);
        double exn = energy(xn, dim, params);
        double delta = exn - ex;
        if (delta < 0.0 || hala_sim_rand_uniform() < exp(-delta / temp)) {
            memcpy(x, xn, dim * sizeof(double));
            ex = exn;
            if (ex < result->best_energy) {
                memcpy(result->best_x, x, dim * sizeof(double));
                result->best_energy = ex;
            }
        }
        temp *= cooling_rate;
        iter++;
    }
    result->iterations = iter;
    result->final_temp = temp;
}

/* ========================================================================== */
/*  BOOTSTRAP & JACKKNIFE                                                     */
/* ========================================================================== */

typedef double (*HalaSimStatistic)(const double *data, int n, void *params);

typedef struct {
    double estimate;
    double bias;
    double std_error;
    double ci_lower;
    double ci_upper;
} HalaSimBootstrapResult;

void hala_sim_bootstrap(const double *data, int n, HalaSimStatistic stat_func,
                        int n_bootstrap, double confidence, void *params,
                        HalaSimBootstrapResult *result) {
    double original = stat_func(data, n, params);
    double *boot_stats = (double *)malloc(n_bootstrap * sizeof(double));
    double *resample = (double *)malloc(n * sizeof(double));
    if (!boot_stats || !resample) {
        free(boot_stats); free(resample); return;
    }

    double sum = 0.0;
    for (int b = 0; b < n_bootstrap; b++) {
        for (int i = 0; i < n; i++)
            resample[i] = data[hala_sim_rand_int(0, n)];
        boot_stats[b] = stat_func(resample, n, params);
        sum += boot_stats[b];
    }
    double mean = sum / n_bootstrap;
    double var = 0.0;
    for (int b = 0; b < n_bootstrap; b++)
        var += (boot_stats[b] - mean) * (boot_stats[b] - mean);
    var /= (n_bootstrap - 1);

    /* Sort for percentile CI */
    for (int i = 0; i < n_bootstrap - 1; i++)
        for (int j = i + 1; j < n_bootstrap; j++)
            if (boot_stats[j] < boot_stats[i]) {
                double tmp = boot_stats[i];
                boot_stats[i] = boot_stats[j];
                boot_stats[j] = tmp;
            }

    double alpha = (1.0 - confidence) / 2.0;
    int lo_idx = (int)(alpha * n_bootstrap);
    int hi_idx = (int)((1.0 - alpha) * n_bootstrap);
    if (hi_idx >= n_bootstrap) hi_idx = n_bootstrap - 1;

    result->estimate = original;
    result->bias = mean - original;
    result->std_error = sqrt(var);
    result->ci_lower = boot_stats[lo_idx];
    result->ci_upper = boot_stats[hi_idx];

    free(boot_stats);
    free(resample);
}

void hala_sim_jackknife(const double *data, int n, HalaSimStatistic stat_func,
                        void *params, double *estimate, double *bias,
                        double *std_error) {
    double original = stat_func(data, n, params);
    double *jack = (double *)malloc(n * sizeof(double));
    double *subset = (double *)malloc((n-1) * sizeof(double));
    if (!jack || !subset) { free(jack); free(subset); return; }

    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        int k = 0;
        for (int j = 0; j < n; j++)
            if (j != i) subset[k++] = data[j];
        jack[i] = stat_func(subset, n-1, params);
        sum += jack[i];
    }
    double mean = sum / n;
    double var = 0.0;
    for (int i = 0; i < n; i++)
        var += (jack[i] - mean) * (jack[i] - mean);
    var *= (n - 1.0) / n;

    *estimate = original;
    *bias = (n - 1.0) * (mean - original);
    *std_error = sqrt(var);

    free(jack);
    free(subset);
}

/* ========================================================================== */
/*  RANDOM WALKS                                                              */
/* ========================================================================== */

typedef struct {
    double positions[HALA_SIM_MAX_STEPS][3];
    int n_steps;
    int dim;
    double displacement;
    double msd; /* mean squared displacement */
} HalaSimRandomWalkResult;

void hala_sim_random_walk_1d(int n_steps, double step_size,
                             HalaSimRandomWalkResult *result) {
    result->dim = 1;
    result->n_steps = n_steps < HALA_SIM_MAX_STEPS ? n_steps : HALA_SIM_MAX_STEPS;
    double x = 0.0;
    for (int i = 0; i < result->n_steps; i++) {
        result->positions[i][0] = x;
        result->positions[i][1] = 0;
        result->positions[i][2] = 0;
        x += (hala_sim_rand_uniform() < 0.5 ? -1.0 : 1.0) * step_size;
    }
    result->displacement = fabs(x);
    result->msd = x * x;
}

void hala_sim_random_walk_2d(int n_steps, double step_size,
                             HalaSimRandomWalkResult *result) {
    result->dim = 2;
    result->n_steps = n_steps < HALA_SIM_MAX_STEPS ? n_steps : HALA_SIM_MAX_STEPS;
    double x = 0.0, y = 0.0;
    for (int i = 0; i < result->n_steps; i++) {
        result->positions[i][0] = x;
        result->positions[i][1] = y;
        result->positions[i][2] = 0;
        double angle = hala_sim_rand_uniform() * 2.0 * M_PI;
        x += step_size * cos(angle);
        y += step_size * sin(angle);
    }
    result->displacement = sqrt(x*x + y*y);
    result->msd = x*x + y*y;
}

void hala_sim_random_walk_3d(int n_steps, double step_size,
                             HalaSimRandomWalkResult *result) {
    result->dim = 3;
    result->n_steps = n_steps < HALA_SIM_MAX_STEPS ? n_steps : HALA_SIM_MAX_STEPS;
    double x = 0.0, y = 0.0, z = 0.0;
    for (int i = 0; i < result->n_steps; i++) {
        result->positions[i][0] = x;
        result->positions[i][1] = y;
        result->positions[i][2] = z;
        double theta = acos(1.0 - 2.0 * hala_sim_rand_uniform());
        double phi = 2.0 * M_PI * hala_sim_rand_uniform();
        x += step_size * sin(theta) * cos(phi);
        y += step_size * sin(theta) * sin(phi);
        z += step_size * cos(theta);
    }
    result->displacement = sqrt(x*x + y*y + z*z);
    result->msd = x*x + y*y + z*z;
}

/* Brownian motion */
void hala_sim_brownian_motion(double dt, double diffusion, int n_steps,
                              HalaSimRandomWalkResult *result) {
    result->dim = 1;
    result->n_steps = n_steps < HALA_SIM_MAX_STEPS ? n_steps : HALA_SIM_MAX_STEPS;
    double x = 0.0;
    double sigma = sqrt(2.0 * diffusion * dt);
    for (int i = 0; i < result->n_steps; i++) {
        result->positions[i][0] = x;
        x += sigma * hala_sim_rand_normal();
    }
    result->displacement = fabs(x);
    result->msd = x * x;
}

/* Geometric Brownian motion */
void hala_sim_geometric_brownian(double s0, double mu, double sigma,
                                 double dt, int n_steps,
                                 HalaSimRandomWalkResult *result) {
    result->dim = 1;
    result->n_steps = n_steps < HALA_SIM_MAX_STEPS ? n_steps : HALA_SIM_MAX_STEPS;
    double s = s0;
    for (int i = 0; i < result->n_steps; i++) {
        result->positions[i][0] = s;
        s *= exp((mu - 0.5*sigma*sigma)*dt + sigma*sqrt(dt)*hala_sim_rand_normal());
    }
    result->displacement = fabs(s - s0);
    result->msd = (s - s0) * (s - s0);
}

/* ========================================================================== */
/*  GAME OF LIFE (CELLULAR AUTOMATON)                                         */
/* ========================================================================== */

typedef struct {
    int grid[HALA_SIM_MAX_GRID][HALA_SIM_MAX_GRID];
    int rows, cols;
    int generation;
    int alive_count;
} HalaSimGameOfLife;

void hala_sim_gol_init(HalaSimGameOfLife *gol, int rows, int cols) {
    memset(gol, 0, sizeof(*gol));
    gol->rows = rows < HALA_SIM_MAX_GRID ? rows : HALA_SIM_MAX_GRID;
    gol->cols = cols < HALA_SIM_MAX_GRID ? cols : HALA_SIM_MAX_GRID;
}

void hala_sim_gol_set(HalaSimGameOfLife *gol, int r, int c, int alive) {
    if (r >= 0 && r < gol->rows && c >= 0 && c < gol->cols)
        gol->grid[r][c] = alive ? 1 : 0;
}

void hala_sim_gol_randomize(HalaSimGameOfLife *gol, double density) {
    for (int r = 0; r < gol->rows; r++)
        for (int c = 0; c < gol->cols; c++)
            gol->grid[r][c] = hala_sim_rand_uniform() < density ? 1 : 0;
}

static int hala_sim_gol_neighbors(const HalaSimGameOfLife *gol, int r, int c) {
    int count = 0;
    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            int nr = (r + dr + gol->rows) % gol->rows;
            int nc = (c + dc + gol->cols) % gol->cols;
            count += gol->grid[nr][nc];
        }
    return count;
}

void hala_sim_gol_step(HalaSimGameOfLife *gol) {
    int next[HALA_SIM_MAX_GRID][HALA_SIM_MAX_GRID];
    gol->alive_count = 0;
    for (int r = 0; r < gol->rows; r++)
        for (int c = 0; c < gol->cols; c++) {
            int n = hala_sim_gol_neighbors(gol, r, c);
            if (gol->grid[r][c])
                next[r][c] = (n == 2 || n == 3) ? 1 : 0;
            else
                next[r][c] = (n == 3) ? 1 : 0;
            gol->alive_count += next[r][c];
        }
    memcpy(gol->grid, next, sizeof(gol->grid));
    gol->generation++;
}

void hala_sim_gol_run(HalaSimGameOfLife *gol, int generations) {
    for (int g = 0; g < generations; g++)
        hala_sim_gol_step(gol);
}

/* ========================================================================== */
/*  BLOCK DIAGRAM SIMULATION                                                  */
/* ========================================================================== */

typedef enum {
    HALA_BLK_CONSTANT, HALA_BLK_STEP, HALA_BLK_RAMP, HALA_BLK_SINE,
    HALA_BLK_PULSE, HALA_BLK_GAIN, HALA_BLK_SUM, HALA_BLK_PRODUCT,
    HALA_BLK_INTEGRATOR, HALA_BLK_DERIVATIVE, HALA_BLK_DELAY,
    HALA_BLK_SATURATION, HALA_BLK_DEADZONE, HALA_BLK_TRANSFER_FN,
    HALA_BLK_PID, HALA_BLK_MUX, HALA_BLK_DEMUX, HALA_BLK_CUSTOM
} HalaSimBlockType;

typedef struct {
    HalaSimBlockType type;
    char name[64];
    double params[16];
    double state[16];
    double inputs[HALA_SIM_MAX_PORTS];
    double outputs[HALA_SIM_MAX_PORTS];
    int n_inputs, n_outputs;
    int id;
    void (*custom_func)(double t, double dt, double *inputs, int n_in,
                        double *outputs, int n_out, double *state,
                        double *params, void *ctx);
    void *custom_ctx;
} HalaSimBlock;

typedef struct {
    int from_block, from_port;
    int to_block, to_port;
} HalaSimConnection;

typedef struct {
    HalaSimBlock blocks[HALA_SIM_MAX_BLOCKS];
    int n_blocks;
    HalaSimConnection connections[HALA_SIM_MAX_CONNECTIONS];
    int n_connections;
    int exec_order[HALA_SIM_MAX_BLOCKS];
    int order_valid;
    double t;
    double dt;
} HalaSimBlockDiagram;

void hala_sim_bd_init(HalaSimBlockDiagram *bd, double dt) {
    memset(bd, 0, sizeof(*bd));
    bd->dt = dt;
}

int hala_sim_bd_add_block(HalaSimBlockDiagram *bd, HalaSimBlockType type,
                          const char *name, const double *params, int n_params) {
    if (bd->n_blocks >= HALA_SIM_MAX_BLOCKS) return -1;
    HalaSimBlock *b = &bd->blocks[bd->n_blocks];
    memset(b, 0, sizeof(*b));
    b->type = type;
    b->id = bd->n_blocks;
    if (name) strncpy(b->name, name, 63);
    if (params && n_params > 0)
        memcpy(b->params, params, (n_params < 16 ? n_params : 16) * sizeof(double));

    switch (type) {
        case HALA_BLK_CONSTANT: b->n_inputs = 0; b->n_outputs = 1; break;
        case HALA_BLK_STEP:     b->n_inputs = 0; b->n_outputs = 1; break;
        case HALA_BLK_RAMP:     b->n_inputs = 0; b->n_outputs = 1; break;
        case HALA_BLK_SINE:     b->n_inputs = 0; b->n_outputs = 1; break;
        case HALA_BLK_PULSE:    b->n_inputs = 0; b->n_outputs = 1; break;
        case HALA_BLK_GAIN:     b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_SUM:      b->n_inputs = 2; b->n_outputs = 1; break;
        case HALA_BLK_PRODUCT:  b->n_inputs = 2; b->n_outputs = 1; break;
        case HALA_BLK_INTEGRATOR: b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_DERIVATIVE: b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_DELAY:    b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_SATURATION: b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_DEADZONE: b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_TRANSFER_FN: b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_PID:      b->n_inputs = 1; b->n_outputs = 1; break;
        case HALA_BLK_MUX:      b->n_inputs = HALA_SIM_MAX_PORTS; b->n_outputs = 1; break;
        case HALA_BLK_DEMUX:    b->n_inputs = 1; b->n_outputs = HALA_SIM_MAX_PORTS; break;
        case HALA_BLK_CUSTOM:   b->n_inputs = 1; b->n_outputs = 1; break;
    }
    bd->order_valid = 0;
    return bd->n_blocks++;
}

int hala_sim_bd_connect(HalaSimBlockDiagram *bd, int from_blk, int from_port,
                        int to_blk, int to_port) {
    if (bd->n_connections >= HALA_SIM_MAX_CONNECTIONS) return -1;
    HalaSimConnection *c = &bd->connections[bd->n_connections++];
    c->from_block = from_blk; c->from_port = from_port;
    c->to_block = to_blk; c->to_port = to_port;
    bd->order_valid = 0;
    return 0;
}

/* Topological sort for execution order */
static int hala_sim_bd_topo_sort(HalaSimBlockDiagram *bd) {
    int in_degree[HALA_SIM_MAX_BLOCKS] = {0};
    for (int i = 0; i < bd->n_connections; i++)
        in_degree[bd->connections[i].to_block]++;

    int queue[HALA_SIM_MAX_BLOCKS], front = 0, back = 0;
    for (int i = 0; i < bd->n_blocks; i++)
        if (in_degree[i] == 0) queue[back++] = i;

    int idx = 0;
    while (front < back) {
        int b = queue[front++];
        bd->exec_order[idx++] = b;
        for (int i = 0; i < bd->n_connections; i++) {
            if (bd->connections[i].from_block == b) {
                int to = bd->connections[i].to_block;
                if (--in_degree[to] == 0) queue[back++] = to;
            }
        }
    }
    /* If cycle detected, use natural order */
    if (idx < bd->n_blocks) {
        for (int i = 0; i < bd->n_blocks; i++) bd->exec_order[i] = i;
    }
    bd->order_valid = 1;
    return 0;
}

static void hala_sim_bd_eval_block(HalaSimBlock *b, double t, double dt) {
    switch (b->type) {
        case HALA_BLK_CONSTANT:
            b->outputs[0] = b->params[0];
            break;
        case HALA_BLK_STEP:
            /* params: [step_time, amplitude, offset] */
            b->outputs[0] = t >= b->params[0] ? b->params[1] + b->params[2] : b->params[2];
            break;
        case HALA_BLK_RAMP:
            /* params: [start_time, slope] */
            b->outputs[0] = t >= b->params[0] ? b->params[1] * (t - b->params[0]) : 0.0;
            break;
        case HALA_BLK_SINE:
            /* params: [amplitude, frequency, phase, offset] */
            b->outputs[0] = b->params[0] * sin(2.0*M_PI*b->params[1]*t + b->params[2]) + b->params[3];
            break;
        case HALA_BLK_PULSE:
            /* params: [period, duty_cycle, amplitude] */
            {
                double phase = fmod(t, b->params[0]);
                b->outputs[0] = phase < b->params[0] * b->params[1] ? b->params[2] : 0.0;
            }
            break;
        case HALA_BLK_GAIN:
            b->outputs[0] = b->params[0] * b->inputs[0];
            break;
        case HALA_BLK_SUM:
            /* params[0..n]: signs (+1 or -1) */
            b->outputs[0] = 0.0;
            for (int i = 0; i < b->n_inputs; i++) {
                double sign = (i < 16 && b->params[i] != 0.0) ? b->params[i] : 1.0;
                b->outputs[0] += sign * b->inputs[i];
            }
            break;
        case HALA_BLK_PRODUCT:
            b->outputs[0] = b->inputs[0] * b->inputs[1];
            break;
        case HALA_BLK_INTEGRATOR:
            /* state[0] = integral */
            b->state[0] += b->inputs[0] * dt;
            b->outputs[0] = b->state[0];
            break;
        case HALA_BLK_DERIVATIVE:
            /* state[0] = previous input */
            b->outputs[0] = dt > 0 ? (b->inputs[0] - b->state[0]) / dt : 0.0;
            b->state[0] = b->inputs[0];
            break;
        case HALA_BLK_DELAY:
            /* Simple one-step delay; state[0] = previous */
            b->outputs[0] = b->state[0];
            b->state[0] = b->inputs[0];
            break;
        case HALA_BLK_SATURATION:
            /* params: [lower, upper] */
            {
                double v = b->inputs[0];
                if (v < b->params[0]) v = b->params[0];
                if (v > b->params[1]) v = b->params[1];
                b->outputs[0] = v;
            }
            break;
        case HALA_BLK_DEADZONE:
            /* params: [lower, upper] */
            {
                double v = b->inputs[0];
                if (v > b->params[0] && v < b->params[1]) v = 0.0;
                else if (v >= b->params[1]) v -= b->params[1];
                else v -= b->params[0];
                b->outputs[0] = v;
            }
            break;
        case HALA_BLK_TRANSFER_FN:
            /* First-order: params[0]=num_coeff, params[1]=den_coeff, params[2]=den_coeff0 */
            /* y[n] = (b0*x[n] - a1*y[n-1]) / a0 */
            {
                double b0 = b->params[0], a1 = b->params[1], a0 = b->params[2];
                if (fabs(a0) < HALA_SIM_EPS) a0 = 1.0;
                b->outputs[0] = (b0 * b->inputs[0] - a1 * b->state[0]) / a0;
                b->state[0] = b->outputs[0];
            }
            break;
        case HALA_BLK_PID:
            /* params: [Kp, Ki, Kd], state: [integral, prev_error] */
            {
                double err = b->inputs[0];
                double Kp = b->params[0], Ki = b->params[1], Kd = b->params[2];
                b->state[0] += err * dt;
                double deriv = dt > 0 ? (err - b->state[1]) / dt : 0.0;
                b->outputs[0] = Kp * err + Ki * b->state[0] + Kd * deriv;
                b->state[1] = err;
            }
            break;
        case HALA_BLK_MUX:
            /* Pack inputs into single output (just sum for simplicity) */
            b->outputs[0] = 0.0;
            for (int i = 0; i < b->n_inputs; i++) b->outputs[0] += b->inputs[i];
            break;
        case HALA_BLK_DEMUX:
            /* Copy input to all outputs */
            for (int i = 0; i < b->n_outputs; i++) b->outputs[i] = b->inputs[0];
            break;
        case HALA_BLK_CUSTOM:
            if (b->custom_func)
                b->custom_func(t, dt, b->inputs, b->n_inputs,
                              b->outputs, b->n_outputs, b->state,
                              b->params, b->custom_ctx);
            break;
    }
}

void hala_sim_bd_step(HalaSimBlockDiagram *bd) {
    if (!bd->order_valid) hala_sim_bd_topo_sort(bd);

    /* Propagate connections */
    for (int i = 0; i < bd->n_connections; i++) {
        HalaSimConnection *c = &bd->connections[i];
        bd->blocks[c->to_block].inputs[c->to_port] =
            bd->blocks[c->from_block].outputs[c->from_port];
    }

    /* Evaluate blocks in topological order */
    for (int i = 0; i < bd->n_blocks; i++) {
        int idx = bd->exec_order[i];
        hala_sim_bd_eval_block(&bd->blocks[idx], bd->t, bd->dt);
    }
    bd->t += bd->dt;
}

void hala_sim_bd_run(HalaSimBlockDiagram *bd, double duration) {
    int steps = (int)(duration / bd->dt + 0.5);
    for (int i = 0; i < steps; i++) hala_sim_bd_step(bd);
}

/* ========================================================================== */
/*  SIGNAL INTERPOLATION                                                      */
/* ========================================================================== */

typedef struct {
    double times[HALA_SIM_MAX_SIGNALS];
    double values[HALA_SIM_MAX_SIGNALS];
    int n;
} HalaSimSignal;

void hala_sim_signal_init(HalaSimSignal *sig) {
    memset(sig, 0, sizeof(*sig));
}

int hala_sim_signal_add(HalaSimSignal *sig, double t, double v) {
    if (sig->n >= HALA_SIM_MAX_SIGNALS) return -1;
    sig->times[sig->n] = t;
    sig->values[sig->n] = v;
    sig->n++;
    return 0;
}

double hala_sim_signal_interp(const HalaSimSignal *sig, double t) {
    if (sig->n == 0) return 0.0;
    if (t <= sig->times[0]) return sig->values[0];
    if (t >= sig->times[sig->n-1]) return sig->values[sig->n-1];
    for (int i = 0; i < sig->n - 1; i++) {
        if (t >= sig->times[i] && t <= sig->times[i+1]) {
            double frac = (t - sig->times[i]) / (sig->times[i+1] - sig->times[i]);
            return sig->values[i] + frac * (sig->values[i+1] - sig->values[i]);
        }
    }
    return sig->values[sig->n-1];
}

/* ========================================================================== */
/*  PHYSICAL SYSTEM COMPONENTS                                                */
/* ========================================================================== */

typedef enum {
    HALA_PHYS_RESISTOR, HALA_PHYS_CAPACITOR, HALA_PHYS_INDUCTOR,
    HALA_PHYS_MASS, HALA_PHYS_SPRING, HALA_PHYS_DAMPER,
    HALA_PHYS_THERMAL
} HalaPhysCompType;

typedef struct {
    HalaPhysCompType type;
    char name[64];
    double value;       /* R, C, L, m, k, b, or thermal_resistance */
    double state;       /* internal state (voltage, position, temp, etc.) */
    double flow;        /* current, velocity, heat flow */
    double effort;      /* voltage, force, temperature diff */
    int node_a, node_b; /* connection nodes */
} HalaPhysComponent;

typedef struct {
    HalaPhysComponent components[HALA_SIM_MAX_COMPONENTS];
    int n_components;
    double node_values[HALA_SIM_MAX_NODES];
    int n_nodes;
    double dt;
    double t;
} HalaPhysSystem;

void hala_sim_phys_init(HalaPhysSystem *sys, double dt) {
    memset(sys, 0, sizeof(*sys));
    sys->dt = dt;
}

int hala_sim_phys_add(HalaPhysSystem *sys, HalaPhysCompType type,
                      const char *name, double value, int node_a, int node_b) {
    if (sys->n_components >= HALA_SIM_MAX_COMPONENTS) return -1;
    HalaPhysComponent *c = &sys->components[sys->n_components];
    memset(c, 0, sizeof(*c));
    c->type = type;
    c->value = value;
    c->node_a = node_a;
    c->node_b = node_b;
    if (name) strncpy(c->name, name, 63);
    if (node_a >= sys->n_nodes) sys->n_nodes = node_a + 1;
    if (node_b >= sys->n_nodes) sys->n_nodes = node_b + 1;
    return sys->n_components++;
}

void hala_sim_phys_step(HalaPhysSystem *sys) {
    for (int i = 0; i < sys->n_components; i++) {
        HalaPhysComponent *c = &sys->components[i];
        double diff = sys->node_values[c->node_a] - sys->node_values[c->node_b];
        c->effort = diff;

        switch (c->type) {
            case HALA_PHYS_RESISTOR:
                /* V = IR => I = V/R */
                c->flow = (c->value > HALA_SIM_EPS) ? diff / c->value : 0.0;
                break;
            case HALA_PHYS_CAPACITOR:
                /* I = C * dV/dt */
                c->flow = c->value * (diff - c->state) / sys->dt;
                c->state = diff;
                break;
            case HALA_PHYS_INDUCTOR:
                /* V = L * dI/dt => dI = V*dt/L */
                if (c->value > HALA_SIM_EPS)
                    c->flow += diff * sys->dt / c->value;
                break;
            case HALA_PHYS_MASS:
                /* F = ma => a = F/m, integrate to get velocity */
                if (c->value > HALA_SIM_EPS) {
                    double accel = diff / c->value;
                    c->flow += accel * sys->dt;
                    c->state += c->flow * sys->dt;
                }
                break;
            case HALA_PHYS_SPRING:
                /* F = kx */
                c->flow = c->value * c->state;
                c->state += (diff) * sys->dt; /* displacement */
                break;
            case HALA_PHYS_DAMPER:
                /* F = bv */
                c->flow = c->value * diff;
                break;
            case HALA_PHYS_THERMAL:
                /* Q = dT / R_thermal */
                c->flow = (c->value > HALA_SIM_EPS) ? diff / c->value : 0.0;
                break;
        }
    }
    sys->t += sys->dt;
}

void hala_sim_phys_run(HalaPhysSystem *sys, double duration) {
    int steps = (int)(duration / sys->dt + 0.5);
    for (int i = 0; i < steps; i++) hala_sim_phys_step(sys);
}

/* ========================================================================== */
/*  NEWTON SOLVER FOR NONLINEAR SYSTEMS                                       */
/* ========================================================================== */

typedef void (*HalaSimNLFunc)(const double *x, double *f, int n, void *params);
typedef void (*HalaSimNLJacobian)(const double *x, double *J, int n, void *params);

typedef struct {
    double solution[HALA_SIM_MAX_ODE_DIM];
    double residual;
    int iterations;
    int converged;
} HalaSimNewtonResult;

/* Simple Gaussian elimination for small systems */
static int hala_sim_gauss_solve(double *A, double *b, double *x, int n) {
    /* A is n x n row-major, b is n, solution in x */
    double aug[HALA_SIM_MAX_ODE_DIM][HALA_SIM_MAX_ODE_DIM + 1];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) aug[i][j] = A[i*n + j];
        aug[i][n] = b[i];
    }
    for (int col = 0; col < n; col++) {
        /* Partial pivoting */
        int max_row = col;
        double max_val = fabs(aug[col][col]);
        for (int row = col + 1; row < n; row++) {
            if (fabs(aug[row][col]) > max_val) {
                max_val = fabs(aug[row][col]);
                max_row = row;
            }
        }
        if (max_val < HALA_SIM_EPS) return -1;
        if (max_row != col) {
            for (int j = 0; j <= n; j++) {
                double tmp = aug[col][j];
                aug[col][j] = aug[max_row][j];
                aug[max_row][j] = tmp;
            }
        }
        for (int row = col + 1; row < n; row++) {
            double factor = aug[row][col] / aug[col][col];
            for (int j = col; j <= n; j++)
                aug[row][j] -= factor * aug[col][j];
        }
    }
    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        x[i] = aug[i][n];
        for (int j = i + 1; j < n; j++)
            x[i] -= aug[i][j] * x[j];
        x[i] /= aug[i][i];
    }
    return 0;
}

void hala_sim_newton(HalaSimNLFunc func, HalaSimNLJacobian jac,
                     const double *x0, int n, double tol, int max_iter,
                     void *params, HalaSimNewtonResult *result) {
    double x[HALA_SIM_MAX_ODE_DIM], f[HALA_SIM_MAX_ODE_DIM];
    double J[HALA_SIM_MAX_ODE_DIM * HALA_SIM_MAX_ODE_DIM];
    double dx[HALA_SIM_MAX_ODE_DIM], neg_f[HALA_SIM_MAX_ODE_DIM];
    memcpy(x, x0, n * sizeof(double));
    result->converged = 0;

    for (int iter = 0; iter < max_iter; iter++) {
        func(x, f, n, params);
        double res = 0.0;
        for (int i = 0; i < n; i++) res += f[i] * f[i];
        res = sqrt(res);
        result->residual = res;
        result->iterations = iter + 1;

        if (res < tol) {
            result->converged = 1;
            memcpy(result->solution, x, n * sizeof(double));
            return;
        }

        if (jac) {
            jac(x, J, n, params);
        } else {
            /* Numerical Jacobian */
            double x_pert[HALA_SIM_MAX_ODE_DIM], f_pert[HALA_SIM_MAX_ODE_DIM];
            for (int j = 0; j < n; j++) {
                memcpy(x_pert, x, n * sizeof(double));
                double h = fmax(1e-8, fabs(x[j]) * 1e-8);
                x_pert[j] += h;
                func(x_pert, f_pert, n, params);
                for (int i = 0; i < n; i++)
                    J[i*n + j] = (f_pert[i] - f[i]) / h;
            }
        }

        for (int i = 0; i < n; i++) neg_f[i] = -f[i];
        if (hala_sim_gauss_solve(J, neg_f, dx, n) != 0) break;
        for (int i = 0; i < n; i++) x[i] += dx[i];
    }
    memcpy(result->solution, x, n * sizeof(double));
}

/* ========================================================================== */
/*  LINEARIZATION                                                             */
/* ========================================================================== */

void hala_sim_linearize(HalaSimODEFunc f, const double *x0, const double *u0,
                        int n_states, int n_inputs, void *params,
                        double *A, double *B) {
    /* Compute A = df/dx and B = df/du at operating point (x0, u0) */
    double f0[HALA_SIM_MAX_ODE_DIM], fp[HALA_SIM_MAX_ODE_DIM];
    double xp[HALA_SIM_MAX_ODE_DIM];

    /* Evaluate at nominal point */
    f(0.0, x0, f0, n_states, params);

    /* A matrix: df/dx */
    for (int j = 0; j < n_states; j++) {
        memcpy(xp, x0, n_states * sizeof(double));
        double h = fmax(1e-8, fabs(x0[j]) * 1e-8);
        xp[j] += h;
        f(0.0, xp, fp, n_states, params);
        for (int i = 0; i < n_states; i++)
            A[i * n_states + j] = (fp[i] - f0[i]) / h;
    }

    /* B matrix: df/du (using params as input channel) */
    if (B && u0) {
        for (int j = 0; j < n_inputs; j++) {
            /* Perturb input j */
            double *u_pert = (double *)malloc(n_inputs * sizeof(double));
            if (!u_pert) return;
            memcpy(u_pert, u0, n_inputs * sizeof(double));
            double h = fmax(1e-8, fabs(u0[j]) * 1e-8);
            u_pert[j] += h;
            f(0.0, x0, fp, n_states, u_pert);
            for (int i = 0; i < n_states; i++)
                B[i * n_inputs + j] = (fp[i] - f0[i]) / h;
            free(u_pert);
        }
    }
}

/* ========================================================================== */
/*  TRIM / EQUILIBRIUM FINDER                                                 */
/* ========================================================================== */

typedef struct {
    double state[HALA_SIM_MAX_ODE_DIM];
    double residual;
    int converged;
    int iterations;
} HalaSimTrimResult;

void hala_sim_trim(HalaSimODEFunc f, const double *x_guess, int n,
                   void *params, double tol, int max_iter,
                   HalaSimTrimResult *result) {
    /* Find x such that f(0, x, dx) = 0 (equilibrium) */
    /* Wrap ODE func as nonlinear system for Newton solver */
    double x[HALA_SIM_MAX_ODE_DIM], dx[HALA_SIM_MAX_ODE_DIM];
    memcpy(x, x_guess, n * sizeof(double));

    for (int iter = 0; iter < max_iter; iter++) {
        f(0.0, x, dx, n, params);
        double res = 0.0;
        for (int i = 0; i < n; i++) res += dx[i] * dx[i];
        res = sqrt(res);
        result->residual = res;
        result->iterations = iter + 1;

        if (res < tol) {
            result->converged = 1;
            memcpy(result->state, x, n * sizeof(double));
            return;
        }

        /* Numerical Jacobian and Newton step */
        double J[HALA_SIM_MAX_ODE_DIM * HALA_SIM_MAX_ODE_DIM];
        double xp[HALA_SIM_MAX_ODE_DIM], fp[HALA_SIM_MAX_ODE_DIM];
        double neg_dx[HALA_SIM_MAX_ODE_DIM], delta[HALA_SIM_MAX_ODE_DIM];

        for (int j = 0; j < n; j++) {
            memcpy(xp, x, n * sizeof(double));
            double h = fmax(1e-8, fabs(x[j]) * 1e-8);
            xp[j] += h;
            f(0.0, xp, fp, n, params);
            for (int i = 0; i < n; i++)
                J[i*n + j] = (fp[i] - dx[i]) / h;
        }
        for (int i = 0; i < n; i++) neg_dx[i] = -dx[i];
        if (hala_sim_gauss_solve(J, neg_dx, delta, n) != 0) break;
        for (int i = 0; i < n; i++) x[i] += delta[i];
    }
    result->converged = 0;
    memcpy(result->state, x, n * sizeof(double));
}

/* ========================================================================== */
/*  SENSITIVITY ANALYSIS                                                      */
/* ========================================================================== */

typedef double (*HalaSimSensFunc)(const double *params, int n_params, void *ctx);

typedef struct {
    double sensitivities[HALA_SIM_MAX_DIM];
    double normalized[HALA_SIM_MAX_DIM];
    int n_params;
    double base_value;
} HalaSimSensResult;

void hala_sim_sensitivity(HalaSimSensFunc func, const double *params,
                          int n_params, double delta_frac, void *ctx,
                          HalaSimSensResult *result) {
    result->n_params = n_params;
    result->base_value = func(params, n_params, ctx);

    double *p_pert = (double *)malloc(n_params * sizeof(double));
    if (!p_pert) return;

    for (int j = 0; j < n_params; j++) {
        memcpy(p_pert, params, n_params * sizeof(double));
        double h = fmax(1e-10, fabs(params[j]) * delta_frac);
        p_pert[j] += h;
        double f_plus = func(p_pert, n_params, ctx);
        p_pert[j] = params[j] - h;
        double f_minus = func(p_pert, n_params, ctx);

        result->sensitivities[j] = (f_plus - f_minus) / (2.0 * h);
        /* Normalized: (df/f) / (dp/p) */
        if (fabs(result->base_value) > HALA_SIM_EPS && fabs(params[j]) > HALA_SIM_EPS)
            result->normalized[j] = result->sensitivities[j] * params[j] / result->base_value;
        else
            result->normalized[j] = result->sensitivities[j];
    }
    free(p_pert);
}

/* ========================================================================== */
/*  PARAMETER SWEEP                                                           */
/* ========================================================================== */

typedef struct {
    double param_values[HALA_SIM_MAX_SAMPLES];
    double results[HALA_SIM_MAX_SAMPLES];
    int n_points;
} HalaSimSweepResult;

void hala_sim_param_sweep(HalaSimSensFunc func, const double *base_params,
                          int n_params, int sweep_param_idx,
                          double lo, double hi, int n_points,
                          void *ctx, HalaSimSweepResult *result) {
    result->n_points = n_points < HALA_SIM_MAX_SAMPLES ? n_points : HALA_SIM_MAX_SAMPLES;
    double *p = (double *)malloc(n_params * sizeof(double));
    if (!p) return;

    for (int i = 0; i < result->n_points; i++) {
        memcpy(p, base_params, n_params * sizeof(double));
        double val = lo + (hi - lo) * i / (result->n_points - 1);
        p[sweep_param_idx] = val;
        result->param_values[i] = val;
        result->results[i] = func(p, n_params, ctx);
    }
    free(p);
}

/* ========================================================================== */
/*  MULTI-PARAMETER SWEEP (2D)                                                */
/* ========================================================================== */

typedef struct {
    double param1_values[256];
    double param2_values[256];
    double results[256][256];
    int n1, n2;
} HalaSimSweep2DResult;

void hala_sim_param_sweep_2d(HalaSimSensFunc func, const double *base_params,
                             int n_params, int idx1, double lo1, double hi1, int n1,
                             int idx2, double lo2, double hi2, int n2,
                             void *ctx, HalaSimSweep2DResult *result) {
    result->n1 = n1 < 256 ? n1 : 256;
    result->n2 = n2 < 256 ? n2 : 256;
    double *p = (double *)malloc(n_params * sizeof(double));
    if (!p) return;

    for (int i = 0; i < result->n1; i++) {
        result->param1_values[i] = lo1 + (hi1 - lo1) * i / (result->n1 - 1);
        for (int j = 0; j < result->n2; j++) {
            if (i == 0)
                result->param2_values[j] = lo2 + (hi2 - lo2) * j / (result->n2 - 1);
            memcpy(p, base_params, n_params * sizeof(double));
            p[idx1] = result->param1_values[i];
            p[idx2] = result->param2_values[j];
            result->results[i][j] = func(p, n_params, ctx);
        }
    }
    free(p);
}

/* ========================================================================== */
/*  HISTOGRAM                                                                 */
/* ========================================================================== */

typedef struct {
    double bin_edges[1025];
    int counts[1024];
    double density[1024];
    int n_bins;
    int total;
} HalaSimHistogram;

void hala_sim_histogram(const double *data, int n, int n_bins,
                        double lo, double hi, HalaSimHistogram *hist) {
    if (n_bins > 1024) n_bins = 1024;
    hist->n_bins = n_bins;
    hist->total = n;
    memset(hist->counts, 0, sizeof(hist->counts));

    double bin_width = (hi - lo) / n_bins;
    for (int i = 0; i <= n_bins; i++)
        hist->bin_edges[i] = lo + i * bin_width;

    for (int i = 0; i < n; i++) {
        if (data[i] < lo || data[i] > hi) continue;
        int bin = (int)((data[i] - lo) / bin_width);
        if (bin >= n_bins) bin = n_bins - 1;
        if (bin < 0) bin = 0;
        hist->counts[bin]++;
    }

    for (int i = 0; i < n_bins; i++)
        hist->density[i] = (double)hist->counts[i] / (n * bin_width);
}

/* ========================================================================== */
/*  CORRELATION                                                               */
/* ========================================================================== */

double hala_sim_correlation(const double *x, const double *y, int n) {
    if (n < 2) return 0.0;
    double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
    for (int i = 0; i < n; i++) {
        sx += x[i]; sy += y[i];
        sxx += x[i]*x[i]; syy += y[i]*y[i];
        sxy += x[i]*y[i];
    }
    double num = n*sxy - sx*sy;
    double den = sqrt((n*sxx - sx*sx) * (n*syy - sy*sy));
    return den > HALA_SIM_EPS ? num / den : 0.0;
}

/* Autocorrelation */
void hala_sim_autocorrelation(const double *data, int n, double *result, int max_lag) {
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += data[i];
    mean /= n;
    double var = 0.0;
    for (int i = 0; i < n; i++) var += (data[i]-mean)*(data[i]-mean);

    for (int lag = 0; lag <= max_lag && lag < n; lag++) {
        double sum = 0.0;
        for (int i = 0; i < n - lag; i++)
            sum += (data[i]-mean) * (data[i+lag]-mean);
        result[lag] = var > HALA_SIM_EPS ? sum / var : 0.0;
    }
}

/* ========================================================================== */
/*  MOVING AVERAGE FILTER                                                     */
/* ========================================================================== */

void hala_sim_moving_average(const double *data, int n, int window,
                             double *result) {
    if (window <= 0 || n <= 0) return;
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        sum += data[i];
        if (i >= window) sum -= data[i - window];
        int count = (i < window) ? (i + 1) : window;
        result[i] = sum / count;
    }
}

/* ========================================================================== */
/*  EXPONENTIAL SMOOTHING                                                     */
/* ========================================================================== */

void hala_sim_exp_smooth(const double *data, int n, double alpha,
                         double *result) {
    if (n <= 0) return;
    result[0] = data[0];
    for (int i = 1; i < n; i++)
        result[i] = alpha * data[i] + (1.0 - alpha) * result[i-1];
}

/* ========================================================================== */
/*  END OF hala_simulate.c                                                    */
/* ========================================================================== */
