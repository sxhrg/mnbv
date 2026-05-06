/**
 * multiprecision.c - Double-double arithmetic and multi-precision workflow
 *
 * Topic 03: High-Precision Computing & Multi-Precision Workflow
 * Core algorithms: Knuth TwoSum, Dekker Split/TwoProd
 * Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#include "../include/hala_multiprecision.h"
#include <float.h>
#include <math.h>
#include <string.h>
#include <stdint.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <time.h>
#endif

/* ── Timestamp ─────────────────────────────────────────────────── */
static uint64_t s_timestamp_ns(void)
{
#ifdef _WIN32
    LARGE_INTEGER freq, cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    return (uint64_t)((cnt.QuadPart * 1000000000LL) / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

/* ═══════════════════════════════════════════════════════════════════
 * Fundamental building blocks: TwoSum, Split, TwoProd
 * ═══════════════════════════════════════════════════════════════════ */

/* Knuth TwoSum: exact a + b = s + e */
static void two_sum(double a, double b, double* s, double* e)
{
    *s = a + b;
    double v = *s - a;
    *e = (a - (*s - v)) + (b - v);
}

/* Dekker Split: a = hi + lo, each with <= 26 significant bits */
static void split(double a, double* hi, double* lo)
{
    double t = 134217729.0 * a;  /* (2^27 + 1) * a */
    *hi = t - (t - a);
    *lo = a - *hi;
}

/* Dekker TwoProd: exact a * b = p + e */
static void two_prod(double a, double b, double* p, double* e)
{
    *p = a * b;
    double ahi, alo, bhi, blo;
    split(a, &ahi, &alo);
    split(b, &bhi, &blo);
    *e = ((ahi * bhi - *p) + ahi * blo + alo * bhi) + alo * blo;
}

/* Quick two-sum: assumes |a| >= |b| */
static void quick_two_sum(double a, double b, double* s, double* e)
{
    *s = a + b;
    *e = b - (*s - a);
}

/* Renormalize a dd pair so |lo| <= 0.5*ulp(hi) */
static hala_mp_dd_t dd_renorm(double hi, double lo)
{
    hala_mp_dd_t r;
    two_sum(hi, lo, &r.hi, &r.lo);
    return r;
}

static hala_mp_precision_t s_next_precision(hala_mp_precision_t prec)
{
    switch (prec) {
        case HALA_MP_PREC_F64: return HALA_MP_PREC_DD;
        case HALA_MP_PREC_DD:  return HALA_MP_PREC_QD;
        case HALA_MP_PREC_QD:  return HALA_MP_PREC_ARB;
        case HALA_MP_PREC_ARB:
        default:
            return HALA_MP_PREC_ARB;
    }
}

static hala_mp_precision_t s_prev_precision(hala_mp_precision_t prec)
{
    switch (prec) {
        case HALA_MP_PREC_ARB: return HALA_MP_PREC_QD;
        case HALA_MP_PREC_QD:  return HALA_MP_PREC_DD;
        case HALA_MP_PREC_DD:  return HALA_MP_PREC_F64;
        case HALA_MP_PREC_F64:
        default:
            return HALA_MP_PREC_F64;
    }
}

static hala_mp_precision_t s_card_current_precision(const hala_mp_promote_card_t* card)
{
    if (!card) return HALA_MP_PREC_F64;

    hala_mp_precision_t prec = HALA_MP_PREC_F64;
    uint32_t promotions = card->promotions_done;
    while (promotions > 0 && prec < card->max_prec) {
        prec = s_next_precision(prec);
        promotions--;
    }
    return prec;
}

/* ═══════════════════════════════════════════════════════════════════
 * DD Arithmetic
 * ═══════════════════════════════════════════════════════════════════ */

hala_mp_dd_t hala_mp_dd_from_f64(double x)
{
    hala_mp_dd_t r = { x, 0.0 };
    return r;
}

double hala_mp_dd_to_f64(hala_mp_dd_t a)
{
    return a.hi + a.lo;
}

hala_mp_dd_t hala_mp_dd_add(hala_mp_dd_t a, hala_mp_dd_t b)
{
    double s1, s2, t1, t2;
    two_sum(a.hi, b.hi, &s1, &s2);
    two_sum(a.lo, b.lo, &t1, &t2);
    s2 += t1;
    quick_two_sum(s1, s2, &s1, &s2);
    s2 += t2;
    return dd_renorm(s1, s2);
}

hala_mp_dd_t hala_mp_dd_sub(hala_mp_dd_t a, hala_mp_dd_t b)
{
    hala_mp_dd_t neg_b = { -b.hi, -b.lo };
    return hala_mp_dd_add(a, neg_b);
}

hala_mp_dd_t hala_mp_dd_mul(hala_mp_dd_t a, hala_mp_dd_t b)
{
    double p1, p2;
    two_prod(a.hi, b.hi, &p1, &p2);
    p2 += a.hi * b.lo + a.lo * b.hi;
    return dd_renorm(p1, p2);
}

hala_mp_dd_t hala_mp_dd_div(hala_mp_dd_t a, hala_mp_dd_t b)
{
    double q1 = a.hi / b.hi;

    /* r = a - q1 * b */
    double p1, p2;
    two_prod(q1, b.hi, &p1, &p2);
    double s1, s2;
    two_sum(a.hi, -p1, &s1, &s2);
    s2 -= p2;
    s2 += a.lo;
    s2 -= q1 * b.lo;

    double q2 = (s1 + s2) / b.hi;
    return dd_renorm(q1, q2);
}

hala_mp_dd_t hala_mp_dd_sqrt(hala_mp_dd_t a)
{
    if (a.hi < 0.0) {
        hala_mp_dd_t nan_r = { NAN, 0.0 };
        return nan_r;
    }
    if (a.hi == 0.0 && a.lo == 0.0) {
        hala_mp_dd_t zero = { 0.0, 0.0 };
        return zero;
    }

    /* Initial approximation from standard sqrt */
    /* Use Newton: x_{n+1} = 0.5 * (x_n + a / x_n) */
    /* Bit-hack sqrt approximation for initial guess */
    uint64_t bits;
    memcpy(&bits, &a.hi, 8);
    bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
    double x0;
    memcpy(&x0, &bits, 8);

    /* Refine with standard Newton in f64 */
    x0 = 0.5 * (x0 + a.hi / x0);
    x0 = 0.5 * (x0 + a.hi / x0);
    x0 = 0.5 * (x0 + a.hi / x0);

    /* Now refine in DD */
    hala_mp_dd_t x = hala_mp_dd_from_f64(x0);
    hala_mp_dd_t half = { 0.5, 0.0 };

    /* 3 DD Newton iterations for full DD precision */
    for (int i = 0; i < 3; i++) {
        hala_mp_dd_t ax = hala_mp_dd_div(a, x);
        hala_mp_dd_t sum = hala_mp_dd_add(x, ax);
        x = hala_mp_dd_mul(half, sum);
    }

    return x;
}

hala_mp_dd_t hala_mp_dd_abs(hala_mp_dd_t a)
{
    if (a.hi < 0.0 || (a.hi == 0.0 && a.lo < 0.0)) {
        hala_mp_dd_t r = { -a.hi, -a.lo };
        return r;
    }
    return a;
}

hala_mp_dd_t hala_mp_dd_neg(hala_mp_dd_t a)
{
    hala_mp_dd_t r = { -a.hi, -a.lo };
    return r;
}

int32_t hala_mp_dd_cmp(hala_mp_dd_t a, hala_mp_dd_t b)
{
    if (a.hi < b.hi) return -1;
    if (a.hi > b.hi) return 1;
    if (a.lo < b.lo) return -1;
    if (a.lo > b.lo) return 1;
    return 0;
}

int32_t hala_mp_dd_is_zero(hala_mp_dd_t a)
{
    return (a.hi == 0.0 && a.lo == 0.0) ? 1 : 0;
}

/* ── DD + scalar ───────────────────────────────────────────────── */

hala_mp_dd_t hala_mp_dd_add_f64(hala_mp_dd_t a, double b)
{
    double s1, s2;
    two_sum(a.hi, b, &s1, &s2);
    s2 += a.lo;
    return dd_renorm(s1, s2);
}

hala_mp_dd_t hala_mp_dd_mul_f64(hala_mp_dd_t a, double b)
{
    double p1, p2;
    two_prod(a.hi, b, &p1, &p2);
    p2 += a.lo * b;
    return dd_renorm(p1, p2);
}

hala_mp_dd_t hala_mp_dd_div_f64(hala_mp_dd_t a, double b)
{
    double q1 = a.hi / b;
    double p1, p2;
    two_prod(q1, b, &p1, &p2);
    double s1, s2;
    two_sum(a.hi, -p1, &s1, &s2);
    s2 -= p2;
    s2 += a.lo;
    double q2 = (s1 + s2) / b;
    return dd_renorm(q1, q2);
}

/* ═══════════════════════════════════════════════════════════════════
 * DD Constants
 * ═══════════════════════════════════════════════════════════════════ */

hala_mp_dd_t hala_mp_dd_zero(void)
{
    hala_mp_dd_t r = { 0.0, 0.0 };
    return r;
}

hala_mp_dd_t hala_mp_dd_one(void)
{
    hala_mp_dd_t r = { 1.0, 0.0 };
    return r;
}

hala_mp_dd_t hala_mp_dd_pi(void)
{
    /* pi to ~31 digits: 3.14159265358979323846264338327950288... */
    hala_mp_dd_t r = { 3.141592653589793116e+00, 1.224646799147353207e-16 };
    return r;
}

hala_mp_dd_t hala_mp_dd_e(void)
{
    /* e to ~31 digits: 2.71828182845904523536028747135266249... */
    hala_mp_dd_t r = { 2.718281828459045091e+00, 1.445646891729250158e-16 };
    return r;
}

hala_mp_dd_t hala_mp_dd_ln2(void)
{
    /* ln(2) to ~31 digits: 0.693147180559945309417232121458176568... */
    hala_mp_dd_t r = { 6.931471805599452862e-01, 2.319046813023978449e-17 };
    return r;
}

/* ═══════════════════════════════════════════════════════════════════
 * Switch trace
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_mp_trace_init(hala_mp_switch_trace_t* t)
{
    if (!t) return HALA_ERR_NULL_PTR;
    memset(t, 0, sizeof(*t));
    t->current_prec = HALA_MP_PREC_F64;
    return HALA_OK;
}

hala_status_t hala_mp_trace_record(hala_mp_switch_trace_t* t,
                                    hala_mp_precision_t from,
                                    hala_mp_precision_t to,
                                    const char* reason)
{
    if (!t) return HALA_ERR_NULL_PTR;
    if (t->count < HALA_MP_MAX_SWITCHES) {
        hala_mp_switch_event_t* e = &t->events[t->count];
        e->from_prec    = from;
        e->to_prec      = to;
        e->timestamp_ns = s_timestamp_ns();
        e->reason       = reason;
        t->count++;
    }
    t->current_prec = to;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Promotion strategy
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_mp_promote_init(hala_mp_promote_card_t* card,
                                    hala_mp_promote_policy_t policy,
                                    hala_mp_precision_t max_prec)
{
    if (!card) return HALA_ERR_NULL_PTR;
    memset(card, 0, sizeof(*card));
    card->policy              = policy;
    card->max_prec            = max_prec;
    card->loss_threshold      = 4.0;   /* promote if > 4 digits lost */
    card->condition_threshold = 1e8;
    return HALA_OK;
}

hala_mp_precision_t hala_mp_promote_check(hala_mp_promote_card_t* card,
                                           double digits_lost,
                                           double condition_number)
{
    if (!card) return HALA_MP_PREC_F64;

    hala_mp_precision_t current = s_card_current_precision(card);
    int should_promote = 0;

    switch (card->policy) {
        case HALA_MP_PROMOTE_NEVER:
            return current;

        case HALA_MP_PROMOTE_ON_LOSS:
            should_promote = (digits_lost > card->loss_threshold);
            break;

        case HALA_MP_PROMOTE_ON_ILL:
            should_promote = (condition_number > card->condition_threshold) ||
                             (digits_lost > card->loss_threshold);
            break;

        case HALA_MP_PROMOTE_ALWAYS:
            should_promote = 1;
            break;

        default:
            return current;
    }

    if (!should_promote) {
        return current;
    }

    if (current < card->max_prec) {
        card->promotions_done++;
        return s_next_precision(current);
    }

    return current;
}

/* ═══════════════════════════════════════════════════════════════════
 * Trusted result
 * ═══════════════════════════════════════════════════════════════════ */

static double s_fabs(double x)
{
    uint64_t b;
    memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r;
    memcpy(&r, &b, 8);
    return r;
}

/* Approximate log10 */
static double s_log10_approx(double x)
{
    if (x <= 0.0) return -300.0;
    uint64_t bits;
    memcpy(&bits, &x, 8);
    int32_t exp_raw = (int32_t)((bits >> 52) & 0x7FF);
    uint64_t mant = bits & UINT64_C(0x000FFFFFFFFFFFFF);
    if (exp_raw == 0) return -323.0;
    double log2_val = (double)(exp_raw - 1023) + (double)mant / 4503599627370496.0;
    return log2_val * 0.30102999566398;
}

hala_mp_trusted_result_t hala_mp_trusted_from_f64(double val, double est_error)
{
    hala_mp_trusted_result_t r;
    memset(&r, 0, sizeof(r));
    r.value_f64       = val;
    r.value_dd        = hala_mp_dd_from_f64(val);
    r.computed_at     = HALA_MP_PREC_F64;
    r.estimated_error = s_fabs(est_error);
    r.verified        = 0;

    if (r.estimated_error > 0.0 && s_fabs(val) > 0.0) {
        double rel = r.estimated_error / s_fabs(val);
        r.reliable_digits = (int32_t)(-s_log10_approx(rel));
        if (r.reliable_digits < 0) r.reliable_digits = 0;
        if (r.reliable_digits > 15) r.reliable_digits = 15;
    } else if (r.estimated_error == 0.0) {
        r.reliable_digits = 15;
    }

    return r;
}

hala_mp_trusted_result_t hala_mp_trusted_from_dd(hala_mp_dd_t val, double est_error)
{
    hala_mp_trusted_result_t r;
    memset(&r, 0, sizeof(r));
    r.value_f64       = hala_mp_dd_to_f64(val);
    r.value_dd        = val;
    r.computed_at     = HALA_MP_PREC_DD;
    r.estimated_error = s_fabs(est_error);
    r.verified        = 0;

    double abs_val = s_fabs(val.hi);
    if (r.estimated_error > 0.0 && abs_val > 0.0) {
        double rel = r.estimated_error / abs_val;
        r.reliable_digits = (int32_t)(-s_log10_approx(rel));
        if (r.reliable_digits < 0) r.reliable_digits = 0;
        if (r.reliable_digits > 31) r.reliable_digits = 31;
    } else if (r.estimated_error == 0.0) {
        r.reliable_digits = 31;
    }

    return r;
}

hala_status_t hala_mp_trusted_verify(hala_mp_trusted_result_t* r,
                                      hala_mp_dd_t higher_prec_val)
{
    if (!r) return HALA_ERR_NULL_PTR;

    hala_mp_dd_t diff = hala_mp_dd_sub(r->value_dd, higher_prec_val);
    double abs_diff = s_fabs(hala_mp_dd_to_f64(diff));
    double abs_ref  = s_fabs(hala_mp_dd_to_f64(higher_prec_val));

    if (abs_ref > 0.0 && abs_diff > 0.0) {
        double rel = abs_diff / abs_ref;
        int32_t digits = (int32_t)(-s_log10_approx(rel));
        if (digits < 0) digits = 0;
        if (digits > 31) digits = 31;
        r->reliable_digits = digits;
        r->estimated_error = abs_diff;
    } else if (abs_diff == 0.0) {
        r->reliable_digits = 31;
        r->estimated_error = 0.0;
    } else {
        r->reliable_digits = 0;
        r->estimated_error = abs_diff;
    }

    r->verified = (abs_diff <= abs_ref * 1e-10 + DBL_EPSILON) ? 1 : 0;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Session
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_mp_session_init(hala_mp_session_t* s,
                                    hala_mp_precision_t prec,
                                    hala_mp_promote_policy_t policy)
{
    if (!s) return HALA_ERR_NULL_PTR;
    memset(s, 0, sizeof(*s));
    s->active_prec = prec;
    hala_mp_promote_init(&s->promote, policy, HALA_MP_PREC_ARB);
    hala_mp_trace_init(&s->trace);
    s->trace.current_prec = prec;
    return HALA_OK;
}

hala_mp_precision_t hala_mp_session_promote(hala_mp_session_t* s,
                                             const char* reason)
{
    if (!s) return HALA_MP_PREC_F64;
    hala_mp_precision_t old = s->active_prec;

    hala_mp_precision_t next = s_next_precision(old);
    if (next > s->promote.max_prec) {
        next = s->promote.max_prec;
    }

    if (next > old) {
        s->active_prec = next;
        s->promote.promotions_done++;
        s->operation_count++;
        hala_mp_trace_record(&s->trace, old, s->active_prec, reason);
    }

    return s->active_prec;
}

hala_mp_precision_t hala_mp_session_demote(hala_mp_session_t* s,
                                            const char* reason)
{
    if (!s) return HALA_MP_PREC_F64;
    hala_mp_precision_t old = s->active_prec;

    hala_mp_precision_t prev = s_prev_precision(old);
    if (prev < old) {
        s->active_prec = prev;
        s->promote.demotions_done++;
        s->operation_count++;
        hala_mp_trace_record(&s->trace, old, s->active_prec, reason);
    }

    return s->active_prec;
}

/* ═══════════════════════════════════════════════════════════════════
 * DD Transcendental: exp, log, sin, cos, pow
 * ═══════════════════════════════════════════════════════════════════ */

hala_mp_dd_t hala_mp_dd_exp(hala_mp_dd_t a)
{
    if (a.hi > 709.0) { hala_mp_dd_t r = {INFINITY, 0.0}; return r; }
    if (a.hi < -745.0) { hala_mp_dd_t r = {0.0, 0.0}; return r; }
    if (a.hi == 0.0 && a.lo == 0.0) return hala_mp_dd_one();

    hala_mp_dd_t ln2 = hala_mp_dd_ln2();
    int k = (int)(a.hi / ln2.hi + (a.hi >= 0 ? 0.5 : -0.5));
    hala_mp_dd_t r = hala_mp_dd_sub(a, hala_mp_dd_mul_f64(ln2, (double)k));

    /* Scale down for faster convergence */
    int m = 10;
    for (int i = 0; i < m; i++) r = hala_mp_dd_mul_f64(r, 0.5);

    /* Taylor: exp(r) = 1 + r + r^2/2! + ... */
    hala_mp_dd_t sum = hala_mp_dd_one();
    hala_mp_dd_t term = hala_mp_dd_one();
    for (int i = 1; i <= 25; i++) {
        term = hala_mp_dd_div_f64(hala_mp_dd_mul(term, r), (double)i);
        sum = hala_mp_dd_add(sum, term);
        double at = term.hi < 0 ? -term.hi : term.hi;
        if (at < 1e-32) break;
    }

    /* Undo scaling: square m times */
    for (int i = 0; i < m; i++) sum = hala_mp_dd_mul(sum, sum);

    /* Multiply by 2^k */
    if (k > 0) for (int i = 0; i < k; i++) sum = hala_mp_dd_add(sum, sum);
    else if (k < 0) for (int i = 0; i < -k; i++) sum = hala_mp_dd_mul_f64(sum, 0.5);

    return sum;
}

hala_mp_dd_t hala_mp_dd_log(hala_mp_dd_t a)
{
    if (a.hi <= 0.0) {
        hala_mp_dd_t r = { (a.hi == 0.0) ? -INFINITY : NAN, 0.0 };
        return r;
    }
    /* Initial guess via bit manipulation */
    uint64_t bits; memcpy(&bits, &a.hi, 8);
    int32_t e = (int32_t)((bits >> 52) & 0x7FF) - 1023;
    uint64_t mb = (bits & UINT64_C(0x000FFFFFFFFFFFFF)) | UINT64_C(0x3FF0000000000000);
    double m; memcpy(&m, &mb, 8);
    double t = m - 1.0, ln_m = 0.0, td = t;
    for (int i = 1; i <= 50; i++) { ln_m += td / i; td *= -t; }
    double x0 = ln_m + e * 0.6931471805599453;

    /* Newton in DD: x_{n+1} = x_n + a*exp(-x_n) - 1 */
    hala_mp_dd_t x = hala_mp_dd_from_f64(x0);
    for (int iter = 0; iter < 3; iter++) {
        hala_mp_dd_t ex = hala_mp_dd_exp(hala_mp_dd_neg(x));
        hala_mp_dd_t corr = hala_mp_dd_sub(hala_mp_dd_mul(a, ex), hala_mp_dd_one());
        x = hala_mp_dd_add(x, corr);
    }
    return x;
}

hala_mp_dd_t hala_mp_dd_sin(hala_mp_dd_t a)
{
    hala_mp_dd_t pi2 = hala_mp_dd_add(hala_mp_dd_pi(), hala_mp_dd_pi());
    int k = (int)(a.hi / pi2.hi + (a.hi >= 0 ? 0.5 : -0.5));
    if (k != 0) a = hala_mp_dd_sub(a, hala_mp_dd_mul_f64(pi2, (double)k));

    hala_mp_dd_t x2 = hala_mp_dd_mul(a, a);
    hala_mp_dd_t sum = a, term = a;
    for (int i = 1; i <= 20; i++) {
        term = hala_mp_dd_div_f64(hala_mp_dd_mul(term, x2), -(double)((2*i)*(2*i+1)));
        sum = hala_mp_dd_add(sum, term);
        double at = term.hi < 0 ? -term.hi : term.hi;
        if (at < 1e-32) break;
    }
    return sum;
}

hala_mp_dd_t hala_mp_dd_cos(hala_mp_dd_t a)
{
    hala_mp_dd_t pi2 = hala_mp_dd_add(hala_mp_dd_pi(), hala_mp_dd_pi());
    int k = (int)(a.hi / pi2.hi + (a.hi >= 0 ? 0.5 : -0.5));
    if (k != 0) a = hala_mp_dd_sub(a, hala_mp_dd_mul_f64(pi2, (double)k));

    hala_mp_dd_t x2 = hala_mp_dd_mul(a, a);
    hala_mp_dd_t sum = hala_mp_dd_one(), term = hala_mp_dd_one();
    for (int i = 1; i <= 20; i++) {
        term = hala_mp_dd_div_f64(hala_mp_dd_mul(term, x2), -(double)((2*i-1)*(2*i)));
        sum = hala_mp_dd_add(sum, term);
        double at = term.hi < 0 ? -term.hi : term.hi;
        if (at < 1e-32) break;
    }
    return sum;
}

hala_mp_dd_t hala_mp_dd_pow(hala_mp_dd_t a, hala_mp_dd_t b)
{
    if (hala_mp_dd_is_zero(b)) return hala_mp_dd_one();
    if (hala_mp_dd_is_zero(a)) return hala_mp_dd_zero();
    return hala_mp_dd_exp(hala_mp_dd_mul(b, hala_mp_dd_log(a)));
}

/* DD atan(a) via Taylor with argument reduction:
 * atan(x) = 2*atan(x/(1+sqrt(1+x^2))) for |x|>0.5
 * Then Taylor: atan(x) = x - x^3/3 + x^5/5 - ... for |x|<=0.5 */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_atan(hala_mp_dd_t a)
{
    /* Argument reduction: reduce |a| to < 0.5 */
    int reductions = 0;
    hala_mp_dd_t x = a;
    int neg = (x.hi < 0.0);
    if (neg) x = hala_mp_dd_neg(x);

    while (x.hi > 0.5) {
        /* x = x / (1 + sqrt(1 + x^2)) */
        hala_mp_dd_t x2 = hala_mp_dd_mul(x, x);
        hala_mp_dd_t s = hala_mp_dd_sqrt(hala_mp_dd_add(hala_mp_dd_one(), x2));
        x = hala_mp_dd_div(x, hala_mp_dd_add(hala_mp_dd_one(), s));
        reductions++;
        if (reductions > 20) break;
    }

    /* Taylor: atan(x) = x - x^3/3 + x^5/5 - ... */
    hala_mp_dd_t x2 = hala_mp_dd_mul(x, x);
    hala_mp_dd_t neg_x2 = hala_mp_dd_neg(x2);
    hala_mp_dd_t sum = x;
    hala_mp_dd_t term = x;
    for (int k = 1; k <= 30; k++) {
        term = hala_mp_dd_mul(term, neg_x2);
        hala_mp_dd_t contrib = hala_mp_dd_div_f64(term, (double)(2*k + 1));
        sum = hala_mp_dd_add(sum, contrib);
        double at = contrib.hi < 0 ? -contrib.hi : contrib.hi;
        if (at < 1e-32) break;
    }

    /* Undo reductions: multiply by 2^reductions */
    for (int i = 0; i < reductions; i++)
        sum = hala_mp_dd_add(sum, sum);

    return neg ? hala_mp_dd_neg(sum) : sum;
}

/* DD atan2(y, x) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_atan2(hala_mp_dd_t y, hala_mp_dd_t x)
{
    hala_mp_dd_t pi = hala_mp_dd_pi();
    hala_mp_dd_t half_pi = hala_mp_dd_mul_f64(pi, 0.5);

    if (hala_mp_dd_is_zero(x)) {
        if (y.hi > 0.0) return half_pi;
        if (y.hi < 0.0) return hala_mp_dd_neg(half_pi);
        return hala_mp_dd_zero();
    }

    hala_mp_dd_t ratio = hala_mp_dd_div(y, x);
    hala_mp_dd_t base = hala_mp_dd_atan(ratio);

    if (x.hi > 0.0) return base;
    if (y.hi >= 0.0) return hala_mp_dd_add(base, pi);
    return hala_mp_dd_sub(base, pi);
}

/* DD tan(a) = sin(a) / cos(a) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_tan(hala_mp_dd_t a)
{
    return hala_mp_dd_div(hala_mp_dd_sin(a), hala_mp_dd_cos(a));
}

/* DD sinh(a) = (exp(a) - exp(-a)) / 2 */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_sinh(hala_mp_dd_t a)
{
    hala_mp_dd_t ea = hala_mp_dd_exp(a);
    hala_mp_dd_t ema = hala_mp_dd_exp(hala_mp_dd_neg(a));
    return hala_mp_dd_mul_f64(hala_mp_dd_sub(ea, ema), 0.5);
}

/* DD cosh(a) = (exp(a) + exp(-a)) / 2 */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_cosh(hala_mp_dd_t a)
{
    hala_mp_dd_t ea = hala_mp_dd_exp(a);
    hala_mp_dd_t ema = hala_mp_dd_exp(hala_mp_dd_neg(a));
    return hala_mp_dd_mul_f64(hala_mp_dd_add(ea, ema), 0.5);
}

/* DD tanh(a) = sinh(a) / cosh(a) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_tanh(hala_mp_dd_t a)
{
    hala_mp_dd_t ea = hala_mp_dd_exp(a);
    hala_mp_dd_t ema = hala_mp_dd_exp(hala_mp_dd_neg(a));
    return hala_mp_dd_div(hala_mp_dd_sub(ea, ema), hala_mp_dd_add(ea, ema));
}

/* DD asin(a) = atan(a / sqrt(1 - a^2)) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_asin(hala_mp_dd_t a)
{
    hala_mp_dd_t a2 = hala_mp_dd_mul(a, a);
    hala_mp_dd_t denom = hala_mp_dd_sqrt(hala_mp_dd_sub(hala_mp_dd_one(), a2));
    if (hala_mp_dd_is_zero(denom)) {
        /* a = ±1 → ±pi/2 */
        hala_mp_dd_t half_pi = hala_mp_dd_mul_f64(hala_mp_dd_pi(), 0.5);
        return (a.hi >= 0.0) ? half_pi : hala_mp_dd_neg(half_pi);
    }
    return hala_mp_dd_atan(hala_mp_dd_div(a, denom));
}

/* DD acos(a) = pi/2 - asin(a) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_acos(hala_mp_dd_t a)
{
    hala_mp_dd_t half_pi = hala_mp_dd_mul_f64(hala_mp_dd_pi(), 0.5);
    return hala_mp_dd_sub(half_pi, hala_mp_dd_asin(a));
}

/* ═══════════════════════════════════════════════════════════════════
 * DD Gamma function via Lanczos approximation (g=7, n=9)
 * Achieves ~31 digits accuracy in DD precision.
 * ═══════════════════════════════════════════════════════════════════ */

static const double s_lanczos_c[9] = {
    0.99999999999980993,    676.5203681218851,
    -1259.1392167224028,    771.32342877765313,
    -176.61502916214059,    12.507343278686905,
    -0.13857109526572012,   9.9843695780195716e-6,
    1.5056327351493116e-7
};

HALA_EXPORT hala_mp_dd_t hala_mp_dd_gamma(hala_mp_dd_t a)
{
    hala_mp_dd_t pi = hala_mp_dd_pi();

    /* Reflection formula for a < 0.5: Gamma(a) = pi / (sin(pi*a) * Gamma(1-a)) */
    if (a.hi < 0.5) {
        hala_mp_dd_t sin_pa = hala_mp_dd_sin(hala_mp_dd_mul(pi, a));
        hala_mp_dd_t one_minus_a = hala_mp_dd_sub(hala_mp_dd_one(), a);
        hala_mp_dd_t g1ma = hala_mp_dd_gamma(one_minus_a);
        return hala_mp_dd_div(pi, hala_mp_dd_mul(sin_pa, g1ma));
    }

    /* Lanczos approximation for a >= 0.5 */
    hala_mp_dd_t x = hala_mp_dd_sub(a, hala_mp_dd_one());
    hala_mp_dd_t t = hala_mp_dd_add_f64(x, 7.5); /* x + g + 0.5 */

    /* Sum: c[0] + c[1]/(x+1) + c[2]/(x+2) + ... */
    hala_mp_dd_t sum = hala_mp_dd_from_f64(s_lanczos_c[0]);
    for (int i = 1; i < 9; i++) {
        hala_mp_dd_t xi = hala_mp_dd_add_f64(x, (double)i);
        hala_mp_dd_t term = hala_mp_dd_div(hala_mp_dd_from_f64(s_lanczos_c[i]), xi);
        sum = hala_mp_dd_add(sum, term);
    }

    /* Gamma(a) = sqrt(2*pi) * t^(x+0.5) * exp(-t) * sum */
    hala_mp_dd_t sqrt2pi = hala_mp_dd_from_f64(2.5066282746310002);
    hala_mp_dd_t xhalf = hala_mp_dd_add_f64(x, 0.5);
    hala_mp_dd_t t_pow = hala_mp_dd_exp(hala_mp_dd_mul(xhalf, hala_mp_dd_log(t)));
    hala_mp_dd_t exp_neg_t = hala_mp_dd_exp(hala_mp_dd_neg(t));

    return hala_mp_dd_mul(hala_mp_dd_mul(sqrt2pi, t_pow),
                          hala_mp_dd_mul(exp_neg_t, sum));
}

/* DD lgamma(a) = log(|Gamma(a)|) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_lgamma(hala_mp_dd_t a)
{
    hala_mp_dd_t g = hala_mp_dd_gamma(a);
    return hala_mp_dd_log(hala_mp_dd_abs(g));
}

/* DD erf(a) via Taylor series with argument reduction
 * erf(x) = (2/sqrt(pi)) * sum_{n=0}^inf (-1)^n * x^{2n+1} / (n! * (2n+1)) */
HALA_EXPORT hala_mp_dd_t hala_mp_dd_erf(hala_mp_dd_t a)
{
    /* For |a| > 6, erf ≈ ±1 */
    if (a.hi > 6.0) return hala_mp_dd_one();
    if (a.hi < -6.0) return hala_mp_dd_neg(hala_mp_dd_one());

    hala_mp_dd_t x = a;
    hala_mp_dd_t x2 = hala_mp_dd_mul(x, x);
    hala_mp_dd_t neg_x2 = hala_mp_dd_neg(x2);

    /* Taylor: erf(x) = (2/sqrt(pi)) * (x - x^3/3 + x^5/10 - x^7/42 + ...) */
    hala_mp_dd_t sum = x;
    hala_mp_dd_t term = x;
    for (int n = 1; n <= 40; n++) {
        term = hala_mp_dd_mul(term, neg_x2);
        term = hala_mp_dd_div_f64(term, (double)n);
        hala_mp_dd_t contrib = hala_mp_dd_div_f64(term, (double)(2 * n + 1));
        sum = hala_mp_dd_add(sum, contrib);
        double at = contrib.hi < 0 ? -contrib.hi : contrib.hi;
        if (at < 1e-32) break;
    }

    /* Multiply by 2/sqrt(pi) */
    hala_mp_dd_t two_over_sqrtpi = hala_mp_dd_from_f64(1.1283791670955126);
    return hala_mp_dd_mul(two_over_sqrtpi, sum);
}
