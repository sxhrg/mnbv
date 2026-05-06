/******************************************************************************
 * hala_stats_advanced.c
 *
 * Comprehensive statistics library implementing distributions, descriptive
 * statistics, hypothesis testing, regression, and sampling methods.
 *
 * No external dependencies beyond math.h, stdlib.h, string.h, float.h, stdio.h.
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_E
#define M_E 2.71828182845904523536
#endif

#define HALA_STATS_MAX_ITER  1000
#define HALA_STATS_EPS       1e-12
#define HALA_STATS_LN2PI     1.8378770664093454836
#define HALA_STATS_MAX_DATA  10000

/* ========================================================================== */
/*  INTERNAL RNG (xorshift64)                                                 */
/* ========================================================================== */

static unsigned long long hala_stats_rng_state = 88172645463325252ULL;

void hala_stats_seed(unsigned long long s) {
    if (s == 0) s = 88172645463325252ULL;
    hala_stats_rng_state = s;
}

static unsigned long long hala_stats_xorshift64(void) {
    unsigned long long x = hala_stats_rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    hala_stats_rng_state = x;
    return x;
}

static double hala_stats_rand_uniform01(void) {
    return (hala_stats_xorshift64() >> 11) * (1.0 / 9007199254740992.0);
}

/* ========================================================================== */
/*  SPECIAL FUNCTIONS (internal helpers)                                      */
/* ========================================================================== */

/* Log-gamma via Lanczos approximation */
static double hala_stats_lgamma_internal(double x) {
    static const double c[8] = {
        676.5203681218851,    -1259.1392167224028,
        771.32342877765313,   -176.61502916214059,
        12.507343278686905,   -0.13857109526572012,
        9.9843695780195716e-6, 1.5056327351493116e-7
    };
    if (x < 0.5) {
        return log(M_PI / sin(M_PI * x)) - hala_stats_lgamma_internal(1.0 - x);
    }
    x -= 1.0;
    double a = 0.99999999999980993;
    double t = x + 7.5;
    for (int i = 0; i < 8; i++) {
        a += c[i] / (x + (double)(i + 1));
    }
    return 0.5 * HALA_STATS_LN2PI + (x + 0.5) * log(t) - t + log(a);
}

static double hala_stats_gamma_func(double x) {
    return exp(hala_stats_lgamma_internal(x));
}

static double hala_stats_beta_func(double a, double b) {
    return exp(hala_stats_lgamma_internal(a) + hala_stats_lgamma_internal(b)
               - hala_stats_lgamma_internal(a + b));
}

/* Continued fraction for regularized incomplete beta */
static double hala_stats_betacf(double a, double b, double x) {
    double qab = a + b;
    double qap = a + 1.0;
    double qam = a - 1.0;
    double cc = 1.0;
    double d = 1.0 - qab * x / qap;
    if (fabs(d) < 1e-30) d = 1e-30;
    d = 1.0 / d;
    double h = d;
    for (int m = 1; m <= HALA_STATS_MAX_ITER; m++) {
        int m2 = 2 * m;
        double aa = (double)m * (b - (double)m) * x /
                    ((qam + (double)m2) * (a + (double)m2));
        d = 1.0 + aa * d;
        if (fabs(d) < 1e-30) d = 1e-30;
        cc = 1.0 + aa / cc;
        if (fabs(cc) < 1e-30) cc = 1e-30;
        d = 1.0 / d;
        h *= d * cc;
        aa = -(a + (double)m) * (qab + (double)m) * x /
             ((a + (double)m2) * (qap + (double)m2));
        d = 1.0 + aa * d;
        if (fabs(d) < 1e-30) d = 1e-30;
        cc = 1.0 + aa / cc;
        if (fabs(cc) < 1e-30) cc = 1e-30;
        d = 1.0 / d;
        double del = d * cc;
        h *= del;
        if (fabs(del - 1.0) < HALA_STATS_EPS) break;
    }
    return h;
}

/* Regularized incomplete beta function I_x(a,b) */
static double hala_stats_betainc(double a, double b, double x) {
    if (x < 0.0 || x > 1.0) return 0.0;
    if (x == 0.0 || x == 1.0) return x;
    double bt = exp(hala_stats_lgamma_internal(a + b)
                    - hala_stats_lgamma_internal(a) - hala_stats_lgamma_internal(b)
                    + a * log(x) + b * log(1.0 - x));
    if (x < (a + 1.0) / (a + b + 2.0)) {
        return bt * hala_stats_betacf(a, b, x) / a;
    } else {
        return 1.0 - bt * hala_stats_betacf(b, a, 1.0 - x) / b;
    }
}

/* Regularized lower incomplete gamma P(a,x) */
static double hala_stats_gammainc_lower(double a, double x) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) return 0.0;
    /* Series expansion for x < a+1 */
    if (x < a + 1.0) {
        double sum = 1.0 / a;
        double term = 1.0 / a;
        for (int n = 1; n < HALA_STATS_MAX_ITER; n++) {
            term *= x / (a + (double)n);
            sum += term;
            if (fabs(term) < HALA_STATS_EPS * fabs(sum)) break;
        }
        return sum * exp(-x + a * log(x) - hala_stats_lgamma_internal(a));
    } else {
        /* Continued fraction for upper gamma, return 1 - Q(a,x) */
        double cc = 1.0;
        double d2 = x + 1.0 - a;
        if (fabs(d2) < 1e-30) d2 = 1e-30;
        d2 = 1.0 / d2;
        double h = d2;
        for (int i = 1; i <= HALA_STATS_MAX_ITER; i++) {
            double an = -(double)i * ((double)i - a);
            double bn = x + 2.0 * (double)i + 1.0 - a;
            d2 = bn + an * d2;
            if (fabs(d2) < 1e-30) d2 = 1e-30;
            cc = bn + an / cc;
            if (fabs(cc) < 1e-30) cc = 1e-30;
            d2 = 1.0 / d2;
            double del = d2 * cc;
            h *= del;
            if (fabs(del - 1.0) < HALA_STATS_EPS) break;
        }
        double upper = exp(-x + a * log(x) - hala_stats_lgamma_internal(a)) * h;
        return 1.0 - upper;
    }
}

/* Error function via incomplete gamma */
static double hala_stats_erf_internal(double x) {
    if (x >= 0.0) return hala_stats_gammainc_lower(0.5, x * x);
    else return -hala_stats_gammainc_lower(0.5, x * x);
}

/* Comparison for qsort */
static int hala_stats_cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    if (da < db) return -1;
    if (da > db) return 1;
    return 0;
}

/* ========================================================================== */
/*  1. NORMAL DISTRIBUTION                                                    */
/* ========================================================================== */

double hala_stats_normal_pdf(double x, double mu, double sigma) {
    double z = (x - mu) / sigma;
    return exp(-0.5 * z * z) / (sigma * sqrt(2.0 * M_PI));
}

double hala_stats_normal_cdf(double x, double mu, double sigma) {
    double z = (x - mu) / (sigma * sqrt(2.0));
    return 0.5 * (1.0 + hala_stats_erf_internal(z));
}

double hala_stats_normal_quantile(double p, double mu, double sigma) {
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return INFINITY;
    static const double a[] = {
        -3.969683028665376e+01,  2.209460984245205e+02,
        -2.759285104469687e+02,  1.383577518672690e+02,
        -3.066479806614716e+01,  2.506628277459239e+00
    };
    static const double b[] = {
        -5.447609879822406e+01,  1.615858368580409e+02,
        -1.556989798598866e+02,  6.680131188771972e+01,
        -1.328068155288572e+01
    };
    static const double c[] = {
        -7.784894002430293e-03, -3.223964580411365e-01,
        -2.400758277161838e+00, -2.549732539343734e+00,
         4.374664141464968e+00,  2.938163982698783e+00
    };
    static const double d[] = {
         7.784695709041462e-03,  3.224671290700398e-01,
         2.445134137142996e+00,  3.754408661907416e+00
    };
    double q, r, z;
    double plow = 0.02425, phigh = 1.0 - plow;
    if (p < plow) {
        q = sqrt(-2.0 * log(p));
        z = (((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
            ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0);
    } else if (p <= phigh) {
        q = p - 0.5;
        r = q * q;
        z = (((((a[0]*r+a[1])*r+a[2])*r+a[3])*r+a[4])*r+a[5]) * q /
            (((((b[0]*r+b[1])*r+b[2])*r+b[3])*r+b[4])*r+1.0);
    } else {
        q = sqrt(-2.0 * log(1.0 - p));
        z = -(((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
             ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0);
    }
    return mu + sigma * z;
}

double hala_stats_normal_rand(double mu, double sigma) {
    double u1 = hala_stats_rand_uniform01();
    double u2 = hala_stats_rand_uniform01();
    if (u1 < 1e-15) u1 = 1e-15;
    double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
    return mu + sigma * z;
}

/* ========================================================================== */
/*  2. STUDENT-T DISTRIBUTION                                                 */
/* ========================================================================== */

double hala_stats_t_pdf(double x, double df) {
    double c = hala_stats_gamma_func((df + 1.0) / 2.0) /
               (sqrt(df * M_PI) * hala_stats_gamma_func(df / 2.0));
    return c * pow(1.0 + x * x / df, -(df + 1.0) / 2.0);
}

double hala_stats_t_cdf(double x, double df) {
    double t2 = x * x;
    double p = hala_stats_betainc(df / 2.0, 0.5, df / (df + t2));
    p = 1.0 - p;
    if (x >= 0.0) return 0.5 + 0.5 * p;
    else return 0.5 - 0.5 * p;
}

/* Inverse t-CDF via bisection */
double hala_stats_t_quantile(double p, double df) {
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return INFINITY;
    if (fabs(p - 0.5) < HALA_STATS_EPS) return 0.0;
    double lo = -1000.0, hi = 1000.0, mid;
    for (int i = 0; i < 100; i++) {
        mid = 0.5 * (lo + hi);
        if (hala_stats_t_cdf(mid, df) < p) lo = mid;
        else hi = mid;
    }
    return 0.5 * (lo + hi);
}

/* ========================================================================== */
/*  3. CHI-SQUARED DISTRIBUTION                                              */
/* ========================================================================== */

double hala_stats_chi2_pdf(double x, double k) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) {
        if (k == 2.0) return 0.5;
        if (k < 2.0) return INFINITY;
        return 0.0;
    }
    double hk = k / 2.0;
    return exp((hk - 1.0) * log(x) - x / 2.0 - hk * log(2.0)
               - hala_stats_lgamma_internal(hk));
}

double hala_stats_chi2_cdf(double x, double k) {
    if (x <= 0.0) return 0.0;
    return hala_stats_gammainc_lower(k / 2.0, x / 2.0);
}

/* ========================================================================== */
/*  4. F-DISTRIBUTION                                                         */
/* ========================================================================== */

double hala_stats_f_pdf(double x, double d1, double d2) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) {
        if (d1 == 2.0) return 1.0;
        if (d1 < 2.0) return INFINITY;
        return 0.0;
    }
    double num = pow(d1 * x, d1) * pow(d2, d2);
    double den = pow(d1 * x + d2, d1 + d2);
    return sqrt(num / den) / (x * hala_stats_beta_func(d1 / 2.0, d2 / 2.0));
}

double hala_stats_f_cdf(double x, double d1, double d2) {
    if (x <= 0.0) return 0.0;
    return hala_stats_betainc(d1 / 2.0, d2 / 2.0, d1 * x / (d1 * x + d2));
}

/* ========================================================================== */
/*  5. EXPONENTIAL DISTRIBUTION                                               */
/* ========================================================================== */

double hala_stats_exp_pdf(double x, double lambda) {
    if (x < 0.0) return 0.0;
    return lambda * exp(-lambda * x);
}

double hala_stats_exp_cdf(double x, double lambda) {
    if (x < 0.0) return 0.0;
    return 1.0 - exp(-lambda * x);
}

double hala_stats_exp_rand(double lambda) {
    double u = hala_stats_rand_uniform01();
    if (u < 1e-15) u = 1e-15;
    return -log(u) / lambda;
}

/* ========================================================================== */
/*  5b. POISSON DISTRIBUTION                                                  */
/* ========================================================================== */

double hala_stats_poisson_pmf(int k, double lambda) {
    if (k < 0) return 0.0;
    return exp((double)k * log(lambda) - lambda
               - hala_stats_lgamma_internal((double)(k + 1)));
}

double hala_stats_poisson_cdf(int k, double lambda) {
    if (k < 0) return 0.0;
    return 1.0 - hala_stats_gammainc_lower((double)(k + 1), lambda);
}

int hala_stats_poisson_rand(double lambda) {
    if (lambda < 30.0) {
        double L = exp(-lambda);
        int k = 0;
        double p = 1.0;
        do {
            k++;
            p *= hala_stats_rand_uniform01();
        } while (p > L);
        return k - 1;
    }
    double z = hala_stats_normal_rand(lambda, sqrt(lambda));
    int r = (int)(z + 0.5);
    return r < 0 ? 0 : r;
}

/* ========================================================================== */
/*  5c. BINOMIAL DISTRIBUTION                                                 */
/* ========================================================================== */

double hala_stats_binom_pmf(int k, int n, double p) {
    if (k < 0 || k > n) return 0.0;
    double lc = hala_stats_lgamma_internal((double)(n + 1))
                - hala_stats_lgamma_internal((double)(k + 1))
                - hala_stats_lgamma_internal((double)(n - k + 1));
    return exp(lc + (double)k * log(p) + (double)(n - k) * log(1.0 - p));
}

double hala_stats_binom_cdf(int k, int n, double p) {
    if (k < 0) return 0.0;
    if (k >= n) return 1.0;
    return hala_stats_betainc((double)(k + 1), (double)(n - k), 1.0 - p);
}

/* ========================================================================== */
/*  5d. GAMMA DISTRIBUTION                                                    */
/* ========================================================================== */

double hala_stats_gamma_pdf(double x, double alpha, double beta) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) {
        if (alpha == 1.0) return beta;
        if (alpha < 1.0) return INFINITY;
        return 0.0;
    }
    return exp((alpha - 1.0) * log(x) - beta * x + alpha * log(beta)
               - hala_stats_lgamma_internal(alpha));
}

double hala_stats_gamma_cdf(double x, double alpha, double beta) {
    if (x <= 0.0) return 0.0;
    return hala_stats_gammainc_lower(alpha, beta * x);
}

/* Gamma random variate via Marsaglia-Tsang method */
double hala_stats_gamma_rand(double alpha, double beta) {
    if (alpha < 1.0) {
        double u = hala_stats_rand_uniform01();
        return hala_stats_gamma_rand(alpha + 1.0, beta) * pow(u, 1.0 / alpha);
    }
    double d = alpha - 1.0 / 3.0;
    double c = 1.0 / sqrt(9.0 * d);
    while (1) {
        double x, v;
        do {
            x = hala_stats_normal_rand(0.0, 1.0);
            v = 1.0 + c * x;
        } while (v <= 0.0);
        v = v * v * v;
        double u = hala_stats_rand_uniform01();
        if (u < 1.0 - 0.0331 * (x * x) * (x * x)) return d * v / beta;
        if (log(u) < 0.5 * x * x + d * (1.0 - v + log(v))) return d * v / beta;
    }
}

/* ========================================================================== */
/*  5e. BETA DISTRIBUTION                                                     */
/* ========================================================================== */

double hala_stats_beta_pdf(double x, double alpha, double beta) {
    if (x < 0.0 || x > 1.0) return 0.0;
    if (x == 0.0 || x == 1.0) {
        if (alpha > 1.0 && beta > 1.0) return 0.0;
        if (alpha < 1.0 || beta < 1.0) return INFINITY;
        return 1.0;
    }
    return exp((alpha - 1.0) * log(x) + (beta - 1.0) * log(1.0 - x)
               - hala_stats_lgamma_internal(alpha) - hala_stats_lgamma_internal(beta)
               + hala_stats_lgamma_internal(alpha + beta));
}

double hala_stats_beta_cdf(double x, double alpha, double beta) {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;
    return hala_stats_betainc(alpha, beta, x);
}

double hala_stats_beta_rand(double alpha, double beta) {
    double x = hala_stats_gamma_rand(alpha, 1.0);
    double y = hala_stats_gamma_rand(beta, 1.0);
    return x / (x + y);
}

/* ========================================================================== */
/*  5f. UNIFORM DISTRIBUTION                                                  */
/* ========================================================================== */

double hala_stats_uniform_pdf(double x, double a, double b) {
    if (x < a || x > b) return 0.0;
    return 1.0 / (b - a);
}

double hala_stats_uniform_cdf(double x, double a, double b) {
    if (x <= a) return 0.0;
    if (x >= b) return 1.0;
    return (x - a) / (b - a);
}

double hala_stats_uniform_rand(double a, double b) {
    return a + (b - a) * hala_stats_rand_uniform01();
}

/* ========================================================================== */
/*  5g. CAUCHY DISTRIBUTION                                                   */
/* ========================================================================== */

double hala_stats_cauchy_pdf(double x, double x0, double gamma_param) {
    double z = (x - x0) / gamma_param;
    return 1.0 / (M_PI * gamma_param * (1.0 + z * z));
}

double hala_stats_cauchy_cdf(double x, double x0, double gamma_param) {
    return 0.5 + atan((x - x0) / gamma_param) / M_PI;
}

double hala_stats_cauchy_rand(double x0, double gamma_param) {
    double u = hala_stats_rand_uniform01();
    return x0 + gamma_param * tan(M_PI * (u - 0.5));
}

/* ========================================================================== */
/*  5h. LOGNORMAL DISTRIBUTION                                                */
/* ========================================================================== */

double hala_stats_lognormal_pdf(double x, double mu, double sigma) {
    if (x <= 0.0) return 0.0;
    double lx = log(x);
    double z = (lx - mu) / sigma;
    return exp(-0.5 * z * z) / (x * sigma * sqrt(2.0 * M_PI));
}

double hala_stats_lognormal_cdf(double x, double mu, double sigma) {
    if (x <= 0.0) return 0.0;
    return hala_stats_normal_cdf(log(x), mu, sigma);
}

double hala_stats_lognormal_rand(double mu, double sigma) {
    return exp(hala_stats_normal_rand(mu, sigma));
}

/* ========================================================================== */
/*  5i. WEIBULL DISTRIBUTION                                                  */
/* ========================================================================== */

double hala_stats_weibull_pdf(double x, double k, double lambda) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) {
        if (k == 1.0) return 1.0 / lambda;
        if (k < 1.0) return INFINITY;
        return 0.0;
    }
    double z = x / lambda;
    return (k / lambda) * pow(z, k - 1.0) * exp(-pow(z, k));
}

double hala_stats_weibull_cdf(double x, double k, double lambda) {
    if (x <= 0.0) return 0.0;
    return 1.0 - exp(-pow(x / lambda, k));
}

double hala_stats_weibull_rand(double k, double lambda) {
    double u = hala_stats_rand_uniform01();
    if (u < 1e-15) u = 1e-15;
    return lambda * pow(-log(u), 1.0 / k);
}

/* ========================================================================== */
/*  7. DESCRIPTIVE STATISTICS: Mean, Variance, Std, Skewness, Kurtosis       */
/* ========================================================================== */

double hala_stats_mean(const double *data, int n) {
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += data[i];
    return sum / (double)n;
}

double hala_stats_variance(const double *data, int n, int ddof) {
    double mu = hala_stats_mean(data, n);
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double d = data[i] - mu;
        sum += d * d;
    }
    return sum / (double)(n - ddof);
}

double hala_stats_std(const double *data, int n, int ddof) {
    return sqrt(hala_stats_variance(data, n, ddof));
}

double hala_stats_skewness(const double *data, int n) {
    double mu = hala_stats_mean(data, n);
    double s = hala_stats_std(data, n, 1);
    if (s < HALA_STATS_EPS) return 0.0;
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double z = (data[i] - mu) / s;
        sum += z * z * z;
    }
    return sum * (double)n / ((double)(n - 1) * (double)(n - 2));
}

double hala_stats_kurtosis(const double *data, int n) {
    double mu = hala_stats_mean(data, n);
    double s = hala_stats_std(data, n, 1);
    if (s < HALA_STATS_EPS) return 0.0;
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double z = (data[i] - mu) / s;
        sum += z * z * z * z;
    }
    /* Excess kurtosis */
    double nn = (double)n;
    double k = (nn * (nn + 1.0)) / ((nn - 1.0) * (nn - 2.0) * (nn - 3.0)) * sum
               - 3.0 * (nn - 1.0) * (nn - 1.0) / ((nn - 2.0) * (nn - 3.0));
    return k;
}

/* ========================================================================== */
/*  8. MEDIAN, PERCENTILES, IQR                                               */
/* ========================================================================== */

double hala_stats_median(const double *data, int n) {
    double *sorted = (double *)malloc((size_t)n * sizeof(double));
    memcpy(sorted, data, (size_t)n * sizeof(double));
    qsort(sorted, (size_t)n, sizeof(double), hala_stats_cmp_double);
    double med;
    if (n % 2 == 0) {
        med = 0.5 * (sorted[n / 2 - 1] + sorted[n / 2]);
    } else {
        med = sorted[n / 2];
    }
    free(sorted);
    return med;
}

double hala_stats_percentile(const double *data, int n, double p) {
    double *sorted = (double *)malloc((size_t)n * sizeof(double));
    memcpy(sorted, data, (size_t)n * sizeof(double));
    qsort(sorted, (size_t)n, sizeof(double), hala_stats_cmp_double);
    double idx = p / 100.0 * (double)(n - 1);
    int lo = (int)floor(idx);
    int hi = (int)ceil(idx);
    double frac = idx - (double)lo;
    double result;
    if (lo < 0) lo = 0;
    if (hi >= n) hi = n - 1;
    result = sorted[lo] * (1.0 - frac) + sorted[hi] * frac;
    free(sorted);
    return result;
}

double hala_stats_iqr(const double *data, int n) {
    return hala_stats_percentile(data, n, 75.0) - hala_stats_percentile(data, n, 25.0);
}

/* ========================================================================== */
/*  9. COVARIANCE MATRIX, CORRELATION MATRIX                                  */
/* ========================================================================== */

/*
 * data is stored row-major: data[i * p + j] = observation i, variable j
 * n = number of observations, p = number of variables
 * out is p x p matrix (row-major)
 */
void hala_stats_cov_matrix(const double *data, int n, int p, double *out) {
    double *means = (double *)malloc((size_t)p * sizeof(double));
    for (int j = 0; j < p; j++) {
        double s = 0.0;
        for (int i = 0; i < n; i++) s += data[i * p + j];
        means[j] = s / (double)n;
    }
    for (int j1 = 0; j1 < p; j1++) {
        for (int j2 = j1; j2 < p; j2++) {
            double s = 0.0;
            for (int i = 0; i < n; i++) {
                s += (data[i * p + j1] - means[j1]) * (data[i * p + j2] - means[j2]);
            }
            out[j1 * p + j2] = s / (double)(n - 1);
            out[j2 * p + j1] = out[j1 * p + j2];
        }
    }
    free(means);
}

void hala_stats_cor_matrix(const double *data, int n, int p, double *out) {
    double *cov = (double *)malloc((size_t)(p * p) * sizeof(double));
    hala_stats_cov_matrix(data, n, p, cov);
    for (int j1 = 0; j1 < p; j1++) {
        for (int j2 = 0; j2 < p; j2++) {
            double denom = sqrt(cov[j1 * p + j1] * cov[j2 * p + j2]);
            out[j1 * p + j2] = (denom > HALA_STATS_EPS) ? cov[j1 * p + j2] / denom : 0.0;
        }
    }
    free(cov);
}

double hala_stats_covariance(const double *x, const double *y, int n) {
    double mx = hala_stats_mean(x, n);
    double my = hala_stats_mean(y, n);
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        s += (x[i] - mx) * (y[i] - my);
    }
    return s / (double)(n - 1);
}

double hala_stats_correlation(const double *x, const double *y, int n) {
    double cov = hala_stats_covariance(x, y, n);
    double sx = hala_stats_std(x, n, 1);
    double sy = hala_stats_std(y, n, 1);
    if (sx < HALA_STATS_EPS || sy < HALA_STATS_EPS) return 0.0;
    return cov / (sx * sy);
}

/* ========================================================================== */
/*  10. WEIGHTED STATISTICS                                                   */
/* ========================================================================== */

double hala_stats_weighted_mean(const double *data, const double *weights, int n) {
    double sw = 0.0, swx = 0.0;
    for (int i = 0; i < n; i++) {
        sw += weights[i];
        swx += weights[i] * data[i];
    }
    return swx / sw;
}

double hala_stats_weighted_variance(const double *data, const double *weights, int n) {
    double sw = 0.0, sw2 = 0.0;
    for (int i = 0; i < n; i++) {
        sw += weights[i];
        sw2 += weights[i] * weights[i];
    }
    double mu = hala_stats_weighted_mean(data, weights, n);
    double num = 0.0;
    for (int i = 0; i < n; i++) {
        double d = data[i] - mu;
        num += weights[i] * d * d;
    }
    /* Bessel correction for weighted */
    return num / (sw - sw2 / sw);
}

double hala_stats_weighted_std(const double *data, const double *weights, int n) {
    return sqrt(hala_stats_weighted_variance(data, weights, n));
}

/* ========================================================================== */
/*  11. HYPOTHESIS TESTING                                                    */
/* ========================================================================== */

/* Result struct for hypothesis tests */
typedef struct {
    double statistic;
    double p_value;
    double df;
} hala_stats_test_result;

/* One-sample t-test: H0: mean = mu0 */
hala_stats_test_result hala_stats_ttest_1samp(const double *data, int n, double mu0) {
    hala_stats_test_result res;
    double m = hala_stats_mean(data, n);
    double s = hala_stats_std(data, n, 1);
    res.df = (double)(n - 1);
    res.statistic = (m - mu0) / (s / sqrt((double)n));
    /* Two-tailed p-value */
    res.p_value = 2.0 * (1.0 - hala_stats_t_cdf(fabs(res.statistic), res.df));
    return res;
}

/* Two-sample independent t-test (Welch's) */
hala_stats_test_result hala_stats_ttest_ind(const double *x, int nx,
                                            const double *y, int ny) {
    hala_stats_test_result res;
    double mx = hala_stats_mean(x, nx);
    double my = hala_stats_mean(y, ny);
    double vx = hala_stats_variance(x, nx, 1);
    double vy = hala_stats_variance(y, ny, 1);
    double se = sqrt(vx / (double)nx + vy / (double)ny);
    res.statistic = (mx - my) / se;
    /* Welch-Satterthwaite degrees of freedom */
    double num = (vx / (double)nx + vy / (double)ny);
    num = num * num;
    double den = (vx / (double)nx) * (vx / (double)nx) / (double)(nx - 1)
               + (vy / (double)ny) * (vy / (double)ny) / (double)(ny - 1);
    res.df = num / den;
    res.p_value = 2.0 * (1.0 - hala_stats_t_cdf(fabs(res.statistic), res.df));
    return res;
}

/* Paired t-test */
hala_stats_test_result hala_stats_ttest_paired(const double *x, const double *y, int n) {
    double *diff = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) diff[i] = x[i] - y[i];
    hala_stats_test_result res = hala_stats_ttest_1samp(diff, n, 0.0);
    free(diff);
    return res;
}

/* Chi-squared goodness-of-fit test */
hala_stats_test_result hala_stats_chi2_gof(const double *observed,
                                           const double *expected, int k) {
    hala_stats_test_result res;
    res.statistic = 0.0;
    for (int i = 0; i < k; i++) {
        double d = observed[i] - expected[i];
        res.statistic += d * d / expected[i];
    }
    res.df = (double)(k - 1);
    res.p_value = 1.0 - hala_stats_chi2_cdf(res.statistic, res.df);
    return res;
}

/* Chi-squared test of independence for r x c contingency table */
hala_stats_test_result hala_stats_chi2_independence(const double *table,
                                                    int rows, int cols) {
    hala_stats_test_result res;
    double *row_sum = (double *)calloc((size_t)rows, sizeof(double));
    double *col_sum = (double *)calloc((size_t)cols, sizeof(double));
    double total = 0.0;
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            row_sum[i] += table[i * cols + j];
            col_sum[j] += table[i * cols + j];
            total += table[i * cols + j];
        }
    }
    res.statistic = 0.0;
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            double expected = row_sum[i] * col_sum[j] / total;
            double d = table[i * cols + j] - expected;
            res.statistic += d * d / expected;
        }
    }
    res.df = (double)((rows - 1) * (cols - 1));
    res.p_value = 1.0 - hala_stats_chi2_cdf(res.statistic, res.df);
    free(row_sum);
    free(col_sum);
    return res;
}

/* F-test for equality of variances */
hala_stats_test_result hala_stats_ftest(const double *x, int nx,
                                        const double *y, int ny) {
    hala_stats_test_result res;
    double vx = hala_stats_variance(x, nx, 1);
    double vy = hala_stats_variance(y, ny, 1);
    if (vx >= vy) {
        res.statistic = vx / vy;
        res.df = (double)(nx - 1); /* df1 stored in df, df2 = ny-1 */
    } else {
        res.statistic = vy / vx;
        res.df = (double)(ny - 1);
    }
    double df1 = (double)(nx - 1);
    double df2 = (double)(ny - 1);
    if (vx < vy) { double tmp = df1; df1 = df2; df2 = tmp; }
    res.p_value = 2.0 * (1.0 - hala_stats_f_cdf(res.statistic, df1, df2));
    if (res.p_value > 1.0) res.p_value = 1.0;
    return res;
}

/* Kolmogorov-Smirnov one-sample test against standard normal */
hala_stats_test_result hala_stats_ks_test_normal(const double *data, int n,
                                                  double mu, double sigma) {
    hala_stats_test_result res;
    double *sorted = (double *)malloc((size_t)n * sizeof(double));
    memcpy(sorted, data, (size_t)n * sizeof(double));
    qsort(sorted, (size_t)n, sizeof(double), hala_stats_cmp_double);
    double d_max = 0.0;
    for (int i = 0; i < n; i++) {
        double fn = (double)(i + 1) / (double)n;
        double fn_prev = (double)i / (double)n;
        double fx = hala_stats_normal_cdf(sorted[i], mu, sigma);
        double d1 = fabs(fn - fx);
        double d2 = fabs(fn_prev - fx);
        double d = (d1 > d2) ? d1 : d2;
        if (d > d_max) d_max = d;
    }
    res.statistic = d_max;
    res.df = (double)n;
    /* Approximate p-value using Kolmogorov distribution asymptotic */
    double sqn = sqrt((double)n);
    double z = (sqn + 0.12 + 0.11 / sqn) * d_max;
    double pval = 0.0;
    for (int k = 1; k <= 100; k++) {
        double term = 2.0 * ((k % 2 == 0) ? -1.0 : 1.0) * exp(-2.0 * (double)k * (double)k * z * z);
        pval += term;
    }
    if (pval < 0.0) pval = 0.0;
    if (pval > 1.0) pval = 1.0;
    res.p_value = pval;
    free(sorted);
    return res;
}

/* Two-sample Kolmogorov-Smirnov test */
hala_stats_test_result hala_stats_ks_test_2samp(const double *x, int nx,
                                                 const double *y, int ny) {
    hala_stats_test_result res;
    double *sx = (double *)malloc((size_t)nx * sizeof(double));
    double *sy = (double *)malloc((size_t)ny * sizeof(double));
    memcpy(sx, x, (size_t)nx * sizeof(double));
    memcpy(sy, y, (size_t)ny * sizeof(double));
    qsort(sx, (size_t)nx, sizeof(double), hala_stats_cmp_double);
    qsort(sy, (size_t)ny, sizeof(double), hala_stats_cmp_double);
    double d_max = 0.0;
    int i = 0, j = 0;
    while (i < nx && j < ny) {
        double fx = (double)(i + 1) / (double)nx;
        double fy = (double)(j + 1) / (double)ny;
        if (sx[i] <= sy[j]) {
            double d = fabs(fx - (double)j / (double)ny);
            if (d > d_max) d_max = d;
            i++;
        } else {
            double d = fabs((double)i / (double)nx - fy);
            if (d > d_max) d_max = d;
            j++;
        }
    }
    while (i < nx) {
        double d = fabs((double)(i + 1) / (double)nx - 1.0);
        if (d > d_max) d_max = d;
        i++;
    }
    while (j < ny) {
        double d = fabs(1.0 - (double)(j + 1) / (double)ny);
        if (d > d_max) d_max = d;
        j++;
    }
    res.statistic = d_max;
    double en = sqrt((double)nx * (double)ny / (double)(nx + ny));
    double z = (en + 0.12 + 0.11 / en) * d_max;
    double pval = 0.0;
    for (int k = 1; k <= 100; k++) {
        double term = 2.0 * ((k % 2 == 0) ? -1.0 : 1.0) * exp(-2.0 * (double)k * (double)k * z * z);
        pval += term;
    }
    if (pval < 0.0) pval = 0.0;
    if (pval > 1.0) pval = 1.0;
    res.p_value = pval;
    res.df = 0.0;
    free(sx);
    free(sy);
    return res;
}

/* Mann-Whitney U test */
hala_stats_test_result hala_stats_mann_whitney(const double *x, int nx,
                                               const double *y, int ny) {
    hala_stats_test_result res;
    double U = 0.0;
    for (int i = 0; i < nx; i++) {
        for (int j = 0; j < ny; j++) {
            if (x[i] > y[j]) U += 1.0;
            else if (x[i] == y[j]) U += 0.5;
        }
    }
    double mu_U = (double)nx * (double)ny / 2.0;
    double sigma_U = sqrt((double)nx * (double)ny * (double)(nx + ny + 1) / 12.0);
    res.statistic = U;
    double z = (U - mu_U) / sigma_U;
    res.p_value = 2.0 * (1.0 - hala_stats_normal_cdf(fabs(z), 0.0, 1.0));
    res.df = 0.0;
    return res;
}

/* Wilcoxon signed-rank test (paired) */
hala_stats_test_result hala_stats_wilcoxon_signed_rank(const double *x,
                                                       const double *y, int n) {
    hala_stats_test_result res;
    double *diff = (double *)malloc((size_t)n * sizeof(double));
    double *absd = (double *)malloc((size_t)n * sizeof(double));
    int *rank_idx = (int *)malloc((size_t)n * sizeof(int));
    int m = 0;
    for (int i = 0; i < n; i++) {
        double d = x[i] - y[i];
        if (fabs(d) > HALA_STATS_EPS) {
            diff[m] = d;
            absd[m] = fabs(d);
            m++;
        }
    }
    /* Rank the absolute differences */
    for (int i = 0; i < m; i++) rank_idx[i] = i;
    /* Simple insertion sort for ranking */
    for (int i = 1; i < m; i++) {
        int key = rank_idx[i];
        int j = i - 1;
        while (j >= 0 && absd[rank_idx[j]] > absd[key]) {
            rank_idx[j + 1] = rank_idx[j];
            j--;
        }
        rank_idx[j + 1] = key;
    }
    double *ranks = (double *)malloc((size_t)m * sizeof(double));
    for (int i = 0; i < m; ) {
        int j = i;
        while (j < m - 1 && fabs(absd[rank_idx[j + 1]] - absd[rank_idx[i]]) < HALA_STATS_EPS) j++;
        double avg_rank = 0.5 * ((double)(i + 1) + (double)(j + 1));
        for (int k = i; k <= j; k++) ranks[rank_idx[k]] = avg_rank;
        i = j + 1;
    }
    double W_plus = 0.0;
    for (int i = 0; i < m; i++) {
        if (diff[i] > 0.0) W_plus += ranks[i];
    }
    res.statistic = W_plus;
    double mu_W = (double)m * (double)(m + 1) / 4.0;
    double sigma_W = sqrt((double)m * (double)(m + 1) * (double)(2 * m + 1) / 24.0);
    double z = (W_plus - mu_W) / sigma_W;
    res.p_value = 2.0 * (1.0 - hala_stats_normal_cdf(fabs(z), 0.0, 1.0));
    res.df = (double)m;
    free(diff);
    free(absd);
    free(rank_idx);
    free(ranks);
    return res;
}

/* One-way ANOVA F-test */
/* groups: array of group data pointers, sizes: array of group sizes, k: number of groups */
hala_stats_test_result hala_stats_anova_oneway(const double **groups,
                                                const int *sizes, int k) {
    hala_stats_test_result res;
    int N = 0;
    double grand_sum = 0.0;
    for (int g = 0; g < k; g++) {
        N += sizes[g];
        for (int i = 0; i < sizes[g]; i++) grand_sum += groups[g][i];
    }
    double grand_mean = grand_sum / (double)N;
    double ss_between = 0.0;
    double ss_within = 0.0;
    for (int g = 0; g < k; g++) {
        double gm = hala_stats_mean(groups[g], sizes[g]);
        ss_between += (double)sizes[g] * (gm - grand_mean) * (gm - grand_mean);
        for (int i = 0; i < sizes[g]; i++) {
            double d = groups[g][i] - gm;
            ss_within += d * d;
        }
    }
    double df1 = (double)(k - 1);
    double df2 = (double)(N - k);
    res.statistic = (ss_between / df1) / (ss_within / df2);
    res.df = df1;
    res.p_value = 1.0 - hala_stats_f_cdf(res.statistic, df1, df2);
    return res;
}

/* ========================================================================== */
/*  12. REGRESSION                                                            */
/* ========================================================================== */

/* Result struct for simple linear regression */
typedef struct {
    double intercept;
    double slope;
    double r_squared;
    double se_intercept;
    double se_slope;
    double t_intercept;
    double t_slope;
    double p_intercept;
    double p_slope;
} hala_stats_linreg_result;

/* Simple OLS: y = a + b*x */
hala_stats_linreg_result hala_stats_linreg(const double *x, const double *y, int n) {
    hala_stats_linreg_result res;
    double mx = hala_stats_mean(x, n);
    double my = hala_stats_mean(y, n);
    double sxx = 0.0, sxy = 0.0, syy = 0.0;
    for (int i = 0; i < n; i++) {
        double dx = x[i] - mx;
        double dy = y[i] - my;
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    res.slope = sxy / sxx;
    res.intercept = my - res.slope * mx;
    /* R-squared */
    double ss_res = 0.0;
    for (int i = 0; i < n; i++) {
        double e = y[i] - (res.intercept + res.slope * x[i]);
        ss_res += e * e;
    }
    res.r_squared = 1.0 - ss_res / syy;
    /* Standard errors */
    double mse = ss_res / (double)(n - 2);
    res.se_slope = sqrt(mse / sxx);
    res.se_intercept = sqrt(mse * (1.0 / (double)n + mx * mx / sxx));
    /* t-statistics and p-values */
    double df = (double)(n - 2);
    res.t_slope = res.slope / res.se_slope;
    res.t_intercept = res.intercept / res.se_intercept;
    res.p_slope = 2.0 * (1.0 - hala_stats_t_cdf(fabs(res.t_slope), df));
    res.p_intercept = 2.0 * (1.0 - hala_stats_t_cdf(fabs(res.t_intercept), df));
    return res;
}

/* ---- Internal: Solve Ax = b via Cholesky for symmetric positive-definite A ---- */
/* A is p x p (row-major), b is length p, solution written to x_out */
static int hala_stats_cholesky_solve(const double *A, const double *b,
                                     double *x_out, int p) {
    double *L = (double *)calloc((size_t)(p * p), sizeof(double));
    /* Cholesky decomposition A = L * L^T */
    for (int i = 0; i < p; i++) {
        for (int j = 0; j <= i; j++) {
            double sum = 0.0;
            for (int k = 0; k < j; k++) sum += L[i * p + k] * L[j * p + k];
            if (i == j) {
                double val = A[i * p + i] - sum;
                if (val <= 0.0) { free(L); return -1; } /* Not positive definite */
                L[i * p + j] = sqrt(val);
            } else {
                L[i * p + j] = (A[i * p + j] - sum) / L[j * p + j];
            }
        }
    }
    /* Forward substitution: L * y = b */
    double *yy = (double *)malloc((size_t)p * sizeof(double));
    for (int i = 0; i < p; i++) {
        double sum = 0.0;
        for (int k = 0; k < i; k++) sum += L[i * p + k] * yy[k];
        yy[i] = (b[i] - sum) / L[i * p + i];
    }
    /* Back substitution: L^T * x = y */
    for (int i = p - 1; i >= 0; i--) {
        double sum = 0.0;
        for (int k = i + 1; k < p; k++) sum += L[k * p + i] * x_out[k];
        x_out[i] = (yy[i] - sum) / L[i * p + i];
    }
    free(L);
    free(yy);
    return 0;
}

/* Result struct for multiple regression */
typedef struct {
    double *coeffs;     /* length p+1: [intercept, b1, b2, ..., bp] */
    double r_squared;
    double adj_r_squared;
    double f_statistic;
    double f_p_value;
    double *se;         /* standard errors, length p+1 */
    double *t_stats;    /* t-statistics, length p+1 */
    double *p_values;   /* p-values, length p+1 */
    int p;              /* number of predictors (not counting intercept) */
    int n;              /* number of observations */
} hala_stats_multreg_result;

/* Free a multiple regression result */
void hala_stats_multreg_free(hala_stats_multreg_result *res) {
    if (res->coeffs) { free(res->coeffs); res->coeffs = NULL; }
    if (res->se) { free(res->se); res->se = NULL; }
    if (res->t_stats) { free(res->t_stats); res->t_stats = NULL; }
    if (res->p_values) { free(res->p_values); res->p_values = NULL; }
}

/*
 * Multiple linear regression: y = b0 + b1*x1 + b2*x2 + ... + bp*xp
 * X is n x p (row-major), y is length n
 * Uses normal equations: (X^T X) beta = X^T y  (with intercept column prepended)
 */
hala_stats_multreg_result hala_stats_multreg(const double *X, const double *y,
                                              int n, int p) {
    hala_stats_multreg_result res;
    res.n = n;
    res.p = p;
    int pp = p + 1; /* including intercept */
    res.coeffs = (double *)malloc((size_t)pp * sizeof(double));
    res.se = (double *)malloc((size_t)pp * sizeof(double));
    res.t_stats = (double *)malloc((size_t)pp * sizeof(double));
    res.p_values = (double *)malloc((size_t)pp * sizeof(double));

    /* Build augmented X with intercept column: Xa[i][0] = 1, Xa[i][1..p] = X[i][0..p-1] */
    double *Xa = (double *)malloc((size_t)(n * pp) * sizeof(double));
    for (int i = 0; i < n; i++) {
        Xa[i * pp + 0] = 1.0;
        for (int j = 0; j < p; j++) {
            Xa[i * pp + (j + 1)] = X[i * p + j];
        }
    }

    /* Compute X^T X */
    double *XtX = (double *)calloc((size_t)(pp * pp), sizeof(double));
    for (int j1 = 0; j1 < pp; j1++) {
        for (int j2 = j1; j2 < pp; j2++) {
            double s = 0.0;
            for (int i = 0; i < n; i++) s += Xa[i * pp + j1] * Xa[i * pp + j2];
            XtX[j1 * pp + j2] = s;
            XtX[j2 * pp + j1] = s;
        }
    }

    /* Compute X^T y */
    double *Xty = (double *)calloc((size_t)pp, sizeof(double));
    for (int j = 0; j < pp; j++) {
        for (int i = 0; i < n; i++) Xty[j] += Xa[i * pp + j] * y[i];
    }

    /* Solve normal equations */
    hala_stats_cholesky_solve(XtX, Xty, res.coeffs, pp);

    /* Compute residuals and R-squared */
    double my = hala_stats_mean(y, n);
    double ss_res = 0.0, ss_tot = 0.0;
    for (int i = 0; i < n; i++) {
        double yhat = 0.0;
        for (int j = 0; j < pp; j++) yhat += Xa[i * pp + j] * res.coeffs[j];
        double e = y[i] - yhat;
        ss_res += e * e;
        ss_tot += (y[i] - my) * (y[i] - my);
    }
    res.r_squared = 1.0 - ss_res / ss_tot;
    res.adj_r_squared = 1.0 - (ss_res / (double)(n - pp)) / (ss_tot / (double)(n - 1));

    /* F-statistic */
    double ss_reg = ss_tot - ss_res;
    double df_reg = (double)p;
    double df_res = (double)(n - pp);
    res.f_statistic = (ss_reg / df_reg) / (ss_res / df_res);
    res.f_p_value = 1.0 - hala_stats_f_cdf(res.f_statistic, df_reg, df_res);

    /* Standard errors via (X^T X)^{-1} diagonal */
    /* Invert X^T X using Cholesky: solve for each column of identity */
    double mse = ss_res / df_res;
    double *inv_col = (double *)malloc((size_t)pp * sizeof(double));
    double *ei = (double *)calloc((size_t)pp, sizeof(double));
    for (int j = 0; j < pp; j++) {
        memset(ei, 0, (size_t)pp * sizeof(double));
        ei[j] = 1.0;
        hala_stats_cholesky_solve(XtX, ei, inv_col, pp);
        res.se[j] = sqrt(mse * inv_col[j]);
        res.t_stats[j] = res.coeffs[j] / res.se[j];
        res.p_values[j] = 2.0 * (1.0 - hala_stats_t_cdf(fabs(res.t_stats[j]), df_res));
    }

    free(Xa);
    free(XtX);
    free(Xty);
    free(inv_col);
    free(ei);
    return res;
}

/*
 * Polynomial regression: y = b0 + b1*x + b2*x^2 + ... + bd*x^d
 * Internally builds the Vandermonde matrix and calls multreg.
 */
hala_stats_multreg_result hala_stats_polyreg(const double *x, const double *y,
                                              int n, int degree) {
    int p = degree;
    double *X = (double *)malloc((size_t)(n * p) * sizeof(double));
    for (int i = 0; i < n; i++) {
        double xp = x[i];
        for (int j = 0; j < p; j++) {
            X[i * p + j] = xp;
            xp *= x[i];
        }
    }
    hala_stats_multreg_result res = hala_stats_multreg(X, y, n, p);
    free(X);
    return res;
}

/*
 * Ridge regression: minimize ||y - Xb||^2 + lambda * ||b||^2
 * Solves (X^T X + lambda * I) b = X^T y
 * coeffs[0] = intercept (not penalized), coeffs[1..p] = slopes
 */
void hala_stats_ridge(const double *X, const double *y, int n, int p,
                      double lambda, double *coeffs_out) {
    int pp = p + 1;
    double *Xa = (double *)malloc((size_t)(n * pp) * sizeof(double));
    for (int i = 0; i < n; i++) {
        Xa[i * pp + 0] = 1.0;
        for (int j = 0; j < p; j++) Xa[i * pp + (j + 1)] = X[i * p + j];
    }
    double *XtX = (double *)calloc((size_t)(pp * pp), sizeof(double));
    for (int j1 = 0; j1 < pp; j1++) {
        for (int j2 = j1; j2 < pp; j2++) {
            double s = 0.0;
            for (int i = 0; i < n; i++) s += Xa[i * pp + j1] * Xa[i * pp + j2];
            XtX[j1 * pp + j2] = s;
            XtX[j2 * pp + j1] = s;
        }
    }
    /* Add lambda to diagonal (skip intercept at index 0) */
    for (int j = 1; j < pp; j++) XtX[j * pp + j] += lambda;

    double *Xty = (double *)calloc((size_t)pp, sizeof(double));
    for (int j = 0; j < pp; j++) {
        for (int i = 0; i < n; i++) Xty[j] += Xa[i * pp + j] * y[i];
    }
    hala_stats_cholesky_solve(XtX, Xty, coeffs_out, pp);
    free(Xa);
    free(XtX);
    free(Xty);
}

/*
 * LASSO regression via coordinate descent
 * minimize (1/2n) ||y - Xb||^2 + lambda * ||b[1:]||_1
 * coeffs_out has length p+1: [intercept, b1, ..., bp]
 */
void hala_stats_lasso(const double *X, const double *y, int n, int p,
                      double lambda, double *coeffs_out, int max_iter, double tol) {
    int pp = p + 1;
    double *Xa = (double *)malloc((size_t)(n * pp) * sizeof(double));
    for (int i = 0; i < n; i++) {
        Xa[i * pp + 0] = 1.0;
        for (int j = 0; j < p; j++) Xa[i * pp + (j + 1)] = X[i * p + j];
    }
    /* Initialize coefficients to zero */
    memset(coeffs_out, 0, (size_t)pp * sizeof(double));

    /* Precompute column norms squared */
    double *col_norm2 = (double *)malloc((size_t)pp * sizeof(double));
    for (int j = 0; j < pp; j++) {
        double s = 0.0;
        for (int i = 0; i < n; i++) s += Xa[i * pp + j] * Xa[i * pp + j];
        col_norm2[j] = s;
    }

    double *residual = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) residual[i] = y[i]; /* since coeffs = 0 */

    for (int iter = 0; iter < max_iter; iter++) {
        double max_change = 0.0;
        for (int j = 0; j < pp; j++) {
            if (col_norm2[j] < HALA_STATS_EPS) continue;
            /* Compute partial residual dot product */
            double rho = 0.0;
            for (int i = 0; i < n; i++) {
                rho += Xa[i * pp + j] * (residual[i] + Xa[i * pp + j] * coeffs_out[j]);
            }
            double new_coeff;
            if (j == 0) {
                /* Don't penalize intercept */
                new_coeff = rho / col_norm2[j];
            } else {
                /* Soft thresholding */
                double lam_n = lambda * (double)n;
                if (rho > lam_n) new_coeff = (rho - lam_n) / col_norm2[j];
                else if (rho < -lam_n) new_coeff = (rho + lam_n) / col_norm2[j];
                else new_coeff = 0.0;
            }
            double delta = new_coeff - coeffs_out[j];
            if (fabs(delta) > max_change) max_change = fabs(delta);
            /* Update residual */
            for (int i = 0; i < n; i++) {
                residual[i] -= Xa[i * pp + j] * delta;
            }
            coeffs_out[j] = new_coeff;
        }
        if (max_change < tol) break;
    }
    free(Xa);
    free(col_norm2);
    free(residual);
}

/* ========================================================================== */
/*  13. BOOTSTRAP                                                             */
/* ========================================================================== */

/*
 * Bootstrap confidence interval for a statistic.
 * stat_func: function that computes the statistic from data of length n.
 * Returns lower and upper bounds of the (1-alpha) confidence interval.
 */
void hala_stats_bootstrap_ci(const double *data, int n,
                             double (*stat_func)(const double *, int),
                             int n_bootstrap, double alpha,
                             double *ci_lower, double *ci_upper) {
    double *boot_stats = (double *)malloc((size_t)n_bootstrap * sizeof(double));
    double *sample = (double *)malloc((size_t)n * sizeof(double));
    for (int b = 0; b < n_bootstrap; b++) {
        /* Resample with replacement */
        for (int i = 0; i < n; i++) {
            int idx = (int)(hala_stats_rand_uniform01() * (double)n);
            if (idx >= n) idx = n - 1;
            sample[i] = data[idx];
        }
        boot_stats[b] = stat_func(sample, n);
    }
    qsort(boot_stats, (size_t)n_bootstrap, sizeof(double), hala_stats_cmp_double);
    int lo_idx = (int)(alpha / 2.0 * (double)n_bootstrap);
    int hi_idx = (int)((1.0 - alpha / 2.0) * (double)n_bootstrap);
    if (lo_idx < 0) lo_idx = 0;
    if (hi_idx >= n_bootstrap) hi_idx = n_bootstrap - 1;
    *ci_lower = boot_stats[lo_idx];
    *ci_upper = boot_stats[hi_idx];
    free(boot_stats);
    free(sample);
}

/* Bootstrap standard error */
double hala_stats_bootstrap_se(const double *data, int n,
                               double (*stat_func)(const double *, int),
                               int n_bootstrap) {
    double *boot_stats = (double *)malloc((size_t)n_bootstrap * sizeof(double));
    double *sample = (double *)malloc((size_t)n * sizeof(double));
    for (int b = 0; b < n_bootstrap; b++) {
        for (int i = 0; i < n; i++) {
            int idx = (int)(hala_stats_rand_uniform01() * (double)n);
            if (idx >= n) idx = n - 1;
            sample[i] = data[idx];
        }
        boot_stats[b] = stat_func(sample, n);
    }
    double se = hala_stats_std(boot_stats, n_bootstrap, 1);
    free(boot_stats);
    free(sample);
    return se;
}

/* ========================================================================== */
/*  14. KERNEL DENSITY ESTIMATION                                             */
/* ========================================================================== */

/* Gaussian KDE: evaluate density at point x */
double hala_stats_kde_eval(const double *data, int n, double bandwidth, double x) {
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double z = (x - data[i]) / bandwidth;
        sum += exp(-0.5 * z * z);
    }
    return sum / ((double)n * bandwidth * sqrt(2.0 * M_PI));
}

/* Silverman's rule of thumb for bandwidth */
double hala_stats_kde_bandwidth_silverman(const double *data, int n) {
    double s = hala_stats_std(data, n, 1);
    double iqr = hala_stats_iqr(data, n);
    double h = iqr / 1.34;
    if (h < s) s = h;
    return 0.9 * s * pow((double)n, -0.2);
}

/* Evaluate KDE on a grid */
void hala_stats_kde_grid(const double *data, int n, double bandwidth,
                         double x_min, double x_max, int n_grid,
                         double *grid_x, double *grid_y) {
    double step = (x_max - x_min) / (double)(n_grid - 1);
    for (int i = 0; i < n_grid; i++) {
        grid_x[i] = x_min + (double)i * step;
        grid_y[i] = hala_stats_kde_eval(data, n, bandwidth, grid_x[i]);
    }
}

/* ========================================================================== */
/*  15. MCMC: METROPOLIS-HASTINGS SAMPLER                                     */
/* ========================================================================== */

/*
 * Generic Metropolis-Hastings sampler.
 * log_target: log of the (unnormalized) target density.
 * proposal_sigma: standard deviation of the Gaussian proposal.
 * x0: initial value.
 * n_samples: number of samples to generate.
 * burn_in: number of initial samples to discard.
 * samples_out: output array of length n_samples.
 * Returns acceptance rate.
 */
double hala_stats_mh_sampler(double (*log_target)(double),
                             double proposal_sigma, double x0,
                             int n_samples, int burn_in,
                             double *samples_out) {
    double x = x0;
    double lp = log_target(x);
    int total = n_samples + burn_in;
    int accepted = 0;
    int idx = 0;
    for (int i = 0; i < total; i++) {
        double x_prop = x + hala_stats_normal_rand(0.0, proposal_sigma);
        double lp_prop = log_target(x_prop);
        double log_alpha = lp_prop - lp;
        double u = hala_stats_rand_uniform01();
        if (u < 1e-300) u = 1e-300;
        if (log(u) < log_alpha) {
            x = x_prop;
            lp = lp_prop;
            accepted++;
        }
        if (i >= burn_in) {
            samples_out[idx++] = x;
        }
    }
    return (double)accepted / (double)total;
}

/*
 * Multivariate Metropolis-Hastings (diagonal proposal).
 * log_target: log of the target density, takes (double *x, int dim).
 * proposal_sigma: array of length dim with proposal std devs per dimension.
 * x0: initial point (length dim).
 * dim: dimensionality.
 * n_samples, burn_in: as above.
 * samples_out: output array of size n_samples * dim (row-major).
 * Returns acceptance rate.
 */
double hala_stats_mh_sampler_mv(double (*log_target)(const double *, int),
                                const double *proposal_sigma,
                                const double *x0, int dim,
                                int n_samples, int burn_in,
                                double *samples_out) {
    double *x = (double *)malloc((size_t)dim * sizeof(double));
    double *x_prop = (double *)malloc((size_t)dim * sizeof(double));
    memcpy(x, x0, (size_t)dim * sizeof(double));
    double lp = log_target(x, dim);
    int total = n_samples + burn_in;
    int accepted = 0;
    int idx = 0;
    for (int i = 0; i < total; i++) {
        for (int d = 0; d < dim; d++) {
            x_prop[d] = x[d] + hala_stats_normal_rand(0.0, proposal_sigma[d]);
        }
        double lp_prop = log_target(x_prop, dim);
        double log_alpha = lp_prop - lp;
        double u = hala_stats_rand_uniform01();
        if (u < 1e-300) u = 1e-300;
        if (log(u) < log_alpha) {
            memcpy(x, x_prop, (size_t)dim * sizeof(double));
            lp = lp_prop;
            accepted++;
        }
        if (i >= burn_in) {
            memcpy(samples_out + idx * dim, x, (size_t)dim * sizeof(double));
            idx++;
        }
    }
    free(x);
    free(x_prop);
    return (double)accepted / (double)total;
}

/* ========================================================================== */
/*  16. UTILITY: MOVING AVERAGE, CUMULATIVE SUM, RANK                         */
/* ========================================================================== */

/* Simple moving average with window size w */
void hala_stats_moving_avg(const double *data, int n, int w, double *out) {
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        sum += data[i];
        if (i >= w) sum -= data[i - w];
        if (i >= w - 1) {
            out[i - w + 1] = sum / (double)w;
        }
    }
}

/* Cumulative sum */
void hala_stats_cumsum(const double *data, int n, double *out) {
    out[0] = data[0];
    for (int i = 1; i < n; i++) out[i] = out[i - 1] + data[i];
}

/* Rank data (average ranks for ties) */
void hala_stats_rank(const double *data, int n, double *ranks_out) {
    int *idx = (int *)malloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) idx[i] = i;
    /* Insertion sort by data value */
    for (int i = 1; i < n; i++) {
        int key = idx[i];
        int j = i - 1;
        while (j >= 0 && data[idx[j]] > data[key]) {
            idx[j + 1] = idx[j];
            j--;
        }
        idx[j + 1] = key;
    }
    for (int i = 0; i < n; ) {
        int j = i;
        while (j < n - 1 && fabs(data[idx[j + 1]] - data[idx[i]]) < HALA_STATS_EPS) j++;
        double avg_rank = 0.5 * ((double)(i + 1) + (double)(j + 1));
        for (int k = i; k <= j; k++) ranks_out[idx[k]] = avg_rank;
        i = j + 1;
    }
    free(idx);
}

/* Spearman rank correlation */
double hala_stats_spearman(const double *x, const double *y, int n) {
    double *rx = (double *)malloc((size_t)n * sizeof(double));
    double *ry = (double *)malloc((size_t)n * sizeof(double));
    hala_stats_rank(x, n, rx);
    hala_stats_rank(y, n, ry);
    double r = hala_stats_correlation(rx, ry, n);
    free(rx);
    free(ry);
    return r;
}

/* ========================================================================== */
/*  17. TEST SUITE                                                            */
/* ========================================================================== */

#ifdef HALA_STATS_TEST

static int tests_run = 0;
static int tests_passed = 0;

static void assert_near(const char *name, double got, double expected, double tol) {
    tests_run++;
    if (fabs(got - expected) < tol) {
        tests_passed++;
    } else {
        printf("  FAIL: %s: got %.10g, expected %.10g (tol %.1e)\n",
               name, got, expected, tol);
    }
}

static double test_stat_mean(const double *d, int n) { return hala_stats_mean(d, n); }

static double test_log_std_normal(double x) { return -0.5 * x * x; }

int main(void) {
    printf("=== HaLa Stats Advanced Test Suite ===\n\n");

    /* --- Normal distribution --- */
    printf("[Normal Distribution]\n");
    assert_near("N(0,1) PDF at 0", hala_stats_normal_pdf(0.0, 0.0, 1.0),
                0.3989422804, 1e-6);
    assert_near("N(0,1) CDF at 0", hala_stats_normal_cdf(0.0, 0.0, 1.0),
                0.5, 1e-6);
    assert_near("N(0,1) CDF at 1.96", hala_stats_normal_cdf(1.96, 0.0, 1.0),
                0.975, 1e-3);
    assert_near("N(0,1) quantile 0.975", hala_stats_normal_quantile(0.975, 0.0, 1.0),
                1.96, 1e-3);

    /* --- Student-t distribution --- */
    printf("[Student-t Distribution]\n");
    assert_near("t(10) CDF at 0", hala_stats_t_cdf(0.0, 10.0), 0.5, 1e-6);
    assert_near("t(10) CDF at 2.228", hala_stats_t_cdf(2.228, 10.0), 0.975, 1e-2);

    /* --- Chi-squared distribution --- */
    printf("[Chi-squared Distribution]\n");
    assert_near("chi2(2) CDF at 5.991", hala_stats_chi2_cdf(5.991, 2.0), 0.95, 1e-2);
    assert_near("chi2(1) CDF at 3.841", hala_stats_chi2_cdf(3.841, 1.0), 0.95, 1e-2);

    /* --- F distribution --- */
    printf("[F Distribution]\n");
    assert_near("F(5,10) CDF at 3.326", hala_stats_f_cdf(3.326, 5.0, 10.0), 0.95, 1e-2);

    /* --- Exponential distribution --- */
    printf("[Exponential Distribution]\n");
    assert_near("Exp(1) PDF at 1", hala_stats_exp_pdf(1.0, 1.0),
                0.3678794412, 1e-6);
    assert_near("Exp(1) CDF at 1", hala_stats_exp_cdf(1.0, 1.0),
                0.6321205588, 1e-6);

    /* --- Poisson distribution --- */
    printf("[Poisson Distribution]\n");
    assert_near("Poisson(3) PMF k=3", hala_stats_poisson_pmf(3, 3.0),
                0.2240418, 1e-4);
    assert_near("Poisson(3) CDF k=3", hala_stats_poisson_cdf(3, 3.0),
                0.6472, 1e-3);

    /* --- Binomial distribution --- */
    printf("[Binomial Distribution]\n");
    assert_near("Binom(10,0.5) PMF k=5", hala_stats_binom_pmf(5, 10, 0.5),
                0.24609375, 1e-6);

    /* --- Beta distribution --- */
    printf("[Beta Distribution]\n");
    assert_near("Beta(2,5) CDF at 0.5", hala_stats_beta_cdf(0.5, 2.0, 5.0),
                0.890625, 1e-4);

    /* --- Weibull distribution --- */
    printf("[Weibull Distribution]\n");
    assert_near("Weibull(1,1) CDF at 1", hala_stats_weibull_cdf(1.0, 1.0, 1.0),
                1.0 - exp(-1.0), 1e-6);

    /* --- Descriptive statistics --- */
    printf("[Descriptive Statistics]\n");
    double data5[] = {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0};
    int n5 = 8;
    assert_near("mean", hala_stats_mean(data5, n5), 5.0, 1e-10);
    assert_near("variance(ddof=1)", hala_stats_variance(data5, n5, 1),
                4.571428571, 1e-6);
    assert_near("std(ddof=1)", hala_stats_std(data5, n5, 1),
                2.13809, 1e-4);
    assert_near("median", hala_stats_median(data5, n5), 4.5, 1e-10);
    assert_near("percentile 25", hala_stats_percentile(data5, n5, 25.0), 3.5, 1e-10);
    assert_near("percentile 75", hala_stats_percentile(data5, n5, 75.0), 6.5, 1e-10);
    assert_near("IQR", hala_stats_iqr(data5, n5), 3.0, 1e-10);

    /* --- Covariance and correlation --- */
    printf("[Covariance & Correlation]\n");
    double cx[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double cy[] = {2.0, 4.0, 5.0, 4.0, 5.0};
    assert_near("covariance", hala_stats_covariance(cx, cy, 5), 1.5, 1e-6);
    double r = hala_stats_correlation(cx, cy, 5);
    assert_near("correlation in [0,1]", (r > 0.0 && r < 1.0) ? 1.0 : 0.0, 1.0, 0.1);

    /* --- Weighted statistics --- */
    printf("[Weighted Statistics]\n");
    double wd[] = {1.0, 2.0, 3.0};
    double ww[] = {1.0, 2.0, 1.0};
    assert_near("weighted mean", hala_stats_weighted_mean(wd, ww, 3), 2.0, 1e-10);

    /* --- Hypothesis tests --- */
    printf("[Hypothesis Tests]\n");
    double ht[] = {5.1, 4.9, 5.0, 5.2, 4.8, 5.1, 5.0, 4.9, 5.0, 5.1};
    hala_stats_test_result tr = hala_stats_ttest_1samp(ht, 10, 5.0);
    assert_near("1-sample t-test p > 0.05", (tr.p_value > 0.05) ? 1.0 : 0.0, 1.0, 0.1);

    double hx[] = {5.1, 5.5, 4.8, 5.2, 5.0};
    double hy[] = {4.9, 5.1, 4.7, 5.0, 4.8};
    hala_stats_test_result tr2 = hala_stats_ttest_ind(hx, 5, hy, 5);
    assert_near("2-sample t-test stat > 0", (tr2.statistic > 0.0) ? 1.0 : 0.0, 1.0, 0.1);

    /* Chi-squared GOF */
    double obs[] = {16.0, 18.0, 16.0, 14.0, 12.0, 12.0};
    double exp_arr[] = {16.0, 16.0, 16.0, 16.0, 16.0, 8.0};
    hala_stats_test_result tr3 = hala_stats_chi2_gof(obs, exp_arr, 6);
    assert_near("chi2 GOF stat >= 0", (tr3.statistic >= 0.0) ? 1.0 : 0.0, 1.0, 0.1);

    /* --- Simple linear regression --- */
    printf("[Linear Regression]\n");
    double rx2[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double ry2[] = {2.1, 3.9, 6.2, 7.8, 10.1};
    hala_stats_linreg_result lr = hala_stats_linreg(rx2, ry2, 5);
    assert_near("slope ~2", lr.slope, 2.0, 0.2);
    assert_near("intercept ~0", lr.intercept, 0.0, 0.5);
    assert_near("R^2 > 0.99", (lr.r_squared > 0.99) ? 1.0 : 0.0, 1.0, 0.1);

    /* --- Ridge regression --- */
    printf("[Ridge Regression]\n");
    double rX[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double rY[] = {2.1, 3.9, 6.2, 7.8, 10.1};
    double ridge_coeffs[2];
    hala_stats_ridge(rX, rY, 5, 1, 0.1, ridge_coeffs);
    assert_near("ridge slope ~2", ridge_coeffs[1], 2.0, 0.5);

    /* --- Bootstrap --- */
    printf("[Bootstrap]\n");
    double bdata[] = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0};
    hala_stats_seed(42);
    double ci_lo, ci_hi;
    hala_stats_bootstrap_ci(bdata, 10, test_stat_mean, 1000, 0.05, &ci_lo, &ci_hi);
    assert_near("bootstrap CI contains 5.5",
                (ci_lo < 5.5 && ci_hi > 5.5) ? 1.0 : 0.0, 1.0, 0.1);

    /* --- KDE --- */
    printf("[KDE]\n");
    double kde_data[] = {-1.0, 0.0, 0.5, 1.0, 1.5};
    double bw = hala_stats_kde_bandwidth_silverman(kde_data, 5);
    assert_near("KDE bandwidth > 0", (bw > 0.0) ? 1.0 : 0.0, 1.0, 0.1);
    double kde_val = hala_stats_kde_eval(kde_data, 5, bw, 0.5);
    assert_near("KDE at 0.5 > 0", (kde_val > 0.0) ? 1.0 : 0.0, 1.0, 0.1);

    /* --- MCMC --- */
    printf("[MCMC Metropolis-Hastings]\n");
    /* Sample from standard normal */
    hala_stats_seed(123);
    double *mcmc_samples = (double *)malloc(2000 * sizeof(double));
    double acc = hala_stats_mh_sampler(test_log_std_normal, 1.0, 0.0, 2000, 500, mcmc_samples);
    double mcmc_mean = hala_stats_mean(mcmc_samples, 2000);
    assert_near("MCMC mean ~0", mcmc_mean, 0.0, 0.3);
    assert_near("MCMC acceptance > 0.2", (acc > 0.2) ? 1.0 : 0.0, 1.0, 0.1);
    free(mcmc_samples);

    /* --- Spearman correlation --- */
    printf("[Spearman Correlation]\n");
    double sp_x[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double sp_y[] = {5.0, 6.0, 7.0, 8.0, 7.0};
    double sp = hala_stats_spearman(sp_x, sp_y, 5);
    assert_near("Spearman > 0", (sp > 0.0) ? 1.0 : 0.0, 1.0, 0.1);

    /* --- Moving average --- */
    printf("[Moving Average]\n");
    double ma_data[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double ma_out[3];
    hala_stats_moving_avg(ma_data, 5, 3, ma_out);
    assert_near("MA(3) first", ma_out[0], 2.0, 1e-10);
    assert_near("MA(3) second", ma_out[1], 3.0, 1e-10);
    assert_near("MA(3) third", ma_out[2], 4.0, 1e-10);

    /* --- Summary --- */
    printf("\n=== Results: %d / %d tests passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}

#endif /* HALA_STATS_TEST */

/* ========================================================================== */
/*  PUBLIC API — matching hala_algorithms.h declarations                        */
/* ========================================================================== */

#include "hala_algorithms.h"

/* hala_stats_normal_pdf, hala_stats_normal_cdf, hala_stats_normal_quantile
   are already defined above with matching signatures */

void hala_stats_linear_regression(const double *x, const double *y, int n,
                                   double *slope, double *intercept, double *r_squared) {
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (int i = 0; i < n; i++) {
        sx += x[i]; sy += y[i];
        sxx += x[i] * x[i]; sxy += x[i] * y[i]; syy += y[i] * y[i];
    }
    double nn = (double)n;
    double denom = nn * sxx - sx * sx;
    if (fabs(denom) < 1e-30) { *slope = 0; *intercept = sy / nn; *r_squared = 0; return; }
    *slope = (nn * sxy - sx * sy) / denom;
    *intercept = (sy - (*slope) * sx) / nn;
    double ss_tot = syy - sy * sy / nn;
    double ss_res = 0;
    for (int i = 0; i < n; i++) {
        double e = y[i] - (*slope * x[i] + *intercept);
        ss_res += e * e;
    }
    *r_squared = (ss_tot > 1e-30) ? 1.0 - ss_res / ss_tot : 0.0;
}

void hala_stats_multiple_regression(const double *X, const double *y,
                                     double *beta, int n, int p) {
    /* Normal equations: beta = (X^T X)^{-1} X^T y */
    /* X is n x p row-major */
    double *XtX = (double *)calloc((size_t)(p * p), sizeof(double));
    double *Xty = (double *)calloc((size_t)p, sizeof(double));
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < p; j++) {
            Xty[j] += X[i * p + j] * y[i];
            for (int k = j; k < p; k++) {
                XtX[j * p + k] += X[i * p + j] * X[i * p + k];
            }
        }
    }
    for (int j = 0; j < p; j++)
        for (int k = 0; k < j; k++)
            XtX[j * p + k] = XtX[k * p + j];

    /* Solve via Gaussian elimination */
    double *A = (double *)malloc((size_t)(p * p) * sizeof(double));
    double *b = (double *)malloc((size_t)p * sizeof(double));
    memcpy(A, XtX, (size_t)(p * p) * sizeof(double));
    memcpy(b, Xty, (size_t)p * sizeof(double));
    for (int col = 0; col < p; col++) {
        int pivot = col;
        for (int row = col + 1; row < p; row++)
            if (fabs(A[row * p + col]) > fabs(A[pivot * p + col])) pivot = row;
        if (pivot != col) {
            for (int j = 0; j < p; j++) { double t = A[col*p+j]; A[col*p+j] = A[pivot*p+j]; A[pivot*p+j] = t; }
            double t = b[col]; b[col] = b[pivot]; b[pivot] = t;
        }
        if (fabs(A[col * p + col]) < 1e-30) continue;
        for (int row = col + 1; row < p; row++) {
            double f = A[row * p + col] / A[col * p + col];
            for (int j = col + 1; j < p; j++) A[row * p + j] -= f * A[col * p + j];
            b[row] -= f * b[col];
        }
    }
    for (int i = p - 1; i >= 0; i--) {
        double s = b[i];
        for (int j = i + 1; j < p; j++) s -= A[i * p + j] * beta[j];
        beta[i] = s / A[i * p + i];
    }
    free(XtX); free(Xty); free(A); free(b);
}

double hala_stats_ttest_1sample(const double *x, int n, double mu0) {
    double m = hala_stats_mean(x, n);
    double s = hala_stats_std(x, n, 1);
    if (s < 1e-30) return 0.0;
    return (m - mu0) / (s / sqrt((double)n));
}

double hala_stats_ttest_2sample(const double *x, int nx, const double *y, int ny) {
    double mx = hala_stats_mean(x, nx);
    double my = hala_stats_mean(y, ny);
    double sx = hala_stats_variance(x, nx, 1);
    double sy = hala_stats_variance(y, ny, 1);
    double se = sqrt(sx / (double)nx + sy / (double)ny);
    if (se < 1e-30) return 0.0;
    return (mx - my) / se;
}

void hala_stats_bootstrap(const double *x, int n,
                           double (*stat)(const double *, int),
                           double *ci_lo, double *ci_hi, int n_boot) {
    double *samples = (double *)malloc((size_t)n * sizeof(double));
    double *stats = (double *)malloc((size_t)n_boot * sizeof(double));
    for (int b = 0; b < n_boot; b++) {
        for (int i = 0; i < n; i++) {
            int idx = (int)(hala_stats_rand_uniform01() * n);
            if (idx >= n) idx = n - 1;
            samples[i] = x[idx];
        }
        stats[b] = stat(samples, n);
    }
    /* Sort and take 2.5% and 97.5% percentiles */
    qsort(stats, (size_t)n_boot, sizeof(double), hala_stats_cmp_double);
    int lo_idx = (int)(0.025 * n_boot);
    int hi_idx = (int)(0.975 * n_boot);
    if (hi_idx >= n_boot) hi_idx = n_boot - 1;
    *ci_lo = stats[lo_idx];
    *ci_hi = stats[hi_idx];
    free(samples); free(stats);
}

void hala_stats_kde(const double *x, int n, const double *xi,
                     double *density, int ni, double bandwidth) {
    if (bandwidth <= 0.0) {
        /* Silverman's rule */
        double s = hala_stats_std(x, n, 1);
        bandwidth = 1.06 * s * pow((double)n, -0.2);
        if (bandwidth < 1e-30) bandwidth = 1.0;
    }
    double inv_h = 1.0 / bandwidth;
    double norm = 1.0 / ((double)n * bandwidth * sqrt(2.0 * M_PI));
    for (int i = 0; i < ni; i++) {
        double sum = 0.0;
        for (int j = 0; j < n; j++) {
            double z = (xi[i] - x[j]) * inv_h;
            sum += exp(-0.5 * z * z);
        }
        density[i] = sum * norm;
    }
}

void hala_stats_adv_run_tests(void) {
    printf("=== hala_stats_advanced tests ===\n");

    /* Normal PDF/CDF */
    double pdf = hala_stats_normal_pdf(0.0, 0.0, 1.0);
    printf("  normal_pdf(0,0,1) = %.6f (expect ~0.3989)\n", pdf);

    double cdf = hala_stats_normal_cdf(0.0, 0.0, 1.0);
    printf("  normal_cdf(0,0,1) = %.6f (expect 0.5)\n", cdf);

    /* Linear regression */
    double rx[] = {1, 2, 3, 4, 5};
    double ry[] = {2.1, 3.9, 6.1, 7.9, 10.1};
    double slope, intercept, r2;
    hala_stats_linear_regression(rx, ry, 5, &slope, &intercept, &r2);
    printf("  linreg: slope=%.3f intercept=%.3f r2=%.4f\n", slope, intercept, r2);

    /* T-test */
    double tx[] = {5.1, 4.9, 5.0, 5.2, 4.8};
    double t = hala_stats_ttest_1sample(tx, 5, 5.0);
    printf("  ttest_1sample: t=%.4f\n", t);

    printf("=== hala_stats_advanced tests done ===\n");
}
