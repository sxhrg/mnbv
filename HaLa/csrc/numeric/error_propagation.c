/**
 * error_propagation.c - Error propagation and stability diagnostics
 *
 * Topic 02: Error Propagation & Stability Diagnostics
 * Pure C11, no external dependencies beyond libc.
 */
#define HALA_BUILDING
#include "../include/hala_error_propagation.h"
#include "../include/hala_memory.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static int32_t s_significant_digits_estimate(double value);

/* ── Internal helpers ──────────────────────────────────────────── */

static double s_fabs(double x)
{
    uint64_t b;
    memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r;
    memcpy(&r, &b, 8);
    return r;
}

static double s_sqrt(double x)
{
    if (x <= 0.0) return 0.0;

    double g = (x >= 1.0) ? x : 1.0;
    for (int32_t i = 0; i < 64; i++) {
        const double next = 0.5 * (g + x / g);
        if (s_fabs(next - g) <= next * 1e-15) {
            g = next;
            break;
        }
        g = next;
    }
    return g;
}

static double s_fmax(double a, double b) { return a > b ? a : b; }

static double s_vector_norm(const double* values, int32_t count)
{
    if (!values || count <= 0) return 0.0;

    double max_abs = 0.0;
    for (int32_t i = 0; i < count; i++) {
        double abs_v = s_fabs(values[i]);
        if (abs_v > max_abs) max_abs = abs_v;
    }
    if (max_abs == 0.0) return 0.0;

    double sum_sq = 0.0;
    for (int32_t i = 0; i < count; i++) {
        double scaled = values[i] / max_abs;
        sum_sq += scaled * scaled;
    }
    return max_abs * s_sqrt(sum_sq);
}

static double s_scaled_column_norm(const double* J,
                                   int32_t rows,
                                   int32_t cols,
                                   int32_t column,
                                   double scale)
{
    double max_abs = 0.0;
    for (int32_t r = 0; r < rows; r++) {
        double abs_v = s_fabs(J[r * cols + column]) * scale;
        if (abs_v > max_abs) max_abs = abs_v;
    }
    if (max_abs == 0.0) return 0.0;

    double sum_sq = 0.0;
    for (int32_t r = 0; r < rows; r++) {
        double scaled = (J[r * cols + column] * scale) / max_abs;
        sum_sq += scaled * scaled;
    }
    return max_abs * s_sqrt(sum_sq);
}

static int s_is_finite(double x)
{
    uint64_t b;
    memcpy(&b, &x, 8);
    return ((b >> 52) & 0x7FF) != 0x7FF;
}

static hala_fp_class_t s_classify_f64(double x)
{
    uint64_t bits;
    memcpy(&bits, &x, 8);

    const uint32_t sign = (uint32_t)(bits >> 63);
    const uint32_t exp = (uint32_t)((bits >> 52) & 0x7FFu);
    const uint64_t mant = bits & UINT64_C(0x000FFFFFFFFFFFFF);

    if (exp == 0x7FFu) {
        if (mant == 0u) {
            return sign ? HALA_FP_NEGATIVE_INFINITE : HALA_FP_INFINITE;
        }
        if (mant & UINT64_C(0x0008000000000000)) {
            return HALA_FP_QUIET_NAN;
        }
        return HALA_FP_SIGNALING_NAN;
    }

    if (exp == 0u) {
        if (mant == 0u) {
            return sign ? HALA_FP_NEGATIVE_ZERO : HALA_FP_ZERO;
        }
        return sign ? HALA_FP_NEGATIVE_SUBNORMAL : HALA_FP_SUBNORMAL;
    }

    return sign ? HALA_FP_NEGATIVE_NORMAL : HALA_FP_NORMAL;
}

static void s_tracker_update_condition(hala_ep_tracker_t* t,
                                       double condition,
                                       const char* op_name,
                                       double input_perturbation,
                                       double output_perturbation)
{
    if (!t) return;
    if (condition >= t->worst_condition.condition_number) {
        t->worst_condition.condition_number = condition;
        t->worst_condition.amplification = condition;
        t->worst_condition.input_perturbation = input_perturbation;
        t->worst_condition.output_perturbation = output_perturbation;
        t->worst_condition.threshold = 1e8;
        t->worst_condition.is_ill_conditioned =
            (condition > t->worst_condition.threshold) ? 1 : 0;
        t->worst_condition.operation_name = op_name;
    }
}

/* Approximate log10(x) for x > 0 using bit manipulation.
 * log10(x) = log2(x) / log2(10) ≈ log2(x) * 0.30103
 * log2(x) ≈ exponent + mantissa_fraction */
static double s_log10_approx(double x)
{
    if (x <= 0.0) return -1e30;
    uint64_t bits;
    memcpy(&bits, &x, 8);
    int32_t exp_raw = (int32_t)((bits >> 52) & 0x7FF);
    uint64_t mant = bits & UINT64_C(0x000FFFFFFFFFFFFF);

    if (exp_raw == 0) {
        /* Subnormal: very small, approximate */
        return -323.0;
    }

    double log2_val = (double)(exp_raw - 1023) + (double)mant / 4503599627370496.0;
    return log2_val * 0.30102999566398;
}

/* Machine epsilon for f64 */
#define HALA_F64_EPSILON 2.220446049250313e-16

/* ═══════════════════════════════════════════════════════════════════
 * Error Budget
 * ═══════════════════════════════════════════════════════════════════ */

static void s_budget_update(hala_ep_error_budget_t* b)
{
    b->total_error = b->input_error + b->roundoff_error
                   + b->truncation_error + b->cancellation_error;
    b->budget_exceeded = (b->total_error > b->relative_budget) ? 1 : 0;
}

hala_status_t hala_ep_budget_init(hala_ep_error_budget_t* b,
                                  double input_err,
                                  double rel_budget)
{
    if (!b) return HALA_ERR_NULL_PTR;
    memset(b, 0, sizeof(*b));
    b->input_error = s_fabs(input_err);
    b->relative_budget = s_fabs(rel_budget);
    s_budget_update(b);
    return HALA_OK;
}

hala_status_t hala_ep_budget_add_roundoff(hala_ep_error_budget_t* b, double err)
{
    if (!b) return HALA_ERR_NULL_PTR;
    b->roundoff_error += s_fabs(err);
    b->operation_count++;
    s_budget_update(b);
    return HALA_OK;
}

hala_status_t hala_ep_budget_add_truncation(hala_ep_error_budget_t* b, double err)
{
    if (!b) return HALA_ERR_NULL_PTR;
    b->truncation_error += s_fabs(err);
    b->operation_count++;
    s_budget_update(b);
    return HALA_OK;
}

hala_status_t hala_ep_budget_add_cancellation(hala_ep_error_budget_t* b, double err)
{
    if (!b) return HALA_ERR_NULL_PTR;
    b->cancellation_error += s_fabs(err);
    b->operation_count++;
    s_budget_update(b);
    return HALA_OK;
}

int32_t hala_ep_budget_check(const hala_ep_error_budget_t* b)
{
    if (!b) return -1;
    return b->budget_exceeded;
}

/* ═══════════════════════════════════════════════════════════════════
 * Condition Number Analysis
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ep_condition_eval(double f_x,
                                     double f_x_perturbed,
                                     double x,
                                     double x_perturbed,
                                     const char* op_name,
                                     hala_ep_condition_record_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    memset(out, 0, sizeof(*out));

    double dx = x_perturbed - x;
    double df = f_x_perturbed - f_x;

    out->input_perturbation  = s_fabs(dx);
    out->output_perturbation = s_fabs(df);
    out->operation_name      = op_name;
    out->threshold           = 1e8;

    double abs_x  = s_fabs(x);
    double abs_fx = s_fabs(f_x);

    if (abs_fx == 0.0 || abs_x == 0.0 || out->input_perturbation == 0.0) {
        out->condition_number  = INFINITY;
        out->amplification     = INFINITY;
        out->is_ill_conditioned = 1;
        return HALA_OK;
    }

    /* kappa = |x * df / (dx * f(x))| */
    out->condition_number = s_fabs(x * df / (dx * f_x));

    /* amplification = |df/f| / |dx/x| */
    double rel_out = s_fabs(df) / abs_fx;
    double rel_in  = s_fabs(dx) / abs_x;
    out->amplification = (rel_in > 0.0) ? (rel_out / rel_in) : INFINITY;

    out->is_ill_conditioned = (out->condition_number > out->threshold) ? 1 : 0;

    return HALA_OK;
}

hala_status_t hala_ep_condition_eval_jacobian(const double* J,
                                              int32_t rows,
                                              int32_t cols,
                                              const double* x,
                                              hala_ep_condition_record_t* out)
{
    if (!J || !out) return HALA_ERR_NULL_PTR;
    if (rows <= 0 || cols <= 0) return HALA_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    out->threshold      = 1e8;
    out->operation_name = "jacobian";

    /*
     * Estimate condition number via ratio of largest to smallest scaled
     * column norm of J.  Column c is scaled by |x[c]| (or 1 if x is NULL
     * or x[c]==0).  This is a cheap proxy for the true 2-norm condition
     * number and avoids a full SVD.
     */
    double max_col_norm = 0.0;
    double min_col_norm = 1e300;

    for (int32_t c = 0; c < cols; c++) {
        double scale = (x && s_fabs(x[c]) > 0.0) ? s_fabs(x[c]) : 1.0;
        double col_norm = s_scaled_column_norm(J, rows, cols, c, scale);
        if (col_norm > max_col_norm) max_col_norm = col_norm;
        if (col_norm < min_col_norm) min_col_norm = col_norm;
    }

    double kappa = (min_col_norm > 0.0) ? (max_col_norm / min_col_norm) : 1e300;
    out->condition_number   = kappa;
    out->amplification      = kappa;
    out->is_ill_conditioned = (kappa > out->threshold) ? 1 : 0;

    /* input/output perturbation: scale by ||x|| * eps */
    double x_norm = x ? s_vector_norm(x, cols) : 0.0;
    out->input_perturbation  = x_norm * HALA_F64_EPSILON;
    out->output_perturbation = out->input_perturbation * kappa;

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Stability Diagnostics
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ep_stability_init(hala_ep_stability_card_t* card)
{
    if (!card) return HALA_ERR_NULL_PTR;
    memset(card, 0, sizeof(*card));
    card->level = HALA_EP_STABLE;
    return HALA_OK;
}

hala_status_t hala_ep_stability_record_op(hala_ep_stability_card_t* card,
                                           double forward_err,
                                           double backward_err,
                                           double condition)
{
    if (!card) return HALA_ERR_NULL_PTR;

    double fe = s_fabs(forward_err);
    double be = s_fabs(backward_err);
    double cn = s_fabs(condition);

    if (fe > card->forward_error)  card->forward_error  = fe;
    if (be > card->backward_error) card->backward_error = be;
    if (cn > card->worst_condition) card->worst_condition = cn;

    card->total_operations++;

    /* Update growth factor */
    if (card->backward_error > 0.0) {
        card->growth_factor = card->forward_error / card->backward_error;
    } else if (card->forward_error > 0.0) {
        card->growth_factor = 1e15;
    }

    return HALA_OK;
}

hala_status_t hala_ep_stability_finalize(hala_ep_stability_card_t* card)
{
    if (!card) return HALA_ERR_NULL_PTR;

    /* Estimate significant digits lost from growth factor */
    if (card->growth_factor > 1.0) {
        double log_gf = s_log10_approx(card->growth_factor);
        card->significant_digits_lost = (int32_t)log_gf;
        if (card->significant_digits_lost < 0) card->significant_digits_lost = 0;
    } else {
        card->significant_digits_lost = 0;
    }

    /* Assign stability level */
    double gf = card->growth_factor;
    int32_t dl = card->significant_digits_lost;

    if (gf < 2.0 && dl < 2) {
        card->level = HALA_EP_STABLE;
    } else if (gf < 10.0 && dl < 4) {
        card->level = HALA_EP_MARGINAL;
    } else if (gf < 1000.0 && dl < 8) {
        card->level = HALA_EP_UNSTABLE;
    } else {
        card->level = HALA_EP_CATASTROPHIC;
    }

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Distortion Evidence
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ep_distortion_pack_init(hala_ep_distortion_pack_t* pack)
{
    if (!pack) return HALA_ERR_NULL_PTR;
    memset(pack, 0, sizeof(*pack));
    pack->capacity = HALA_EP_MAX_EVIDENCE;
    return HALA_OK;
}

hala_status_t hala_ep_distortion_record(hala_ep_distortion_pack_t* pack,
                                         double original,
                                         double distorted,
                                         const char* cause)
{
    if (!pack) return HALA_ERR_NULL_PTR;
    if (pack->count >= pack->capacity) return HALA_OK; /* silently drop */

    hala_ep_distortion_evidence_t* e = &pack->items[pack->count];
    e->original_value       = original;
    e->distorted_value      = distorted;
    e->distortion_magnitude = s_fabs(original - distorted);
    e->cause                = cause;
    e->original_class       = s_classify_f64(original);
    e->distorted_class      = s_classify_f64(distorted);

    /* Compute digits lost */
    double abs_orig = s_fabs(original);
    if (abs_orig > 0.0 && e->distortion_magnitude > 0.0) {
        const double change_ratio = e->distortion_magnitude / abs_orig;
        const double retained_ratio = s_fabs(distorted) / abs_orig;

        e->digits_lost = 0;
        if (change_ratio > 0.0 && change_ratio < 1.0) {
            e->digits_lost = (int32_t)(-s_log10_approx(change_ratio));
            if (e->digits_lost < 0) e->digits_lost = 0;
        }
        if (retained_ratio > 0.0 && retained_ratio < 1.0) {
            const int32_t retained_digits = (int32_t)(-s_log10_approx(retained_ratio));
            if (retained_digits > e->digits_lost) {
                e->digits_lost = retained_digits;
            }
        } else if (retained_ratio == 0.0 || change_ratio >= 1.0) {
            const int32_t full_loss = s_significant_digits_estimate(original);
            if (full_loss > e->digits_lost) {
                e->digits_lost = full_loss;
            }
        }
    } else {
        e->digits_lost = 0;
    }

    pack->count++;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Cancellation Detection
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ep_detect_cancellation_f64(double a, double b,
                                               double result,
                                               int32_t* digits_lost)
{
    if (!digits_lost) return HALA_ERR_NULL_PTR;
    *digits_lost = 0;

    /* No cancellation if a and b have different signs */
    uint64_t ba, bb;
    memcpy(&ba, &a, 8);
    memcpy(&bb, &b, 8);
    if ((ba >> 63) != (bb >> 63)) return HALA_OK;

    /* No cancellation if result is zero, inf, or nan */
    if (!s_is_finite(result)) return HALA_OK;
    double abs_result = s_fabs(result);
    if (abs_result == 0.0) return HALA_OK;

    double max_ab = s_fmax(s_fabs(a), s_fabs(b));
    if (max_ab == 0.0) return HALA_OK;

    double ratio = abs_result / max_ab;
    if (ratio >= 0.5) return HALA_OK;

    /* digits_lost = floor(-log10(ratio)) */
    double neg_log = -s_log10_approx(ratio);
    *digits_lost = (int32_t)neg_log;
    if (*digits_lost < 0) *digits_lost = 0;

    return HALA_OK;
}

int32_t hala_ep_significant_digits_f64(double value)
{
    return s_significant_digits_estimate(value);
}

/* ═══════════════════════════════════════════════════════════════════
 * Error Propagation Tracker
 * ═══════════════════════════════════════════════════════════════════ */

hala_ep_tracker_t* hala_ep_tracker_create(double input_err, double rel_budget)
{
    hala_ep_tracker_t* t = (hala_ep_tracker_t*)hala_alloc(sizeof(hala_ep_tracker_t));
    if (!t) return NULL;
    memset(t, 0, sizeof(*t));

    hala_ep_budget_init(&t->budget, input_err, rel_budget);
    hala_ep_stability_init(&t->stability);
    hala_ep_distortion_pack_init(&t->evidence);
    t->worst_condition.threshold        = 1e8;
    t->worst_condition.condition_number = 0.0;
    t->tracking_enabled = 1;

    return t;
}

hala_status_t hala_ep_tracker_record_add(hala_ep_tracker_t* t,
                                          double a, double b, double result)
{
    if (!t) return HALA_ERR_NULL_PTR;
    if (!t->tracking_enabled) return HALA_OK;
    (void)a;
    (void)b;

    /* Roundoff error for addition: eps * |result| */
    double roundoff = HALA_F64_EPSILON * s_fabs(result);
    hala_ep_budget_add_roundoff(&t->budget, roundoff);

    /* Forward error ~ roundoff, backward error ~ eps */
    hala_ep_stability_record_op(&t->stability, roundoff, HALA_F64_EPSILON, 1.0);
    s_tracker_update_condition(t, 1.0, "add", HALA_F64_EPSILON, roundoff);

    return HALA_OK;
}

hala_status_t hala_ep_tracker_record_sub(hala_ep_tracker_t* t,
                                          double a, double b, double result)
{
    if (!t) return HALA_ERR_NULL_PTR;
    if (!t->tracking_enabled) return HALA_OK;

    /* Roundoff error for subtraction: eps * |result| */
    double roundoff = HALA_F64_EPSILON * s_fabs(result);
    hala_ep_budget_add_roundoff(&t->budget, roundoff);

    /* Cancellation detection */
    int32_t dlost = 0;
    hala_ep_detect_cancellation_f64(a, b, result, &dlost);

    if (dlost > 0) {
        t->stability.cancellation_events++;

        /* Cancellation error estimate */
        double max_ab = s_fmax(s_fabs(a), s_fabs(b));
        double cancel_err = HALA_F64_EPSILON * max_ab;
        hala_ep_budget_add_cancellation(&t->budget, cancel_err);

        /* Record distortion evidence */
        const double reference_scale = (s_fabs(a) >= s_fabs(b)) ? a : b;
        hala_ep_distortion_record(&t->evidence, reference_scale, result,
                                  "subtraction_cancellation");

        /* Condition number for subtraction: kappa = max(|a|,|b|) / |a-b| */
        double abs_result = s_fabs(result);
        double condition = (abs_result > 0.0) ? (max_ab / abs_result) : 1e15;
        hala_ep_stability_record_op(&t->stability, cancel_err, HALA_F64_EPSILON, condition);
        s_tracker_update_condition(t, condition, "sub", HALA_F64_EPSILON, cancel_err);
    } else {
        hala_ep_stability_record_op(&t->stability, roundoff, HALA_F64_EPSILON, 1.0);
        s_tracker_update_condition(t, 1.0, "sub", HALA_F64_EPSILON, roundoff);
    }

    return HALA_OK;
}

hala_status_t hala_ep_tracker_record_mul(hala_ep_tracker_t* t,
                                          double a, double b, double result)
{
    if (!t) return HALA_ERR_NULL_PTR;
    if (!t->tracking_enabled) return HALA_OK;
    (void)a;
    (void)b;

    /* Relative roundoff for multiplication: eps */
    double roundoff = HALA_F64_EPSILON * s_fabs(result);
    hala_ep_budget_add_roundoff(&t->budget, roundoff);

    /* Condition number for multiplication is 1 (well-conditioned) */
    hala_ep_stability_record_op(&t->stability, roundoff, HALA_F64_EPSILON, 1.0);
    s_tracker_update_condition(t, 1.0, "mul", HALA_F64_EPSILON, roundoff);

    return HALA_OK;
}

hala_status_t hala_ep_tracker_record_div(hala_ep_tracker_t* t,
                                          double a, double b, double result)
{
    if (!t) return HALA_ERR_NULL_PTR;
    if (!t->tracking_enabled) return HALA_OK;

    double abs_b = s_fabs(b);

    /* Check for division by near-zero */
    if (abs_b < HALA_F64_EPSILON) {
        hala_ep_distortion_record(&t->evidence, a / (abs_b > 0 ? b : 1.0),
                                   result, "division_near_zero");
        hala_ep_stability_record_op(&t->stability, s_fabs(result), HALA_F64_EPSILON, 1e15);
        s_tracker_update_condition(t, 1e15, "div", HALA_F64_EPSILON, s_fabs(result));
        return HALA_OK;
    }

    double roundoff = HALA_F64_EPSILON * s_fabs(result);
    hala_ep_budget_add_roundoff(&t->budget, roundoff);

    /* Condition number for division is 1 (well-conditioned when b is not small) */
    hala_ep_stability_record_op(&t->stability, roundoff, HALA_F64_EPSILON, 1.0);
    s_tracker_update_condition(t, 1.0, "div", HALA_F64_EPSILON, roundoff);

    return HALA_OK;
}

hala_status_t hala_ep_tracker_get_stability(const hala_ep_tracker_t* t,
                                             hala_ep_stability_card_t* out)
{
    if (!t || !out) return HALA_ERR_NULL_PTR;

    /* Copy and finalize */
    *out = t->stability;
    hala_ep_stability_finalize(out);

    return HALA_OK;
}

void hala_ep_tracker_destroy(hala_ep_tracker_t* t)
{
    if (t) hala_free(t);
}

static int32_t s_significant_digits_estimate(double value)
{
    if (!s_is_finite(value)) return 0;
    if (s_fabs(value) == 0.0) return 0;

    uint64_t bits;
    memcpy(&bits, &value, 8);
    uint32_t exp_raw = (uint32_t)((bits >> 52) & 0x7FFu);

    if (exp_raw == 0u) {
        uint64_t mant = bits & UINT64_C(0x000FFFFFFFFFFFFF);
        if (mant == 0u) return 0;
        int32_t leading = 0;
        uint64_t test = UINT64_C(0x0008000000000000);
        while (!(mant & test) && leading < 52) {
            leading++;
            test >>= 1;
        }
        return (int32_t)((52 - leading) * 0.30103);
    }

    return 15;
}
