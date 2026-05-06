/**
 * series.c - Sequences, series and convergence control
 * Topic 12. Pure C11, no external dependencies.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_series.h"

#include <float.h>
#include <math.h>
#include <string.h>

#define HALA_SR_MAX_ACCEL_INPUT 64
#define HALA_SR_MAX_LEVIN_INPUT 32
#define HALA_SR_PI 3.14159265358979323846264338327950288

typedef struct {
    hala_sr_term_func_t abs_term;
    void* inner_ctx;
} s_alt_term_ctx_t;

static double s_absd(double x) {
    return fabs(x);
}

static double s_positive_tol(double x) {
    return (x > 0.0) ? x : DBL_EPSILON;
}

static double s_eval_limit(const hala_sr_criterion_card_t* card, double partial_sum) {
    return s_positive_tol(card->tol_abs) + s_positive_tol(card->tol_rel) * (1.0 + s_absd(partial_sum));
}

static int s_sign_changed(double a, double b) {
    if (a == 0.0 || b == 0.0) {
        return 1;
    }
    return (a < 0.0 && b > 0.0) || (a > 0.0 && b < 0.0);
}

static hala_status_t s_prepare_card(const hala_sr_criterion_card_t* input,
                                    hala_sr_criterion_card_t* card) {
    if (!card) {
        return HALA_ERR_NULL_PTR;
    }

    if (input) {
        *card = *input;
    } else {
        hala_status_t status = hala_sr_criterion_default(card);
        if (status != HALA_OK) {
            return status;
        }
    }

    if (card->kind < HALA_SR_CRITERION_MIXED || card->kind > HALA_SR_CRITERION_ALTERNATING) {
        return HALA_ERR_INVALID_ARG;
    }

    card->tol_abs = s_positive_tol(card->tol_abs);
    card->tol_rel = s_positive_tol(card->tol_rel);
    if (card->min_terms <= 0) {
        card->min_terms = 1;
    }
    if (card->consecutive_passes <= 0) {
        card->consecutive_passes = 1;
    }

    return HALA_OK;
}

static void s_update_cache(hala_sr_term_cache_t* cache, double term, double partial_sum) {
    double abs_term = s_absd(term);

    cache->partial_sum = partial_sum;
    cache->abs_sum += abs_term;
    cache->last_term = term;
    if (abs_term > cache->max_abs_term) {
        cache->max_abs_term = abs_term;
    }
    cache->terms_used += 1;
}

static void s_set_truncation_last_term(hala_sr_truncation_desc_t* truncation, double last_abs) {
    truncation->model = HALA_SR_TAIL_LAST_TERM;
    truncation->estimate = last_abs;
    truncation->bound = last_abs;
    truncation->ratio_hint = 0.0;
    truncation->certified = 0;
}

static void s_finalize_truncation(const hala_sr_criterion_card_t* card,
                                  double prev_abs,
                                  double last_abs,
                                  int alternating_ok,
                                  int monotone_ok,
                                  hala_sr_truncation_desc_t* truncation) {
    memset(truncation, 0, sizeof(*truncation));

    if (card->kind == HALA_SR_CRITERION_ALTERNATING && alternating_ok && monotone_ok) {
        truncation->model = HALA_SR_TAIL_ALTERNATING;
        truncation->estimate = last_abs;
        truncation->bound = last_abs;
        truncation->ratio_hint = (prev_abs > DBL_MIN) ? last_abs / prev_abs : 0.0;
        truncation->certified = 1;
        return;
    }

    if (prev_abs > DBL_MIN) {
        double ratio = last_abs / prev_abs;
        if (ratio >= 0.0 && ratio < 1.0) {
            truncation->model = HALA_SR_TAIL_GEOMETRIC;
            truncation->estimate = last_abs * ratio / (1.0 - ratio);
            truncation->bound = truncation->estimate;
            truncation->ratio_hint = ratio;
            truncation->certified = 1;
            return;
        }
    }

    s_set_truncation_last_term(truncation, last_abs);
}

static double s_alternating_signed_term(int64_t n, void* ctx) {
    s_alt_term_ctx_t* alt = (s_alt_term_ctx_t*)ctx;
    double value = s_absd(alt->abs_term(n, alt->inner_ctx));
    return (n & 1) ? -value : value;
}

static hala_status_t s_euler_from_abs_terms(const double* abs_terms, int32_t n_terms, double* result) {
    double work[HALA_SR_MAX_ACCEL_INPUT];
    double sum = 0.0;
    int32_t count;

    if (!abs_terms || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (n_terms <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    count = (n_terms < HALA_SR_MAX_ACCEL_INPUT) ? n_terms : HALA_SR_MAX_ACCEL_INPUT;
    for (int32_t i = 0; i < count; ++i) {
        work[i] = s_absd(abs_terms[i]);
    }

    for (int32_t order = 0; order < count; ++order) {
        sum += ldexp(work[0], -(order + 1));
        for (int32_t i = 0; i < count - order - 1; ++i) {
            work[i] = work[i] - work[i + 1];
        }
    }

    *result = sum;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_criterion_default(hala_sr_criterion_card_t* card) {
    if (!card) {
        return HALA_ERR_NULL_PTR;
    }

    card->kind = HALA_SR_CRITERION_MIXED;
    card->tol_abs = 1e-12;
    card->tol_rel = 1e-12;
    card->min_terms = 1;
    card->consecutive_passes = 2;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_term_cache_reset(hala_sr_term_cache_t* cache, int64_t first_index) {
    if (!cache) {
        return HALA_ERR_NULL_PTR;
    }

    memset(cache, 0, sizeof(*cache));
    cache->first_index = first_index;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_sum_with_card(hala_sr_term_func_t term, void* ctx,
                                                int64_t n_start, int64_t max_terms,
                                                const hala_sr_criterion_card_t* card,
                                                hala_sr_term_cache_t* cache,
                                                hala_sr_truncation_desc_t* truncation,
                                                hala_sr_result_t* result) {
    hala_sr_criterion_card_t local_card;
    hala_sr_term_cache_t local_cache;
    hala_sr_truncation_desc_t local_truncation;
    hala_sr_term_cache_t* out_cache = cache ? cache : &local_cache;
    hala_sr_truncation_desc_t* out_truncation = truncation ? truncation : &local_truncation;
    double partial_sum = 0.0;
    double prev_term = 0.0;
    double prev_abs = 0.0;
    int pass_count = 0;
    int alternating_ok = 1;
    int monotone_ok = 1;

    if (!term || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (max_terms <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    if (s_prepare_card(card, &local_card) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_sr_term_cache_reset(out_cache, n_start);
    memset(out_truncation, 0, sizeof(*out_truncation));
    memset(result, 0, sizeof(*result));
    result->status = HALA_SR_MAX_TERMS;

    for (int64_t i = 0; i < max_terms; ++i) {
        double value = term(n_start + i, ctx);
        double abs_value;
        int criterion_met = 0;

        if (!isfinite(value)) {
            result->partial_sum = partial_sum;
            result->last_term = value;
            result->error_estimate = INFINITY;
            result->terms_used = out_cache->terms_used;
            result->status = HALA_SR_DIVERGED;
            out_truncation->model = HALA_SR_TAIL_NONE;
            return HALA_OK;
        }

        partial_sum += value;
        abs_value = s_absd(value);
        s_update_cache(out_cache, value, partial_sum);

        if (i > 0) {
            if (!s_sign_changed(prev_term, value)) {
                alternating_ok = 0;
            }
            if (abs_value > prev_abs * (1.0 + 16.0 * DBL_EPSILON)) {
                monotone_ok = 0;
            }
        }

        switch (local_card.kind) {
            case HALA_SR_CRITERION_ABSOLUTE:
                criterion_met = abs_value <= local_card.tol_abs;
                break;
            case HALA_SR_CRITERION_RELATIVE:
                criterion_met = abs_value <= local_card.tol_rel * (1.0 + s_absd(partial_sum));
                break;
            case HALA_SR_CRITERION_ALTERNATING:
                criterion_met = alternating_ok && monotone_ok && (abs_value <= s_eval_limit(&local_card, partial_sum));
                break;
            case HALA_SR_CRITERION_MIXED:
            default:
                criterion_met = abs_value <= s_eval_limit(&local_card, partial_sum);
                break;
        }

        if (out_cache->terms_used >= local_card.min_terms && criterion_met) {
            pass_count += 1;
        } else {
            pass_count = 0;
        }

        if (pass_count >= local_card.consecutive_passes) {
            s_finalize_truncation(&local_card, prev_abs, abs_value, alternating_ok, monotone_ok, out_truncation);
            result->partial_sum = partial_sum;
            result->last_term = value;
            result->error_estimate = out_truncation->bound;
            result->terms_used = out_cache->terms_used;
            result->status = HALA_SR_CONVERGED;
            return HALA_OK;
        }

        prev_term = value;
        prev_abs = abs_value;
    }

    s_finalize_truncation(&local_card, prev_abs, s_absd(out_cache->last_term), alternating_ok, monotone_ok, out_truncation);
    result->partial_sum = partial_sum;
    result->last_term = out_cache->last_term;
    result->error_estimate = out_truncation->bound;
    result->terms_used = out_cache->terms_used;
    result->status = HALA_SR_MAX_TERMS;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_sum(hala_sr_term_func_t term, void* ctx,
                                      int64_t n_start, int64_t max_terms,
                                      double tol, hala_sr_result_t* result) {
    hala_sr_criterion_card_t card;

    if (!result) {
        return HALA_ERR_NULL_PTR;
    }
    if (hala_sr_criterion_default(&card) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    card.kind = HALA_SR_CRITERION_MIXED;
    card.tol_abs = tol;
    card.tol_rel = tol;
    card.consecutive_passes = 1;
    return hala_sr_sum_with_card(term, ctx, n_start, max_terms, &card, NULL, NULL, result);
}

HALA_EXPORT hala_status_t hala_sr_sum_alternating(hala_sr_term_func_t abs_term, void* ctx,
                                                  int64_t max_terms, double tol,
                                                  hala_sr_result_t* result) {
    hala_sr_criterion_card_t card;
    s_alt_term_ctx_t alt;

    if (!abs_term || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (hala_sr_criterion_default(&card) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    alt.abs_term = abs_term;
    alt.inner_ctx = ctx;

    card.kind = HALA_SR_CRITERION_ALTERNATING;
    card.tol_abs = tol;
    card.tol_rel = tol;
    card.consecutive_passes = 1;
    return hala_sr_sum_with_card(s_alternating_signed_term, &alt, 0, max_terms, &card, NULL, NULL, result);
}

HALA_EXPORT double hala_sr_aitken(double s0, double s1, double s2) {
    double d1 = s1 - s0;
    double d2 = s2 - s1;
    double dd = d2 - d1;

    if (s_absd(dd) <= DBL_MIN) {
        return s2;
    }
    return s0 - (d1 * d1) / dd;
}

HALA_EXPORT hala_status_t hala_sr_wynn_epsilon(const double* sums, int32_t n, double* result) {
    double epsilon[HALA_SR_MAX_ACCEL_INPUT][HALA_SR_MAX_ACCEL_INPUT + 1];
    double best;
    int32_t count;

    if (!sums || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (n <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    count = (n < HALA_SR_MAX_ACCEL_INPUT) ? n : HALA_SR_MAX_ACCEL_INPUT;
    memset(epsilon, 0, sizeof(epsilon));
    for (int32_t i = 0; i < count; ++i) {
        epsilon[i][1] = sums[i];
    }

    best = sums[count - 1];
    for (int32_t k = 1; k < count; ++k) {
        for (int32_t i = 0; i < count - k; ++i) {
            double diff = epsilon[i + 1][k] - epsilon[i][k];
            if (!isfinite(diff) || s_absd(diff) <= DBL_MIN) {
                epsilon[i][k + 1] = HUGE_VAL;
            } else {
                epsilon[i][k + 1] = epsilon[i + 1][k - 1] + 1.0 / diff;
            }
        }
        if (((k + 1) & 1) == 1 && isfinite(epsilon[0][k + 1])) {
            best = epsilon[0][k + 1];
        }
    }

    *result = best;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_euler_transform(hala_sr_term_func_t abs_term, void* ctx,
                                                  int32_t n_terms, double* result) {
    double abs_terms[HALA_SR_MAX_ACCEL_INPUT];
    int32_t count;

    if (!abs_term || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (n_terms <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    count = (n_terms < HALA_SR_MAX_ACCEL_INPUT) ? n_terms : HALA_SR_MAX_ACCEL_INPUT;
    for (int32_t i = 0; i < count; ++i) {
        abs_terms[i] = s_absd(abs_term((int64_t)i, ctx));
    }
    return s_euler_from_abs_terms(abs_terms, count, result);
}

HALA_EXPORT hala_status_t hala_sr_richardson(const double* approx, int32_t n,
                                             double ratio, double* result) {
    double table[HALA_SR_MAX_ACCEL_INPUT][HALA_SR_MAX_ACCEL_INPUT];
    int32_t count;

    if (!approx || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (n < 2 || ratio <= 1.0) {
        return HALA_ERR_INVALID_ARG;
    }

    count = (n < HALA_SR_MAX_ACCEL_INPUT) ? n : HALA_SR_MAX_ACCEL_INPUT;
    memset(table, 0, sizeof(table));
    for (int32_t i = 0; i < count; ++i) {
        table[i][0] = approx[i];
    }

    for (int32_t col = 1; col < count; ++col) {
        double ratio_power = pow(ratio, (double)col);
        double denom = ratio_power - 1.0;
        if (s_absd(denom) <= DBL_MIN) {
            return HALA_ERR_INVALID_ARG;
        }
        for (int32_t row = 0; row < count - col; ++row) {
            table[row][col] = (ratio_power * table[row + 1][col - 1] - table[row][col - 1]) / denom;
        }
    }

    *result = table[0][count - 1];
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_levin_u(const double* terms, int32_t n, double* result) {
    double numerator[HALA_SR_MAX_LEVIN_INPUT];
    double denominator[HALA_SR_MAX_LEVIN_INPUT];
    double partial_sum = 0.0;
    int32_t count;
    int32_t order;

    if (!terms || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (n < 2) {
        return HALA_ERR_INVALID_ARG;
    }

    count = (n < HALA_SR_MAX_LEVIN_INPUT) ? n : HALA_SR_MAX_LEVIN_INPUT;
    order = count - 1;

    for (int32_t i = 0; i < count; ++i) {
        double omega;
        double scale;

        partial_sum += terms[i];
        omega = (double)(i + 1) * terms[i];
        if (!isfinite(omega) || s_absd(omega) <= DBL_MIN) {
            omega = (omega < 0.0) ? -DBL_MIN : DBL_MIN;
        }

        scale = (order > 1) ? pow((double)(i + 1), (double)(order - 1)) : 1.0;
        numerator[i] = scale * partial_sum / omega;
        denominator[i] = scale / omega;
    }

    for (int32_t step = 0; step < order; ++step) {
        for (int32_t i = 0; i < count - step - 1; ++i) {
            numerator[i] = numerator[i + 1] - numerator[i];
            denominator[i] = denominator[i + 1] - denominator[i];
        }
    }

    if (s_absd(denominator[0]) <= DBL_MIN || !isfinite(denominator[0])) {
        *result = partial_sum;
    } else {
        *result = numerator[0] / denominator[0];
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_accelerate_record(const double* partial_sums, int32_t n,
                                                    hala_sr_accel_t method,
                                                    double* result,
                                                    hala_sr_accel_record_t* record) {
    const double* window;
    double terms[HALA_SR_MAX_ACCEL_INPUT];
    double abs_terms[HALA_SR_MAX_ACCEL_INPUT];
    double accelerated;
    int32_t count;

    if (!partial_sums || !result) {
        return HALA_ERR_NULL_PTR;
    }
    if (n <= 0) {
        return HALA_ERR_INVALID_ARG;
    }

    count = (n < HALA_SR_MAX_ACCEL_INPUT) ? n : HALA_SR_MAX_ACCEL_INPUT;
    window = partial_sums + (n - count);
    accelerated = window[count - 1];

    switch (method) {
        case HALA_SR_ACCEL_NONE:
            break;
        case HALA_SR_ACCEL_AITKEN:
            if (count < 3) {
                return HALA_ERR_INVALID_ARG;
            }
            accelerated = hala_sr_aitken(window[count - 3], window[count - 2], window[count - 1]);
            break;
        case HALA_SR_ACCEL_EPSILON:
            if (hala_sr_wynn_epsilon(window, count, &accelerated) != HALA_OK) {
                return HALA_ERR_INVALID_ARG;
            }
            break;
        case HALA_SR_ACCEL_RICHARDSON:
            if (count < 2 || hala_sr_richardson(window, count, 2.0, &accelerated) != HALA_OK) {
                return HALA_ERR_INVALID_ARG;
            }
            break;
        case HALA_SR_ACCEL_LEVIN:
            terms[0] = window[0];
            for (int32_t i = 1; i < count; ++i) {
                terms[i] = window[i] - window[i - 1];
            }
            if (hala_sr_levin_u(terms, count, &accelerated) != HALA_OK) {
                return HALA_ERR_INVALID_ARG;
            }
            break;
        case HALA_SR_ACCEL_EULER: {
            double sign0;
            terms[0] = window[0];
            for (int32_t i = 1; i < count; ++i) {
                terms[i] = window[i] - window[i - 1];
            }
            sign0 = (terms[0] < 0.0) ? -1.0 : 1.0;
            for (int32_t i = 0; i < count; ++i) {
                abs_terms[i] = s_absd(terms[i]);
                if (i > 0 && !s_sign_changed(terms[i - 1], terms[i])) {
                    return HALA_ERR_INVALID_ARG;
                }
            }
            if (s_euler_from_abs_terms(abs_terms, count, &accelerated) != HALA_OK) {
                return HALA_ERR_INVALID_ARG;
            }
            accelerated *= sign0;
            break;
        }
        default:
            return HALA_ERR_INVALID_ARG;
    }

    *result = accelerated;
    if (record) {
        record->method = method;
        record->inputs_used = count;
        record->baseline_value = window[count - 1];
        record->accelerated_value = accelerated;
        record->delta = accelerated - record->baseline_value;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sr_accelerate(const double* partial_sums, int32_t n,
                                             hala_sr_accel_t method, double* result) {
    return hala_sr_accelerate_record(partial_sums, n, method, result, NULL);
}

HALA_EXPORT double hala_sr_exp_series(double x, int32_t max_terms, double tol) {
    double sum = 1.0;
    double term = 1.0;
    double target = s_positive_tol(tol);

    if (max_terms <= 0) {
        return 1.0;
    }

    for (int32_t n = 1; n <= max_terms; ++n) {
        term *= x / (double)n;
        sum += term;
        if (s_absd(term) <= target * (1.0 + s_absd(sum))) {
            break;
        }
    }
    return sum;
}

HALA_EXPORT double hala_sr_sin_series(double x, int32_t max_terms, double tol) {
    double y = remainder(x, 2.0 * HALA_SR_PI);
    double sum = y;
    double term = y;
    double y2 = y * y;
    double target = s_positive_tol(tol);

    if (max_terms <= 0) {
        return y;
    }

    for (int32_t n = 1; n <= max_terms; ++n) {
        term *= -y2 / ((double)(2 * n) * (double)(2 * n + 1));
        sum += term;
        if (s_absd(term) <= target * (1.0 + s_absd(sum))) {
            break;
        }
    }
    return sum;
}

HALA_EXPORT double hala_sr_cos_series(double x, int32_t max_terms, double tol) {
    double y = remainder(x, 2.0 * HALA_SR_PI);
    double sum = 1.0;
    double term = 1.0;
    double y2 = y * y;
    double target = s_positive_tol(tol);

    if (max_terms <= 0) {
        return 1.0;
    }

    for (int32_t n = 1; n <= max_terms; ++n) {
        term *= -y2 / ((double)(2 * n - 1) * (double)(2 * n));
        sum += term;
        if (s_absd(term) <= target * (1.0 + s_absd(sum))) {
            break;
        }
    }
    return sum;
}

HALA_EXPORT double hala_sr_ln1p_series(double x, int32_t max_terms, double tol) {
    double y;
    double y2;
    double term;
    double sum = 0.0;
    double target = s_positive_tol(tol);

    if (x <= -1.0) {
        return NAN;
    }
    if (max_terms <= 0 || x == 0.0) {
        return 0.0;
    }

    y = x / (2.0 + x);
    y2 = y * y;
    term = y;

    for (int32_t n = 0; n < max_terms; ++n) {
        double add = term / (double)(2 * n + 1);
        sum += add;
        if (s_absd(add) <= target * (1.0 + s_absd(sum))) {
            break;
        }
        term *= y2;
    }
    return 2.0 * sum;
}

static double s_atan_series_core(double x, int32_t max_terms, double tol) {
    double sum = 0.0;
    double term = x;
    double x2 = x * x;
    double target = s_positive_tol(tol);

    for (int32_t n = 0; n < max_terms; ++n) {
        double add = term / (double)(2 * n + 1);
        sum += add;
        if (s_absd(add) <= target * (1.0 + s_absd(sum))) {
            break;
        }
        term *= -x2;
    }
    return sum;
}

HALA_EXPORT double hala_sr_atan_series(double x, int32_t max_terms, double tol) {
    double ax = s_absd(x);

    if (max_terms <= 0) {
        return 0.0;
    }
    if (ax > 1.0) {
        double base = (x > 0.0) ? (0.5 * HALA_SR_PI) : (-0.5 * HALA_SR_PI);
        return base - s_atan_series_core(1.0 / x, max_terms, tol);
    }
    if (ax > 0.5) {
        double reduced = x / (1.0 + sqrt(1.0 + x * x));
        return 2.0 * s_atan_series_core(reduced, max_terms, tol);
    }
    return s_atan_series_core(x, max_terms, tol);
}

HALA_EXPORT int32_t hala_sr_ratio_test(hala_sr_term_func_t term, void* ctx,
                                       int64_t n_start, int32_t n_check) {
    double ratio_sum = 0.0;
    int32_t count = 0;
    double prev;

    if (!term) {
        return -1;
    }
    if (n_check <= 0) {
        return 0;
    }

    prev = s_absd(term(n_start, ctx));
    for (int32_t i = 1; i <= n_check; ++i) {
        double current = s_absd(term(n_start + i, ctx));
        if (prev > DBL_MIN) {
            ratio_sum += current / prev;
            count += 1;
        }
        prev = current;
    }

    if (count == 0) {
        return 0;
    }

    ratio_sum /= (double)count;
    if (ratio_sum < 0.99) {
        return 1;
    }
    if (ratio_sum > 1.01) {
        return -1;
    }
    return 0;
}

HALA_EXPORT int32_t hala_sr_root_test(hala_sr_term_func_t term, void* ctx,
                                      int64_t n_start, int32_t n_check) {
    double root_sum = 0.0;
    int32_t count = 0;

    if (!term) {
        return -1;
    }
    if (n_check <= 0) {
        return 0;
    }

    for (int32_t i = 0; i < n_check; ++i) {
        int64_t n = n_start + i;
        double value = s_absd(term(n, ctx));
        if (n > 0 && value > 0.0) {
            root_sum += pow(value, 1.0 / (double)n);
            count += 1;
        }
    }

    if (count == 0) {
        return 0;
    }

    root_sum /= (double)count;
    if (root_sum < 0.99) {
        return 1;
    }
    if (root_sum > 1.01) {
        return -1;
    }
    return 0;
}
