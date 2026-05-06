/**
 * hala_error_propagation.h - Error propagation and stability diagnostics
 *
 * Topic 02: Error Propagation & Stability Diagnostics
 * Frozen objects: Error Budget, Condition Record, Stability Card,
 *                 Distortion Evidence Pack, Error Propagation Tracker
 *
 * C11, extern "C" wrapped, prefix: hala_ep_
 */
#pragma once
#ifndef HALA_ERROR_PROPAGATION_H
#define HALA_ERROR_PROPAGATION_H

#include "hala_platform.h"
#include "hala_float_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Frozen Object 1: Error Budget Table
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    double   input_error;        /* upper bound on input error          */
    double   roundoff_error;     /* accumulated rounding error          */
    double   truncation_error;   /* estimated truncation error          */
    double   cancellation_error; /* estimated cancellation error        */
    double   total_error;        /* total error bound = sum of above    */
    double   relative_budget;    /* relative error budget               */
    int32_t  budget_exceeded;    /* 1 if total_error > relative_budget  */
    uint32_t operation_count;    /* number of operations recorded       */
} hala_ep_error_budget_t;

/* ═══════════════════════════════════════════════════════════════════
 * Frozen Object 2: Condition Amplification Record
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    double   condition_number;    /* condition number κ                 */
    double   input_perturbation;  /* input perturbation δx              */
    double   output_perturbation; /* output perturbation δf             */
    double   amplification;       /* amplification = |δf/f| / |δx/x|   */
    int32_t  is_ill_conditioned;  /* 1 if κ > threshold                 */
    double   threshold;           /* ill-conditioned threshold (1e8)    */
    const char* operation_name;   /* name of the operation              */
} hala_ep_condition_record_t;

/* ═══════════════════════════════════════════════════════════════════
 * Frozen Object 3: Stability Diagnostic Card
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_EP_STABLE       = 0,
    HALA_EP_MARGINAL     = 1,
    HALA_EP_UNSTABLE     = 2,
    HALA_EP_CATASTROPHIC = 3
} hala_ep_stability_level_t;

typedef struct {
    hala_ep_stability_level_t level;
    double   forward_error;           /* forward error bound             */
    double   backward_error;          /* backward error bound            */
    double   growth_factor;           /* error growth factor             */
    int32_t  significant_digits_lost; /* decimal digits lost             */
    double   worst_condition;         /* worst condition number seen     */
    uint32_t total_operations;        /* total operations recorded       */
    uint32_t cancellation_events;     /* number of cancellation events   */
} hala_ep_stability_card_t;

/* ═══════════════════════════════════════════════════════════════════
 * Frozen Object 4: Distortion Evidence Pack
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    double   original_value;       /* value before distortion           */
    double   distorted_value;      /* value after distortion            */
    double   distortion_magnitude; /* magnitude of distortion           */
    int32_t  digits_lost;          /* significant decimal digits lost   */
    hala_fp_class_t original_class;  /* fp class of original value      */
    hala_fp_class_t distorted_class; /* fp class of distorted value     */
    const char* cause;             /* human-readable cause description  */
} hala_ep_distortion_evidence_t;

#define HALA_EP_MAX_EVIDENCE 64

typedef struct {
    hala_ep_distortion_evidence_t items[HALA_EP_MAX_EVIDENCE];
    uint32_t count;
    uint32_t capacity;
} hala_ep_distortion_pack_t;

/* ═══════════════════════════════════════════════════════════════════
 * Frozen Object 5: Error Propagation Tracker
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_ep_error_budget_t    budget;
    hala_ep_stability_card_t  stability;
    hala_ep_distortion_pack_t evidence;
    hala_ep_condition_record_t worst_condition;
    int32_t  tracking_enabled;
} hala_ep_tracker_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Error Budget
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Initialize an error budget with initial input error and relative budget.
 * @param b          budget to initialize (must not be NULL)
 * @param input_err  upper bound on input error
 * @param rel_budget relative error budget threshold
 * @return HALA_OK or HALA_ERR_NULL_PTR
 */
HALA_EXPORT hala_status_t hala_ep_budget_init(
    hala_ep_error_budget_t* b,
    double input_err,
    double rel_budget);

/**
 * Accumulate a rounding error contribution into the budget.
 * Updates total_error and budget_exceeded flag.
 */
HALA_EXPORT hala_status_t hala_ep_budget_add_roundoff(
    hala_ep_error_budget_t* b,
    double err);

/**
 * Accumulate a truncation error contribution into the budget.
 */
HALA_EXPORT hala_status_t hala_ep_budget_add_truncation(
    hala_ep_error_budget_t* b,
    double err);

/**
 * Accumulate a cancellation error contribution into the budget.
 */
HALA_EXPORT hala_status_t hala_ep_budget_add_cancellation(
    hala_ep_error_budget_t* b,
    double err);

/**
 * Check whether the budget has been exceeded.
 * @return 1 if exceeded, 0 otherwise, -1 on NULL
 */
HALA_EXPORT int32_t hala_ep_budget_check(const hala_ep_error_budget_t* b);

/* ═══════════════════════════════════════════════════════════════════
 * API - Condition Number Analysis
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Evaluate condition number from a pair of function evaluations.
 * κ ≈ |x * (f(x+δ) - f(x)) / (δ * f(x))|
 *
 * @param f_x           f(x)
 * @param f_x_perturbed f(x + δx)
 * @param x             input value x
 * @param x_perturbed   perturbed input x + δx
 * @param op_name       name of the operation (may be NULL)
 * @param out           output condition record
 */
HALA_EXPORT hala_status_t hala_ep_condition_eval(
    double f_x,
    double f_x_perturbed,
    double x,
    double x_perturbed,
    const char* op_name,
    hala_ep_condition_record_t* out);

/**
 * Estimate condition number from a Jacobian matrix (row-major).
 * Uses the ratio of largest to smallest singular value approximation
 * via the Frobenius norm of J and its pseudo-inverse estimate.
 *
 * @param J     Jacobian matrix, row-major, rows x cols
 * @param rows  number of rows
 * @param cols  number of columns
 * @param x     input vector of length cols (used for relative scaling)
 * @param out   output condition record
 */
HALA_EXPORT hala_status_t hala_ep_condition_eval_jacobian(
    const double* J,
    int32_t rows,
    int32_t cols,
    const double* x,
    hala_ep_condition_record_t* out);

/* ═══════════════════════════════════════════════════════════════════
 * API - Stability Diagnostics
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Initialize a stability card to zero / STABLE state.
 */
HALA_EXPORT hala_status_t hala_ep_stability_init(hala_ep_stability_card_t* card);

/**
 * Record one operation's forward error, backward error, and condition number.
 * Updates growth_factor, worst_condition, and cancellation_events.
 */
HALA_EXPORT hala_status_t hala_ep_stability_record_op(
    hala_ep_stability_card_t* card,
    double forward_err,
    double backward_err,
    double condition);

/**
 * Finalize the stability card: compute significant_digits_lost and
 * assign the stability level based on growth_factor and digits lost.
 *
 * Level rules:
 *   STABLE       : growth_factor < 2   && significant_digits_lost < 2
 *   MARGINAL     : growth_factor < 10  && significant_digits_lost < 4
 *   UNSTABLE     : growth_factor < 1000 && significant_digits_lost < 8
 *   CATASTROPHIC : otherwise
 */
HALA_EXPORT hala_status_t hala_ep_stability_finalize(hala_ep_stability_card_t* card);

/* ═══════════════════════════════════════════════════════════════════
 * API - Distortion Evidence
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Initialize a distortion evidence pack (capacity = HALA_EP_MAX_EVIDENCE).
 */
HALA_EXPORT hala_status_t hala_ep_distortion_pack_init(hala_ep_distortion_pack_t* pack);

/**
 * Record a distortion event. If the pack is full, the entry is silently dropped.
 * Computes distortion_magnitude, digits_lost, and fp classes automatically.
 *
 * @param pack      evidence pack
 * @param original  original value
 * @param distorted distorted value
 * @param cause     cause string (pointer stored, not copied; may be NULL)
 */
HALA_EXPORT hala_status_t hala_ep_distortion_record(
    hala_ep_distortion_pack_t* pack,
    double original,
    double distorted,
    const char* cause);

/* ═══════════════════════════════════════════════════════════════════
 * API - Cancellation Detection
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Detect catastrophic cancellation in a subtraction a - b = result.
 * Cancellation occurs when a and b have the same sign and |result| << max(|a|,|b|).
 *
 * digits_lost = floor(-log10(|result| / max(|a|, |b|)))
 *             = 0 if no cancellation or result is zero/inf/nan
 *
 * @param a           minuend
 * @param b           subtrahend
 * @param result      computed result (a - b)
 * @param digits_lost output: number of decimal digits lost (>= 0)
 * @return HALA_OK or HALA_ERR_NULL_PTR
 */
HALA_EXPORT hala_status_t hala_ep_detect_cancellation_f64(
    double a,
    double b,
    double result,
    int32_t* digits_lost);

/**
 * Estimate the number of significant decimal digits in a double value.
 * Based on the number of non-zero mantissa bits relative to machine epsilon.
 *
 * @param value  the double value
 * @return number of significant decimal digits (0..15), or 0 for non-finite
 */
HALA_EXPORT int32_t hala_ep_significant_digits_f64(double value);

/* ═══════════════════════════════════════════════════════════════════
 * API - Error Propagation Tracker
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Allocate and initialize a tracker.
 * @param input_err   initial input error bound
 * @param rel_budget  relative error budget
 * @return pointer to tracker, or NULL on allocation failure
 */
HALA_EXPORT hala_ep_tracker_t* hala_ep_tracker_create(
    double input_err,
    double rel_budget);

/**
 * Record an addition: result = a + b.
 * Error propagation: |δ(a+b)| <= |δa| + |δb| + ε|a+b|
 */
HALA_EXPORT hala_status_t hala_ep_tracker_record_add(
    hala_ep_tracker_t* t,
    double a,
    double b,
    double result);

/**
 * Record a subtraction: result = a - b.
 * Error propagation: |δ(a-b)| <= |δa| + |δb| + ε|a-b|, plus cancellation check.
 */
HALA_EXPORT hala_status_t hala_ep_tracker_record_sub(
    hala_ep_tracker_t* t,
    double a,
    double b,
    double result);

/**
 * Record a multiplication: result = a * b.
 * Relative error: |δ(ab)/ab| <= |δa/a| + |δb/b| + ε
 */
HALA_EXPORT hala_status_t hala_ep_tracker_record_mul(
    hala_ep_tracker_t* t,
    double a,
    double b,
    double result);

/**
 * Record a division: result = a / b.
 * Relative error: |δ(a/b)/(a/b)| <= |δa/a| + |δb/b| + ε
 */
HALA_EXPORT hala_status_t hala_ep_tracker_record_div(
    hala_ep_tracker_t* t,
    double a,
    double b,
    double result);

/**
 * Copy the current stability card into *out.
 * Calls hala_ep_stability_finalize internally before copying.
 */
HALA_EXPORT hala_status_t hala_ep_tracker_get_stability(
    const hala_ep_tracker_t* t,
    hala_ep_stability_card_t* out);

/**
 * Free a tracker created by hala_ep_tracker_create.
 * Safe to call with NULL.
 */
HALA_EXPORT void hala_ep_tracker_destroy(hala_ep_tracker_t* t);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ERROR_PROPAGATION_H */
