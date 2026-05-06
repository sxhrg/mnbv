/**
 * expint.c - Exponential integrals, sine/cosine integrals, Fresnel, Dawson, Lambert W
 *
 * E1(x), Ei(x), En(x), li(x), Si(x), Ci(x), Shi(x), Chi(x),
 * Fresnel S/C, Dawson, Lambert W0/W-1, Debye D_n, hypergeometric 0F1/1F1/2F1
 */
#define HALA_BUILDING
#include "../include/hala_special_ext.h"
#include <string.h>
#include <stdint.h>

static double s_fabs(double x)
{
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8);
    return r;
}

static double s_exp(double x)
{
    if (x > 709.0) return INFINITY;
    if (x < -745.0) return 0.0;
    double ln2 = 0.6931471805599453;
    int k = (int)(x / ln2 + (x >= 0 ? 0.5 : -0.5));
    double r = x - k * ln2;
    double term = 1.0, sum = 1.0;
    for (int i = 1; i <= 25; i++) {
        term *= r / i;
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    if (k >= 0) { for (int i = 0; i < k; i++) sum *= 2.0; }
    else { for (int i = 0; i < -k; i++) sum *= 0.5; }
    return sum;
}

static double s_ln(double x)
{
    if (x <= 0.0) return -INFINITY;
    uint64_t bits; memcpy(&bits, &x, 8);
    int32_t exp_raw = (int32_t)((bits >> 52) & 0x7FF) - 1023;
    uint64_t m_bits = (bits & UINT64_C(0x000FFFFFFFFFFFFF)) | UINT64_C(0x3FF0000000000000);
    double m; memcpy(&m, &m_bits, 8);
    double t = m - 1.0;
    double sum = 0.0, term = t;
    for (int i = 1; i <= 50; i++) {
        sum += term / i;
        term *= -t;
        if (s_fabs(term / i) < 1e-17) break;
    }
    return sum + exp_raw * 0.6931471805599453;
}

static double s_sin(double x)
{
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double term = y, sum = y, y2 = y * y;
    for (int i = 1; i <= 20; i++) {
        term *= -y2 / ((2*i) * (2*i + 1));
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}

static double s_cos(double x)
{
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double term = 1.0, sum = 1.0, y2 = y * y;
    for (int i = 1; i <= 20; i++) {
        term *= -y2 / ((2*i - 1) * (2*i));
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * E1(x) - Exponential integral (x > 0)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_expint_e1(double x)
{
    if (x <= 0.0) return (x == 0.0) ? INFINITY : NAN;

    if (x <= 1.0) {
        /* Series: E1(x) = -gamma - ln(x) - sum_{n=1}^inf (-x)^n / (n * n!) */
        double euler = 0.5772156649015329;
        double sum = -euler - s_ln(x);
        double term = -x;
        for (int n = 1; n <= 40; n++) {
            sum -= term / n;
            term *= -x / (n + 1);
            if (s_fabs(term / n) < 1e-17) break;
        }
        return sum;
    }

    /* Continued fraction for x > 1: E1(x) = exp(-x) * CF */
    /* Lentz method */
    double a, b, f, c, d;
    f = 1e-30;
    c = f;
    d = 0.0;
    b = x + 1.0;
    d = 1.0 / b;
    c = b;
    f = d;

    for (int n = 1; n <= 60; n++) {
        a = -(double)(n * n);
        b += 2.0;
        d = 1.0 / (b + a * d);
        c = b + a / c;
        double delta = c * d;
        f *= delta;
        if (s_fabs(delta - 1.0) < 1e-15) break;
    }

    return s_exp(-x) * f;
}

/* ═══════════════════════════════════════════════════════════════════
 * Ei(x) - Exponential integral
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_expint_ei(double x)
{
    if (x == 0.0) return -INFINITY;

    if (s_fabs(x) <= 40.0) {
        /* Series: Ei(x) = gamma + ln|x| + sum_{n=1}^inf x^n / (n * n!) */
        double euler = 0.5772156649015329;
        double sum = euler + s_ln(s_fabs(x));
        double term = x;
        for (int n = 1; n <= 60; n++) {
            sum += term / n;
            term *= x / (n + 1);
            if (s_fabs(term / n) < 1e-17 * s_fabs(sum)) break;
        }
        return sum;
    }

    /* Asymptotic for large x: Ei(x) ~ exp(x)/x * sum */
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 30; n++) {
        term *= (double)n / x;
        if (s_fabs(term) > s_fabs(sum)) break; /* diverging */
        sum += term;
    }
    return s_exp(x) / x * sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * En(x) - Generalized exponential integral
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_expint_en(int n, double x)
{
    if (n == 1) return hala_sf_expint_e1(x);
    if (x < 0.0) return NAN;
    if (x == 0.0) return (n > 1) ? 1.0 / (n - 1) : INFINITY;

    /* Recurrence: E_{n+1}(x) = (exp(-x) - x*E_n(x)) / n */
    double en = hala_sf_expint_e1(x);
    double ex = s_exp(-x);
    for (int k = 2; k <= n; k++) {
        en = (ex - x * en) / (k - 1);
    }
    return en;
}

/* ═══════════════════════════════════════════════════════════════════
 * li(x) - Logarithmic integral
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_li(double x)
{
    if (x <= 0.0) return NAN;
    if (x == 1.0) return -INFINITY;
    return hala_sf_expint_ei(s_ln(x));
}

/* ═══════════════════════════════════════════════════════════════════
 * Si(x), Ci(x) - Sine and cosine integrals
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_si(double x)
{
    double sign = 1.0;
    if (x < 0.0) {
        sign = -1.0;
        x = -x;
    }

    if (x <= 4.0) {
        double sum = x;
        double term = x;
        for (int k = 1; k <= 100; ++k) {
            double t;
            term *= -x * x / ((double)(2 * k) * (double)(2 * k + 1));
            t = term / (double)(2 * k + 1);
            sum += t;
            if (s_fabs(t) < s_fabs(sum) * 1e-15) break;
        }
        return sign * sum;
    }

    {
        double x2 = x * x;
        double f = 1.0 / x;
        double g = 1.0 / x2;
        double fn = f;
        double gn = g;
        for (int k = 1; k <= 20; ++k) {
            fn *= -(double)(2 * k) * (double)(2 * k - 1) / x2;
            gn *= -(double)(2 * k + 1) * (double)(2 * k) / x2;
            f += fn;
            g += gn;
            if (s_fabs(fn) < 1e-15 && s_fabs(gn) < 1e-15) break;
        }
        return sign * (1.57079632679489661923 - f * s_cos(x) - g * s_sin(x));
    }
}

double hala_sf_ci(double x)
{
    if (x <= 0.0) return (x == 0.0) ? -INFINITY : NAN;
    if (x <= 4.0) {
        double sum = 0.57721566490153286061 + s_ln(x);
        double term = 1.0;
        for (int k = 1; k <= 100; ++k) {
            double t;
            term *= -x * x / ((double)(2 * k - 1) * (double)(2 * k));
            t = term / (double)(2 * k);
            sum += t;
            if (s_fabs(t) < s_fabs(sum) * 1e-15) break;
        }
        return sum;
    }

    {
        double x2 = x * x;
        double f = 1.0 / x;
        double g = 1.0 / x2;
        double fn = f;
        double gn = g;
        for (int k = 1; k <= 20; ++k) {
            fn *= -(double)(2 * k) * (double)(2 * k - 1) / x2;
            gn *= -(double)(2 * k + 1) * (double)(2 * k) / x2;
            f += fn;
            g += gn;
            if (s_fabs(fn) < 1e-15 && s_fabs(gn) < 1e-15) break;
        }
        return f * s_sin(x) - g * s_cos(x);
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Shi(x), Chi(x) - Hyperbolic sine/cosine integrals
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_shi(double x)
{
    /* Shi(x) = sum_{n=0}^inf x^{2n+1} / ((2n+1) * (2n+1)!) */
    double sum = 0.0, term = x;
    double x2 = x * x;
    for (int n = 0; n <= 40; n++) {
        int k = 2*n + 1;
        sum += term / k;
        term *= x2 / ((k + 1) * (k + 2));
        if (s_fabs(term / k) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}

double hala_sf_chi(double x)
{
    if (x <= 0.0) return (x == 0.0) ? -INFINITY : NAN;
    double euler = 0.5772156649015329;
    double sum = euler + s_ln(x);
    double x2 = x * x;
    double term = 1.0;
    for (int n = 1; n <= 40; n++) {
        int k = 2 * n;
        term *= x2 / ((double)(k - 1) * (double)k);
        sum += term / k;
        if (s_fabs(term / k) < 1e-17 * (1.0 + s_fabs(sum))) break;
    }
    return sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * Fresnel integrals S(x), C(x)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_fresnel_s(double x)
{
    /* S(x) = integral_0^x sin(pi*t^2/2) dt */
    /* Series: S(x) = sum_{n=0}^inf (-1)^n * (pi/2)^{2n+1} * x^{4n+3} / ((4n+3)*(2n+1)!) */
    double pi_2 = 1.5707963267948966;
    double sum = 0.0;
    double x2 = x * x;
    double x3 = x2 * x;
    double term = pi_2 * x3 / 3.0;
    double factor = -pi_2 * pi_2 * x2 * x2;

    for (int n = 0; n <= 30; n++) {
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum) && n > 0) break;
        term *= factor / ((2*n + 2) * (2*n + 3) * (4*n + 7));
        /* Simplified recurrence */
        if (n == 0) {
            term = -pi_2 * pi_2 * pi_2 * x3 * x2 * x2 / (7.0 * 6.0);
        }
    }
    /* Fallback: direct numerical integration for better accuracy */
    /* Use simple adaptive Simpson */
    int N = 100;
    double h = x / N;
    sum = 0.0;
    for (int i = 0; i < N; i++) {
        double t0 = i * h;
        double t1 = (i + 1) * h;
        double tm = 0.5 * (t0 + t1);
        sum += (h / 6.0) * (s_sin(pi_2 * t0 * t0) + 4.0 * s_sin(pi_2 * tm * tm) + s_sin(pi_2 * t1 * t1));
    }
    return sum;
}

double hala_sf_fresnel_c(double x)
{
    double pi_2 = 1.5707963267948966;
    int N = 100;
    double h = x / N;
    double sum = 0.0;
    for (int i = 0; i < N; i++) {
        double t0 = i * h;
        double t1 = (i + 1) * h;
        double tm = 0.5 * (t0 + t1);
        sum += (h / 6.0) * (s_cos(pi_2 * t0 * t0) + 4.0 * s_cos(pi_2 * tm * tm) + s_cos(pi_2 * t1 * t1));
    }
    return sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * Dawson function: D(x) = exp(-x^2) * integral_0^x exp(t^2) dt
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_dawson(double x)
{
    /* Series for small x: D(x) = x - 2x^3/3 + 4x^5/15 - ... */
    /* D(x) = sum_{n=0}^inf (-1)^n * 2^n * x^{2n+1} / (1*3*5*...*(2n+1)) */
    if (s_fabs(x) < 4.0) {
        double sum = 0.0, term = x;
        double x2 = x * x;
        for (int n = 0; n <= 40; n++) {
            sum += term;
            term *= -2.0 * x2 / (2*n + 3);
            if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
        }
        return sum;
    }

    /* Asymptotic for large x: D(x) ~ 1/(2x) + 1/(4x^3) + ... */
    double sum = 0.0, term = 1.0;
    double inv2x2 = 1.0 / (2.0 * x * x);
    for (int n = 0; n <= 20; n++) {
        sum += term;
        term *= (2*n + 1) * inv2x2;
        if (s_fabs(term) > s_fabs(sum)) break;
    }
    return sum / (2.0 * x);
}

/* ═══════════════════════════════════════════════════════════════════
 * Lambert W function
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_lambert_w0(double x)
{
    if (x < -1.0 / 2.718281828459045) return NAN; /* -1/e */
    if (x == 0.0) return 0.0;

    /* Initial guess */
    double w;
    if (x < 1.0) {
        w = x * (1.0 - x * (1.0 - 2.0 * x));
    } else {
        w = s_ln(x);
        if (w > 3.0) w -= s_ln(w);
    }

    /* Halley iteration */
    for (int i = 0; i < 20; i++) {
        double ew = s_exp(w);
        double wew = w * ew;
        double f = wew - x;
        double fp = ew * (w + 1.0);
        if (s_fabs(fp) < 1e-300) break;
        double fpp = ew * (w + 2.0);
        double dw = -f / (fp - f * fpp / (2.0 * fp));
        w += dw;
        if (s_fabs(dw) < 1e-15 * (1.0 + s_fabs(w))) break;
    }
    return w;
}

double hala_sf_lambert_wm1(double x)
{
    if (x >= 0.0 || x < -1.0 / 2.718281828459045) return NAN;

    /* Initial guess for W_{-1} branch */
    double w = s_ln(-x) - s_ln(-s_ln(-x));

    for (int i = 0; i < 20; i++) {
        double ew = s_exp(w);
        double wew = w * ew;
        double f = wew - x;
        double fp = ew * (w + 1.0);
        if (s_fabs(fp) < 1e-300) break;
        double dw = -f / fp;
        w += dw;
        if (s_fabs(dw) < 1e-15 * s_fabs(w)) break;
    }
    return w;
}

/* ═══════════════════════════════════════════════════════════════════
 * Debye functions D_n(x) = (n/x^n) * integral_0^x t^n/(e^t - 1) dt
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_debye(int n, double x)
{
    if (n < 1 || n > 6) return NAN;
    if (x <= 0.0) return (x == 0.0) ? 1.0 : NAN;

    /* Numerical integration via Simpson */
    int N = 200;
    double h = x / N;
    double sum = 0.0;

    for (int i = 1; i < N; i++) {
        double t = i * h;
        double et = s_exp(t);
        if (et <= 1.0) continue;
        double tn = 1.0;
        for (int j = 0; j < n; j++) tn *= t;
        double f = tn / (et - 1.0);
        sum += (i % 2 == 0) ? 2.0 * f : 4.0 * f;
    }
    /* Endpoints: t=0 contributes 0 (limit), t=x */
    {
        double t = x;
        double et = s_exp(t);
        double tn = 1.0;
        for (int j = 0; j < n; j++) tn *= t;
        if (et > 1.0) sum += tn / (et - 1.0);
    }
    sum *= h / 3.0;

    /* Multiply by n/x^n */
    double xn = 1.0;
    for (int j = 0; j < n; j++) xn *= x;
    return (double)n / xn * sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * Hypergeometric functions
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_hyp0f1(double b, double x)
{
    /* 0F1(;b;x) = sum_{n=0}^inf x^n / ((b)_n * n!) */
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 100; n++) {
        term *= x / (n * (b + n - 1));
        sum += term;
        if (s_fabs(term) < 1e-16 * s_fabs(sum)) break;
    }
    return sum;
}

double hala_sf_hyp1f1(double a, double b, double x)
{
    /* Kummer 1F1(a;b;x) = sum_{n=0}^inf (a)_n * x^n / ((b)_n * n!) */
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 200; n++) {
        term *= (a + n - 1) * x / ((b + n - 1) * n);
        sum += term;
        if (s_fabs(term) < 1e-16 * s_fabs(sum)) break;
    }
    return sum;
}

double hala_sf_hyp2f1(double a, double b, double c, double x)
{
    /* Gauss 2F1(a,b;c;x) for |x| < 1 */
    if (s_fabs(x) >= 1.0) return NAN; /* needs analytic continuation */
    double sum = 1.0, term = 1.0;
    for (int n = 1; n <= 200; n++) {
        term *= (a + n - 1) * (b + n - 1) * x / ((c + n - 1) * n);
        sum += term;
        if (s_fabs(term) < 1e-16 * s_fabs(sum)) break;
    }
    return sum;
}
