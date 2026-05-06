/**
 * robust.cpp - Robust statistics, outlier detection, normality tests
 * Topic 01: Descriptive Statistics and Robust Statistics
 */
#define HALA_BUILDING
#include "hala_stats.h"
#include "hala_descriptive_stats.h"
#include "hala_memory.h"
#include "hala_special.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include <numeric>
#include <cfloat>
#include <random>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* helper: array to vector */
static std::vector<double> to_vec_r(const hala_array_t* x) {
    std::vector<double> v((size_t)x->size);
    for (int64_t i = 0; i < x->size; i++)
        v[(size_t)i] = hala_array_get_f64(x, i);
    return v;
}

/* helper: median of vector (modifies input) */
static double vec_median(std::vector<double>& v) {
    if (v.empty()) return NAN;
    size_t n = v.size();
    std::nth_element(v.begin(), v.begin() + (long)(n / 2), v.end());
    double med = v[n / 2];
    if (n % 2 == 0) {
        double lo = *std::max_element(v.begin(), v.begin() + (long)(n / 2));
        med = (lo + med) / 2.0;
    }
    return med;
}

/* helper: median of const vector (copies) */
static double vec_median_copy(const std::vector<double>& v) {
    std::vector<double> tmp = v;
    return vec_median(tmp);
}

/* helper: inverse t-distribution CDF via bisection */
static double t_ppf(double p, double df) {
    if (p <= 0.0) return -1e30;
    if (p >= 1.0) return 1e30;
    double lo = -1000.0, hi = 1000.0;
    for (int iter = 0; iter < 200; iter++) {
        double mid = (lo + hi) / 2.0;
        double cdf_val = hala_t_cdf(mid, df);
        if (cdf_val < p) lo = mid;
        else hi = mid;
    }
    return (lo + hi) / 2.0;
}

/* helper: KS p-value using the same piecewise approximation as the frozen
 * Python result-object surface */
static double ks_estimated_normal_pvalue(double statistic, int64_t n) {
    if (!(statistic == statistic) || n <= 0) return NAN;
    double sqrt_n = std::sqrt((double)n);
    double denom = (sqrt_n > 1.0) ? sqrt_n : 1.0;
    double lambda = (sqrt_n + 0.12 + 0.11 / denom) * statistic;
    if (lambda < 0.27) return 1.0;

    double p;
    if (lambda < 1.0) {
        double q = std::exp(-1.233701 / (lambda * lambda));
        p = 1.0 - 2.506628 / lambda * (q - std::pow(q, 9.0) + std::pow(q, 25.0));
    } else {
        double q = std::exp(-2.0 * lambda * lambda);
        p = 2.0 * (q - std::pow(q, 4.0) + std::pow(q, 9.0));
    }
    if (p < 0.0) p = 0.0;
    if (p > 1.0) p = 1.0;
    return p;
}

/* helper: KS test against a normal distribution with estimated mean/std */
static hala_test_result_t ks_test_estimated_normal(const hala_array_t* x) {
    hala_test_result_t result = {NAN, NAN};
    if (!x || x->size == 0) return result;

    int64_t n = x->size;
    std::vector<double> ordered = to_vec_r(x);
    double mean = std::accumulate(ordered.begin(), ordered.end(), 0.0) / (double)n;

    if (n == 1) {
        result.statistic = 0.0;
        result.pvalue = 1.0;
        return result;
    }

    double var_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = ordered[(size_t)i] - mean;
        var_sum += d * d;
    }
    double sd = std::sqrt(var_sum / (double)(n - 1));
    if (sd < 1e-300) {
        result.statistic = 0.0;
        result.pvalue = 1.0;
        return result;
    }

    std::sort(ordered.begin(), ordered.end());

    double d_plus = 0.0;
    double d_minus = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double empirical = (double)(i + 1) / (double)n;
        double empirical_prev = (double)i / (double)n;
        double theoretical = hala_norm_cdf(ordered[(size_t)i], mean, sd);
        double local_plus = empirical - theoretical;
        double local_minus = theoretical - empirical_prev;
        if (local_plus > d_plus) d_plus = local_plus;
        if (local_minus > d_minus) d_minus = local_minus;
    }

    result.statistic = (d_plus > d_minus) ? d_plus : d_minus;
    result.pvalue = ks_estimated_normal_pvalue(result.statistic, n);
    return result;
}

/* ===================================================================
 * 1. hala_mad - Median Absolute Deviation
 * =================================================================== */
extern "C" {

double hala_mad(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;

    double med = hala_median(x);
    if (std::isnan(med)) return NAN;

    std::vector<double> abs_dev((size_t)n);
    for (int64_t i = 0; i < n; i++)
        abs_dev[(size_t)i] = std::fabs(hala_array_get_f64(x, i) - med);

    return vec_median(abs_dev);
}

/* ===================================================================
 * 2. hala_biweight_midvariance - Tukey's biweight midvariance
 * =================================================================== */
double hala_biweight_midvariance(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;

    double med = hala_median(x);
    double mad_val = hala_mad(x);
    if (std::isnan(med) || std::isnan(mad_val)) return NAN;
    if (mad_val < 1e-300) return 0.0;

    const double c = 9.0;
    double numerator = 0.0;
    double denominator = 0.0;

    for (int64_t i = 0; i < n; i++) {
        double xi = hala_array_get_f64(x, i);
        double u = (xi - med) / (c * mad_val);
        double u2 = u * u;
        if (std::fabs(u) < 1.0) {
            double diff = xi - med;
            double one_minus_u2 = 1.0 - u2;
            double om4 = one_minus_u2 * one_minus_u2;
            om4 = om4 * om4;
            numerator += diff * diff * om4;
            denominator += one_minus_u2 * (1.0 - 5.0 * u2);
        }
    }

    if (std::fabs(denominator) < 1e-300) return 0.0;
    return (double)n * numerator / (denominator * denominator);
}

/* ===================================================================
 * 3. hala_qn_scale - Rousseeuw & Croux Qn estimator
 * =================================================================== */
double hala_qn_scale(const hala_array_t* x) {
    if (!x || x->size < 2) return NAN;
    int64_t n = x->size;

    static const double cn_small[] = {
        0.0, 0.0, 0.0, 0.743, 1.851, 0.954, 1.351, 0.993, 1.198, 1.005
    };

    std::vector<double> v = to_vec_r(x);

    int64_t h = n / 2 + 1;
    int64_t k = h * (h - 1) / 2;

    double qn_raw;

    if (n <= 5000) {
        int64_t npairs = n * (n - 1) / 2;
        std::vector<double> diffs;
        diffs.reserve((size_t)npairs);
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = i + 1; j < n; j++)
                diffs.push_back(std::fabs(v[(size_t)i] - v[(size_t)j]));

        int64_t idx = k - 1;
        if (idx < 0) idx = 0;
        if (idx >= (int64_t)diffs.size()) idx = (int64_t)diffs.size() - 1;
        std::nth_element(diffs.begin(), diffs.begin() + idx, diffs.end());
        qn_raw = diffs[(size_t)idx];
    } else {
        std::mt19937_64 rng(42);
        int64_t max_pairs = 5000LL * 4999LL / 2LL;
        std::vector<double> diffs;
        diffs.reserve((size_t)max_pairs);
        std::uniform_int_distribution<int64_t> dist(0, n - 1);
        for (int64_t p = 0; p < max_pairs; p++) {
            int64_t i = dist(rng);
            int64_t j = dist(rng);
            while (j == i) j = dist(rng);
            diffs.push_back(std::fabs(v[(size_t)i] - v[(size_t)j]));
        }
        double total_pairs = (double)n * (double)(n - 1) / 2.0;
        int64_t k_sub = (int64_t)((double)k / total_pairs * (double)diffs.size());
        if (k_sub < 1) k_sub = 1;
        if (k_sub > (int64_t)diffs.size()) k_sub = (int64_t)diffs.size();
        int64_t idx = k_sub - 1;
        std::nth_element(diffs.begin(), diffs.begin() + idx, diffs.end());
        qn_raw = diffs[(size_t)idx];
    }

    qn_raw *= 2.2219;

    double cn;
    if (n <= 9) {
        cn = cn_small[(size_t)n];
        if (cn < 1e-300) cn = 1.0;
    } else {
        if (n % 2 == 1)
            cn = 1.0;
        else
            cn = 1.0 / (1.0 - 0.76 / (double)n + 0.28 / ((double)n * (double)n));
    }

    return qn_raw * cn;
}

/* ===================================================================
 * 4. hala_sn_scale - Rousseeuw & Croux Sn estimator
 * =================================================================== */
double hala_sn_scale(const hala_array_t* x) {
    if (!x || x->size < 2) return NAN;
    int64_t n = x->size;

    static const double cn_small[] = {
        0.0, 0.0, 0.743, 1.851, 0.954, 1.351, 0.993, 1.198, 1.005, 0.994
    };

    std::vector<double> v = to_vec_r(x);
    std::vector<double> hi_med((size_t)n);

    if (n <= 5000) {
        for (int64_t i = 0; i < n; i++) {
            std::vector<double> diffs((size_t)n);
            for (int64_t j = 0; j < n; j++)
                diffs[(size_t)j] = std::fabs(v[(size_t)i] - v[(size_t)j]);
            hi_med[(size_t)i] = vec_median(diffs);
        }
    } else {
        std::mt19937_64 rng(42);
        std::uniform_int_distribution<int64_t> dist(0, n - 1);
        for (int64_t i = 0; i < n; i++) {
            std::vector<double> diffs(5000);
            for (int s = 0; s < 5000; s++) {
                int64_t j = dist(rng);
                diffs[(size_t)s] = std::fabs(v[(size_t)i] - v[(size_t)j]);
            }
            hi_med[(size_t)i] = vec_median(diffs);
        }
    }

    double sn_raw = 1.1926 * vec_median(hi_med);

    double cn;
    if (n >= 2 && n <= 9) {
        cn = cn_small[(size_t)(n - 1)];
        if (cn < 1e-300) cn = 1.0;
    } else if (n >= 10) {
        if (n % 2 == 1)
            cn = 1.0;
        else
            cn = 1.0 / (1.0 - 0.76 / (double)n + 0.28 / ((double)n * (double)n));
    } else {
        cn = 1.0;
    }

    return sn_raw * cn;
}

/* ===================================================================
 * 5. hala_huber_m_estimate - Huber M-estimator (IRLS)
 * =================================================================== */
hala_huber_result_t hala_huber_m_estimate(const hala_array_t* x, double k) {
    hala_huber_result_t result = {NAN, NAN};
    if (!x || x->size == 0) return result;
    int64_t n = x->size;

    if (k <= 0.0) k = 1.345;

    double location = hala_median(x);
    double mad_val = hala_mad(x);
    double scale = 1.4826 * mad_val;

    if (scale < 1e-300) {
        result.location = location;
        result.scale = 0.0;
        return result;
    }

    for (int iter = 0; iter < 100; iter++) {
        double w_sum = 0.0;
        double wx_sum = 0.0;

        for (int64_t i = 0; i < n; i++) {
            double xi = hala_array_get_f64(x, i);
            double r = (xi - location) / scale;
            double w;
            if (std::fabs(r) <= k)
                w = 1.0;
            else
                w = k / std::fabs(r);
            w_sum += w;
            wx_sum += w * xi;
        }

        if (w_sum < 1e-300) break;

        double location_new = wx_sum / w_sum;
        if (std::fabs(location_new - location) < 1e-8 * scale) {
            location = location_new;
            break;
        }
        location = location_new;
    }

    result.location = location;
    result.scale = scale;
    return result;
}

/* ===================================================================
 * 6. hala_hodges_lehmann - Hodges-Lehmann estimator
 * =================================================================== */
double hala_hodges_lehmann(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;

    std::vector<double> v = to_vec_r(x);

    if (n <= 3000) {
        /* Exact: all n*(n+1)/2 Walsh averages */
        int64_t total = n * (n + 1) / 2;
        std::vector<double> walsh;
        walsh.reserve((size_t)total);
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = i; j < n; j++)
                walsh.push_back((v[(size_t)i] + v[(size_t)j]) / 2.0);
        return vec_median(walsh);
    } else {
        /* Random subsampling for large n */
        std::mt19937_64 rng(42);
        std::uniform_int_distribution<int64_t> dist(0, n - 1);
        int64_t nsamp = 5000000;
        std::vector<double> walsh((size_t)nsamp);
        for (int64_t s = 0; s < nsamp; s++) {
            int64_t i = dist(rng);
            int64_t j = dist(rng);
            if (j < i) std::swap(i, j);
            walsh[(size_t)s] = (v[(size_t)i] + v[(size_t)j]) / 2.0;
        }
        return vec_median(walsh);
    }
}

/* ===================================================================
 * 7. hala_tau_scale - Tau scale estimator
 * =================================================================== */
double hala_tau_scale(const hala_array_t* x) {
    if (!x || x->size == 0) return NAN;
    int64_t n = x->size;

    double s0 = hala_mad(x);
    double med = hala_median(x);
    if (std::isnan(s0) || std::isnan(med)) return NAN;
    if (s0 < 1e-300) return 0.0;

    const double c1 = 4.5;
    const double c2 = 3.0;

    /* Step 1: biweight weights for location */
    double w1_sum = 0.0;
    double w1x_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double xi = hala_array_get_f64(x, i);
        double t = (xi - med) / (c1 * s0);
        if (std::fabs(t) < 1.0) {
            double one_minus_t2 = 1.0 - t * t;
            double w1 = one_minus_t2 * one_minus_t2;
            w1_sum += w1;
            w1x_sum += w1 * xi;
        }
    }

    double mu;
    if (w1_sum < 1e-300)
        mu = med;
    else
        mu = w1x_sum / w1_sum;

    /* Step 2: Huber rho for scale */
    double rho_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double xi = hala_array_get_f64(x, i);
        double u = (xi - mu) / s0;
        double rho = u * u;
        if (rho > c2 * c2)
            rho = c2 * c2;
        rho_sum += rho;
    }

    double tau2 = s0 * s0 / (double)n * rho_sum;
    return std::sqrt(tau2);
}

/* ===================================================================
 * 8. hala_robust_metrics_compute - All robust metrics
 * =================================================================== */
hala_robust_metrics_t hala_robust_metrics_compute(const hala_array_t* x) {
    hala_robust_metrics_t m;
    std::memset(&m, 0, sizeof(m));

    if (!x || x->size == 0) {
        m.median = NAN; m.mad = NAN; m.biweight_midvar = NAN;
        m.qn_scale = NAN; m.sn_scale = NAN;
        m.huber_location = NAN; m.huber_scale = NAN;
        m.trimmed_mean_10 = NAN; m.trimmed_mean_20 = NAN;
        m.winsorized_var = NAN; m.hodges_lehmann = NAN;
        m.tau_scale = NAN;
        return m;
    }

    m.median = hala_median(x);
    m.mad = hala_mad(x);
    m.biweight_midvar = hala_biweight_midvariance(x);
    m.qn_scale = hala_qn_scale(x);
    m.sn_scale = hala_sn_scale(x);

    hala_huber_result_t huber = hala_huber_m_estimate(x, 1.345);
    m.huber_location = huber.location;
    m.huber_scale = huber.scale;

    m.trimmed_mean_10 = hala_trimmed_mean(x, 0.1);
    m.trimmed_mean_20 = hala_trimmed_mean(x, 0.2);

    /* Winsorized variance (20%): winsorize then compute variance */
    {
        int64_t n = x->size;
        std::vector<double> v = to_vec_r(x);
        std::sort(v.begin(), v.end());
        int64_t cut = (int64_t)std::floor(0.2 * n);
        double lo_val = v[(size_t)cut];
        double hi_val = v[(size_t)(n - 1 - cut)];

        /* Winsorize */
        std::vector<double> w((size_t)n);
        for (int64_t i = 0; i < n; i++) {
            if (v[(size_t)i] < lo_val) w[(size_t)i] = lo_val;
            else if (v[(size_t)i] > hi_val) w[(size_t)i] = hi_val;
            else w[(size_t)i] = v[(size_t)i];
        }

        /* Compute variance of winsorized data */
        double wm = 0.0;
        for (int64_t i = 0; i < n; i++) wm += w[(size_t)i];
        wm /= (double)n;
        double wvar = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double d = w[(size_t)i] - wm;
            wvar += d * d;
        }
        m.winsorized_var = (n > 1) ? wvar / (double)(n - 1) : 0.0;
    }

    m.hodges_lehmann = hala_hodges_lehmann(x);
    m.tau_scale = hala_tau_scale(x);

    return m;
}

/* ===================================================================
 * 9. hala_outlier_detect_iqr - IQR fence method
 * =================================================================== */
hala_outlier_record_t hala_outlier_detect_iqr(const hala_array_t* x, double k) {
    hala_outlier_record_t r;
    std::memset(&r, 0, sizeof(r));
    r.method = 0;

    if (!x || x->size == 0) return r;
    int64_t n = x->size;

    double q1 = hala_percentile(x, 25.0);
    double q3 = hala_percentile(x, 75.0);
    double iqr = q3 - q1;
    double lower = q1 - k * iqr;
    double upper = q3 + k * iqr;
    r.lower_fence = lower;
    r.upper_fence = upper;

    /* First pass: count outliers */
    int64_t cnt = 0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        if (v < lower || v > upper) cnt++;
    }

    if (cnt == 0) return r;

    r.indices = (int64_t*)hala_alloc((size_t)cnt * sizeof(int64_t));
    r.values  = (double*)hala_alloc((size_t)cnt * sizeof(double));
    r.scores  = (double*)hala_alloc((size_t)cnt * sizeof(double));
    if (!r.indices || !r.values || !r.scores) {
        hala_free(r.indices); hala_free(r.values); hala_free(r.scores);
        r.indices = NULL; r.values = NULL; r.scores = NULL;
        return r;
    }

    /* Compute mean and std for z-score */
    double mean = hala_mean_all(x);
    double var_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = hala_array_get_f64(x, i) - mean;
        var_sum += d * d;
    }
    double sd = (n > 1) ? std::sqrt(var_sum / (double)(n - 1)) : 0.0;

    int64_t idx = 0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        if (v < lower || v > upper) {
            r.indices[idx] = i;
            r.values[idx] = v;
            r.scores[idx] = (sd > 1e-300) ? (v - mean) / sd : 0.0;
            idx++;
        }
    }
    r.count = cnt;
    return r;
}

/* ===================================================================
 * 10. hala_outlier_detect_zscore - Z-score method
 * =================================================================== */
hala_outlier_record_t hala_outlier_detect_zscore(const hala_array_t* x, double threshold) {
    hala_outlier_record_t r;
    std::memset(&r, 0, sizeof(r));
    r.method = 1;

    if (!x || x->size == 0) return r;
    int64_t n = x->size;

    double mean = hala_mean_all(x);
    double var_sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = hala_array_get_f64(x, i) - mean;
        var_sum += d * d;
    }
    double sd = (n > 1) ? std::sqrt(var_sum / (double)(n - 1)) : 0.0;

    r.lower_fence = mean - threshold * sd;
    r.upper_fence = mean + threshold * sd;

    if (sd < 1e-300) return r;

    /* Count outliers */
    int64_t cnt = 0;
    for (int64_t i = 0; i < n; i++) {
        double z = (hala_array_get_f64(x, i) - mean) / sd;
        if (std::fabs(z) > threshold) cnt++;
    }

    if (cnt == 0) return r;

    r.indices = (int64_t*)hala_alloc((size_t)cnt * sizeof(int64_t));
    r.values  = (double*)hala_alloc((size_t)cnt * sizeof(double));
    r.scores  = (double*)hala_alloc((size_t)cnt * sizeof(double));
    if (!r.indices || !r.values || !r.scores) {
        hala_free(r.indices); hala_free(r.values); hala_free(r.scores);
        r.indices = NULL; r.values = NULL; r.scores = NULL;
        return r;
    }

    int64_t idx = 0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        double z = (v - mean) / sd;
        if (std::fabs(z) > threshold) {
            r.indices[idx] = i;
            r.values[idx] = v;
            r.scores[idx] = z;
            idx++;
        }
    }
    r.count = cnt;
    return r;
}

/* ===================================================================
 * 11. hala_outlier_detect_modified_zscore - Modified Z-score (MAD)
 * =================================================================== */
hala_outlier_record_t hala_outlier_detect_modified_zscore(
    const hala_array_t* x, double threshold)
{
    hala_outlier_record_t r;
    std::memset(&r, 0, sizeof(r));
    r.method = 2;

    if (!x || x->size == 0) return r;
    int64_t n = x->size;

    double med = hala_median(x);
    double mad_val = hala_mad(x);

    if (std::isnan(med) || std::isnan(mad_val) || mad_val < 1e-300) {
        r.lower_fence = med;
        r.upper_fence = med;
        return r;
    }

    /* Modified z-score: M_i = 0.6745 * (x_i - med) / mad */
    r.lower_fence = med - threshold * mad_val / 0.6745;
    r.upper_fence = med + threshold * mad_val / 0.6745;

    /* Count outliers */
    int64_t cnt = 0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        double m_score = 0.6745 * (v - med) / mad_val;
        if (std::fabs(m_score) > threshold) cnt++;
    }

    if (cnt == 0) return r;

    r.indices = (int64_t*)hala_alloc((size_t)cnt * sizeof(int64_t));
    r.values  = (double*)hala_alloc((size_t)cnt * sizeof(double));
    r.scores  = (double*)hala_alloc((size_t)cnt * sizeof(double));
    if (!r.indices || !r.values || !r.scores) {
        hala_free(r.indices); hala_free(r.values); hala_free(r.scores);
        r.indices = NULL; r.values = NULL; r.scores = NULL;
        return r;
    }

    int64_t idx = 0;
    for (int64_t i = 0; i < n; i++) {
        double v = hala_array_get_f64(x, i);
        double m_score = 0.6745 * (v - med) / mad_val;
        if (std::fabs(m_score) > threshold) {
            r.indices[idx] = i;
            r.values[idx] = v;
            r.scores[idx] = m_score;
            idx++;
        }
    }
    r.count = cnt;
    return r;
}

/* ===================================================================
 * 12. hala_outlier_detect_grubbs - Grubbs test (iterative)
 * =================================================================== */
hala_outlier_record_t hala_outlier_detect_grubbs(const hala_array_t* x, double alpha) {
    hala_outlier_record_t r;
    std::memset(&r, 0, sizeof(r));
    r.method = 3;

    if (!x || x->size < 3) return r;

    /* Work with a mutable copy */
    std::vector<double> data = to_vec_r(x);
    std::vector<int64_t> orig_indices(data.size());
    for (size_t i = 0; i < data.size(); i++)
        orig_indices[i] = (int64_t)i;

    /* Collect outliers */
    std::vector<int64_t> out_indices;
    std::vector<double> out_values;
    std::vector<double> out_scores;

    while (data.size() >= 3) {
        int64_t nn = (int64_t)data.size();

        /* Compute mean and std */
        double mean = 0.0;
        for (size_t i = 0; i < data.size(); i++) mean += data[i];
        mean /= (double)nn;

        double ss = 0.0;
        for (size_t i = 0; i < data.size(); i++) {
            double d = data[i] - mean;
            ss += d * d;
        }
        double sd = std::sqrt(ss / (double)(nn - 1));
        if (sd < 1e-300) break;

        /* Find max |x_i - mean| */
        double max_dev = 0.0;
        size_t max_idx = 0;
        for (size_t i = 0; i < data.size(); i++) {
            double dev = std::fabs(data[i] - mean);
            if (dev > max_dev) {
                max_dev = dev;
                max_idx = i;
            }
        }

        double G = max_dev / sd;

        /* Critical value: t_crit at alpha/(2*n), df = n-2 */
        double p = alpha / (2.0 * (double)nn);
        double t_crit = t_ppf(1.0 - p, (double)(nn - 2));
        double G_crit = ((double)(nn - 1) / std::sqrt((double)nn)) *
                        std::sqrt(t_crit * t_crit /
                                  ((double)(nn - 2) + t_crit * t_crit));

        if (G <= G_crit) break;

        /* This point is an outlier */
        out_indices.push_back(orig_indices[max_idx]);
        out_values.push_back(data[max_idx]);
        out_scores.push_back(G);

        /* Remove from working set */
        data.erase(data.begin() + (long)max_idx);
        orig_indices.erase(orig_indices.begin() + (long)max_idx);
    }

    int64_t cnt = (int64_t)out_indices.size();
    r.count = cnt;
    r.lower_fence = NAN;
    r.upper_fence = NAN;

    if (cnt > 0) {
        r.indices = (int64_t*)hala_alloc((size_t)cnt * sizeof(int64_t));
        r.values  = (double*)hala_alloc((size_t)cnt * sizeof(double));
        r.scores  = (double*)hala_alloc((size_t)cnt * sizeof(double));
        if (!r.indices || !r.values || !r.scores) {
            hala_free(r.indices); hala_free(r.values); hala_free(r.scores);
            r.indices = NULL; r.values = NULL; r.scores = NULL;
            r.count = 0;
            return r;
        }
        for (int64_t i = 0; i < cnt; i++) {
            r.indices[i] = out_indices[(size_t)i];
            r.values[i] = out_values[(size_t)i];
            r.scores[i] = out_scores[(size_t)i];
        }
    }

    return r;
}

/* ===================================================================
 * 13. hala_outlier_record_free
 * =================================================================== */
void hala_outlier_record_free(hala_outlier_record_t* r) {
    if (!r) return;
    hala_free(r->indices);
    hala_free(r->values);
    hala_free(r->scores);
    r->indices = NULL;
    r->values = NULL;
    r->scores = NULL;
    r->count = 0;
}

/* ===================================================================
 * 14. hala_jarque_bera - Jarque-Bera test
 * =================================================================== */
hala_test_result_t hala_jarque_bera(const hala_array_t* x) {
    hala_test_result_t result = {NAN, NAN};
    if (!x || x->size < 3) return result;
    int64_t n = x->size;

    double S = hala_skewness(x);
    double K = hala_kurtosis(x);
    if (std::isnan(S) || std::isnan(K)) return result;

    double JB = ((double)n / 6.0) * (S * S + K * K / 4.0);
    result.statistic = JB;
    result.pvalue = 1.0 - hala_chi2_cdf(JB, 2.0);
    if (result.pvalue < 0.0) result.pvalue = 0.0;
    if (result.pvalue > 1.0) result.pvalue = 1.0;
    return result;
}

/* ===================================================================
 * 15. hala_anderson_darling - Anderson-Darling test
 * =================================================================== */
hala_test_result_t hala_anderson_darling(const hala_array_t* x) {
    hala_test_result_t result = {NAN, NAN};
    if (!x || x->size < 8) return result;
    int64_t n = x->size;

    /* Compute mean and std */
    double mean = hala_mean_all(x);
    std::vector<double> v = to_vec_r(x);
    double ss = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = v[(size_t)i] - mean;
        ss += d * d;
    }
    double sd = std::sqrt(ss / (double)(n - 1));
    if (sd < 1e-300) {
        result.statistic = 0.0;
        result.pvalue = 1.0;
        return result;
    }

    /* Standardize and sort */
    std::vector<double> z((size_t)n);
    for (int64_t i = 0; i < n; i++)
        z[(size_t)i] = (v[(size_t)i] - mean) / sd;
    std::sort(z.begin(), z.end());

    /* A^2 = -n - (1/n) * sum_{i=1}^{n} (2i-1) * [ln(Phi(z_i)) + ln(1 - Phi(z_{n+1-i}))] */
    double A2 = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double phi_zi = hala_norm_cdf(z[(size_t)i], 0.0, 1.0);
        double phi_zni = hala_norm_cdf(z[(size_t)(n - 1 - i)], 0.0, 1.0);

        /* Clamp to avoid log(0) */
        if (phi_zi < 1e-15) phi_zi = 1e-15;
        if (phi_zi > 1.0 - 1e-15) phi_zi = 1.0 - 1e-15;
        if (phi_zni < 1e-15) phi_zni = 1e-15;
        if (phi_zni > 1.0 - 1e-15) phi_zni = 1.0 - 1e-15;

        double coeff = (double)(2 * (i + 1) - 1);
        A2 += coeff * (std::log(phi_zi) + std::log(1.0 - phi_zni));
    }
    A2 = -(double)n - A2 / (double)n;

    /* Stephens correction */
    double A2star = A2 * (1.0 + 0.75 / (double)n + 2.25 / ((double)n * (double)n));

    result.statistic = A2star;

    /* p-value approximation (D'Agostino & Stephens) */
    double p;
    if (A2star >= 0.6)
        p = std::exp(1.2937 - 5.709 * A2star + 0.0186 * A2star * A2star);
    else if (A2star >= 0.34)
        p = std::exp(0.9177 - 4.279 * A2star - 1.38 * A2star * A2star);
    else if (A2star >= 0.2)
        p = 1.0 - std::exp(-8.318 + 42.796 * A2star - 59.938 * A2star * A2star);
    else
        p = 1.0 - std::exp(-13.436 + 101.14 * A2star - 223.73 * A2star * A2star);

    if (p < 0.0) p = 0.0;
    if (p > 1.0) p = 1.0;
    result.pvalue = p;
    return result;
}

/* ===================================================================
 * 16. hala_shapiro_wilk - Shapiro-Wilk test (Royston approximation)
 * =================================================================== */
hala_test_result_t hala_shapiro_wilk(const hala_array_t* x) {
    hala_test_result_t result = {NAN, NAN};
    if (!x || x->size < 3) return result;
    int64_t n = x->size;
    if (n > 5000) n = 5000; /* Recommended limit */

    std::vector<double> v = to_vec_r(x);
    if ((int64_t)v.size() > n) v.resize((size_t)n);
    std::sort(v.begin(), v.end());

    /* Compute mean */
    double mean = 0.0;
    for (int64_t i = 0; i < n; i++) mean += v[(size_t)i];
    mean /= (double)n;

    /* Compute SS = sum((x_i - mean)^2) */
    double SS = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = v[(size_t)i] - mean;
        SS += d * d;
    }
    if (SS < 1e-300) {
        result.statistic = 1.0;
        result.pvalue = 1.0;
        return result;
    }

    /* Compute Blom approximation for expected normal order statistics */
    /* m_i = Phi^{-1}((i - 3/8) / (n + 1/4)) */
    std::vector<double> m((size_t)n);
    double m_norm2 = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double p = ((double)(i + 1) - 0.375) / ((double)n + 0.25);
        m[(size_t)i] = hala_norm_ppf(p, 0.0, 1.0);
        m_norm2 += m[(size_t)i] * m[(size_t)i];
    }

    /* Normalize: a = m / ||m|| */
    double m_norm = std::sqrt(m_norm2);
    if (m_norm < 1e-300) {
        result.statistic = 1.0;
        result.pvalue = 1.0;
        return result;
    }

    std::vector<double> a((size_t)n);
    for (int64_t i = 0; i < n; i++)
        a[(size_t)i] = m[(size_t)i] / m_norm;

    /* W = (sum(a_i * x_(i)))^2 / SS */
    double ax_sum = 0.0;
    for (int64_t i = 0; i < n; i++)
        ax_sum += a[(size_t)i] * v[(size_t)i];

    double W = (ax_sum * ax_sum) / SS;
    if (W > 1.0) W = 1.0;
    result.statistic = W;

    /* p-value via Royston's normal approximation */
    /* For 3 <= n <= 5000 */
    double ln_n = std::log((double)n);

    /* Coefficients for mu and sigma of ln(1-W) */
    /* Royston (1992/1995) approximation */
    double mu, sigma;

    if (n <= 11) {
        /* Small sample: use polynomial in n */
        double nn = (double)n;
        mu = -1.2725 + 1.0521 * nn - 0.26763 * nn * nn + 0.02250 * nn * nn * nn;
        /* Rough sigma approximation for small n */
        sigma = std::exp(0.5440 - 0.39978 * nn + 0.025054 * nn * nn);
        double y = -std::log(1.0 - W);
        double z = (y - mu) / sigma;
        result.pvalue = 1.0 - hala_norm_cdf(z, 0.0, 1.0);
    } else {
        /* Larger sample: Royston's ln(1-W) transformation */
        mu = -1.5861 + (-0.31082) * ln_n + (-0.083751) * ln_n * ln_n + 0.0038915 * ln_n * ln_n * ln_n;
        sigma = std::exp(-0.4803 + (-0.082676) * ln_n + 0.0030302 * ln_n * ln_n);

        double y = std::log(1.0 - W);
        double z = (y - mu) / sigma;
        result.pvalue = 1.0 - hala_norm_cdf(z, 0.0, 1.0);
    }

    if (result.pvalue < 0.0) result.pvalue = 0.0;
    if (result.pvalue > 1.0) result.pvalue = 1.0;
    return result;
}

/* ===================================================================
 * 17. hala_lilliefors - Lilliefors test
 * =================================================================== */
hala_test_result_t hala_lilliefors(const hala_array_t* x) {
    hala_test_result_t result = {NAN, NAN};
    if (!x || x->size < 4) return result;
    int64_t n = x->size;

    /* Compute mean and std */
    double mean = hala_mean_all(x);
    std::vector<double> v = to_vec_r(x);
    double ss = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = v[(size_t)i] - mean;
        ss += d * d;
    }
    double sd = std::sqrt(ss / (double)(n - 1));
    if (sd < 1e-300) {
        result.statistic = 0.0;
        result.pvalue = 1.0;
        return result;
    }

    /* Standardize and sort */
    std::vector<double> z((size_t)n);
    for (int64_t i = 0; i < n; i++)
        z[(size_t)i] = (v[(size_t)i] - mean) / sd;
    std::sort(z.begin(), z.end());

    /* KS statistic: D = max_i |F_n(z_i) - Phi(z_i)| */
    double D = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double Fn = (double)(i + 1) / (double)n;
        double Fn_prev = (double)i / (double)n;
        double Phi = hala_norm_cdf(z[(size_t)i], 0.0, 1.0);

        double d1 = std::fabs(Fn - Phi);
        double d2 = std::fabs(Fn_prev - Phi);
        double d_max = (d1 > d2) ? d1 : d2;
        if (d_max > D) D = d_max;
    }

    result.statistic = D;

    /* Dallal-Wilkinson (1986) p-value approximation */
    double nn = (double)n;
    double Dsqrt = D * std::sqrt(nn);

    /* Check if D is too large for the approximation */
    if (Dsqrt > 2.5) {
        result.pvalue = 0.0;
        return result;
    }

    double p = std::exp(-7.01256 * D * D * (nn + 2.78019)
                        + 2.99587 * D * std::sqrt(nn + 2.78019)
                        - 0.122119
                        + 0.974598 / std::sqrt(nn)
                        + 1.67997 / nn);

    if (p < 0.0) p = 0.0;
    if (p > 1.0) p = 1.0;
    result.pvalue = p;
    return result;
}

/* ===================================================================
 * 18. hala_dist_compare_card_compute - Normality test card
 * =================================================================== */
hala_dist_compare_card_t hala_dist_compare_card_compute(const hala_array_t* x) {
    hala_dist_compare_card_t card;
    std::memset(&card, 0, sizeof(card));

    if (!x || x->size == 0) {
        card.ks_statistic = NAN; card.ks_pvalue = NAN;
        card.sw_statistic = NAN; card.sw_pvalue = NAN;
        card.ad_statistic = NAN;
        card.jb_statistic = NAN; card.jb_pvalue = NAN;
        card.lilliefors_stat = NAN; card.lilliefors_pvalue = NAN;
        card.is_normal_5pct = 0;
        return card;
    }

    /* KS test */
    hala_test_result_t ks = ks_test_estimated_normal(x);
    card.ks_statistic = ks.statistic;
    card.ks_pvalue = ks.pvalue;

    /* Shapiro-Wilk */
    hala_test_result_t sw = hala_shapiro_wilk(x);
    card.sw_statistic = sw.statistic;
    card.sw_pvalue = sw.pvalue;

    /* Anderson-Darling */
    hala_test_result_t ad = hala_anderson_darling(x);
    card.ad_statistic = ad.statistic;
    /* AD p-value stored in ad.pvalue but struct has no ad_pvalue field;
       we use it for the normality decision */
    double ad_pvalue = ad.pvalue;

    /* Jarque-Bera */
    hala_test_result_t jb = hala_jarque_bera(x);
    card.jb_statistic = jb.statistic;
    card.jb_pvalue = jb.pvalue;

    /* Lilliefors */
    hala_test_result_t lf = hala_lilliefors(x);
    card.lilliefors_stat = lf.statistic;
    card.lilliefors_pvalue = lf.pvalue;

    /* is_normal_5pct: all p-values >= 0.05 */
    card.is_normal_5pct = 1;
    if (ks.pvalue < 0.05 || std::isnan(ks.pvalue)) card.is_normal_5pct = 0;
    if (sw.pvalue < 0.05 || std::isnan(sw.pvalue)) card.is_normal_5pct = 0;
    if (ad_pvalue < 0.05 || std::isnan(ad_pvalue)) card.is_normal_5pct = 0;
    if (jb.pvalue < 0.05 || std::isnan(jb.pvalue)) card.is_normal_5pct = 0;
    if (lf.pvalue < 0.05 || std::isnan(lf.pvalue)) card.is_normal_5pct = 0;

    return card;
}

} /* extern "C" */
