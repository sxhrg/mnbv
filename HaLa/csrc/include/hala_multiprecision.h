/**
 * hala_multiprecision.h - High-precision and multi-precision arithmetic
 *
 * Topic 03: High-Precision Computing & Multi-Precision Workflow
 * Frozen objects: Session Description, Precision Switch Trace,
 *                 Promotion Strategy Card, Trusted Result Archive
 *
 * Core: double-double (DD) arithmetic (~31 decimal digits)
 * using Dekker/Knuth TwoSum and TwoProd algorithms.
 *
 * C11, extern "C" wrapped, prefix: hala_mp_
 */
#pragma once
#ifndef HALA_MULTIPRECISION_H
#define HALA_MULTIPRECISION_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Double-double type (~31 decimal digits) ────────────────────── */
typedef struct {
    double hi;  /* high-order component */
    double lo;  /* low-order component, |lo| <= 0.5*ulp(hi) */
} hala_mp_dd_t;

/* ── Precision level ────────────────────────────────────────────── */
typedef enum {
    HALA_MP_PREC_F64 = 0,
    HALA_MP_PREC_DD  = 1,
    HALA_MP_PREC_QD  = 2,
    HALA_MP_PREC_ARB = 3
} hala_mp_precision_t;

/* ── Precision switch event ─────────────────────────────────────── */
typedef struct {
    hala_mp_precision_t from_prec;
    hala_mp_precision_t to_prec;
    uint64_t            timestamp_ns;
    const char*         reason;
} hala_mp_switch_event_t;

#define HALA_MP_MAX_SWITCHES 32

typedef struct {
    hala_mp_switch_event_t events[HALA_MP_MAX_SWITCHES];
    uint32_t               count;
    hala_mp_precision_t    current_prec;
} hala_mp_switch_trace_t;

/* ── Promotion policy ───────────────────────────────────────────── */
typedef enum {
    HALA_MP_PROMOTE_NEVER    = 0,
    HALA_MP_PROMOTE_ON_LOSS  = 1,
    HALA_MP_PROMOTE_ON_ILL   = 2,
    HALA_MP_PROMOTE_ALWAYS   = 3
} hala_mp_promote_policy_t;

typedef struct {
    hala_mp_promote_policy_t policy;
    hala_mp_precision_t      max_prec;
    double                   loss_threshold;
    double                   condition_threshold;
    uint32_t                 promotions_done;
    uint32_t                 demotions_done;
} hala_mp_promote_card_t;

/* ── Trusted result archive ─────────────────────────────────────── */
typedef struct {
    double              value_f64;
    hala_mp_dd_t        value_dd;
    hala_mp_precision_t computed_at;
    double              estimated_error;
    int32_t             reliable_digits;
    int32_t             verified;
} hala_mp_trusted_result_t;

/* ── Session ────────────────────────────────────────────────────── */
typedef struct {
    hala_mp_precision_t    active_prec;
    hala_mp_promote_card_t promote;
    hala_mp_switch_trace_t trace;
    uint32_t               operation_count;
} hala_mp_session_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Double-double arithmetic
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_mp_dd_t hala_mp_dd_from_f64(double x);
HALA_EXPORT double       hala_mp_dd_to_f64(hala_mp_dd_t a);

HALA_EXPORT hala_mp_dd_t hala_mp_dd_add(hala_mp_dd_t a, hala_mp_dd_t b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_sub(hala_mp_dd_t a, hala_mp_dd_t b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_mul(hala_mp_dd_t a, hala_mp_dd_t b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_div(hala_mp_dd_t a, hala_mp_dd_t b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_sqrt(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_abs(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_neg(hala_mp_dd_t a);
HALA_EXPORT int32_t      hala_mp_dd_cmp(hala_mp_dd_t a, hala_mp_dd_t b);
HALA_EXPORT int32_t      hala_mp_dd_is_zero(hala_mp_dd_t a);

/* DD + scalar */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_add_f64(hala_mp_dd_t a, double b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_mul_f64(hala_mp_dd_t a, double b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_div_f64(hala_mp_dd_t a, double b);

/* DD transcendental functions */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_exp(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_log(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_sin(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_cos(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_pow(hala_mp_dd_t a, hala_mp_dd_t b);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_atan(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_atan2(hala_mp_dd_t y, hala_mp_dd_t x);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_tan(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_sinh(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_cosh(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_tanh(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_asin(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_acos(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_gamma(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_lgamma(hala_mp_dd_t a);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_erf(hala_mp_dd_t a);

/* ═══════════════════════════════════════════════════════════════════
 * API - Switch trace
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_mp_trace_init(hala_mp_switch_trace_t* t);
HALA_EXPORT hala_status_t hala_mp_trace_record(hala_mp_switch_trace_t* t,
                                                hala_mp_precision_t from,
                                                hala_mp_precision_t to,
                                                const char* reason);

/* ═══════════════════════════════════════════════════════════════════
 * API - Promotion strategy
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t       hala_mp_promote_init(hala_mp_promote_card_t* card,
                                                      hala_mp_promote_policy_t policy,
                                                      hala_mp_precision_t max_prec);
HALA_EXPORT hala_mp_precision_t hala_mp_promote_check(hala_mp_promote_card_t* card,
                                                       double digits_lost,
                                                       double condition_number);

/* ═══════════════════════════════════════════════════════════════════
 * API - Trusted result
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_mp_trusted_result_t hala_mp_trusted_from_f64(double val, double est_error);
HALA_EXPORT hala_mp_trusted_result_t hala_mp_trusted_from_dd(hala_mp_dd_t val, double est_error);
HALA_EXPORT hala_status_t            hala_mp_trusted_verify(hala_mp_trusted_result_t* r,
                                                             hala_mp_dd_t higher_prec_val);

/* ═══════════════════════════════════════════════════════════════════
 * API - Session
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t       hala_mp_session_init(hala_mp_session_t* s,
                                                      hala_mp_precision_t prec,
                                                      hala_mp_promote_policy_t policy);
HALA_EXPORT hala_mp_precision_t hala_mp_session_promote(hala_mp_session_t* s,
                                                         const char* reason);
HALA_EXPORT hala_mp_precision_t hala_mp_session_demote(hala_mp_session_t* s,
                                                        const char* reason);

/* ═══════════════════════════════════════════════════════════════════
 * DD Constants
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_mp_dd_t hala_mp_dd_zero(void);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_one(void);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_pi(void);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_e(void);
HALA_EXPORT hala_mp_dd_t hala_mp_dd_ln2(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MULTIPRECISION_H */
