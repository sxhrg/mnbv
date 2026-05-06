/**
 * interval.c - Interval arithmetic with directed rounding
 *
 * Topic 04: Interval Arithmetic & Trusted Range Computation
 * Pure C11, no external dependencies.
 * Uses nextafter-style bit manipulation for directed rounding.
 */
#define HALA_BUILDING
#include "../include/hala_interval.h"
#include <string.h>
#include <stdint.h>

static double s_make_special(uint64_t bits)
{
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint64_t s_bits(double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

/* ── Directed rounding helpers ─────────────────────────────────── */

/* Round toward -inf: return the next smaller double */
static double s_round_down(double x)
{
    uint64_t bits;
    memcpy(&bits, &x, 8);
    uint64_t exp = (bits >> 52) & 0x7FF;
    /* NaN/Inf pass through */
    if (exp == 0x7FF) return x;
    /* +0 -> -min_subnormal */
    if (bits == 0) return -5e-324;
    /* -0 -> -min_subnormal */
    if (bits == UINT64_C(0x8000000000000000)) {
        return -5e-324;
    }
    /* positive: decrement bits */
    if (!(bits >> 63)) {
        bits -= 1;
    } else {
        /* negative: increment bits (more negative) */
        bits += 1;
    }
    double r;
    memcpy(&r, &bits, 8);
    return r;
}

/* Round toward +inf: return the next larger double */
static double s_round_up(double x)
{
    uint64_t bits;
    memcpy(&bits, &x, 8);
    uint64_t exp = (bits >> 52) & 0x7FF;
    if (exp == 0x7FF) return x;
    /* +-0 -> min_subnormal */
    if ((bits & UINT64_C(0x7FFFFFFFFFFFFFFF)) == 0) {
        return 5e-324;
    }
    /* positive: increment bits */
    if (!(bits >> 63)) {
        bits += 1;
    } else {
        /* negative: decrement bits (less negative) */
        bits -= 1;
    }
    double r;
    memcpy(&r, &bits, 8);
    return r;
}

static double s_fmin(double a, double b) { return a < b ? a : b; }
static double s_fmax(double a, double b) { return a > b ? a : b; }

static double s_fabs(double x)
{
    uint64_t b;
    b = s_bits(x) & UINT64_C(0x7FFFFFFFFFFFFFFF);
    return s_make_special(b);
}

static int s_is_nan(double x)
{
    uint64_t b = s_bits(x);
    uint64_t exp = (b >> 52) & 0x7FF;
    uint64_t mant = b & UINT64_C(0x000FFFFFFFFFFFFF);
    return (exp == 0x7FF && mant != 0);
}

static double s_pos_inf(void)
{
    return s_make_special(UINT64_C(0x7FF0000000000000));
}

static double s_neg_inf(void)
{
    return s_make_special(UINT64_C(0xFFF0000000000000));
}

static int s_is_pos_inf(double x)
{
    return s_bits(x) == UINT64_C(0x7FF0000000000000);
}

static int s_is_neg_inf(double x)
{
    return s_bits(x) == UINT64_C(0xFFF0000000000000);
}

/* ═══════════════════════════════════════════════════════════════════
 * Construction
 * ═══════════════════════════════════════════════════════════════════ */

hala_iv_t hala_iv_from_f64(double x)
{
    hala_iv_t r = { x, x };
    return r;
}

hala_iv_t hala_iv_from_bounds(double lo, double hi)
{
    hala_iv_t r = { lo, hi };
    return r;
}

hala_iv_t hala_iv_from_midrad(double mid, double rad)
{
    double abs_rad = s_fabs(rad);
    hala_iv_t r = { s_round_down(mid - abs_rad), s_round_up(mid + abs_rad) };
    return r;
}

hala_iv_t hala_iv_empty(void)
{
    hala_iv_t r = { s_pos_inf(), s_neg_inf() };
    return r;
}

hala_iv_t hala_iv_entire(void)
{
    hala_iv_t r = { s_neg_inf(), s_pos_inf() };
    return r;
}

hala_iv_class_t hala_iv_classify(hala_iv_t a)
{
    if (s_is_nan(a.lo) || s_is_nan(a.hi)) return HALA_IV_INVALID;
    if (a.lo > a.hi) return HALA_IV_EMPTY;
    if (s_is_neg_inf(a.lo) && s_is_pos_inf(a.hi)) return HALA_IV_ENTIRE;
    if (s_is_neg_inf(a.lo) || s_is_pos_inf(a.hi)) return HALA_IV_HALF_INF;
    if (a.lo == a.hi) return HALA_IV_POINT;
    return HALA_IV_PROPER;
}

/* ═══════════════════════════════════════════════════════════════════
 * Queries
 * ═══════════════════════════════════════════════════════════════════ */

double hala_iv_width(hala_iv_t a)
{
    if (a.lo > a.hi) return 0.0;
    return a.hi - a.lo;
}

double hala_iv_midpoint(hala_iv_t a)
{
    return 0.5 * (a.lo + a.hi);
}

double hala_iv_radius(hala_iv_t a)
{
    return 0.5 * (a.hi - a.lo);
}

int32_t hala_iv_contains(hala_iv_t a, double x)
{
    return (x >= a.lo && x <= a.hi) ? 1 : 0;
}

int32_t hala_iv_contains_iv(hala_iv_t a, hala_iv_t b)
{
    return (b.lo >= a.lo && b.hi <= a.hi) ? 1 : 0;
}

int32_t hala_iv_overlaps(hala_iv_t a, hala_iv_t b)
{
    return (a.lo <= b.hi && b.lo <= a.hi) ? 1 : 0;
}

int32_t hala_iv_is_empty(hala_iv_t a)
{
    return (a.lo > a.hi) ? 1 : 0;
}

int32_t hala_iv_is_entire(hala_iv_t a)
{
    return (s_is_neg_inf(a.lo) && s_is_pos_inf(a.hi)) ? 1 : 0;
}

/* ═══════════════════════════════════════════════════════════════════
 * Arithmetic with outward rounding
 * ═══════════════════════════════════════════════════════════════════ */

hala_iv_t hala_iv_add(hala_iv_t a, hala_iv_t b)
{
    hala_iv_t r;
    r.lo = s_round_down(a.lo + b.lo);
    r.hi = s_round_up(a.hi + b.hi);
    return r;
}

hala_iv_t hala_iv_sub(hala_iv_t a, hala_iv_t b)
{
    hala_iv_t r;
    r.lo = s_round_down(a.lo - b.hi);
    r.hi = s_round_up(a.hi - b.lo);
    return r;
}

hala_iv_t hala_iv_mul(hala_iv_t a, hala_iv_t b)
{
    double p1 = a.lo * b.lo;
    double p2 = a.lo * b.hi;
    double p3 = a.hi * b.lo;
    double p4 = a.hi * b.hi;

    hala_iv_t r;
    r.lo = s_round_down(s_fmin(s_fmin(p1, p2), s_fmin(p3, p4)));
    r.hi = s_round_up(s_fmax(s_fmax(p1, p2), s_fmax(p3, p4)));
    return r;
}

hala_iv_t hala_iv_div(hala_iv_t a, hala_iv_t b)
{
    /* Division by interval containing zero -> entire */
    if (b.lo <= 0.0 && b.hi >= 0.0) {
        return hala_iv_entire();
    }

    double q1 = a.lo / b.lo;
    double q2 = a.lo / b.hi;
    double q3 = a.hi / b.lo;
    double q4 = a.hi / b.hi;

    hala_iv_t r;
    r.lo = s_round_down(s_fmin(s_fmin(q1, q2), s_fmin(q3, q4)));
    r.hi = s_round_up(s_fmax(s_fmax(q1, q2), s_fmax(q3, q4)));
    return r;
}

hala_iv_t hala_iv_neg(hala_iv_t a)
{
    hala_iv_t r = { -a.hi, -a.lo };
    return r;
}

hala_iv_t hala_iv_abs(hala_iv_t a)
{
    if (a.lo >= 0.0) return a;
    if (a.hi <= 0.0) return hala_iv_neg(a);
    /* Interval straddles zero */
    hala_iv_t r = { 0.0, s_fmax(-a.lo, a.hi) };
    return r;
}

hala_iv_t hala_iv_sqr(hala_iv_t a)
{
    if (a.lo >= 0.0) {
        hala_iv_t r;
        r.lo = s_round_down(a.lo * a.lo);
        r.hi = s_round_up(a.hi * a.hi);
        return r;
    }
    if (a.hi <= 0.0) {
        hala_iv_t r;
        r.lo = s_round_down(a.hi * a.hi);
        r.hi = s_round_up(a.lo * a.lo);
        return r;
    }
    /* Straddles zero */
    double max_abs = s_fmax(-a.lo, a.hi);
    hala_iv_t r = { 0.0, s_round_up(max_abs * max_abs) };
    return r;
}

hala_iv_t hala_iv_sqrt(hala_iv_t a)
{
    if (a.hi < 0.0) return hala_iv_empty();

    double lo = (a.lo <= 0.0) ? 0.0 : a.lo;

    /* Newton sqrt for lower bound (round down) */
    double slo = 0.0;
    if (lo > 0.0) {
        uint64_t bits;
        memcpy(&bits, &lo, 8);
        bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
        memcpy(&slo, &bits, 8);
        for (int i = 0; i < 4; i++) slo = 0.5 * (slo + lo / slo);
        slo = s_round_down(slo);
    }

    /* Newton sqrt for upper bound (round up) */
    double shi = a.hi;
    {
        uint64_t bits;
        memcpy(&bits, &shi, 8);
        bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
        double x;
        memcpy(&x, &bits, 8);
        for (int i = 0; i < 4; i++) x = 0.5 * (x + shi / x);
        shi = s_round_up(x);
    }

    hala_iv_t r = { slo, shi };
    return r;
}

hala_iv_t hala_iv_recip(hala_iv_t a)
{
    if (a.lo <= 0.0 && a.hi >= 0.0) return hala_iv_entire();
    hala_iv_t r;
    r.lo = s_round_down(1.0 / a.hi);
    r.hi = s_round_up(1.0 / a.lo);
    return r;
}

/* ── Scalar-interval mixed ─────────────────────────────────────── */

hala_iv_t hala_iv_add_f64(hala_iv_t a, double b)
{
    hala_iv_t r;
    r.lo = s_round_down(a.lo + b);
    r.hi = s_round_up(a.hi + b);
    return r;
}

hala_iv_t hala_iv_mul_f64(hala_iv_t a, double b)
{
    if (b >= 0.0) {
        hala_iv_t r;
        r.lo = s_round_down(a.lo * b);
        r.hi = s_round_up(a.hi * b);
        return r;
    }
    hala_iv_t r;
    r.lo = s_round_down(a.hi * b);
    r.hi = s_round_up(a.lo * b);
    return r;
}

/* ── Set operations ────────────────────────────────────────────── */

hala_iv_t hala_iv_intersect(hala_iv_t a, hala_iv_t b)
{
    hala_iv_t r;
    r.lo = s_fmax(a.lo, b.lo);
    r.hi = s_fmin(a.hi, b.hi);
    if (r.lo > r.hi) return hala_iv_empty();
    return r;
}

hala_iv_t hala_iv_hull(hala_iv_t a, hala_iv_t b)
{
    hala_iv_t r;
    r.lo = s_fmin(a.lo, b.lo);
    r.hi = s_fmax(a.hi, b.hi);
    return r;
}

/* ═══════════════════════════════════════════════════════════════════
 * Bounding evidence
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_iv_bound_evidence(hala_iv_t iv,
                                      const char* source,
                                      hala_iv_bound_evidence_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    memset(out, 0, sizeof(*out));
    out->interval = iv;
    out->width    = hala_iv_width(iv);
    out->midpoint = hala_iv_midpoint(iv);
    out->radius   = hala_iv_radius(iv);
    out->source   = source;

    double abs_mid = s_fabs(out->midpoint);
    out->relative_width = (abs_mid > 0.0) ? (out->width / abs_mid) : out->width;

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Contraction log
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_iv_contraction_log_init(hala_iv_contraction_log_t* log)
{
    if (!log) return HALA_ERR_NULL_PTR;
    memset(log, 0, sizeof(*log));
    return HALA_OK;
}

hala_status_t hala_iv_contraction_record(hala_iv_contraction_log_t* log,
                                          hala_iv_t before,
                                          hala_iv_t after,
                                          const char* method,
                                          uint32_t iteration)
{
    if (!log) return HALA_ERR_NULL_PTR;
    if (log->count >= HALA_IV_MAX_CONTRACTIONS) return HALA_OK;

    hala_iv_contraction_t* c = &log->items[log->count];
    c->before    = before;
    c->after     = after;
    c->method    = method;
    c->iteration = iteration;

    double wb = hala_iv_width(before);
    double wa = hala_iv_width(after);
    c->contraction_ratio = (wb > 0.0) ? (wa / wb) : 1.0;

    log->count++;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Trusted assertions
 * ═══════════════════════════════════════════════════════════════════ */

hala_iv_assertion_t hala_iv_assert_contains(hala_iv_t iv, double val,
                                             const char* desc)
{
    hala_iv_assertion_t a;
    memset(&a, 0, sizeof(a));
    a.type        = HALA_IV_ASSERT_CONTAINS;
    a.interval    = iv;
    a.test_value  = val;
    a.passed      = hala_iv_contains(iv, val);
    a.description = desc;
    return a;
}

hala_iv_assertion_t hala_iv_assert_positive(hala_iv_t iv, const char* desc)
{
    hala_iv_assertion_t a;
    memset(&a, 0, sizeof(a));
    a.type        = HALA_IV_ASSERT_POSITIVE;
    a.interval    = iv;
    a.passed      = (iv.lo > 0.0) ? 1 : 0;
    a.description = desc;
    return a;
}

hala_iv_assertion_t hala_iv_assert_negative(hala_iv_t iv, const char* desc)
{
    hala_iv_assertion_t a;
    memset(&a, 0, sizeof(a));
    a.type        = HALA_IV_ASSERT_NEGATIVE;
    a.interval    = iv;
    a.passed      = (iv.hi < 0.0) ? 1 : 0;
    a.description = desc;
    return a;
}

hala_iv_assertion_t hala_iv_assert_bounded(hala_iv_t iv, double threshold,
                                            const char* desc)
{
    hala_iv_assertion_t a;
    memset(&a, 0, sizeof(a));
    a.type        = HALA_IV_ASSERT_BOUNDED;
    a.interval    = iv;
    a.threshold   = threshold;
    a.passed      = (hala_iv_width(iv) < threshold) ? 1 : 0;
    a.description = desc;
    return a;
}

/* ═══════════════════════════════════════════════════════════════════
 * Interval Newton step
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_iv_newton_step(hala_iv_func_t f,
                                   hala_iv_func_t df,
                                   hala_iv_t x,
                                   hala_iv_t* out)
{
    if (!f || !df || !out) return HALA_ERR_NULL_PTR;

    double m = hala_iv_midpoint(x);
    hala_iv_t fm = f(hala_iv_from_f64(m));
    hala_iv_t dfx = df(x);

    /* N(x) = m - f(m)/f'(x) intersected with x */
    if (dfx.lo <= 0.0 && dfx.hi >= 0.0) {
        /* f'(x) contains zero: no contraction possible */
        *out = x;
        return HALA_OK;
    }

    hala_iv_t ratio = hala_iv_div(fm, dfx);
    hala_iv_t newton = hala_iv_sub(hala_iv_from_f64(m), ratio);
    *out = hala_iv_intersect(newton, x);

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Interval elementary functions
 * ═══════════════════════════════════════════════════════════════════ */

static double s_sin_scalar(double x) {
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = y, s = y, y2 = y * y;
    for (int i = 1; i <= 20; i++) { t *= -y2/((2*i)*(2*i+1)); s += t; }
    return s;
}
static double s_cos_scalar(double x) {
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = 1.0, s = 1.0, y2 = y * y;
    for (int i = 1; i <= 20; i++) { t *= -y2/((2*i-1)*(2*i)); s += t; }
    return s;
}
static double s_exp_scalar(double x) {
    if (x > 709.0) return INFINITY;
    if (x < -745.0) return 0.0;
    double ln2 = 0.6931471805599453;
    int k = (int)(x / ln2 + (x >= 0 ? 0.5 : -0.5));
    double r = x - k * ln2;
    double t = 1.0, s = 1.0;
    for (int i = 1; i <= 25; i++) { t *= r / i; s += t; }
    if (k >= 0) { for (int i = 0; i < k; i++) s *= 2.0; }
    else { for (int i = 0; i < -k; i++) s *= 0.5; }
    return s;
}
static double s_ln_scalar(double x) {
    if (x <= 0.0) return -INFINITY;
    uint64_t bits; memcpy(&bits, &x, 8);
    int32_t e = (int32_t)((bits >> 52) & 0x7FF) - 1023;
    uint64_t mb = (bits & UINT64_C(0x000FFFFFFFFFFFFF)) | UINT64_C(0x3FF0000000000000);
    double m; memcpy(&m, &mb, 8);
    double t = m - 1.0, sum = 0.0, term = t;
    for (int i = 1; i <= 50; i++) { sum += term / i; term *= -t; if (s_fabs(term/i)<1e-17) break; }
    return sum + e * 0.6931471805599453;
}

/* Interval exp: monotone increasing */
hala_iv_t hala_iv_exp(hala_iv_t a) {
    hala_iv_t r;
    r.lo = s_round_down(s_exp_scalar(a.lo));
    r.hi = s_round_up(s_exp_scalar(a.hi));
    return r;
}

/* Interval log: monotone increasing, domain (0, +inf) */
hala_iv_t hala_iv_log(hala_iv_t a) {
    if (a.hi <= 0.0) return hala_iv_empty();
    double lo = (a.lo <= 0.0) ? s_neg_inf() : s_round_down(s_ln_scalar(a.lo));
    double hi = s_round_up(s_ln_scalar(a.hi));
    hala_iv_t r = { lo, hi };
    return r;
}

/* Interval sin: need to handle periodicity and extrema */
hala_iv_t hala_iv_sin(hala_iv_t a) {
    double pi = 3.14159265358979323846;
    double width = a.hi - a.lo;

    /* If width >= 2*pi, result is [-1, 1] */
    if (width >= 2.0 * pi) {
        hala_iv_t r = { -1.0, 1.0 };
        return r;
    }

    double slo = s_sin_scalar(a.lo);
    double shi = s_sin_scalar(a.hi);
    double lo = s_fmin(slo, shi);
    double hi = s_fmax(slo, shi);

    /* Check if interval contains a maximum (pi/2 + 2k*pi) or minimum (3pi/2 + 2k*pi) */
    double half_pi = pi * 0.5;
    /* Normalize to [0, 2*pi) */
    double a_lo_mod = a.lo - ((int)(a.lo / (2*pi))) * 2*pi;
    if (a_lo_mod < 0) a_lo_mod += 2*pi;

    /* Check for max at pi/2 */
    double next_max = half_pi;
    while (next_max < a_lo_mod) next_max += 2*pi;
    if (next_max <= a_lo_mod + width) hi = 1.0;

    /* Check for min at 3*pi/2 */
    double next_min = 1.5 * pi;
    while (next_min < a_lo_mod) next_min += 2*pi;
    if (next_min <= a_lo_mod + width) lo = -1.0;

    hala_iv_t r = { s_round_down(lo), s_round_up(hi) };
    return r;
}

/* Interval cos: similar to sin with phase shift */
hala_iv_t hala_iv_cos(hala_iv_t a) {
    double pi = 3.14159265358979323846;
    double width = a.hi - a.lo;

    if (width >= 2.0 * pi) {
        hala_iv_t r = { -1.0, 1.0 };
        return r;
    }

    double clo = s_cos_scalar(a.lo);
    double chi = s_cos_scalar(a.hi);
    double lo = s_fmin(clo, chi);
    double hi = s_fmax(clo, chi);

    double a_lo_mod = a.lo - ((int)(a.lo / (2*pi))) * 2*pi;
    if (a_lo_mod < 0) a_lo_mod += 2*pi;

    /* Max at 0 + 2k*pi */
    double next_max = 0.0;
    while (next_max < a_lo_mod) next_max += 2*pi;
    if (next_max <= a_lo_mod + width) hi = 1.0;

    /* Min at pi + 2k*pi */
    double next_min = pi;
    while (next_min < a_lo_mod) next_min += 2*pi;
    if (next_min <= a_lo_mod + width) lo = -1.0;

    hala_iv_t r = { s_round_down(lo), s_round_up(hi) };
    return r;
}

/* Interval power: a^n for integer n */
hala_iv_t hala_iv_powi(hala_iv_t a, int32_t n) {
    if (n == 0) return hala_iv_from_f64(1.0);
    if (n == 1) return a;
    if (n == 2) return hala_iv_sqr(a);
    if (n < 0) return hala_iv_recip(hala_iv_powi(a, -n));

    /* For odd n: monotone */
    if (n % 2 != 0) {
        double lo_pow = 1.0, hi_pow = 1.0;
        double base_lo = a.lo, base_hi = a.hi;
        for (int i = 0; i < n; i++) { lo_pow *= base_lo; hi_pow *= base_hi; }
        hala_iv_t r = { s_round_down(lo_pow), s_round_up(hi_pow) };
        return r;
    }

    /* For even n: need to handle sign */
    if (a.lo >= 0.0) {
        double lo_pow = 1.0, hi_pow = 1.0;
        for (int i = 0; i < n; i++) { lo_pow *= a.lo; hi_pow *= a.hi; }
        hala_iv_t r = { s_round_down(lo_pow), s_round_up(hi_pow) };
        return r;
    }
    if (a.hi <= 0.0) {
        double lo_pow = 1.0, hi_pow = 1.0;
        for (int i = 0; i < n; i++) { lo_pow *= a.hi; hi_pow *= a.lo; }
        hala_iv_t r = { s_round_down(lo_pow), s_round_up(hi_pow) };
        return r;
    }
    /* Straddles zero */
    double neg_pow = 1.0;
    double max_abs = s_fmax(-a.lo, a.hi);
    for (int i = 0; i < n; i++) { neg_pow *= max_abs; }
    hala_iv_t r = { 0.0, s_round_up(neg_pow) };
    return r;
}
