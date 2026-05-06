/**
 * hala_special.c -- HaLa C core: Special mathematical functions
 *
 * Pure C11, self-contained. All routines use well-known numerical
 * approximations (Lanczos, Abramowitz & Stegun, AGM, etc.).
 *
 * Copyright (c) HaLa Project
 */

#include <math.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

#ifndef M_SQRTPI
#define M_SQRTPI 1.77245385090551602730
#endif

/* ================================================================== */
/*  1. Gamma function  (Lanczos approximation, g = 7)                 */
/* ================================================================== */

static const double lanczos_coeff[8] = {
     0.99999999999980993,
   676.5203681218851,
  -1259.1392167224028,
    771.32342877765313,
   -176.61502916214059,
     12.507343278686905,
     -0.13857109526572012,
      9.9843695780195716e-6
};

double hala_gamma(double x)
{
    if (x < 0.5) {
        /* Reflection formula: Gamma(x) = pi / (sin(pi*x) * Gamma(1-x)) */
        return M_PI / (sin(M_PI * x) * hala_gamma(1.0 - x));
    }

    x -= 1.0;
    double a = lanczos_coeff[0];
    double t = x + 7.5; /* g + 0.5 */
    for (int i = 1; i < 8; ++i)
        a += lanczos_coeff[i] / (x + (double)i);

    return sqrt(2.0 * M_PI) * pow(t, x + 0.5) * exp(-t) * a;
}

/* ================================================================== */
/*  2. Log-Gamma                                                      */
/* ================================================================== */

double hala_lgamma(double x)
{
    if (x < 0.5) {
        /* Reflection: lgamma(x) = log(pi/sin(pi*x)) - lgamma(1-x) */
        return log(M_PI / sin(M_PI * x)) - hala_lgamma(1.0 - x);
    }

    x -= 1.0;
    double a = lanczos_coeff[0];
    double t = x + 7.5;
    for (int i = 1; i < 8; ++i)
        a += lanczos_coeff[i] / (x + (double)i);

    return 0.5 * log(2.0 * M_PI) + (x + 0.5) * log(t) - t + log(a);
}

/* ================================================================== */
/*  3. Beta function                                                  */
/* ================================================================== */

double hala_beta(double a, double b)
{
    return exp(hala_lgamma(a) + hala_lgamma(b) - hala_lgamma(a + b));
}

/* ================================================================== */
/*  4. Log-Beta                                                       */
/* ================================================================== */

double hala_lbeta(double a, double b)
{
    return hala_lgamma(a) + hala_lgamma(b) - hala_lgamma(a + b);
}

/* ================================================================== */
/*  5. Error function  (Abramowitz & Stegun 7.1.26)                   */
/* ================================================================== */

double hala_erf(double x)
{
    int sign = 1;
    if (x < 0.0) { sign = -1; x = -x; }

    double t = 1.0 / (1.0 + 0.3275911 * x);
    double t2 = t * t, t3 = t2 * t, t4 = t3 * t, t5 = t4 * t;

    double y = 1.0 - (0.254829592 * t
                     - 0.284496736 * t2
                     + 1.421413741 * t3
                     - 1.453152027 * t4
                     + 1.061405429 * t5) * exp(-x * x);

    return sign * y;
}

/* ================================================================== */
/*  6. Complementary error function                                   */
/* ================================================================== */

double hala_erfc(double x)
{
    return 1.0 - hala_erf(x);
}

/* ================================================================== */
/*  7. Inverse error function  (rational approximation)               */
/* ================================================================== */

double hala_erfinv(double p)
{
    if (p <= -1.0) return -INFINITY;
    if (p >= 1.0)  return  INFINITY;
    if (p == 0.0)  return  0.0;

    double a = 0.147;
    double ln1mp2 = log(1.0 - p * p);
    double s = (p > 0.0) ? 1.0 : -1.0;
    double t1 = 2.0 / (M_PI * a) + 0.5 * ln1mp2;
    double t2 = ln1mp2 / a;

    return s * sqrt(sqrt(t1 * t1 - t2) - t1);
}

/* ================================================================== */
/*  8. Digamma / psi function  (asymptotic + recurrence)              */
/* ================================================================== */

double hala_digamma(double x)
{
    /* Handle negative x via reflection */
    if (x < 0.0 && x == floor(x)) return NAN; /* poles at non-positive integers */
    if (x < 0.0) {
        return hala_digamma(1.0 - x) - M_PI / tan(M_PI * x);
    }

    /* Use recurrence to shift x >= 7 for asymptotic accuracy */
    double result = 0.0;
    while (x < 7.0) {
        result -= 1.0 / x;
        x += 1.0;
    }

    /* Asymptotic expansion */
    double x2 = 1.0 / (x * x);
    result += log(x) - 0.5 / x
            - x2 * (1.0/12.0 - x2 * (1.0/120.0 - x2 * (1.0/252.0
            - x2 * (1.0/240.0 - x2 * (1.0/132.0)))));

    return result;
}

/* ================================================================== */
/*  9. Bessel J0  (polynomial approximation, |x| <= 8 and |x| > 8)   */
/* ================================================================== */

double hala_bessel_j0(double x)
{
    double ax = fabs(x);

    if (ax < 8.0) {
        double y = x * x;
        double num = -2957821389.0 + y * (7062834065.0 + y * (-512359803.6
                   + y * (10879881.29 + y * (-86327.92757 + y * 228.4622733))));
        double den = 40076544269.0 + y * (745249964.8 + y * (7189466.438
                   + y * (47447.26470 + y * (226.1030244 + y * 1.0))));
        return num / den;
    }

    double z = 8.0 / ax;
    double y = z * z;
    double xx = ax - 0.785398164;

    double p0 = 1.0 + y * (-0.1098628627e-2 + y * (0.2734510407e-4
              + y * (-0.2073370639e-5 + y * 0.2093887211e-6)));
    double q0 = -0.1562499995e-1 + y * (0.1430488765e-3
              + y * (-0.6911147651e-5 + y * (0.7621095161e-6
              + y * (-0.934935152e-7))));

    return sqrt(0.636619772 / ax) * (p0 * cos(xx) - z * q0 * sin(xx));
}

/* ================================================================== */
/*  10. Bessel J1                                                     */
/* ================================================================== */

double hala_bessel_j1(double x)
{
    double ax = fabs(x);

    if (ax < 8.0) {
        double y = x * x;
        double num = x * (72362614232.0 + y * (-7895059235.0 + y * (242396853.1
                   + y * (-2972611.439 + y * (15704.48260 + y * (-30.16036606))))));
        double den = 144725228442.0 + y * (2300535178.0 + y * (18583304.74
                   + y * (99447.43394 + y * (376.9991397 + y * 1.0))));
        return num / den;
    }

    double z = 8.0 / ax;
    double y = z * z;
    double xx = ax - 2.356194491;

    double p1 = 1.0 + y * (0.183105e-2 + y * (-0.3516396496e-4
              + y * (0.2457520174e-5 + y * (-0.240337019e-6))));
    double q1 = 0.04687499995 + y * (-0.2002690873e-3
              + y * (0.8449199096e-5 + y * (-0.88228987e-6
              + y * 0.105787412e-6)));

    double ans = sqrt(0.636619772 / ax) * (p1 * cos(xx) - z * q1 * sin(xx));
    return (x < 0.0) ? -ans : ans;
}

/* ================================================================== */
/*  11. Modified Bessel I0                                            */
/* ================================================================== */

double hala_bessel_i0(double x)
{
    double ax = fabs(x);

    if (ax < 3.75) {
        double y = (x / 3.75) * (x / 3.75);
        return 1.0 + y * (3.5156229 + y * (3.0899424 + y * (1.2067492
             + y * (0.2659732 + y * (0.0360768 + y * 0.0045813)))));
    }

    double y = 3.75 / ax;
    return (exp(ax) / sqrt(ax)) * (0.39894228 + y * (0.01328592
         + y * (0.00225319 + y * (-0.00157565 + y * (0.00916281
         + y * (-0.02057706 + y * (0.02635537 + y * (-0.01647633
         + y * 0.00392377))))))));
}

/* ================================================================== */
/*  12. Regularized lower incomplete gamma  P(a, x)                   */
/*      Series for x < a+1, continued fraction otherwise.             */
/* ================================================================== */

double hala_inc_gamma(double a, double x)
{
    if (x < 0.0 || a <= 0.0) return 0.0;
    if (x == 0.0) return 0.0;

    double lg = hala_lgamma(a);

    if (x < a + 1.0) {
        /* Series representation */
        double ap = a;
        double sum = 1.0 / a;
        double del = sum;
        for (int i = 0; i < 200; ++i) {
            ap += 1.0;
            del *= x / ap;
            sum += del;
            if (fabs(del) < fabs(sum) * 1e-15) break;
        }
        return sum * exp(-x + a * log(x) - lg);
    }

    /* Continued fraction (Lentz's method) */
    double f = 1e-30;
    double c = 1e-30;
    double d = 1.0 / (x + 1.0 - a);
    double h = d;

    for (int i = 1; i <= 200; ++i) {
        double an = -(double)i * ((double)i - a);
        double bn = x + 2.0 * (double)i + 1.0 - a;
        d = bn + an * d;
        if (fabs(d) < 1e-30) d = 1e-30;
        c = bn + an / c;
        if (fabs(c) < 1e-30) c = 1e-30;
        d = 1.0 / d;
        double del2 = d * c;
        h *= del2;
        if (fabs(del2 - 1.0) < 1e-15) break;
    }

    /* Q(a,x) = exp(-x + a*ln(x) - lgamma(a)) * h, P = 1 - Q */
    return 1.0 - exp(-x + a * log(x) - lg) * h;
}

/* ================================================================== */
/*  13. Regularized incomplete beta  I_x(a, b)                        */
/*      Lentz continued fraction.                                     */
/* ================================================================== */

static double betacf(double a, double b, double x)
{
    double qab = a + b;
    double qap = a + 1.0;
    double qam = a - 1.0;
    double c = 1.0;
    double d = 1.0 - qab * x / qap;
    if (fabs(d) < 1e-30) d = 1e-30;
    d = 1.0 / d;
    double h = d;

    for (int m = 1; m <= 200; ++m) {
        double m2 = 2.0 * m;
        /* Even step */
        double aa = (double)m * (b - (double)m) * x / ((qam + m2) * (a + m2));
        d = 1.0 + aa * d; if (fabs(d) < 1e-30) d = 1e-30; d = 1.0 / d;
        c = 1.0 + aa / c; if (fabs(c) < 1e-30) c = 1e-30;
        h *= d * c;
        /* Odd step */
        aa = -(a + (double)m) * (qab + (double)m) * x / ((a + m2) * (qap + m2));
        d = 1.0 + aa * d; if (fabs(d) < 1e-30) d = 1e-30; d = 1.0 / d;
        c = 1.0 + aa / c; if (fabs(c) < 1e-30) c = 1e-30;
        double del = d * c;
        h *= del;
        if (fabs(del - 1.0) < 1e-15) break;
    }
    return h;
}

double hala_inc_beta(double x, double a, double b)
{
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;

    double lbeta_ab = hala_lbeta(a, b);
    double front = exp(log(x) * a + log(1.0 - x) * b - lbeta_ab);

    if (x < (a + 1.0) / (a + b + 2.0))
        return front * betacf(a, b, x) / a;
    else
        return 1.0 - front * betacf(b, a, 1.0 - x) / b;
}

/* ================================================================== */
/*  14. Riemann zeta function                                         */
/*      Borwein algorithm for s > 1, reflection for s < 1.            */
/* ================================================================== */

double hala_zeta(double s)
{
    if (s == 1.0) return INFINITY;

    if (s < 0.5) {
        /* Reflection: zeta(s) = 2^s pi^(s-1) sin(pi*s/2) Gamma(1-s) zeta(1-s) */
        return pow(2.0, s) * pow(M_PI, s - 1.0)
             * sin(M_PI * s / 2.0) * hala_gamma(1.0 - s) * hala_zeta(1.0 - s);
    }

    /* Euler-Maclaurin summation with Bernoulli correction terms */
    int N = 50;
    double sum = 0.0;
    for (int k = 1; k <= N; ++k)
        sum += pow((double)k, -s);

    /* Euler-Maclaurin remainder */
    double Ns = pow((double)N, -s);
    sum += Ns / 2.0;
    sum += pow((double)N, 1.0 - s) / (s - 1.0);

    /* Bernoulli correction terms */
    double B2  =  1.0 / 6.0;
    double B4  = -1.0 / 30.0;
    double B6  =  1.0 / 42.0;
    double B8  = -1.0 / 30.0;
    double B10 =  5.0 / 66.0;
    double B12 = -691.0 / 2730.0;

    double Ninv = 1.0 / (double)N;
    double Ninv2 = Ninv * Ninv;
    double sp = s;

    double term = sp * Ninv * Ns * B2 / 2.0;
    sum += term; sp *= (s+1)*(s+2); double Nk = Ninv2;
    term = sp / 24.0 * Nk * Ninv * Ns * B4;
    sum += term; sp *= (s+3)*(s+4); Nk *= Ninv2;
    term = sp / 720.0 * Nk * Ninv * Ns * B6;
    sum += term; sp *= (s+5)*(s+6); Nk *= Ninv2;
    term = sp / 40320.0 * Nk * Ninv * Ns * B8;
    sum += term; sp *= (s+7)*(s+8); Nk *= Ninv2;
    term = sp / 3628800.0 * Nk * Ninv * Ns * B10;
    sum += term; sp *= (s+9)*(s+10); Nk *= Ninv2;
    term = sp / 479001600.0 * Nk * Ninv * Ns * B12;
    sum += term;

    return sum;
}

/* ================================================================== */
/*  15. Polylogarithm  Li_n(x)                                       */
/* ================================================================== */

double hala_polylog(int n, double x)
{
    if (x == 0.0) return 0.0;
    if (n == 1 && x < 1.0) return -log(1.0 - x);

    /* Direct series: Li_n(x) = sum_{k=1}^{inf} x^k / k^n */
    /* Converges for |x| <= 1 */
    if (fabs(x) <= 1.0) {
        double sum = 0.0;
        double xk = 1.0;
        for (int k = 1; k <= 500; ++k) {
            xk *= x;
            double term = xk / pow((double)k, (double)n);
            sum += term;
            if (fabs(term) < fabs(sum) * 1e-15) break;
        }
        return sum;
    }

    /* For x > 1, use the identity relating Li_n(x) and Li_n(1/x) */
    /* Li_n(x) = (-1)^(n-1) Li_n(1/x) + ... (involves log terms) */
    /* Simplified: only handle |x| <= 1 accurately */
    return NAN;
}

/* ================================================================== */
/*  16. Complete elliptic integral K(m)  via AGM                      */
/*      K(m) = pi / (2 * AGM(1, sqrt(1-m)))                          */
/* ================================================================== */

double hala_ellipk(double m)
{
    if (m < 0.0 || m >= 1.0) return NAN;
    if (m == 0.0) return M_PI / 2.0;

    double a = 1.0;
    double b = sqrt(1.0 - m);

    for (int i = 0; i < 100; ++i) {
        double a1 = 0.5 * (a + b);
        double b1 = sqrt(a * b);
        if (fabs(a1 - b1) < 1e-15 * a1) { a = a1; break; }
        a = a1;
        b = b1;
    }

    return M_PI / (2.0 * a);
}

/* ================================================================== */
/*  17. Complete elliptic integral E(m)  via AGM variant              */
/* ================================================================== */

double hala_ellipe(double m)
{
    if (m < 0.0 || m > 1.0) return NAN;
    if (m == 0.0) return M_PI / 2.0;
    if (m == 1.0) return 1.0;

    double a = 1.0;
    double b = sqrt(1.0 - m);
    double c = sqrt(m);
    double sum = m;
    double pow2 = 1.0;

    for (int i = 0; i < 100; ++i) {
        double a1 = 0.5 * (a + b);
        double b1 = sqrt(a * b);
        c = 0.5 * (a - b);
        pow2 *= 2.0;
        sum += pow2 * c * c;
        if (fabs(c) < 1e-15) { a = a1; break; }
        a = a1;
        b = b1;
    }

    return M_PI * (1.0 - 0.5 * sum) / (2.0 * a);
}

/* ================================================================== */
/*  18. Dawson function  F(x) = exp(-x^2) * integral_0^x exp(t^2) dt  */
/*      Rybicki's algorithm (series of exponentials)                   */
/* ================================================================== */

double hala_dawson(double x)
{
    const double H = 0.4;  /* step size */
    const int NMAX = 6;

    if (fabs(x) < 0.2) {
        /* Taylor series: F(x) = x - 2/3 x^3 + 4/15 x^5 - ... */
        double x2 = x * x;
        return x * (1.0 - x2 * (2.0/3.0 - x2 * (4.0/15.0 - x2 * (8.0/105.0
                  - x2 * (16.0/945.0)))));
    }

    int n0 = 2 * (int)(0.5 * x / H + 0.5);
    double xp = x - (double)n0 * H;
    double e1 = exp(2.0 * xp * H);
    double e2 = exp(-xp * xp);

    double d1 = (double)n0 + 1.0;
    double d2 = d1 - 2.0;
    double sum = 0.0;

    double e1_pow = e1;
    double e1_inv = 1.0 / e1;
    double e1_fwd = e1;
    double e1_bwd = e1_inv;

    for (int i = 0; i < NMAX; ++i) {
        sum += exp(-(d1 * H) * (d1 * H)) * e1_fwd / d1;
        d1 += 2.0;
        e1_fwd *= e1 * e1;

        if (d2 > 0.0 || (d2 == 0.0 && i == 0)) {
            sum += exp(-(d2 * H) * (d2 * H)) * e1_bwd / d2;
        } else if (d2 < 0.0) {
            sum -= exp(-(d2 * H) * (d2 * H)) * e1_bwd / (-d2);
        }
        d2 -= 2.0;
        e1_bwd *= e1_inv * e1_inv;
    }

    return (1.0 / M_SQRTPI) * e2 * sum;
}

/* ================================================================== */
/*  19. Fresnel integral S(x) = integral_0^x sin(pi*t^2/2) dt        */
/*      Power series for small x, asymptotic for large x.             */
/* ================================================================== */

double hala_fresnel_s(double x)
{
    double ax = fabs(x);
    double sign = (x < 0.0) ? -1.0 : 1.0;

    if (ax < 4.0) {
        /* Direct power series:
         * S(x) = sum_{k=0}^{inf} (-1)^k (pi/2)^{2k+1} x^{4k+3} / ((2k+1)! (4k+3))
         */
        double sum = 0.0;
        for (int k = 0; k <= 25; ++k) {
            double num = pow(-1.0, k) * pow(M_PI / 2.0, 2*k+1) * pow(ax, 4*k+3);
            /* (2k+1)! * (4k+3) */
            double fac = 1.0;
            for (int j = 2; j <= 2*k+1; ++j) fac *= (double)j;
            double den = fac * (double)(4*k + 3);
            double t = num / den;
            sum += t;
            if (fabs(t) < fabs(sum) * 1e-15 && k > 0) break;
        }
        return sign * sum;
    }

    /* Asymptotic expansion for large x */
    double x2 = ax * ax;
    double pix2 = M_PI * x2 / 2.0;
    double f = 1.0 / (M_PI * ax);
    double g = 1.0 / (M_PI * M_PI * x2 * ax);

    return sign * (0.5 - f * cos(pix2) - g * sin(pix2));
}

/* ================================================================== */
/*  20. Fresnel integral C(x) = integral_0^x cos(pi*t^2/2) dt        */
/* ================================================================== */

double hala_fresnel_c(double x)
{
    double ax = fabs(x);
    double sign = (x < 0.0) ? -1.0 : 1.0;

    if (ax < 4.0) {
        /* Direct power series */
        double sum = 0.0;
        for (int k = 0; k <= 25; ++k) {
            double num = pow(-1.0, k) * pow(M_PI / 2.0, 2*k) * pow(ax, 4*k+1);
            double fac = 1.0;
            for (int j = 2; j <= 2*k; ++j) fac *= (double)j;
            double den = fac * (double)(4*k + 1);
            double t = num / den;
            sum += t;
            if (fabs(t) < fabs(sum) * 1e-15 && k > 0) break;
        }
        return sign * sum;
    }

    /* Asymptotic expansion */
    double x2 = ax * ax;
    double pix2 = M_PI * x2 / 2.0;
    double f = 1.0 / (M_PI * ax);
    double g = 1.0 / (M_PI * M_PI * x2 * ax);

    return sign * (0.5 + f * sin(pix2) - g * cos(pix2));
}
