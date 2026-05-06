/**
 * quadrature.c - Numerical integration and adaptive quadrature
 * Topic 09. Pure C11, no external dependencies.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_quadrature.h"
#include <math.h>
#include <string.h>
#include <stdint.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_fmax(double a, double b) { return a > b ? a : b; }
static double s_fmin(double a, double b) { return a < b ? a : b; }

hala_status_t hala_qd_domain_make(hala_qd_domain_t* domain,
                                    hala_qd_domain_kind_t kind,
                                    double a, double b) {
    if (!domain) return HALA_ERR_NULL_PTR;
    memset(domain, 0, sizeof(*domain));
    domain->kind = kind;
    domain->orientation = 1;

    switch (kind) {
        case HALA_QD_DOMAIN_FINITE:
            domain->a = s_fmin(a, b);
            domain->b = s_fmax(a, b);
            domain->scale_hint = s_fabs(b - a);
            domain->orientation = (a <= b) ? 1 : -1;
            domain->uses_transform = 0;
            return HALA_OK;
        case HALA_QD_DOMAIN_SEMI_INFINITE_UPPER:
            domain->a = a;
            domain->b = b;
            domain->scale_hint = s_fmax(s_fabs(a), 1.0);
            domain->uses_transform = 1;
            return HALA_OK;
        case HALA_QD_DOMAIN_SEMI_INFINITE_LOWER:
            domain->a = a;
            domain->b = b;
            domain->scale_hint = s_fmax(s_fabs(b), 1.0);
            domain->uses_transform = 1;
            return HALA_OK;
        case HALA_QD_DOMAIN_DOUBLE_INFINITE:
            domain->a = a;
            domain->b = b;
            domain->scale_hint = 1.0;
            domain->uses_transform = 1;
            return HALA_OK;
        default:
            memset(domain, 0, sizeof(*domain));
            return HALA_ERR_INVALID_ARG;
    }
}

hala_status_t hala_qd_subinterval_tree_init(hala_qd_subinterval_tree_t* tree) {
    if (!tree) return HALA_ERR_NULL_PTR;
    memset(tree, 0, sizeof(*tree));
    tree->root_index = -1;
    return HALA_OK;
}

hala_status_t hala_qd_error_table_init(hala_qd_error_table_t* table) {
    if (!table) return HALA_ERR_NULL_PTR;
    memset(table, 0, sizeof(*table));
    return HALA_OK;
}

hala_status_t hala_qd_trace_record_init(hala_qd_trace_record_t* trace,
                                          const hala_qd_domain_t* domain) {
    if (!trace || !domain) return HALA_ERR_NULL_PTR;
    memset(trace, 0, sizeof(*trace));
    trace->domain = *domain;
    hala_qd_subinterval_tree_init(&trace->tree);
    hala_qd_error_table_init(&trace->errors);
    return HALA_OK;
}

static int32_t s_trace_add_node(hala_qd_trace_record_t* trace,
                                 int32_t parent_index,
                                 double a, double b,
                                 double estimate, double error_estimate,
                                 int32_t depth) {
    hala_qd_subinterval_tree_t* tree;
    hala_qd_subinterval_t* node;
    int32_t index;

    if (!trace) return -1;
    tree = &trace->tree;
    if (tree->count >= HALA_QD_MAX_SUBINTERVALS) {
        trace->truncated = 1;
        return -1;
    }

    index = tree->count++;
    node = &tree->nodes[index];
    memset(node, 0, sizeof(*node));
    node->a = a;
    node->b = b;
    node->estimate = estimate;
    node->error_estimate = error_estimate;
    node->depth = depth;
    node->parent_index = parent_index;
    node->left_child = -1;
    node->right_child = -1;
    node->is_leaf = 1;

    if (tree->root_index < 0) tree->root_index = index;
    if (depth > tree->max_depth_seen) tree->max_depth_seen = depth;

    if (parent_index >= 0 && parent_index < tree->count) {
        hala_qd_subinterval_t* parent = &tree->nodes[parent_index];
        if (parent->left_child < 0) parent->left_child = index;
        else if (parent->right_child < 0) parent->right_child = index;
        else trace->truncated = 1;
    }

    return index;
}

static void s_trace_mark_split(hala_qd_trace_record_t* trace, int32_t node_index) {
    if (!trace || node_index < 0 || node_index >= trace->tree.count) return;
    trace->tree.nodes[node_index].is_leaf = 0;
    trace->tree.nodes[node_index].accepted = 0;
}

static void s_trace_mark_terminal(hala_qd_trace_record_t* trace,
                                   int32_t node_index,
                                   int32_t accepted) {
    if (!trace || node_index < 0 || node_index >= trace->tree.count) return;
    trace->tree.nodes[node_index].is_leaf = 1;
    trace->tree.nodes[node_index].accepted = accepted;
    trace->tree.leaf_count++;
}

static void s_trace_add_error(hala_qd_trace_record_t* trace,
                               int32_t depth,
                               double error_estimate,
                               int32_t accepted) {
    hala_qd_error_table_t* table;
    hala_qd_error_bucket_t* bucket;

    if (!trace) return;
    table = &trace->errors;
    if (depth < 0) depth = 0;
    if (depth >= HALA_QD_MAX_ERROR_BUCKETS) {
        depth = HALA_QD_MAX_ERROR_BUCKETS - 1;
        trace->truncated = 1;
    }

    bucket = &table->buckets[depth];
    bucket->depth = depth;
    bucket->visits++;
    if (accepted) bucket->accepted++;
    bucket->total_error += error_estimate;
    bucket->max_error = s_fmax(bucket->max_error, error_estimate);

    if (depth + 1 > table->count) table->count = depth + 1;
    table->total_error += error_estimate;
    table->max_error = s_fmax(table->max_error, error_estimate);
}

static void s_trace_add_entry(hala_qd_trace_record_t* trace,
                               double a, double b,
                               double estimate, double error_estimate,
                               double tolerance,
                               int32_t depth, int32_t evals,
                               int32_t accepted) {
    hala_qd_trace_entry_t* entry;

    if (!trace) return;
    if (trace->count >= HALA_QD_MAX_TRACE_ENTRIES) {
        trace->truncated = 1;
        return;
    }

    entry = &trace->entries[trace->count++];
    entry->a = a;
    entry->b = b;
    entry->estimate = estimate;
    entry->error_estimate = error_estimate;
    entry->tolerance = tolerance;
    entry->depth = depth;
    entry->evals = evals;
    entry->accepted = accepted;
}

static double s_exp(double x) {
    return exp(x);
}

static double s_sinh(double x) {
    return sinh(x);
}

/* tanh/cosh via exp */
static double s_tanh(double x) {
    return tanh(x);
}
static double s_cosh(double x) {
    return cosh(x);
}

/* ═══════════════════════════════════════════════════════════════════
 * Basic rules
 * ═══════════════════════════════════════════════════════════════════ */

double hala_qd_trapezoid(hala_qd_func_t f, void* ctx, double a, double b, int32_t n) {
    if (!f || n < 1) return 0.0;
    double h = (b - a) / n;
    double s = 0.5 * (f(a, ctx) + f(b, ctx));
    for (int32_t i = 1; i < n; i++) s += f(a + i * h, ctx);
    return s * h;
}

double hala_qd_simpson(hala_qd_func_t f, void* ctx, double a, double b, int32_t n) {
    if (!f || n < 2) return 0.0;
    if (n % 2 != 0) n++;
    double h = (b - a) / n;
    double s = f(a, ctx) + f(b, ctx);
    for (int32_t i = 1; i < n; i++)
        s += (i % 2 == 0 ? 2.0 : 4.0) * f(a + i * h, ctx);
    return s * h / 3.0;
}

double hala_qd_romberg(hala_qd_func_t f, void* ctx, double a, double b,
                         double tol, int32_t max_iter, hala_qd_result_t* result) {
    if (!f) return 0.0;
    double R[20][20];
    int32_t n = 1;
    R[0][0] = 0.5 * (b - a) * (f(a, ctx) + f(b, ctx));
    int32_t evals = 2;
    if (result) {
        memset(result, 0, sizeof(*result));
        result->value = R[0][0];
        result->n_evals = evals;
        result->n_subdivisions = 1;
    }
    if (max_iter <= 1) {
        return R[0][0];
    }

    for (int32_t k = 1; k < max_iter && k < 20; k++) {
        n *= 2;
        double h = (b - a) / n;
        double sum = 0.0;
        for (int32_t i = 1; i < n; i += 2) { sum += f(a + i * h, ctx); evals++; }
        R[k][0] = 0.5 * R[k-1][0] + h * sum;

        double p4 = 1.0;
        for (int32_t j = 1; j <= k; j++) {
            p4 *= 4.0;
            R[k][j] = (p4 * R[k][j-1] - R[k-1][j-1]) / (p4 - 1.0);
        }

        double err = s_fabs(R[k][k] - R[k-1][k-1]);
        if (result) {
            result->value = R[k][k];
            result->error_estimate = err;
            result->n_evals = evals;
            result->n_subdivisions = n;
        }
        if (err < tol) {
            if (result) result->converged = 1;
            return R[k][k];
        }
    }
    if (result) result->converged = 0;
    return R[max_iter < 20 ? max_iter - 1 : 19][max_iter < 20 ? max_iter - 1 : 19];
}

/* ═══════════════════════════════════════════════════════════════════
 * Gauss-Legendre (5-point and 7-point)
 * ═══════════════════════════════════════════════════════════════════ */

static const double gl5_x[] = { -0.9061798459386640, -0.5384693101056831, 0.0,
                                  0.5384693101056831,  0.9061798459386640 };
static const double gl5_w[] = {  0.2369268850561891,  0.4786286704993665, 0.5688888888888889,
                                  0.4786286704993665,  0.2369268850561891 };

static const double gl7_x[] = { -0.9491079123427585, -0.7415311855993945, -0.4058451513773972, 0.0,
                                  0.4058451513773972,  0.7415311855993945,  0.9491079123427585 };
static const double gl7_w[] = {  0.1294849661688697,  0.2797053914892767,  0.3818300505051189, 0.4179591836734694,
                                  0.3818300505051189,  0.2797053914892767,  0.1294849661688697 };

double hala_qd_gauss_legendre(hala_qd_func_t f, void* ctx, double a, double b, int32_t n) {
    if (!f || n < 1) return 0.0;
    const double* gx = (n <= 5) ? gl5_x : gl7_x;
    const double* gw = (n <= 5) ? gl5_w : gl7_w;
    int32_t np = (n <= 5) ? 5 : 7;

    /* Composite: split [a,b] into panels */
    int32_t panels = (n + np - 1) / np;
    if (panels < 1) panels = 1;
    double h = (b - a) / panels;
    double total = 0.0;
    for (int32_t p = 0; p < panels; p++) {
        double pa = a + p * h;
        double pb = pa + h;
        double mid = 0.5 * (pa + pb);
        double half = 0.5 * (pb - pa);
        for (int32_t j = 0; j < np; j++)
            total += gw[j] * f(mid + half * gx[j], ctx) * half;
    }
    return total;
}

/* Gauss-Hermite (5-point) for integral of f(x)*exp(-x^2) from -inf to +inf */
static const double gh5_x[] = { -2.0201828704560856, -0.9585724646138185, 0.0,
                                  0.9585724646138185,  2.0201828704560856 };
static const double gh5_w[] = {  0.0199532420590459,  0.3936193231522412, 0.9453087204829419,
                                  0.3936193231522412,  0.0199532420590459 };

double hala_qd_gauss_hermite(hala_qd_func_t f, void* ctx, int32_t n) {
    if (!f) return 0.0;
    (void)n;
    double sum = 0.0;
    for (int32_t i = 0; i < 5; i++)
        sum += gh5_w[i] * f(gh5_x[i], ctx);
    return sum;
}

/* Gauss-Laguerre (5-point) for integral of f(x)*exp(-x) from 0 to +inf */
static const double gla5_x[] = { 0.2635603197181409, 1.4134030591065168, 3.5964257710407221,
                                   7.0858100058588376, 12.6408008442757826 };
static const double gla5_w[] = { 0.5217556105828087, 0.3986668110831759, 0.0759424496817076,
                                   0.0036117586799220, 0.0000233699723858 };

double hala_qd_gauss_laguerre(hala_qd_func_t f, void* ctx, int32_t n) {
    if (!f) return 0.0;
    (void)n;
    double sum = 0.0;
    for (int32_t i = 0; i < 5; i++)
        sum += gla5_w[i] * f(gla5_x[i], ctx);
    return sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * Adaptive Gauss-Kronrod (G7-K15)
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_qd_options_default(hala_qd_options_t* opts) {
    if (!opts) return HALA_ERR_NULL_PTR;
    opts->tol_abs = 1e-12;
    opts->tol_rel = 1e-12;
    opts->max_subdivisions = 200;
    opts->max_evals = 10000;
    opts->gauss_order = 15;
    return HALA_OK;
}

/* G7-K15 nodes and weights */
static const double k15_x[] = {
    -0.9914553711208126, -0.9491079123427585, -0.8648644233597691,
    -0.7415311855993945, -0.5860872354676911, -0.4058451513773972,
    -0.2077849550078985,  0.0,
     0.2077849550078985,  0.4058451513773972,  0.5860872354676911,
     0.7415311855993945,  0.8648644233597691,  0.9491079123427585,
     0.9914553711208126
};
static const double k15_w[] = {
    0.0229353220105292, 0.0630920926299786, 0.1047900103222502,
    0.1406532597155259, 0.1690047266392679, 0.1903505780647854,
    0.2044329400752989, 0.2094821410847278,
    0.2044329400752989, 0.1903505780647854, 0.1690047266392679,
    0.1406532597155259, 0.1047900103222502, 0.0630920926299786,
    0.0229353220105292
};
static const double g7_w[] = {
    0.1294849661688697, 0.2797053914892767, 0.3818300505051189,
    0.4179591836734694,
    0.3818300505051189, 0.2797053914892767, 0.1294849661688697
};

static void s_gk15(hala_qd_func_t f, void* ctx, double a, double b,
                    double* result, double* abserr, int32_t* evals) {
    double mid = 0.5 * (a + b);
    double half = 0.5 * (b - a);
    double fv[15];
    for (int32_t i = 0; i < 15; i++) {
        fv[i] = f(mid + half * k15_x[i], ctx);
    }
    *evals = 15;

    double res_k = 0.0;
    for (int32_t i = 0; i < 15; i++) res_k += k15_w[i] * fv[i];
    res_k *= half;

    double res_g = 0.0;
    /* G7 uses indices 1,3,5,7,9,11,13 of K15 */
    for (int32_t i = 0; i < 7; i++) res_g += g7_w[i] * fv[2*i + 1];
    res_g *= half;

    *result = res_k;
    *abserr = s_fabs(res_k - res_g);
}

typedef struct {
    hala_qd_func_t f;
    void* ctx;
    const hala_qd_options_t* opts;
    hala_qd_trace_record_t* trace;
    int32_t max_depth;
    int32_t total_evals;
    int32_t total_subdivisions;
    int32_t limit_hit;
} s_adaptive_state_t;

static void s_adaptive_rec_ex(s_adaptive_state_t* state,
                               double a, double b,
                               double tol_abs, int32_t depth,
                               int32_t parent_index,
                               double* result, double* error) {
    double val;
    double err;
    double tol;
    double mid;
    double val_l;
    double err_l;
    double val_r;
    double err_r;
    int32_t ev;
    int32_t node_index;
    int32_t accepted = 0;
    int32_t forced_stop = 0;

    s_gk15(state->f, state->ctx, a, b, &val, &err, &ev);
    state->total_evals += ev;
    node_index = s_trace_add_node(state->trace, parent_index, a, b, val, err, depth);
    tol = s_fmax(tol_abs, state->opts->tol_rel * s_fabs(val));

    if (err <= tol) {
        accepted = 1;
    } else if (depth >= state->max_depth || state->total_evals >= state->opts->max_evals) {
        forced_stop = 1;
        state->limit_hit = 1;
    }

    if (accepted || forced_stop) {
        state->total_subdivisions++;
        s_trace_add_error(state->trace, depth, err, accepted);
        s_trace_add_entry(state->trace, a, b, val, err, tol, depth, ev, accepted);
        s_trace_mark_terminal(state->trace, node_index, accepted);
        *result = val;
        *error = err;
        return;
    }

    s_trace_add_error(state->trace, depth, err, 0);
    s_trace_add_entry(state->trace, a, b, val, err, tol, depth, ev, 0);
    s_trace_mark_split(state->trace, node_index);

    mid = 0.5 * (a + b);
    s_adaptive_rec_ex(state, a, mid, tol_abs * 0.5, depth + 1, node_index, &val_l, &err_l);
    s_adaptive_rec_ex(state, mid, b, tol_abs * 0.5, depth + 1, node_index, &val_r, &err_r);
    *result = val_l + val_r;
    *error = err_l + err_r;
}

typedef struct {
    hala_qd_func_t f;
    void* ctx;
    double a;
} semi_ctx_t;

static double s_semi_transform(double t, void* vctx) {
    semi_ctx_t* sc = (semi_ctx_t*)vctx;
    if (t <= 0.0) return sc->f(sc->a, sc->ctx);
    if (t >= 1.0) return 0.0;
    double omt = 1.0 - t;
    double x = sc->a + t / omt;
    double jac = 1.0 / (omt * omt);
    return sc->f(x, sc->ctx) * jac;
}

typedef struct {
    hala_qd_func2_t f;
    void* ctx;
    double x;
} dbl_inner_ctx_t;

typedef struct {
    hala_qd_func2_t f;
    void* ctx;
    double ay;
    double by;
    hala_qd_options_t inner_opts;
    int32_t total_evals;
    double total_error;
    int32_t inner_converged;
    hala_status_t status;
} dbl_outer_ctx_t;

static double s_dbl_inner(double y, void* vctx) {
    dbl_inner_ctx_t* ic = (dbl_inner_ctx_t*)vctx;
    return ic->f(ic->x, y, ic->ctx);
}

static double s_dbl_outer(double x, void* vctx) {
    dbl_outer_ctx_t* oc = (dbl_outer_ctx_t*)vctx;
    dbl_inner_ctx_t ic;
    hala_qd_result_t inner;
    hala_status_t status;

    ic.f = oc->f;
    ic.ctx = oc->ctx;
    ic.x = x;

    status = hala_qd_adaptive(s_dbl_inner, &ic, oc->ay, oc->by, &oc->inner_opts, &inner);
    if (status != HALA_OK) {
        oc->status = status;
        oc->inner_converged = 0;
        return 0.0;
    }

    oc->total_evals += inner.n_evals;
    oc->total_error += inner.error_estimate;
    if (!inner.converged) oc->inner_converged = 0;
    return inner.value;
}

hala_status_t hala_qd_adaptive_trace(hala_qd_func_t f, void* ctx,
                                       double a, double b,
                                       const hala_qd_options_t* opts,
                                       hala_qd_result_t* result,
                                       hala_qd_trace_record_t* trace) {
    if (!f || !opts || !result) return HALA_ERR_NULL_PTR;
    memset(result, 0, sizeof(*result));
    if (trace) {
        hala_qd_domain_t domain;
        hala_status_t status = hala_qd_domain_make(&domain, HALA_QD_DOMAIN_FINITE, a, b);
        if (status != HALA_OK) return status;
        status = hala_qd_trace_record_init(trace, &domain);
        if (status != HALA_OK) return status;
    }
    if (a == b) {
        result->converged = 1;
        result->n_subdivisions = 1;
        if (trace) {
            int32_t node_index = s_trace_add_node(trace, -1, a, b, 0.0, 0.0, 0);
            s_trace_add_error(trace, 0, 0.0, 1);
            s_trace_add_entry(trace, a, b, 0.0, 0.0, 0.0, 0, 0, 1);
            s_trace_mark_terminal(trace, node_index, 1);
            trace->converged = 1;
        }
        return HALA_OK;
    }

    s_adaptive_state_t state;
    double val, err;
    int32_t max_depth = (opts->max_subdivisions > 0) ? opts->max_subdivisions : 0;

    memset(&state, 0, sizeof(state));
    state.f = f;
    state.ctx = ctx;
    state.opts = opts;
    state.trace = trace;
    state.max_depth = max_depth;

    s_adaptive_rec_ex(&state, a, b, opts->tol_abs, 0, -1, &val, &err);

    result->value = val;
    result->error_estimate = err;
    result->n_evals = state.total_evals;
    result->n_subdivisions = state.total_subdivisions;
    result->converged = (!state.limit_hit &&
                         err <= s_fmax(opts->tol_abs, opts->tol_rel * s_fabs(val))) ? 1 : 0;
    if (trace) trace->converged = result->converged;
    return HALA_OK;
}

hala_status_t hala_qd_adaptive(hala_qd_func_t f, void* ctx,
                                 double a, double b,
                                 const hala_qd_options_t* opts,
                                 hala_qd_result_t* result) {
    return hala_qd_adaptive_trace(f, ctx, a, b, opts, result, NULL);
}

/* ═══════════════════════════════════════════════════════════════════
 * Semi-infinite integral via tanh-sinh
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_qd_semi_infinite(hala_qd_func_t f, void* ctx,
                                      double a, const hala_qd_options_t* opts,
                                      hala_qd_result_t* result) {
    if (!f || !opts || !result) return HALA_ERR_NULL_PTR;
    semi_ctx_t sc;
    hala_qd_result_t local;
    hala_status_t status;

    sc.f = f;
    sc.ctx = ctx;
    sc.a = a;

    status = hala_qd_adaptive(s_semi_transform, &sc, 0.0, 1.0 - 1e-12, opts, &local);
    if (status != HALA_OK) {
        memset(result, 0, sizeof(*result));
        return status;
    }

    *result = local;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Double integral
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_qd_dblquad(hala_qd_func2_t f, void* ctx,
                                double ax, double bx, double ay, double by,
                                const hala_qd_options_t* opts,
                                hala_qd_result_t* result) {
    if (!f || !opts || !result) return HALA_ERR_NULL_PTR;
    dbl_outer_ctx_t outer;
    hala_qd_result_t local;
    hala_status_t status;
    double width;

    memset(result, 0, sizeof(*result));
    if (ax == bx || ay == by) {
        result->converged = 1;
        return HALA_OK;
    }

    memset(&outer, 0, sizeof(outer));
    outer.f = f;
    outer.ctx = ctx;
    outer.ay = ay;
    outer.by = by;
    outer.inner_opts = *opts;
    outer.inner_converged = 1;
    outer.status = HALA_OK;

    width = s_fabs(bx - ax);
    outer.inner_opts.tol_abs = s_fmax(opts->tol_abs * 0.25 / s_fmax(width, 1.0), 1e-15);
    outer.inner_opts.tol_rel = opts->tol_rel * 0.25;

    status = hala_qd_adaptive(s_dbl_outer, &outer, ax, bx, opts, &local);
    if (status != HALA_OK || outer.status != HALA_OK) {
        memset(result, 0, sizeof(*result));
        return status != HALA_OK ? status : outer.status;
    }

    *result = local;
    result->n_evals = outer.total_evals;
    result->error_estimate += outer.total_error;
    result->converged = result->converged && outer.inner_converged;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Tanh-sinh (double exponential) quadrature
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_qd_tanh_sinh(hala_qd_func_t f, void* ctx,
                                  double a, double b, double tol,
                                  hala_qd_result_t* result) {
    if (!f || !result) return HALA_ERR_NULL_PTR;
    memset(result, 0, sizeof(*result));
    if (a == b) {
        result->converged = 1;
        result->n_subdivisions = 1;
        return HALA_OK;
    }

    {
        double mid = 0.5 * (a + b);
        double half = 0.5 * (b - a);
        double pi_2 = 1.5707963267948966;
        double prev_sum = 0.0;
        int32_t total_evals = 0;
        int have_prev = 0;

        for (int32_t level = 0; level < 14; level++) {
            double h = 1.0;
            double sum = 0.0;
            int32_t level_evals = 0;

            for (int32_t i = 0; i < level; i++) h *= 0.5;

            for (int32_t k = 0; k < 4096; k++) {
                double weight;
                double term;

                if (k == 0) {
                    weight = pi_2;
                    term = f(mid, ctx) * weight;
                    sum += term;
                    level_evals++;
                } else {
                    double t = (double)k * h;
                    double u = pi_2 * s_sinh(t);
                    double tanh_u = s_tanh(u);
                    double cosh_u = s_cosh(u);
                    double xoff;

                    weight = pi_2 * s_cosh(t) / (cosh_u * cosh_u);
                    xoff = half * tanh_u;
                    term = (f(mid + xoff, ctx) + f(mid - xoff, ctx)) * weight;
                    sum += term;
                    level_evals += 2;

                    if (k > 8) {
                        double contrib = half * h * s_fabs(term);
                        if ((contrib < tol * 0.125 && tanh_u > 1.0 - 1e-12) ||
                            (contrib < tol * 0.03125 && t > 6.0)) {
                            break;
                        }
                    }
                }
            }

            result->value = sum * half * h;
            total_evals += level_evals;
            result->n_evals = total_evals;
            result->n_subdivisions = 1 << level;
            result->error_estimate = have_prev ? s_fabs(result->value - prev_sum) : 0.0;

            if (have_prev && result->error_estimate <= tol) {
                result->converged = 1;
                return HALA_OK;
            }

            prev_sum = result->value;
            have_prev = 1;
        }
    }

    result->converged = 0;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Clenshaw-Curtis quadrature
 * Uses Chebyshev nodes cos(k*pi/n) and DCT-based weights.
 * ═══════════════════════════════════════════════════════════════════ */

static double s_cos_local(double x) {
    return cos(x);
}

HALA_EXPORT double hala_qd_clenshaw_curtis(hala_qd_func_t f, void* ctx,
                                             double a, double b, int32_t n)
{
    if (!f || n < 1) return 0.0;
    if (n > 256) n = 256;

    {
        int32_t N = n;
        double pi = 3.14159265358979323846;
        double sum = 0.0;
        double w0;

        if (N == 1) {
            return 0.5 * (b - a) * (f(a, ctx) + f(b, ctx));
        }

        w0 = (N % 2 == 0)
            ? 1.0 / ((double)N * (double)N - 1.0)
            : 1.0 / ((double)N * (double)N);

        for (int32_t k = 0; k <= N; k++) {
            double theta = pi * (double)k / (double)N;
            double xi = s_cos_local(theta);
            double xk = 0.5 * ((a + b) + (b - a) * xi);
            double wk;

            if (k == 0 || k == N) {
                wk = w0;
            } else {
                double v = 1.0;
                if (N % 2 == 0) {
                    for (int32_t j = 1; j < N / 2; j++) {
                        v -= 2.0 * s_cos_local(2.0 * (double)j * theta) /
                             (4.0 * (double)j * (double)j - 1.0);
                    }
                    v -= s_cos_local((double)N * theta) /
                         ((double)N * (double)N - 1.0);
                } else {
                    for (int32_t j = 1; j <= (N - 1) / 2; j++) {
                        v -= 2.0 * s_cos_local(2.0 * (double)j * theta) /
                             (4.0 * (double)j * (double)j - 1.0);
                    }
                }
                wk = 2.0 * v / (double)N;
            }

            sum += wk * f(xk, ctx);
        }

        return 0.5 * (b - a) * sum;
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Adaptive Simpson quadrature
 * Recursively subdivides until error estimate < tolerance.
 * ═══════════════════════════════════════════════════════════════════ */

static double s_simpson_rule(double a, double b, double fa, double fm, double fb) {
    return (b - a) / 6.0 * (fa + 4.0 * fm + fb);
}

static double s_adaptive_simpson_rec(hala_qd_func_t f, void* ctx,
                                       double a, double b,
                                       double fa, double fm, double fb,
                                       double whole, double tol,
                                       int32_t depth, int32_t* evals,
                                       int32_t* subdivisions) {
    double m = 0.5 * (a + b);
    double lm = 0.5 * (a + m);
    double rm = 0.5 * (m + b);
    double flm = f(lm, ctx); (*evals)++;
    double frm = f(rm, ctx); (*evals)++;

    double left  = s_simpson_rule(a, m, fa, flm, fm);
    double right = s_simpson_rule(m, b, fm, frm, fb);
    double refined = left + right;

    /* Richardson error estimate: |refined - whole| / 15 */
    double err = s_fabs(refined - whole) / 15.0;

    if (err <= tol || depth <= 0) {
        (*subdivisions)++;
        return refined + (refined - whole) / 15.0; /* Richardson correction */
    }

    double l = s_adaptive_simpson_rec(f, ctx, a, m, fa, flm, fm, left, tol * 0.5,
                                      depth - 1, evals, subdivisions);
    double r = s_adaptive_simpson_rec(f, ctx, m, b, fm, frm, fb, right, tol * 0.5,
                                      depth - 1, evals, subdivisions);
    return l + r;
}

HALA_EXPORT hala_status_t hala_qd_adaptive_simpson(hala_qd_func_t f, void* ctx,
                                                      double a, double b,
                                                      double tol,
                                                      hala_qd_result_t* result) {
    if (!f || !result) return HALA_ERR_NULL_PTR;
    memset(result, 0, sizeof(*result));
    if (a == b) {
        result->converged = 1;
        result->n_subdivisions = 1;
        return HALA_OK;
    }

    double fa = f(a, ctx);
    double fb = f(b, ctx);
    double fm = f(0.5 * (a + b), ctx);
    int32_t evals = 3;
    int32_t subdivisions = 0;

    double whole = s_simpson_rule(a, b, fa, fm, fb);
    double val = s_adaptive_simpson_rec(f, ctx, a, b, fa, fm, fb, whole, tol, 30,
                                        &evals, &subdivisions);

    result->value = val;
    result->error_estimate = tol;
    result->n_evals = evals;
    result->n_subdivisions = subdivisions;
    result->converged = 1;
    return HALA_OK;
}
