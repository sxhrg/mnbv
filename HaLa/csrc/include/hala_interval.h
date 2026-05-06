/**
 * hala_interval.h - Interval arithmetic and verified range computation
 *
 * Topic 04: Interval Arithmetic & Trusted Range Computation
 * Frozen objects: Interval Object, Bounding Error Evidence,
 *                 Range Contraction Record, Trusted Assertion Card
 *
 * IEEE 754 compliant directed rounding interval arithmetic.
 * C11, extern "C" wrapped, prefix: hala_iv_
 */
#pragma once
#ifndef HALA_INTERVAL_H
#define HALA_INTERVAL_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Interval object [lo, hi] ───────────────────────────────────── */
typedef struct {
    double lo;  /* lower bound (rounded toward -inf) */
    double hi;  /* upper bound (rounded toward +inf) */
} hala_iv_t;

/* ── Interval classification ────────────────────────────────────── */
typedef enum {
    HALA_IV_PROPER    = 0,  /* lo <= hi, finite */
    HALA_IV_EMPTY     = 1,  /* lo > hi (empty set) */
    HALA_IV_ENTIRE    = 2,  /* [-inf, +inf] */
    HALA_IV_HALF_INF  = 3,  /* one bound infinite */
    HALA_IV_POINT     = 4,  /* lo == hi */
    HALA_IV_INVALID   = 5   /* contains NaN */
} hala_iv_class_t;

/* ── Bounding error evidence ────────────────────────────────────── */
typedef struct {
    hala_iv_t   interval;
    double      width;           /* hi - lo */
    double      midpoint;        /* (lo + hi) / 2 */
    double      radius;          /* width / 2 */
    double      relative_width;  /* width / |midpoint| */
    const char* source;          /* description of origin */
} hala_iv_bound_evidence_t;

/* ── Range contraction record ───────────────────────────────────── */
typedef struct {
    hala_iv_t   before;
    hala_iv_t   after;
    double      contraction_ratio;  /* after.width / before.width */
    const char* method;             /* contraction method name */
    uint32_t    iteration;
} hala_iv_contraction_t;

#define HALA_IV_MAX_CONTRACTIONS 64

typedef struct {
    hala_iv_contraction_t items[HALA_IV_MAX_CONTRACTIONS];
    uint32_t count;
} hala_iv_contraction_log_t;

/* ── Trusted assertion card ─────────────────────────────────────── */
typedef enum {
    HALA_IV_ASSERT_CONTAINS   = 0,  /* interval contains a value */
    HALA_IV_ASSERT_EXCLUDES   = 1,  /* interval excludes a value */
    HALA_IV_ASSERT_POSITIVE   = 2,  /* entire interval > 0 */
    HALA_IV_ASSERT_NEGATIVE   = 3,  /* entire interval < 0 */
    HALA_IV_ASSERT_BOUNDED    = 4,  /* width < threshold */
    HALA_IV_ASSERT_MONOTONE   = 5   /* function monotone on interval */
} hala_iv_assert_type_t;

typedef struct {
    hala_iv_assert_type_t type;
    hala_iv_t             interval;
    double                test_value;
    double                threshold;
    int32_t               passed;
    const char*           description;
} hala_iv_assertion_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Interval construction
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_iv_t       hala_iv_from_f64(double x);
HALA_EXPORT hala_iv_t       hala_iv_from_bounds(double lo, double hi);
HALA_EXPORT hala_iv_t       hala_iv_from_midrad(double mid, double rad);
HALA_EXPORT hala_iv_t       hala_iv_empty(void);
HALA_EXPORT hala_iv_t       hala_iv_entire(void);
HALA_EXPORT hala_iv_class_t hala_iv_classify(hala_iv_t a);

/* ═══════════════════════════════════════════════════════════════════
 * API - Interval queries
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double  hala_iv_width(hala_iv_t a);
HALA_EXPORT double  hala_iv_midpoint(hala_iv_t a);
HALA_EXPORT double  hala_iv_radius(hala_iv_t a);
HALA_EXPORT int32_t hala_iv_contains(hala_iv_t a, double x);
HALA_EXPORT int32_t hala_iv_contains_iv(hala_iv_t a, hala_iv_t b);
HALA_EXPORT int32_t hala_iv_overlaps(hala_iv_t a, hala_iv_t b);
HALA_EXPORT int32_t hala_iv_is_empty(hala_iv_t a);
HALA_EXPORT int32_t hala_iv_is_entire(hala_iv_t a);

/* ═══════════════════════════════════════════════════════════════════
 * API - Interval arithmetic (directed rounding)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_iv_t hala_iv_add(hala_iv_t a, hala_iv_t b);
HALA_EXPORT hala_iv_t hala_iv_sub(hala_iv_t a, hala_iv_t b);
HALA_EXPORT hala_iv_t hala_iv_mul(hala_iv_t a, hala_iv_t b);
HALA_EXPORT hala_iv_t hala_iv_div(hala_iv_t a, hala_iv_t b);
HALA_EXPORT hala_iv_t hala_iv_neg(hala_iv_t a);
HALA_EXPORT hala_iv_t hala_iv_abs(hala_iv_t a);
HALA_EXPORT hala_iv_t hala_iv_sqr(hala_iv_t a);
HALA_EXPORT hala_iv_t hala_iv_sqrt(hala_iv_t a);
HALA_EXPORT hala_iv_t hala_iv_recip(hala_iv_t a);

/* Scalar-interval mixed */
HALA_EXPORT hala_iv_t hala_iv_add_f64(hala_iv_t a, double b);
HALA_EXPORT hala_iv_t hala_iv_mul_f64(hala_iv_t a, double b);

/* Set operations */
HALA_EXPORT hala_iv_t hala_iv_intersect(hala_iv_t a, hala_iv_t b);
HALA_EXPORT hala_iv_t hala_iv_hull(hala_iv_t a, hala_iv_t b);

/* ═══════════════════════════════════════════════════════════════════
 * API - Bounding evidence
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_iv_bound_evidence(hala_iv_t iv,
                                                   const char* source,
                                                   hala_iv_bound_evidence_t* out);

/* ═══════════════════════════════════════════════════════════════════
 * API - Contraction log
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_iv_contraction_log_init(hala_iv_contraction_log_t* log);
HALA_EXPORT hala_status_t hala_iv_contraction_record(hala_iv_contraction_log_t* log,
                                                       hala_iv_t before,
                                                       hala_iv_t after,
                                                       const char* method,
                                                       uint32_t iteration);

/* ═══════════════════════════════════════════════════════════════════
 * API - Trusted assertions
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_iv_assertion_t hala_iv_assert_contains(hala_iv_t iv, double val,
                                                         const char* desc);
HALA_EXPORT hala_iv_assertion_t hala_iv_assert_positive(hala_iv_t iv, const char* desc);
HALA_EXPORT hala_iv_assertion_t hala_iv_assert_negative(hala_iv_t iv, const char* desc);
HALA_EXPORT hala_iv_assertion_t hala_iv_assert_bounded(hala_iv_t iv, double threshold,
                                                        const char* desc);

/* ═══════════════════════════════════════════════════════════════════
 * API - Interval Newton method for root isolation
 * ═══════════════════════════════════════════════════════════════════ */

typedef hala_iv_t (*hala_iv_func_t)(hala_iv_t x);

HALA_EXPORT hala_status_t hala_iv_newton_step(hala_iv_func_t f,
                                                hala_iv_func_t df,
                                                hala_iv_t x,
                                                hala_iv_t* out);

#ifdef __cplusplus
}
#endif

#endif /* HALA_INTERVAL_H */
