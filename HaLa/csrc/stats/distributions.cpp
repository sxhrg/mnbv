/**
 * distributions.cpp - Probability distributions (PDF, CDF, sampling)
 */
#define HALA_BUILDING
#include "hala_stats.h"
#include "hala_special.h"
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ── Normal distribution ────────────────────────────────────────── */
double hala_norm_pdf(double x, double mu, double sigma) {
    double z = (x - mu) / sigma;
    return exp(-0.5 * z * z) / (sigma * sqrt(2.0 * M_PI));
}

double hala_norm_cdf(double x, double mu, double sigma) {
    double z = (x - mu) / (sigma * sqrt(2.0));
    return 0.5 * (1.0 + hala_erf(z));
}

double hala_norm_ppf(double p, double mu, double sigma) {
    /* Inverse CDF via erfinv */
    return mu + sigma * sqrt(2.0) * hala_erfinv(2.0 * p - 1.0);
}

double hala_norm_rvs(double mu, double sigma) {
    /* Box-Muller transform */
    static int has_spare = 0;
    static double spare;
    if (has_spare) { has_spare = 0; return mu + sigma * spare; }

    double u, v, s;
    do {
        u = (double)rand() / RAND_MAX * 2.0 - 1.0;
        v = (double)rand() / RAND_MAX * 2.0 - 1.0;
        s = u * u + v * v;
    } while (s >= 1.0 || s == 0.0);

    double mul = sqrt(-2.0 * log(s) / s);
    spare = v * mul;
    has_spare = 1;
    return mu + sigma * u * mul;
}

/* ── Student's t distribution ───────────────────────────────────── */
double hala_t_pdf(double x, double df) {
    double c = hala_gamma((df + 1.0) / 2.0) / (sqrt(df * M_PI) * hala_gamma(df / 2.0));
    return c * pow(1.0 + x * x / df, -(df + 1.0) / 2.0);
}

double hala_t_cdf(double x, double df) {
    /* Use regularized incomplete beta function */
    double t2 = x * x;
    double p = 0.5 * hala_betainc(df / 2.0, 0.5, df / (df + t2));
    return x >= 0 ? 1.0 - p : p;
}

/* ── Chi-squared distribution ───────────────────────────────────── */
double hala_chi2_pdf(double x, double df) {
    if (x < 0) return 0.0;
    double k2 = df / 2.0;
    return pow(x, k2 - 1.0) * exp(-x / 2.0) / (pow(2.0, k2) * hala_gamma(k2));
}

double hala_chi2_cdf(double x, double df) {
    if (x < 0) return 0.0;
    return hala_gammainc(df / 2.0, x / 2.0);
}

/* ── F distribution ─────────────────────────────────────────────── */
double hala_f_pdf(double x, double df1, double df2) {
    if (x < 0) return 0.0;
    double a = df1 / 2.0, b = df2 / 2.0;
    return pow(df1 / df2, a) * pow(x, a - 1.0) /
           (hala_beta(a, b) * pow(1.0 + df1 * x / df2, a + b));
}

double hala_f_cdf(double x, double df1, double df2) {
    if (x < 0) return 0.0;
    return hala_betainc(df1 / 2.0, df2 / 2.0, df1 * x / (df1 * x + df2));
}

/* ── Gamma distribution ─────────────────────────────────────────── */
double hala_gamma_pdf(double x, double a, double scale) {
    if (x < 0) return 0.0;
    double b = 1.0 / scale;
    return pow(b, a) * pow(x, a - 1.0) * exp(-b * x) / hala_gamma(a);
}

double hala_gamma_cdf(double x, double a, double scale) {
    if (x < 0) return 0.0;
    return hala_gammainc(a, x / scale);
}

/* ── Beta distribution ──────────────────────────────────────────── */
double hala_beta_pdf(double x, double a, double b) {
    if (x < 0 || x > 1) return 0.0;
    return pow(x, a - 1.0) * pow(1.0 - x, b - 1.0) / hala_beta(a, b);
}

double hala_beta_cdf(double x, double a, double b) {
    if (x <= 0) return 0.0;
    if (x >= 1) return 1.0;
    return hala_betainc(a, b, x);
}

/* ── Exponential distribution ───────────────────────────────────── */
double hala_exp_pdf(double x, double lambda) {
    if (x < 0) return 0.0;
    return lambda * exp(-lambda * x);
}

double hala_exp_cdf(double x, double lambda) {
    if (x < 0) return 0.0;
    return 1.0 - exp(-lambda * x);
}

/* ── Descriptive statistics ─────────────────────────────────────── */
double hala_median(const hala_array_t* x) {
    if (!x || x->size == 0) return 0.0;
    hala_array_t* sorted = hala_sort(x, 0);
    if (!sorted) return 0.0;
    double result;
    int64_t n = sorted->size;
    if (n % 2 == 1) {
        result = hala_array_get_f64(sorted, n / 2);
    } else {
        result = (hala_array_get_f64(sorted, n/2 - 1) + hala_array_get_f64(sorted, n/2)) / 2.0;
    }
    hala_array_decref(sorted);
    return result;
}

double hala_percentile(const hala_array_t* x, double q) {
    if (!x || x->size == 0) return 0.0;
    hala_array_t* sorted = hala_sort(x, 0);
    if (!sorted) return 0.0;
    double idx = q / 100.0 * (sorted->size - 1);
    int64_t lo = (int64_t)floor(idx);
    int64_t hi = lo + 1;
    if (hi >= sorted->size) hi = sorted->size - 1;
    double frac = idx - lo;
    double result = (1.0 - frac) * hala_array_get_f64(sorted, lo) + frac * hala_array_get_f64(sorted, hi);
    hala_array_decref(sorted);
    return result;
}

double hala_skewness(const hala_array_t* x) {
    if (!x || x->size < 3) return 0.0;
    double mean = hala_mean_all(x);
    double m2 = 0, m3 = 0;
    for (int64_t i = 0; i < x->size; i++) {
        double d = hala_array_get_f64(x, i) - mean;
        m2 += d * d;
        m3 += d * d * d;
    }
    double n = (double)x->size;
    m2 /= n; m3 /= n;
    double s = sqrt(m2);
    return (s > 1e-30) ? m3 / (s * s * s) : 0.0;
}

double hala_kurtosis(const hala_array_t* x) {
    if (!x || x->size < 4) return 0.0;
    double mean = hala_mean_all(x);
    double m2 = 0, m4 = 0;
    for (int64_t i = 0; i < x->size; i++) {
        double d = hala_array_get_f64(x, i) - mean;
        double d2 = d * d;
        m2 += d2;
        m4 += d2 * d2;
    }
    double n = (double)x->size;
    m2 /= n; m4 /= n;
    return (m2 > 1e-30) ? m4 / (m2 * m2) - 3.0 : 0.0;
}

hala_array_t* hala_cov(const hala_array_t* X) {
    if (!X || X->ndim != 2) return NULL;
    int64_t n = X->shape[0], p = X->shape[1];

    int64_t shape[] = {p, p};
    hala_array_t* C = hala_array_zeros(2, shape, HALA_F64);
    if (!C) return NULL;

    /* Compute means */
    std::vector<double> means(p, 0.0);
    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j < p; j++)
            means[j] += hala_array_get_f64(X, i * p + j);
    for (int64_t j = 0; j < p; j++) means[j] /= n;

    /* Covariance */
    for (int64_t j = 0; j < p; j++) {
        for (int64_t k = j; k < p; k++) {
            double s = 0.0;
            for (int64_t i = 0; i < n; i++) {
                double dj = hala_array_get_f64(X, i*p+j) - means[j];
                double dk = hala_array_get_f64(X, i*p+k) - means[k];
                s += dj * dk;
            }
            s /= (double)(n - 1);
            hala_array_set_f64(C, j*p+k, s);
            hala_array_set_f64(C, k*p+j, s);
        }
    }
    return C;
}

hala_array_t* hala_corrcoef(const hala_array_t* X) {
    hala_array_t* C = hala_cov(X);
    if (!C) return NULL;
    int64_t p = C->shape[0];
    std::vector<double> diagonal((size_t)p, 0.0);

    for (int64_t i = 0; i < p; i++)
        diagonal[(size_t)i] = hala_array_get_f64(C, i * p + i);

    /* Normalize: corr[i,j] = cov[i,j] / sqrt(cov[i,i]*cov[j,j]) */
    for (int64_t i = 0; i < p; i++) {
        for (int64_t j = 0; j < p; j++) {
            double cii = diagonal[(size_t)i];
            double cjj = diagonal[(size_t)j];
            double cij = hala_array_get_f64(C, i * p + j);
            double d = sqrt(cii * cjj);
            hala_array_set_f64(C, i * p + j, d > 1e-30 ? cij / d : 0.0);
        }
    }
    return C;
}

} /* extern "C" */
