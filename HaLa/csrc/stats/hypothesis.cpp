/**
 * hypothesis.cpp - Statistical hypothesis tests
 */
#define HALA_BUILDING
#include "hala_stats.h"
#include "hala_special.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

hala_test_result_t hala_ttest_1samp(const hala_array_t* x, double popmean) {
    hala_test_result_t res = {0, 1.0};
    if (!x || x->size < 2) return res;

    double n = (double)x->size;
    double mean = hala_mean_all(x);
    double var = 0.0;
    for (int64_t i = 0; i < x->size; i++) {
        double d = hala_array_get_f64(x, i) - mean;
        var += d * d;
    }
    var /= (n - 1.0);
    double se = sqrt(var / n);
    if (se < 1e-30) return res;

    res.statistic = (mean - popmean) / se;
    double df = n - 1.0;
    /* Two-tailed p-value from t-distribution */
    res.pvalue = 2.0 * (1.0 - hala_t_cdf(fabs(res.statistic), df));
    return res;
}

hala_test_result_t hala_ttest_ind(const hala_array_t* x, const hala_array_t* y) {
    hala_test_result_t res = {0, 1.0};
    if (!x || !y || x->size < 2 || y->size < 2) return res;

    double nx = (double)x->size, ny = (double)y->size;
    double mx = hala_mean_all(x), my = hala_mean_all(y);

    double vx = 0.0, vy = 0.0;
    for (int64_t i = 0; i < x->size; i++) {
        double d = hala_array_get_f64(x, i) - mx; vx += d * d;
    }
    for (int64_t i = 0; i < y->size; i++) {
        double d = hala_array_get_f64(y, i) - my; vy += d * d;
    }
    vx /= (nx - 1.0);
    vy /= (ny - 1.0);

    double se = sqrt(vx / nx + vy / ny);
    if (se < 1e-30) return res;

    res.statistic = (mx - my) / se;

    /* Welch-Satterthwaite degrees of freedom */
    double num = (vx/nx + vy/ny) * (vx/nx + vy/ny);
    double den = (vx/nx)*(vx/nx)/(nx-1) + (vy/ny)*(vy/ny)/(ny-1);
    double df = num / den;

    res.pvalue = 2.0 * (1.0 - hala_t_cdf(fabs(res.statistic), df));
    return res;
}

hala_test_result_t hala_chi2_test(const hala_array_t* observed, const hala_array_t* expected) {
    hala_test_result_t res = {0, 1.0};
    if (!observed || !expected || observed->size != expected->size) return res;

    double chi2 = 0.0;
    for (int64_t i = 0; i < observed->size; i++) {
        double o = hala_array_get_f64(observed, i);
        double e = hala_array_get_f64(expected, i);
        if (e > 1e-30) {
            double d = o - e;
            chi2 += d * d / e;
        }
    }
    res.statistic = chi2;
    double df = (double)(observed->size - 1);
    res.pvalue = 1.0 - hala_chi2_cdf(chi2, df);
    return res;
}

hala_test_result_t hala_ks_test(const hala_array_t* x) {
    /* One-sample KS test against standard normal */
    hala_test_result_t res = {0, 1.0};
    if (!x || x->size < 1) return res;

    hala_array_t* sorted = hala_sort(x, 0);
    if (!sorted) return res;

    int64_t n = sorted->size;
    double D = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double xi = hala_array_get_f64(sorted, i);
        double Fn = (double)(i + 1) / (double)n;
        double Fn_prev = (double)i / (double)n;
        double cdf = hala_norm_cdf(xi, 0.0, 1.0);
        double d1 = fabs(Fn - cdf);
        double d2 = fabs(Fn_prev - cdf);
        double d = d1 > d2 ? d1 : d2;
        if (d > D) D = d;
    }
    hala_array_decref(sorted);

    res.statistic = D;
    /* Approximate p-value (Kolmogorov distribution) */
    double sqn = sqrt((double)n);
    double z = (sqn + 0.12 + 0.11 / sqn) * D;
    /* Asymptotic formula */
    double p = 2.0 * exp(-2.0 * z * z);
    if (p > 1.0) p = 1.0;
    if (p < 0.0) p = 0.0;
    res.pvalue = p;
    return res;
}

} /* extern "C" */
