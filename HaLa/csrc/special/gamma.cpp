/**
 * gamma.cpp - Gamma family special functions
 *
 * Implements: gamma, lgamma, digamma, beta, lbeta, betainc,
 *             gammainc, gammaincc, factorial, gamma_arr
 */
#define HALA_BUILDING
#include "hala_special.h"

#include <cmath>
#include <cfloat>
#include <cstdlib>

/* ── Constants ─────────────────────────────────────────────────── */

static const double HALA_PI  = 3.14159265358979323846;
static const double HALA_LN_SQRT_2PI = 0.9189385332046727417803297;

/* Lanczos approximation coefficients (g = 7, n = 9) */
static const double lanczos_g = 7.0;
static const int    lanczos_n = 9;
static const double lanczos_c[9] = {
     0.99999999999980993,
   676.5203681218851,
  -1259.1392167224028,
    771.32342877765313,
   -176.61502916214059,
     12.507343278686905,
     -0.13857109526572012,
      9.9843695780195716e-6,
      1.5056327351493116e-7
};

/* Precomputed factorials for n = 0..170 */
static const int MAX_FACT = 170;
static double fact_table[171];
static bool   fact_init = false;

static void init_factorial_table(void) {
    if (fact_init) return;
    fact_table[0] = 1.0;
    for (int i = 1; i <= MAX_FACT; i++) {
        fact_table[i] = fact_table[i - 1] * (double)i;
    }
    fact_init = true;
}

/* ── Lanczos gamma core ───────────────────────────────────────── */

/*
 * Compute gamma(x) using the Lanczos approximation.
 * For x < 0.5, use the reflection formula:
 *   gamma(x) = pi / (sin(pi*x) * gamma(1-x))
 */
static double lanczos_gamma(double x) {
    if (x < 0.5) {
        /* Reflection formula */
        double s = sin(HALA_PI * x);
        if (fabs(s) < DBL_EPSILON) return HUGE_VAL; /* pole */
        return HALA_PI / (s * lanczos_gamma(1.0 - x));
    }

    double z = x - 1.0;
    double ag = lanczos_c[0];
    for (int i = 1; i < lanczos_n; i++) {
        ag += lanczos_c[i] / (z + (double)i);
    }

    double t = z + lanczos_g + 0.5;
    return sqrt(2.0 * HALA_PI) * pow(t, z + 0.5) * exp(-t) * ag;
}

/*
 * Compute log(|gamma(x)|) using the Lanczos approximation.
 */
static double lanczos_lgamma(double x) {
    if (x < 0.5) {
        double s = sin(HALA_PI * x);
        if (fabs(s) < DBL_EPSILON) return HUGE_VAL;
        return log(HALA_PI / fabs(s)) - lanczos_lgamma(1.0 - x);
    }

    double z = x - 1.0;
    double ag = lanczos_c[0];
    for (int i = 1; i < lanczos_n; i++) {
        ag += lanczos_c[i] / (z + (double)i);
    }

    double t = z + lanczos_g + 0.5;
    return HALA_LN_SQRT_2PI + (z + 0.5) * log(t) - t + log(ag);
}

/* ── Digamma (psi) function ───────────────────────────────────── */

/*
 * Asymptotic expansion for digamma(x) when x is large:
 *   psi(x) ~ ln(x) - 1/(2x) - sum B_{2k}/(2k * x^{2k})
 *
 * For small x, use recurrence: psi(x+1) = psi(x) + 1/x
 */
static double digamma_impl(double x) {
    /* Handle negative x via reflection:
     * psi(1-x) - psi(x) = pi * cot(pi*x) */
    if (x < 0.0) {
        if (x == floor(x)) return NAN; /* pole at negative integers */
        return digamma_impl(1.0 - x) - HALA_PI / tan(HALA_PI * x);
    }

    /* Use recurrence to shift x >= 7 for asymptotic accuracy */
    double result = 0.0;
    while (x < 7.0) {
        result -= 1.0 / x;
        x += 1.0;
    }

    /* Asymptotic series: Bernoulli numbers B2, B4, B6, B8, B10 */
    double inv  = 1.0 / x;
    double inv2 = inv * inv;
    result += log(x) - 0.5 * inv;
    double sum = 0.0;
    /* B2/(2*x^2) = 1/12 * x^-2 */
    sum += (1.0 / 12.0);
    sum *= inv2;
    sum -= (1.0 / 120.0);
    sum *= inv2;
    sum += (1.0 / 252.0);
    sum *= inv2;
    sum -= (1.0 / 240.0);
    sum *= inv2;
    sum += (1.0 / 132.0);
    sum *= inv2;
    /* The series is -sum */
    result -= sum;

    return result;
}

/* ── Incomplete gamma: series expansion ───────────────────────── */

/*
 * Lower regularized incomplete gamma P(a,x) via series:
 *   P(a,x) = e^{-x} x^a sum_{n=0}^{inf} x^n / gamma(a+n+1)
 *          = e^{-x} x^a / gamma(a) * sum_{n=0}^{inf} x^n / (a*(a+1)*...*(a+n))
 */
static double gammainc_series(double a, double x) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) return 0.0;

    double ap = a;
    double sum = 1.0 / a;
    double term = 1.0 / a;
    for (int n = 1; n < 300; n++) {
        ap += 1.0;
        term *= x / ap;
        sum += term;
        if (fabs(term) < fabs(sum) * DBL_EPSILON) break;
    }

    return sum * exp(-x + a * log(x) - lanczos_lgamma(a));
}

/* ── Incomplete gamma: continued fraction (upper) ─────────────── */

/*
 * Upper regularized incomplete gamma Q(a,x) via continued fraction
 * (Lentz's method):
 *   Q(a,x) = e^{-x} x^a / gamma(a) * CF
 */
static double gammaincc_cf(double a, double x) {
    if (x < 0.0) return 1.0;

    double f = 1e-30; /* tiny */
    double C = 1e-30;
    double D = 1.0 / (x + 1.0 - a);
    f = 1.0 + (1.0 - a) * D;
    /* Lentz continued fraction */
    /* CF = 1/(x+1-a+ 1*(1)/(x+3-a+ 2*(2-a)/(x+5-a+ ...))) */
    for (int n = 1; n < 300; n++) {
        double an = -(double)n * ((double)n - a);
        double bn = x + 2.0 * (double)n + 1.0 - a;
        D = bn + an * D;
        if (fabs(D) < 1e-30) D = 1e-30;
        C = bn + an / C;
        if (fabs(C) < 1e-30) C = 1e-30;
        D = 1.0 / D;
        double delta = C * D;
        f *= delta;
        if (fabs(delta - 1.0) < DBL_EPSILON) break;
    }

    return f * exp(-x + a * log(x) - lanczos_lgamma(a));
}

/* ── Regularized incomplete beta: continued fraction ──────────── */

/*
 * Regularized incomplete beta I_x(a,b) via continued fraction
 * (Lentz's method). Uses the standard CF representation.
 */
static double betainc_cf(double a, double b, double x) {
    double qab = a + b;
    double qap = a + 1.0;
    double qam = a - 1.0;

    double C = 1.0;
    double D = 1.0 / (1.0 - qab * x / qap);
    if (fabs(D) < 1e-30) D = 1e-30;
    double f = D;

    for (int m = 1; m <= 200; m++) {
        double dm = (double)m;

        /* Even step: d_{2m} */
        double num = dm * (b - dm) * x / ((qam + 2.0 * dm) * (a + 2.0 * dm));
        D = 1.0 + num * D;
        if (fabs(D) < 1e-30) D = 1e-30;
        C = 1.0 + num / C;
        if (fabs(C) < 1e-30) C = 1e-30;
        D = 1.0 / D;
        f *= C * D;

        /* Odd step: d_{2m+1} */
        num = -((a + dm) * (qab + dm) * x) / ((a + 2.0 * dm) * (qap + 2.0 * dm));
        D = 1.0 + num * D;
        if (fabs(D) < 1e-30) D = 1e-30;
        C = 1.0 + num / C;
        if (fabs(C) < 1e-30) C = 1e-30;
        D = 1.0 / D;
        double delta = C * D;
        f *= delta;

        if (fabs(delta - 1.0) < 3.0 * DBL_EPSILON) break;
    }

    return f;
}

/* ── Exported functions ───────────────────────────────────────── */

extern "C" {

HALA_EXPORT double hala_gamma(double x) {
    /* Handle special cases */
    if (std::isnan(x)) return NAN;
    if (x == 0.0) return (std::signbit(x)) ? -HUGE_VAL : HUGE_VAL;
    if (x < 0.0 && x == floor(x)) return NAN; /* poles at negative integers */
    if (std::isinf(x)) return (x > 0.0) ? HUGE_VAL : NAN;

    return lanczos_gamma(x);
}

HALA_EXPORT double hala_lgamma(double x) {
    if (std::isnan(x)) return NAN;
    if (std::isinf(x)) return HUGE_VAL;
    if (x <= 0.0 && x == floor(x)) return HUGE_VAL; /* poles */

    return lanczos_lgamma(x);
}

HALA_EXPORT double hala_digamma(double x) {
    if (std::isnan(x)) return NAN;
    if (std::isinf(x) && x > 0.0) return HUGE_VAL;
    if (x <= 0.0 && x == floor(x)) return NAN; /* poles */

    return digamma_impl(x);
}

HALA_EXPORT double hala_beta(double a, double b) {
    if (std::isnan(a) || std::isnan(b)) return NAN;
    return exp(lanczos_lgamma(a) + lanczos_lgamma(b) - lanczos_lgamma(a + b));
}

HALA_EXPORT double hala_lbeta(double a, double b) {
    if (std::isnan(a) || std::isnan(b)) return NAN;
    return lanczos_lgamma(a) + lanczos_lgamma(b) - lanczos_lgamma(a + b);
}

HALA_EXPORT double hala_betainc(double a, double b, double x) {
    /* Regularized incomplete beta function I_x(a,b) */
    if (std::isnan(a) || std::isnan(b) || std::isnan(x)) return NAN;
    if (x < 0.0 || x > 1.0) return NAN;
    if (x == 0.0) return 0.0;
    if (x == 1.0) return 1.0;
    if (a <= 0.0 || b <= 0.0) return NAN;

    /* Prefactor: x^a * (1-x)^b / (a * B(a,b)) */
    double lbeta_ab = lanczos_lgamma(a) + lanczos_lgamma(b) - lanczos_lgamma(a + b);
    double front = exp(a * log(x) + b * log(1.0 - x) - lbeta_ab) / a;

    /* Use symmetry relation for better convergence:
     * I_x(a,b) = 1 - I_{1-x}(b,a) when x > (a+1)/(a+b+2) */
    if (x > (a + 1.0) / (a + b + 2.0)) {
        double lbeta_ba = lbeta_ab; /* symmetric */
        double front2 = exp(b * log(1.0 - x) + a * log(x) - lbeta_ba) / b;
        return 1.0 - front2 * betainc_cf(b, a, 1.0 - x);
    }

    return front * betainc_cf(a, b, x);
}

HALA_EXPORT double hala_gammainc(double a, double x) {
    /* Lower regularized incomplete gamma P(a,x) */
    if (std::isnan(a) || std::isnan(x)) return NAN;
    if (x < 0.0 || a <= 0.0) return NAN;
    if (x == 0.0) return 0.0;

    /* Use series for x < a+1, CF otherwise */
    if (x < a + 1.0) {
        return gammainc_series(a, x);
    } else {
        return 1.0 - gammaincc_cf(a, x);
    }
}

HALA_EXPORT double hala_gammaincc(double a, double x) {
    /* Upper regularized incomplete gamma Q(a,x) = 1 - P(a,x) */
    if (std::isnan(a) || std::isnan(x)) return NAN;
    if (x < 0.0 || a <= 0.0) return NAN;
    if (x == 0.0) return 1.0;

    if (x < a + 1.0) {
        return 1.0 - gammainc_series(a, x);
    } else {
        return gammaincc_cf(a, x);
    }
}

HALA_EXPORT double hala_factorial(int n) {
    if (n < 0) return NAN;
    init_factorial_table();
    if (n <= MAX_FACT) return fact_table[n];
    /* n > 170 overflows double; use gamma */
    return lanczos_gamma((double)n + 1.0);
}

/* ── Array version ─────────────────────────────────────────────── */

HALA_EXPORT hala_array_t* hala_gamma_arr(const hala_array_t* x) {
    if (!x) return NULL;

    hala_array_t* out = hala_array_empty(x->ndim, x->shape, HALA_F64);
    if (!out) return NULL;

    /* Convert input to f64 if needed */
    const hala_array_t* src = x;
    hala_array_t* tmp = NULL;
    if (x->dtype != HALA_F64) {
        tmp = hala_array_astype(x, HALA_F64);
        if (!tmp) { hala_array_decref(out); return NULL; }
        src = tmp;
    }

    if (hala_array_is_contiguous(src)) {
        const double* sp = (const double*)src->data;
        double* dp = (double*)out->data;
        for (int64_t i = 0; i < out->size; i++) {
            dp[i] = hala_gamma(sp[i]);
        }
    } else {
        for (int64_t i = 0; i < out->size; i++) {
            double v = hala_array_get_f64(src, i);
            hala_array_set_f64(out, i, hala_gamma(v));
        }
    }

    if (tmp) hala_array_decref(tmp);
    return out;
}

} /* extern "C" */
