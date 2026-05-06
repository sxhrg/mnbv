/**
 * autoselect.c - Algorithm auto-selection and recommendation
 *
 * Implements the public hala_autoselect.h surface with a small
 * rule-based scorer that is consistent with the Rust-side topic model.
 * Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#ifndef HALA_API
#define HALA_API HALA_EXPORT
#endif
#include "../include/hala_autoselect.h"
#include "../include/hala_memory.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef double (*s_score_fn_t)(const HalaProblemParams* params);

typedef struct s_rule {
    const char* name;
    const char* family;
    double expected_cost;
    double expected_accuracy;
    const char* constraints;
    const char* notes;
    s_score_fn_t score_fn;
} s_rule_t;

static double s_clamp01(double value) {
    if (value <= 0.0) {
        return 0.0;
    }
    if (value >= 1.0) {
        return 1.0;
    }
    return value;
}

static int s_isfinite(double value) {
    return value == value && (value - value) == 0.0;
}

static int s_valid_problem_type(HalaProblemType type) {
    return type >= HALA_PROB_ROOT_FINDING && type <= HALA_PROB_OPTIMIZATION;
}

static int s_valid_smoothness(HalaSmoothnessClass smoothness) {
    return smoothness >= HALA_SMOOTH_ANALYTIC && smoothness <= HALA_SMOOTH_DISCONTINUOUS;
}

static int s_validate_params(const HalaProblemParams* params) {
    if (params == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (!s_valid_problem_type(params->type) ||
        !s_valid_smoothness(params->smoothness)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (params->dimension <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_isfinite(params->domain_lo) ||
        !s_isfinite(params->domain_hi) ||
        !s_isfinite(params->tol) ||
        !s_isfinite(params->budget_ms)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (params->domain_hi < params->domain_lo) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!(params->tol > 0.0)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (params->budget_ms < 0.0) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static size_t s_report_capacity(const HalaAutoSelectReport* report) {
    return report != NULL ? report->n_candidates : 0u;
}

static const char* s_smoothness_name(HalaSmoothnessClass smoothness) {
    switch (smoothness) {
        case HALA_SMOOTH_ANALYTIC:
            return "analytic";
        case HALA_SMOOTH_C_INF:
            return "c_inf";
        case HALA_SMOOTH_C_K:
            return "c_k";
        case HALA_SMOOTH_LIPSCHITZ:
            return "lipschitz";
        case HALA_SMOOTH_DISCONTINUOUS:
            return "discontinuous";
        default:
            return "unknown";
    }
}

static double s_adjust_score(double raw_score,
                             const s_rule_t* rule,
                             const HalaProblemParams* params) {
    double score = raw_score;
    if (params->budget_ms > 0.0 && rule->expected_cost > 2.0) {
        score -= 0.1;
    }
    if (params->tol < 1.0e-10) {
        double bonus = (rule->expected_accuracy - 40.0) / 100.0;
        if (bonus > 0.0) {
            score += bonus;
        }
    }
    return s_clamp01(score);
}

static int s_rule_cmp(const HalaAlgorithmCandidate* lhs,
                      const HalaAlgorithmCandidate* rhs) {
    if (lhs->score > rhs->score) {
        return -1;
    }
    if (lhs->score < rhs->score) {
        return 1;
    }
    if (lhs->expected_cost < rhs->expected_cost) {
        return -1;
    }
    if (lhs->expected_cost > rhs->expected_cost) {
        return 1;
    }
    return strcmp(lhs->name, rhs->name);
}

static void s_sort_candidates(HalaAlgorithmCandidate* candidates, size_t count) {
    size_t i;
    for (i = 1; i < count; ++i) {
        HalaAlgorithmCandidate key = candidates[i];
        size_t j = i;
        while (j > 0 && s_rule_cmp(&key, &candidates[j - 1]) < 0) {
            candidates[j] = candidates[j - 1];
            --j;
        }
        candidates[j] = key;
    }
    for (i = 0; i < count; ++i) {
        candidates[i].rank = (int)(i + 1u);
    }
}

static double s_root_brentq_score(const HalaProblemParams* params) {
    double score = 0.8;
    if (params->smoothness == HALA_SMOOTH_DISCONTINUOUS) {
        score -= 0.4;
    }
    if (params->has_singularities) {
        score -= 0.2;
    }
    return s_clamp01(score);
}

static double s_root_newton_score(const HalaProblemParams* params) {
    double score = 0.7;
    if (params->smoothness == HALA_SMOOTH_ANALYTIC) {
        score += 0.2;
    }
    if (params->smoothness == HALA_SMOOTH_DISCONTINUOUS) {
        score = 0.1;
    }
    return s_clamp01(score);
}

static double s_root_bisection_score(const HalaProblemParams* params) {
    double score = 0.5;
    if (params->has_singularities) {
        score += 0.1;
    }
    return s_clamp01(score);
}

static double s_integration_gk_score(const HalaProblemParams* params) {
    double score = 0.85;
    if (params->smoothness == HALA_SMOOTH_ANALYTIC) {
        score += 0.1;
    }
    if (params->has_singularities) {
        score -= 0.3;
    }
    if (params->is_periodic) {
        score -= 0.1;
    }
    return s_clamp01(score);
}

static double s_integration_clenshaw_score(const HalaProblemParams* params) {
    double score = 0.7;
    if (params->is_periodic) {
        score += 0.25;
    }
    if (params->smoothness == HALA_SMOOTH_ANALYTIC) {
        score += 0.1;
    }
    return s_clamp01(score);
}

static double s_integration_legendre_score(const HalaProblemParams* params) {
    double score = 0.6;
    if (params->smoothness == HALA_SMOOTH_ANALYTIC) {
        score += 0.2;
    }
    if (params->has_singularities) {
        score -= 0.4;
    }
    return s_clamp01(score);
}

static double s_integration_tanh_sinh_score(const HalaProblemParams* params) {
    double score = 0.5;
    if (params->has_singularities) {
        score += 0.4;
    }
    return s_clamp01(score);
}

static double s_ode_dopri5_score(const HalaProblemParams* params) {
    double score = 0.8;
    if (params->is_stiff) {
        score -= 0.5;
    }
    return s_clamp01(score);
}

static double s_ode_radau_score(const HalaProblemParams* params) {
    double score = 0.5;
    if (params->is_stiff) {
        score += 0.45;
    }
    return s_clamp01(score);
}

static double s_ode_bdf_score(const HalaProblemParams* params) {
    double score = 0.6;
    if (params->is_stiff) {
        score += 0.2;
    }
    return s_clamp01(score);
}

static double s_interp_cubic_spline_score(const HalaProblemParams* params) {
    double score = 0.8;
    if (params->smoothness == HALA_SMOOTH_DISCONTINUOUS) {
        score -= 0.4;
    }
    return s_clamp01(score);
}

static double s_interp_barycentric_score(const HalaProblemParams* params) {
    double score = 0.65;
    if (params->smoothness == HALA_SMOOTH_ANALYTIC) {
        score += 0.25;
    }
    return s_clamp01(score);
}

static double s_interp_pchip_score(const HalaProblemParams* params) {
    double score = 0.6;
    if (params->has_singularities) {
        score += 0.1;
    }
    return s_clamp01(score);
}

static double s_opt_lbfgs_score(const HalaProblemParams* params) {
    double score = 0.75;
    if (params->dimension > 10) {
        score += 0.15;
    }
    if (params->smoothness == HALA_SMOOTH_ANALYTIC) {
        score += 0.1;
    }
    return s_clamp01(score);
}

static double s_opt_nelder_mead_score(const HalaProblemParams* params) {
    double score = 0.6;
    if (params->dimension <= 5) {
        score += 0.2;
    }
    if (params->smoothness == HALA_SMOOTH_DISCONTINUOUS) {
        score += 0.1;
    }
    return s_clamp01(score);
}

static double s_opt_golden_section_score(const HalaProblemParams* params) {
    double score = 0.4;
    if (params->dimension == 1) {
        score += 0.5;
    }
    return s_clamp01(score);
}

static const s_rule_t s_root_rules[] = {
    {
        "brentq",
        "rootfind",
        1.0,
        52.0,
        "continuous function with a sign-changing bracket",
        "Robust first choice for bracketed root finding.",
        s_root_brentq_score,
    },
    {
        "newton_raphson",
        "rootfind",
        0.6,
        52.0,
        "requires derivative information and a smooth local model",
        "Fast local convergence when a good initial guess is available.",
        s_root_newton_score,
    },
    {
        "bisection",
        "rootfind",
        2.0,
        48.0,
        "continuous function with a sign-changing bracket",
        "Most conservative choice when robustness dominates speed.",
        s_root_bisection_score,
    },
};

static const s_rule_t s_integration_rules[] = {
    {
        "gauss_kronrod_g7k15",
        "quadrature",
        1.0,
        50.0,
        "smooth finite-interval integrand",
        "Adaptive Gauss-Kronrod is the default smooth quadrature choice.",
        s_integration_gk_score,
    },
    {
        "clenshaw_curtis",
        "quadrature",
        1.2,
        50.0,
        "smooth finite-interval or periodic integrand",
        "Chebyshev-style sampling works well for periodic structure.",
        s_integration_clenshaw_score,
    },
    {
        "gauss_legendre_n32",
        "quadrature",
        0.5,
        45.0,
        "analytic integrand with a fixed-order budget",
        "Low fixed cost when the integrand is smooth and well behaved.",
        s_integration_legendre_score,
    },
    {
        "tanh_sinh",
        "quadrature",
        1.5,
        50.0,
        "endpoint singularities or sharp boundary layers",
        "Best suited to endpoint singular behavior and heavy tails.",
        s_integration_tanh_sinh_score,
    },
};

static const s_rule_t s_ode_rules[] = {
    {
        "dopri5",
        "ode",
        1.0,
        45.0,
        "non-stiff initial-value ODE",
        "Dormand-Prince RK45 is the default non-stiff time integrator.",
        s_ode_dopri5_score,
    },
    {
        "radau_iia",
        "ode",
        3.0,
        50.0,
        "stiff ODE system",
        "Implicit Radau is the preferred stiff-system solver.",
        s_ode_radau_score,
    },
    {
        "bdf_adams",
        "ode",
        2.0,
        48.0,
        "moderately stiff or long-horizon ODE",
        "Multistep methods trade startup cost for long-run efficiency.",
        s_ode_bdf_score,
    },
};

static const s_rule_t s_interpolation_rules[] = {
    {
        "cubic_spline",
        "interpolation",
        1.0,
        40.0,
        "smooth sampled data",
        "General-purpose cubic spline interpolation.",
        s_interp_cubic_spline_score,
    },
    {
        "barycentric_rational",
        "interpolation",
        1.5,
        50.0,
        "analytic target with high-accuracy needs",
        "Rational barycentric interpolation favors smooth analytic data.",
        s_interp_barycentric_score,
    },
    {
        "pchip",
        "interpolation",
        0.8,
        35.0,
        "shape-preserving monotone data",
        "PCHIP helps avoid overshoot near non-smooth transitions.",
        s_interp_pchip_score,
    },
};

static const s_rule_t s_optimization_rules[] = {
    {
        "lbfgs",
        "optimization",
        1.0,
        45.0,
        "smooth high-dimensional objective",
        "L-BFGS is the default smooth large-scale optimizer.",
        s_opt_lbfgs_score,
    },
    {
        "nelder_mead",
        "optimization",
        2.0,
        35.0,
        "low-dimensional or derivative-free search",
        "Simplex search is useful when derivatives are unavailable.",
        s_opt_nelder_mead_score,
    },
    {
        "golden_section",
        "optimization",
        0.8,
        48.0,
        "one-dimensional unimodal objective",
        "Golden-section search is the stable one-dimensional choice.",
        s_opt_golden_section_score,
    },
};

static const s_rule_t* s_rules_for_problem(HalaProblemType type, size_t* count) {
    if (count == NULL) {
        return NULL;
    }
    switch (type) {
        case HALA_PROB_ROOT_FINDING:
            *count = sizeof(s_root_rules) / sizeof(s_root_rules[0]);
            return s_root_rules;
        case HALA_PROB_INTEGRATION:
            *count = sizeof(s_integration_rules) / sizeof(s_integration_rules[0]);
            return s_integration_rules;
        case HALA_PROB_ODE:
            *count = sizeof(s_ode_rules) / sizeof(s_ode_rules[0]);
            return s_ode_rules;
        case HALA_PROB_INTERPOLATION:
            *count = sizeof(s_interpolation_rules) / sizeof(s_interpolation_rules[0]);
            return s_interpolation_rules;
        case HALA_PROB_OPTIMIZATION:
            *count = sizeof(s_optimization_rules) / sizeof(s_optimization_rules[0]);
            return s_optimization_rules;
        default:
            *count = 0;
            return NULL;
    }
}

static void s_fill_candidate(HalaAlgorithmCandidate* dst,
                             const s_rule_t* rule,
                             const HalaProblemParams* params) {
    const double raw_score = rule->score_fn(params);
    dst->name = rule->name;
    dst->family = rule->family;
    dst->expected_cost = rule->expected_cost;
    dst->expected_accuracy = rule->expected_accuracy;
    dst->score = s_adjust_score(raw_score, rule, params);
    dst->rank = 0;
    dst->constraints = rule->constraints;
    dst->notes = rule->notes;
}

static const s_rule_t* s_find_rule_by_name(const char* algo_name,
                                           const HalaProblemParams* params) {
    size_t i;
    size_t count = 0;
    const s_rule_t* rules = NULL;

    if (algo_name == NULL || params == NULL) {
        return NULL;
    }

    rules = s_rules_for_problem(params->type, &count);
    if (rules == NULL) {
        return NULL;
    }

    for (i = 0; i < count; ++i) {
        if (strcmp(rules[i].name, algo_name) == 0) {
            return &rules[i];
        }
    }
    return NULL;
}

static int s_report_append(char* buf, int buf_size, int* used, const char* fmt, ...) {
    int remaining = 0;
    int written = 0;
    va_list args;

    if (buf == NULL || used == NULL || fmt == NULL || buf_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    if (*used >= buf_size) {
        buf[buf_size - 1] = '\0';
        return HALA_ERR_SHAPE;
    }

    remaining = buf_size - *used;
    va_start(args, fmt);
    written = vsnprintf(buf + *used, (size_t)remaining, fmt, args);
    va_end(args);

    if (written < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (written >= remaining) {
        *used = buf_size - 1;
        buf[buf_size - 1] = '\0';
        return HALA_ERR_SHAPE;
    }

    *used += written;
    return HALA_OK;
}

HALA_API HalaProblemParams hala_problem_params_default(HalaProblemType type) {
    HalaProblemParams params;
    params.type = type;
    params.dimension = 1;
    params.domain_lo = 0.0;
    params.domain_hi = 1.0;
    params.tol = 1.0e-8;
    params.is_stiff = 0;
    params.smoothness = HALA_SMOOTH_ANALYTIC;
    params.has_singularities = 0;
    params.is_periodic = 0;
    params.budget_ms = 0.0;
    return params;
}

HALA_API HalaAutoSelectReport* hala_autoselect_report_new(size_t capacity) {
    HalaAutoSelectReport* report = NULL;

    if (capacity == 0u) {
        return NULL;
    }

    report = (HalaAutoSelectReport*)hala_calloc(1u, sizeof(*report));
    if (report == NULL) {
        return NULL;
    }

    report->candidates =
        (HalaAlgorithmCandidate*)hala_calloc(capacity, sizeof(*report->candidates));
    if (report->candidates == NULL) {
        hala_free(report);
        return NULL;
    }

    report->n_candidates = capacity;
    report->best_index = -1;
    report->reasoning = NULL;
    report->problem = hala_problem_params_default(HALA_PROB_ROOT_FINDING);
    return report;
}

HALA_API void hala_autoselect_report_free(HalaAutoSelectReport* report) {
    if (report == NULL) {
        return;
    }
    hala_free(report->candidates);
    hala_free(report);
}

HALA_API int hala_auto_select(const HalaProblemParams* params,
                              HalaAutoSelectReport* out) {
    HalaAlgorithmCandidate ranked[4];
    size_t rule_count = 0u;
    size_t copy_count = 0u;
    size_t capacity = 0u;
    size_t i;
    const s_rule_t* rules = NULL;
    int status = s_validate_params(params);

    if (status != HALA_OK) {
        return status;
    }
    if (out == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (out->candidates == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    /* n_candidates is treated as input capacity and overwritten with output size. */
    capacity = s_report_capacity(out);
    if (capacity == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    rules = s_rules_for_problem(params->type, &rule_count);
    if (rules == NULL || rule_count == 0u || rule_count > sizeof(ranked) / sizeof(ranked[0])) {
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0u; i < rule_count; ++i) {
        s_fill_candidate(&ranked[i], &rules[i], params);
    }
    s_sort_candidates(ranked, rule_count);

    copy_count = rule_count < capacity ? rule_count : capacity;
    memset(out->candidates, 0, capacity * sizeof(*out->candidates));
    for (i = 0u; i < copy_count; ++i) {
        out->candidates[i] = ranked[i];
    }

    out->n_candidates = copy_count;
    out->best_index = copy_count > 0u ? 0 : -1;
    out->reasoning = copy_count > 0u ? out->candidates[0].notes : "no recommendation";
    out->problem = *params;
    return HALA_OK;
}

HALA_API const char* hala_best_algorithm(const HalaProblemParams* params) {
    size_t i;
    size_t rule_count = 0u;
    const s_rule_t* rules = NULL;
    const s_rule_t* best_rule = NULL;
    double best_score = -1.0;

    if (s_validate_params(params) != HALA_OK) {
        return "none";
    }

    rules = s_rules_for_problem(params->type, &rule_count);
    if (rules == NULL || rule_count == 0u) {
        return "none";
    }

    for (i = 0u; i < rule_count; ++i) {
        const double score = s_adjust_score(rules[i].score_fn(params), &rules[i], params);
        if (best_rule == NULL ||
            score > best_score ||
            (score == best_score && rules[i].expected_cost < best_rule->expected_cost)) {
            best_rule = &rules[i];
            best_score = score;
        }
    }

    return best_rule != NULL ? best_rule->name : "none";
}

HALA_API double hala_score_candidate(const char* algo_name,
                                     const HalaProblemParams* params) {
    const s_rule_t* rule = NULL;

    if (s_validate_params(params) != HALA_OK || algo_name == NULL) {
        return 0.0;
    }

    rule = s_find_rule_by_name(algo_name, params);
    if (rule == NULL) {
        return 0.0;
    }
    return s_adjust_score(rule->score_fn(params), rule, params);
}

HALA_API int hala_autoselect_report_str(const HalaAutoSelectReport* report,
                                        char* buf,
                                        int buf_size) {
    int used = 0;
    int status = HALA_OK;
    size_t i;
    const char* best_name = "none";

    if (report == NULL || buf == NULL || buf_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    buf[0] = '\0';
    if (report->best_index >= 0 &&
        (size_t)report->best_index < report->n_candidates) {
        best_name = report->candidates[report->best_index].name;
    }

    status = s_report_append(
        buf,
        buf_size,
        &used,
        "AutoSelectReport(best=%s, candidates=%zu)\n"
        "reason=%s\n"
        "problem: type=%d dim=%d smooth=%s stiff=%d singular=%d periodic=%d tol=%.3e budget_ms=%.3f\n",
        best_name,
        report->n_candidates,
        report->reasoning != NULL ? report->reasoning : "",
        (int)report->problem.type,
        report->problem.dimension,
        s_smoothness_name(report->problem.smoothness),
        report->problem.is_stiff ? 1 : 0,
        report->problem.has_singularities ? 1 : 0,
        report->problem.is_periodic ? 1 : 0,
        report->problem.tol,
        report->problem.budget_ms
    );
    if (status != HALA_OK) {
        return status;
    }

    for (i = 0u; i < report->n_candidates; ++i) {
        const HalaAlgorithmCandidate* candidate = &report->candidates[i];
        status = s_report_append(
            buf,
            buf_size,
            &used,
            "%d. %s [%s] score=%.3f cost=%.2f acc=%.1f constraints=%s notes=%s\n",
            candidate->rank,
            candidate->name != NULL ? candidate->name : "",
            candidate->family != NULL ? candidate->family : "",
            candidate->score,
            candidate->expected_cost,
            candidate->expected_accuracy,
            candidate->constraints != NULL ? candidate->constraints : "",
            candidate->notes != NULL ? candidate->notes : ""
        );
        if (status != HALA_OK) {
            return status;
        }
    }

    return used;
}
