/**
 * bessel.cpp - Bessel functions
 *
 * Implements: J0, J1, Jn, Y0, Y1, Yn, I0, I1, K0, K1
 *
 * Polynomial/rational approximations based on the classic
 * Hart et al. and Cephes approaches.
 */
#define HALA_BUILDING
#include "hala_special.h"

#include <cmath>
#include <cfloat>
#include <cstdlib>

/* ── Constants ─────────────────────────────────────────────────── */

static const double HALA_PI      = 3.14159265358979323846;
static const double HALA_TWO_PI  = 6.28318530717958647693;
static const double HALA_SQRT2PI = 0.7978845608028653559; /* sqrt(2/pi) */
static const double HALA_EULER   = 0.5772156649015328606; /* Euler-Mascheroni */
static const double HALA_LN2     = 0.6931471805599453094;

/* ====================================================================
 * Bessel J0(x)
 * For |x| < 8: polynomial approximation
 * For |x| >= 8: asymptotic form
 * ==================================================================== */

/* J0 polynomial coefficients for |x| < 8 */
static const double j0_pp[] = {
    -6.0524879010899686918e+1,
     2.7309972569964498498e+3,
    -3.4716798978498698698e+4,
     1.4459790693498698698e+5,
    -1.1213002009498698698e+5,
};
static const double j0_pq[] = {
     1.0,
     7.8649879010899686918e+2,
     1.6258767009498698698e+5,
     8.2437009498698698698e+6,
};

/* Rational P(x^2) / Q(x^2) for J0, |x| < 8 */
static double j0_small(double x) {
    double z = x * x;

    /* Use direct series: J0(x) = sum_{k=0}^{inf} (-1)^k (x/2)^{2k} / (k!)^2 */
    double sum = 1.0;
    double term = 1.0;
    double z4 = z * 0.25; /* (x/2)^2 */
    for (int k = 1; k <= 30; k++) {
        term *= -z4 / ((double)k * (double)k);
        sum += term;
        if (fabs(term) < fabs(sum) * DBL_EPSILON) break;
    }
    return sum;
}

/* Asymptotic form for J0(x), x large */
static double j0_large(double x) {
    /* J0(x) ~ sqrt(2/(pi*x)) * cos(x - pi/4)
     * with correction terms P0(x), Q0(x) */
    double ax = fabs(x);
    double z = 8.0 / ax;
    double z2 = z * z;

    /* Asymptotic P0 and Q0 polynomials */
    double p0 = 1.0 + z2 * (-1.0 / 128.0 + z2 * (5.3710937500e-3
                + z2 * (-5.9921264648e-2 + z2 * 1.1775207519531)));
    double q0 = z * (-0.0625 + z2 * (1.6601562500e-3
                + z2 * (-1.0416666666e-2 + z2 * 1.3020833333e-1)));

    double theta = ax - HALA_PI * 0.25;
    return HALA_SQRT2PI / sqrt(ax) * (p0 * cos(theta) - q0 * sin(theta));
}

/* ====================================================================
 * Bessel J1(x)
 * ==================================================================== */

static double j1_small(double x) {
    /* J1(x) = (x/2) * sum_{k=0}^{inf} (-1)^k (x/2)^{2k} / (k! * (k+1)!) */
    double z4 = x * x * 0.25;
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k <= 30; k++) {
        term *= -z4 / ((double)k * (double)(k + 1));
        sum += term;
        if (fabs(term) < fabs(sum) * DBL_EPSILON) break;
    }
    return 0.5 * x * sum;
}

static double j1_large(double x) {
    double ax = fabs(x);
    double z = 8.0 / ax;
    double z2 = z * z;

    double p1 = 1.0 + z2 * (3.0 / 128.0 + z2 * (-1.1067708333e-2
                + z2 * (1.0028839111e-1 + z2 * (-1.7277275025e+0))));
    double q1 = z * (0.1875 + z2 * (-5.8593750000e-3
                + z2 * (2.6041666666e-2 + z2 * (-2.0833333333e-1))));

    double theta = ax - 3.0 * HALA_PI * 0.25;
    double val = HALA_SQRT2PI / sqrt(ax) * (p1 * cos(theta) - q1 * sin(theta));
    return (x < 0.0) ? -val : val;
}

/* ====================================================================
 * Bessel Y0(x)
 * ==================================================================== */

static double y0_small(double x) {
    /* Y0(x) = (2/pi) * [J0(x)*(ln(x/2) + gamma) + series]
     * Series: Y0(x) = (2/pi)*( (ln(x/2)+gamma)*J0(x)
     *                  + sum_{k=1}^{inf} (-1)^{k+1} H_k (x/2)^{2k} / (k!)^2 )
     * where H_k = 1 + 1/2 + ... + 1/k
     */
    double z4 = x * x * 0.25;
    double j0val = j0_small(x);

    double sum = 0.0;
    double term = 1.0;
    double hk = 0.0;
    for (int k = 1; k <= 40; k++) {
        hk += 1.0 / (double)k;
        term *= -z4 / ((double)k * (double)k);
        sum += -term * hk; /* (-1)^{k+1} * H_k * ... = -term * hk since term has (-1)^k */
        if (fabs(term * hk) < fabs(sum) * DBL_EPSILON) break;
    }

    return (2.0 / HALA_PI) * ((log(x * 0.5) + HALA_EULER) * j0val + sum);
}

static double y0_large(double x) {
    double z = 8.0 / x;
    double z2 = z * z;

    double p0 = 1.0 + z2 * (-1.0 / 128.0 + z2 * (5.3710937500e-3
                + z2 * (-5.9921264648e-2 + z2 * 1.1775207519531)));
    double q0 = z * (-0.0625 + z2 * (1.6601562500e-3
                + z2 * (-1.0416666666e-2 + z2 * 1.3020833333e-1)));

    double theta = x - HALA_PI * 0.25;
    return HALA_SQRT2PI / sqrt(x) * (p0 * sin(theta) + q0 * cos(theta));
}

/* ====================================================================
 * Bessel Y1(x)
 * ==================================================================== */

static double y1_small(double x) {
    /* Y1(x) = (2/pi)*[ J1(x)*ln(x/2) - 1/x
     *          + (x/2)*sum_{k=0}^{inf} (-1)^k (H_k + H_{k+1}) (x/2)^{2k} / (k!(k+1)!) ]
     * where H_0 = 0, H_k = 1 + 1/2 + ... + 1/k
     */
    double z4 = x * x * 0.25;
    double j1val = j1_small(x);

    double sum = 0.0;
    double term = 1.0;
    double hk = 0.0;
    double hk1 = 1.0; /* H_1 = 1 */

    /* k=0 term: (H_0 + H_1) * 1 / (0! * 1!) = 1 */
    sum = hk + hk1; /* = 1.0 */

    for (int k = 1; k <= 40; k++) {
        hk += 1.0 / (double)k;
        hk1 = hk + 1.0 / (double)(k + 1);
        term *= -z4 / ((double)k * (double)(k + 1));
        sum += term * (hk + hk1);
        if (fabs(term * (hk + hk1)) < fabs(sum) * DBL_EPSILON) break;
    }

    return (2.0 / HALA_PI) * (j1val * log(x * 0.5) - 1.0 / x + 0.5 * x * sum);
}

static double y1_large(double x) {
    double z = 8.0 / x;
    double z2 = z * z;

    double p1 = 1.0 + z2 * (3.0 / 128.0 + z2 * (-1.1067708333e-2
                + z2 * (1.0028839111e-1 + z2 * (-1.7277275025e+0))));
    double q1 = z * (0.1875 + z2 * (-5.8593750000e-3
                + z2 * (2.6041666666e-2 + z2 * (-2.0833333333e-1))));

    double theta = x - 3.0 * HALA_PI * 0.25;
    return HALA_SQRT2PI / sqrt(x) * (p1 * sin(theta) + q1 * cos(theta));
}

/* ====================================================================
 * Bessel Jn(n, x) - Miller's backward recurrence
 * ==================================================================== */

static double jn_impl(int n, double x) {
    if (n < 0) {
        /* J_{-n}(x) = (-1)^n J_n(x) */
        n = -n;
        double val = jn_impl(n, x);
        return (n & 1) ? -val : val;
    }
    if (n == 0) return hala_j0(x);
    if (n == 1) return hala_j1(x);

    double ax = fabs(x);
    if (ax == 0.0) return 0.0;

    if (ax > (double)n) {
        /* Forward recurrence is stable when x > n */
        double jnm1 = hala_j0(ax);
        double jn_  = hala_j1(ax);
        for (int k = 1; k < n; k++) {
            double tmp = 2.0 * (double)k / ax * jn_ - jnm1;
            jnm1 = jn_;
            jn_ = tmp;
        }
        double result = jn_;
        if (x < 0.0 && (n & 1)) result = -result;
        return result;
    }

    /* Miller's backward recurrence */
    /* Start from a large index M > n, set J_M = 0, J_{M-1} = 1,
     * recur backward, then normalize using sum rule:
     * J_0(x) + 2*sum_{k=1}^{inf} J_{2k}(x) = 1 */
    int m = n;
    /* Choose starting index */
    int start = 2 * ((n + (int)sqrt(40.0 * (double)n)) / 2);
    if (start < n + 10) start = n + 10;
    /* Make start even */
    if (start & 1) start++;

    double jnm1_bk = 0.0; /* J_{m+1} */
    double jn_bk   = 1.0; /* J_m */
    double norm = 0.0;
    double result = 0.0;

    for (int k = start; k >= 0; k--) {
        double tmp = 2.0 * (double)(k + 1) / ax * jn_bk - jnm1_bk;
        jnm1_bk = jn_bk;
        jn_bk = tmp;

        /* Prevent overflow */
        if (fabs(jn_bk) > 1e100) {
            jn_bk *= 1e-100;
            jnm1_bk *= 1e-100;
            norm *= 1e-100;
            result *= 1e-100;
        }

        if (k == n) result = jnm1_bk;

        /* Accumulate normalization: J_0 + 2*(J_2 + J_4 + ...) = 1 */
        if (k == 0) {
            norm += jn_bk;
        } else if ((k & 1) == 0) {
            norm += 2.0 * jn_bk;
        }
    }

    /* Normalize */
    result /= norm;

    if (x < 0.0 && (n & 1)) result = -result;
    return result;
}

/* ====================================================================
 * Bessel Yn(n, x) - Forward recurrence
 * ==================================================================== */

static double yn_impl(int n, double x) {
    if (x <= 0.0) return -HUGE_VAL;

    if (n < 0) {
        n = -n;
        double val = yn_impl(n, x);
        return (n & 1) ? -val : val;
    }
    if (n == 0) return hala_y0(x);
    if (n == 1) return hala_y1(x);

    /* Forward recurrence: Y_{n+1}(x) = (2n/x)*Y_n(x) - Y_{n-1}(x)
     * This is stable for Y_n */
    double ynm1 = hala_y0(x);
    double yn_  = hala_y1(x);
    for (int k = 1; k < n; k++) {
        double tmp = 2.0 * (double)k / x * yn_ - ynm1;
        ynm1 = yn_;
        yn_ = tmp;
        /* Check for overflow */
        if (!std::isfinite(yn_)) return -HUGE_VAL;
    }
    return yn_;
}

/* ====================================================================
 * Modified Bessel I0(x)
 * Polynomial approximation:
 *   |x| <= 3.75: I0(x) = sum of polynomial in (x/3.75)^2
 *   |x| > 3.75:  I0(x) ~ exp(x)/sqrt(x) * polynomial in 3.75/x
 * ==================================================================== */

static double i0_impl(double x) {
    double ax = fabs(x);

    if (ax <= 3.75) {
        double t = x / 3.75;
        double t2 = t * t;
        return 1.0 + t2 * (3.5156229 + t2 * (3.0899424 + t2 * (1.2067492
               + t2 * (0.2659732 + t2 * (0.0360768 + t2 * 0.0045813)))));
    }

    double t = 3.75 / ax;
    double poly = 0.39894228 + t * (0.01328592 + t * (0.00225319
                + t * (-0.00157565 + t * (0.00916281 + t * (-0.02057706
                + t * (0.02635537 + t * (-0.01647633 + t * 0.00392377)))))));
    return exp(ax) / sqrt(ax) * poly;
}

/* ====================================================================
 * Modified Bessel I1(x)
 * ==================================================================== */

static double i1_impl(double x) {
    double ax = fabs(x);

    double result;
    if (ax <= 3.75) {
        double t = x / 3.75;
        double t2 = t * t;
        result = ax * (0.5 + t2 * (0.87890594 + t2 * (0.51498869
                 + t2 * (0.15084934 + t2 * (0.02658733
                 + t2 * (0.00301532 + t2 * 0.00032411))))));
    } else {
        double t = 3.75 / ax;
        result = 0.39894228 + t * (-0.03988024 + t * (-0.00362018
                 + t * (0.00163801 + t * (-0.01031555 + t * (0.02282967
                 + t * (-0.02895312 + t * (0.01787654 + t * (-0.00420059))))))));
        result *= exp(ax) / sqrt(ax);
    }

    return (x < 0.0) ? -result : result;
}

/* ====================================================================
 * Modified Bessel K0(x)
 * ==================================================================== */

static double k0_impl(double x) {
    if (x <= 0.0) return HUGE_VAL;

    if (x <= 2.0) {
        double t = x * 0.5;
        double t2 = t * t;
        double poly = -0.57721566 + t2 * (0.42278420 + t2 * (0.23069756
                      + t2 * (0.03488590 + t2 * (0.00262698
                      + t2 * (0.00010750 + t2 * 0.00000740)))));
        return -log(t) * i0_impl(x) + poly;
    }

    double t = 2.0 / x;
    double poly = 1.25331414 + t * (-0.07832358 + t * (0.02189568
                  + t * (-0.01062446 + t * (0.00587872
                  + t * (-0.00251540 + t * 0.00053208)))));
    return exp(-x) / sqrt(x) * poly;
}

/* ====================================================================
 * Modified Bessel K1(x)
 * ==================================================================== */

static double k1_impl(double x) {
    if (x <= 0.0) return HUGE_VAL;

    if (x <= 2.0) {
        double t = x * 0.5;
        double t2 = t * t;
        double poly = 1.0 + t2 * (0.15443144 + t2 * (-0.67278579
                      + t2 * (-0.18156897 + t2 * (-0.01919402
                      + t2 * (-0.00110404 + t2 * (-0.00004686))))));
        return log(t) * i1_impl(x) + (1.0 / x) * poly;
    }

    double t = 2.0 / x;
    double poly = 1.25331414 + t * (0.23498619 + t * (-0.03655620
                  + t * (0.01504268 + t * (-0.00780353
                  + t * (0.00325614 + t * (-0.00068245))))));
    return exp(-x) / sqrt(x) * poly;
}

/* ── Exported functions ───────────────────────────────────────── */

extern "C" {

HALA_EXPORT double hala_j0(double x) {
    if (std::isnan(x)) return NAN;
    if (fabs(x) < 8.0) return j0_small(x);
    return j0_large(x);
}

HALA_EXPORT double hala_j1(double x) {
    if (std::isnan(x)) return NAN;
    if (fabs(x) < 8.0) return j1_small(x);
    return j1_large(x);
}

HALA_EXPORT double hala_jn(int n, double x) {
    if (std::isnan(x)) return NAN;
    return jn_impl(n, x);
}

HALA_EXPORT double hala_y0(double x) {
    if (std::isnan(x)) return NAN;
    if (x <= 0.0) return -HUGE_VAL;
    if (x < 8.0) return y0_small(x);
    return y0_large(x);
}

HALA_EXPORT double hala_y1(double x) {
    if (std::isnan(x)) return NAN;
    if (x <= 0.0) return -HUGE_VAL;
    if (x < 8.0) return y1_small(x);
    return y1_large(x);
}

HALA_EXPORT double hala_yn(int n, double x) {
    if (std::isnan(x)) return NAN;
    if (x <= 0.0) return -HUGE_VAL;
    return yn_impl(n, x);
}

HALA_EXPORT double hala_i0(double x) {
    if (std::isnan(x)) return NAN;
    return i0_impl(x);
}

HALA_EXPORT double hala_i1(double x) {
    if (std::isnan(x)) return NAN;
    return i1_impl(x);
}

HALA_EXPORT double hala_k0(double x) {
    if (std::isnan(x)) return NAN;
    return k0_impl(x);
}

HALA_EXPORT double hala_k1(double x) {
    if (std::isnan(x)) return NAN;
    return k1_impl(x);
}

} /* extern "C" */
