/**
 * estimation.cpp - Parameter Estimation
 * Topic 03: MLE, Method of Moments, L-Moments, Interval Estimation,
 *           Fisher Information, Bootstrap/Jackknife, KDE.
 */
#define HALA_BUILDING
#include "hala_estimation.h"
#include "hala_memory.h"
#include "hala_stats.h"
#include "hala_special.h"
#include "hala_descriptive_stats.h"
#include "hala_array.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include <numeric>
#include <cfloat>
#include <limits>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const double kEps = 1.0e-12;
static const uint64_t kBootstrapSeed = 0x9E3779B97F4A7C15ULL;

static std::vector<double> to_vec(const hala_array_t* x) {
    std::vector<double> v;
    if (!x || x->size <= 0) return v;
    v.resize((size_t)x->size);
    for (int64_t i = 0; i < x->size; i++)
        v[(size_t)i] = hala_array_get_f64(x, i);
    return v;
}

static hala_array_t* vec_to_arr(const std::vector<double>& v) {
    int64_t n = (int64_t)v.size();
    hala_array_t* a = hala_array_zeros(1, &n, HALA_F64);
    if (!a) return NULL;
    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(a, i, v[(size_t)i]);
    return a;
}

static hala_estimate_record_t make_record(int n_params, hala_est_method_t method) {
    hala_estimate_record_t r;
    std::memset(&r, 0, sizeof(r));
    for (int i = 0; i < 8; i++) {
        r.estimates[i] = NAN;
        r.std_errors[i] = NAN;
    }
    r.n_params = n_params;
    r.method = method;
    r.loglikelihood = NAN;
    r.aic = NAN;
    r.bic = NAN;
    r.converged = 0;
    r.iterations = 0;
    r.gradient_norm = NAN;
    return r;
}

static hala_ci_t make_ci(hala_ci_method_t method) {
    hala_ci_t ci;
    ci.lower = NAN;
    ci.upper = NAN;
    ci.confidence = NAN;
    ci.point_estimate = NAN;
    ci.method = method;
    ci.param_index = 0;
    return ci;
}

static hala_bootstrap_result_t make_bootstrap_result(void) {
    hala_bootstrap_result_t result;
    result.estimate = NAN;
    result.std_error = NAN;
    result.bias = NAN;
    result.samples = NULL;
    result.n_samples = 0;
    return result;
}

static hala_jackknife_result_t make_jackknife_result(void) {
    hala_jackknife_result_t result;
    result.estimate = NAN;
    result.std_error = NAN;
    result.bias = NAN;
    return result;
}

static bool sample_is_valid(const hala_array_t* data, int64_t min_size) {
    if (!data || data->size < min_size) return false;
    for (int64_t i = 0; i < data->size; i++) {
        if (!std::isfinite(hala_array_get_f64(data, i))) return false;
    }
    return true;
}

static double mean_of(const std::vector<double>& sample) {
    if (sample.empty()) return NAN;
    double total = 0.0;
    for (size_t i = 0; i < sample.size(); i++)
        total += sample[i];
    return total / (double)sample.size();
}

static double variance_of(const std::vector<double>& sample, int ddof) {
    if (sample.size() <= (size_t)ddof) return NAN;
    double mean_value = mean_of(sample);
    double total = 0.0;
    for (size_t i = 0; i < sample.size(); i++) {
        double diff = sample[i] - mean_value;
        total += diff * diff;
    }
    return total / (double)(sample.size() - (size_t)ddof);
}

static double min_of(const std::vector<double>& sample) {
    if (sample.empty()) return NAN;
    return *std::min_element(sample.begin(), sample.end());
}

static double max_of(const std::vector<double>& sample) {
    if (sample.empty()) return NAN;
    return *std::max_element(sample.begin(), sample.end());
}

static bool all_nonnegative(const std::vector<double>& sample) {
    for (size_t i = 0; i < sample.size(); i++) {
        if (sample[i] < 0.0) return false;
    }
    return true;
}

static bool all_positive(const std::vector<double>& sample) {
    for (size_t i = 0; i < sample.size(); i++) {
        if (sample[i] <= 0.0) return false;
    }
    return true;
}

static bool all_counts(const std::vector<double>& sample) {
    for (size_t i = 0; i < sample.size(); i++) {
        double rounded = std::round(sample[i]);
        if (sample[i] < 0.0 || std::fabs(sample[i] - rounded) > 1.0e-10) return false;
    }
    return true;
}

static bool all_bernoulli(const std::vector<double>& sample) {
    for (size_t i = 0; i < sample.size(); i++) {
        double rounded = std::round(sample[i]);
        if (std::fabs(sample[i] - rounded) > 1.0e-10) return false;
        if (rounded != 0.0 && rounded != 1.0) return false;
    }
    return true;
}

static double percentile_sorted(const std::vector<double>& sorted, double q) {
    if (sorted.empty()) return NAN;
    if (q <= 0.0) return sorted.front();
    if (q >= 100.0) return sorted.back();

    double position = (q / 100.0) * (double)(sorted.size() - 1);
    size_t lo = (size_t)std::floor(position);
    size_t hi = (size_t)std::ceil(position);
    double weight = position - (double)lo;
    return sorted[lo] + (sorted[hi] - sorted[lo]) * weight;
}

static double combination_value(int64_t n, int k) {
    if (k < 0 || n < k) return 0.0;
    if (k == 0 || n == k) return 1.0;
    if (k == 1) return (double)n;
    if (k == 2) return (double)n * (double)(n - 1) / 2.0;
    if (k == 3) return (double)n * (double)(n - 1) * (double)(n - 2) / 6.0;
    double result = 1.0;
    for (int i = 1; i <= k; i++)
        result *= (double)(n - k + i) / (double)i;
    return result;
}

static double beta_quantile(double q, double a, double b) {
    if (q <= 0.0) return 0.0;
    if (q >= 1.0) return 1.0;
    double lo = 0.0;
    double hi = 1.0;
    for (int iter = 0; iter < 200; iter++) {
        double mid = 0.5 * (lo + hi);
        double cdf_value = hala_betainc(a, b, mid);
        if (cdf_value < q) lo = mid;
        else hi = mid;
        if (hi - lo < 1.0e-12) break;
    }
    return 0.5 * (lo + hi);
}

static double t_ppf(double p, double df) {
    if (p <= 0.0) return -1.0e30;
    if (p >= 1.0) return 1.0e30;
    double lo = -1000.0;
    double hi = 1000.0;
    for (int iter = 0; iter < 200; iter++) {
        double mid = 0.5 * (lo + hi);
        double cdf_value = hala_t_cdf(mid, df);
        if (cdf_value < p) lo = mid;
        else hi = mid;
        if (hi - lo < 1.0e-12) break;
    }
    return 0.5 * (lo + hi);
}

static double chi2_ppf(double p, double df) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return 1.0e30;
    double lo = 0.0;
    double hi = std::max(1.0, df);
    while (hala_chi2_cdf(hi, df) < p && hi < 1.0e12)
        hi *= 2.0;
    for (int iter = 0; iter < 200; iter++) {
        double mid = 0.5 * (lo + hi);
        double cdf_value = hala_chi2_cdf(mid, df);
        if (cdf_value < p) lo = mid;
        else hi = mid;
        if (hi - lo < 1.0e-10 * std::max(1.0, hi)) break;
    }
    return 0.5 * (lo + hi);
}

static double normal_ppf(double p) {
    if (p <= 0.0) return -1.0e30;
    if (p >= 1.0) return 1.0e30;
    return std::sqrt(2.0) * hala_erfinv(2.0 * p - 1.0);
}

static double trigamma_fd(double x) {
    double h = std::max(1.0e-8, std::fabs(x) * 1.0e-6);
    return (hala_digamma(x + h) - hala_digamma(x)) / h;
}

static double loglikelihood_for(const hala_array_t* data, hala_dist_family_t family, const double* params, int n_params) {
    hala_distribution_t dist;
    std::memset(&dist, 0, sizeof(dist));
    dist.family = family;
    dist.n_params = n_params;
    for (int i = 0; i < n_params; i++)
        dist.params[i] = params[i];
    dist.support_lo = -INFINITY;
    dist.support_hi = INFINITY;
    double ll = 0.0;
    for (int64_t i = 0; i < data->size; i++) {
        double x = hala_array_get_f64(data, i);
        ll += hala_dist_logpdf(&dist, x);
    }
    return ll;
}

static void fill_aic_bic(hala_estimate_record_t* record, int64_t n) {
    int k = record->n_params;
    record->aic = -2.0 * record->loglikelihood + 2.0 * (double)k;
    record->bic = -2.0 * record->loglikelihood + (double)k * std::log((double)n);
}

static hala_array_t* numerical_fisher_information(
    hala_dist_family_t family,
    const hala_array_t* data,
    const double* params,
    int n_params
) {
    if (!sample_is_valid(data, 1) || !params || n_params <= 0 || n_params > 8)
        return NULL;

    int64_t shape[2] = { n_params, n_params };
    hala_array_t* info = hala_array_zeros(2, shape, HALA_F64);
    if (!info) return NULL;

    double center = loglikelihood_for(data, family, params, n_params);
    if (!std::isfinite(center)) return info;

    std::vector<double> base((size_t)n_params);
    std::vector<double> step((size_t)n_params);
    for (int i = 0; i < n_params; i++) {
        base[(size_t)i] = params[i];
        step[(size_t)i] = std::fabs(params[i]) * 1.0e-5 + 1.0e-5;
        if (params[i] > 0.0 && params[i] - step[(size_t)i] <= 0.0)
            step[(size_t)i] = std::max(params[i] * 0.5, 1.0e-6);
    }

    for (int i = 0; i < n_params; i++) {
        for (int j = i; j < n_params; j++) {
            double value = 0.0;
            if (i == j) {
                std::vector<double> plus = base;
                std::vector<double> minus = base;
                plus[(size_t)i] += step[(size_t)i];
                minus[(size_t)i] -= step[(size_t)i];
                if (params[i] > 0.0 && minus[(size_t)i] <= 0.0)
                    minus[(size_t)i] = std::max(params[i] * 0.5, 1.0e-6);
                double ll_plus = loglikelihood_for(data, family, plus.data(), n_params);
                double ll_minus = loglikelihood_for(data, family, minus.data(), n_params);
                double denom = step[(size_t)i] * step[(size_t)i];
                if (std::isfinite(ll_plus) && std::isfinite(ll_minus) && denom > 0.0)
                    value = -(ll_plus - 2.0 * center + ll_minus) / denom;
            } else {
                std::vector<double> pp = base;
                std::vector<double> pm = base;
                std::vector<double> mp = base;
                std::vector<double> mm = base;
                pp[(size_t)i] += step[(size_t)i];
                pp[(size_t)j] += step[(size_t)j];
                pm[(size_t)i] += step[(size_t)i];
                pm[(size_t)j] -= step[(size_t)j];
                mp[(size_t)i] -= step[(size_t)i];
                mp[(size_t)j] += step[(size_t)j];
                mm[(size_t)i] -= step[(size_t)i];
                mm[(size_t)j] -= step[(size_t)j];
                if (params[i] > 0.0) {
                    if (mp[(size_t)i] <= 0.0) mp[(size_t)i] = std::max(params[i] * 0.5, 1.0e-6);
                    if (mm[(size_t)i] <= 0.0) mm[(size_t)i] = std::max(params[i] * 0.5, 1.0e-6);
                }
                if (params[j] > 0.0) {
                    if (pm[(size_t)j] <= 0.0) pm[(size_t)j] = std::max(params[j] * 0.5, 1.0e-6);
                    if (mm[(size_t)j] <= 0.0) mm[(size_t)j] = std::max(params[j] * 0.5, 1.0e-6);
                }
                double ll_pp = loglikelihood_for(data, family, pp.data(), n_params);
                double ll_pm = loglikelihood_for(data, family, pm.data(), n_params);
                double ll_mp = loglikelihood_for(data, family, mp.data(), n_params);
                double ll_mm = loglikelihood_for(data, family, mm.data(), n_params);
                double denom = 4.0 * step[(size_t)i] * step[(size_t)j];
                if (std::isfinite(ll_pp) && std::isfinite(ll_pm) && std::isfinite(ll_mp)
                    && std::isfinite(ll_mm) && denom > 0.0) {
                    value = -(ll_pp - ll_pm - ll_mp + ll_mm) / denom;
                }
            }
            hala_array_set_f64(info, (int64_t)i * n_params + j, value);
            hala_array_set_f64(info, (int64_t)j * n_params + i, value);
        }
    }
    return info;
}

static void invert_1x1_or_2x2(const hala_array_t* info, int n_params, double* std_errors) {
    for (int i = 0; i < n_params; i++) std_errors[i] = NAN;
    if (!info) return;

    if (n_params == 1) {
        double value = hala_array_get_f64(info, 0);
        if (value > kEps) std_errors[0] = std::sqrt(1.0 / value);
        return;
    }

    if (n_params == 2) {
        double a = hala_array_get_f64(info, 0);
        double b = hala_array_get_f64(info, 1);
        double c = hala_array_get_f64(info, 2);
        double d = hala_array_get_f64(info, 3);
        double det = a * d - b * c;
        if (det > kEps && a > 0.0 && d > 0.0) {
            double var0 = d / det;
            double var1 = a / det;
            if (var0 >= 0.0) std_errors[0] = std::sqrt(var0);
            if (var1 >= 0.0) std_errors[1] = std::sqrt(var1);
        }
    }
}

static void fill_mle_std_errors(
    hala_dist_family_t family,
    const hala_array_t* data,
    const double* params,
    int n_params,
    double* std_errors
) {
    for (int i = 0; i < n_params; i++) std_errors[i] = NAN;
    if (!sample_is_valid(data, 1) || !params || n_params <= 0) return;

    double n = (double)data->size;
    switch (family) {
    case HALA_DFAM_NORMAL: {
        double sigma = params[1];
        if (sigma > 0.0) {
            std_errors[0] = sigma / std::sqrt(n);
            std_errors[1] = sigma / std::sqrt(2.0 * n);
        }
        return;
    }
    case HALA_DFAM_EXPONENTIAL: {
        double rate = params[0];
        if (rate > 0.0) std_errors[0] = rate / std::sqrt(n);
        return;
    }
    case HALA_DFAM_POISSON: {
        double lambda = params[0];
        if (lambda > 0.0) std_errors[0] = std::sqrt(lambda / n);
        return;
    }
    case HALA_DFAM_BERNOULLI: {
        double p = params[0];
        if (p > 0.0 && p < 1.0) std_errors[0] = std::sqrt(p * (1.0 - p) / n);
        return;
    }
    case HALA_DFAM_LOGNORMAL: {
        double sigma = params[1];
        if (sigma > 0.0) {
            std_errors[0] = sigma / std::sqrt(n);
            std_errors[1] = sigma / std::sqrt(2.0 * n);
        }
        return;
    }
    case HALA_DFAM_LAPLACE: {
        double b = params[1];
        if (b > 0.0) {
            std_errors[0] = std::sqrt(2.0) * b / std::sqrt(n);
            std_errors[1] = b / std::sqrt(n);
        }
        return;
    }
    case HALA_DFAM_PARETO: {
        double alpha = params[0];
        if (alpha > 0.0) std_errors[0] = alpha / std::sqrt(n);
        return;
    }
    default:
        break;
    }

    hala_array_t* info = numerical_fisher_information(family, data, params, n_params);
    invert_1x1_or_2x2(info, n_params, std_errors);
    if (info) hala_array_decref(info);
}

static void finalize_record(
    hala_estimate_record_t* record,
    hala_dist_family_t family,
    const hala_array_t* data
) {
    if (!record || !sample_is_valid(data, 1) || record->n_params <= 0) return;
    record->loglikelihood = loglikelihood_for(data, family, record->estimates, record->n_params);
    fill_aic_bic(record, data->size);
    fill_mle_std_errors(family, data, record->estimates, record->n_params, record->std_errors);
}

static hala_estimate_record_t invalid_record(hala_dist_family_t family, hala_est_method_t method) {
    int n_params = hala_dist_param_count(family);
    if (n_params <= 0) n_params = 1;
    return make_record(n_params, method);
}

static hala_estimate_record_t mle_normal_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    double mu = mean_of(sample);
    double sigma = std::sqrt(variance_of(sample, 0));
    if (!std::isfinite(sigma) || sigma <= 0.0) return record;

    record.estimates[0] = mu;
    record.estimates[1] = sigma;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_NORMAL, data);
    return record;
}

static hala_estimate_record_t mle_exponential_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(1, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    if (!all_nonnegative(sample)) return record;
    double mean_value = mean_of(sample);
    if (!std::isfinite(mean_value) || mean_value <= 0.0) return record;

    record.estimates[0] = 1.0 / mean_value;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_EXPONENTIAL, data);
    return record;
}

static hala_estimate_record_t mle_poisson_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(1, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    if (!all_counts(sample)) return record;
    double lambda = mean_of(sample);
    if (!std::isfinite(lambda) || lambda <= 0.0) return record;

    record.estimates[0] = lambda;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_POISSON, data);
    return record;
}

static hala_estimate_record_t mle_bernoulli_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(1, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    if (!all_bernoulli(sample)) return record;
    double p = mean_of(sample);
    if (!std::isfinite(p) || p <= 0.0 || p >= 1.0) return record;

    record.estimates[0] = p;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_BERNOULLI, data);
    return record;
}

static hala_estimate_record_t mle_uniform_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    double low = min_of(sample);
    double high = max_of(sample);
    if (!std::isfinite(low) || !std::isfinite(high) || high <= low) return record;

    record.estimates[0] = low;
    record.estimates[1] = high;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_UNIFORM, data);
    return record;
}

static hala_estimate_record_t mle_gamma_core(
    const hala_array_t* data,
    const double* initial,
    int max_iter,
    double tol
) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1) || max_iter <= 0 || tol <= 0.0) return record;
    std::vector<double> sample = to_vec(data);
    if (!all_positive(sample)) return record;

    double mean_value = mean_of(sample);
    double variance = variance_of(sample, 0);
    if (!std::isfinite(mean_value) || !std::isfinite(variance) || mean_value <= 0.0 || variance <= 0.0)
        return record;

    double mean_log = 0.0;
    for (size_t i = 0; i < sample.size(); i++)
        mean_log += std::log(sample[i]);
    mean_log /= (double)sample.size();
    double s = std::log(mean_value) - mean_log;

    double alpha = initial ? initial[0] : NAN;
    if (!std::isfinite(alpha) || alpha <= 0.0) {
        double inside = (s - 3.0) * (s - 3.0) + 24.0 * s;
        alpha = (3.0 - s + std::sqrt(std::max(inside, kEps))) / std::max(12.0 * s, kEps);
    }
    if (!std::isfinite(alpha) || alpha <= 0.0) alpha = 1.0;

    bool converged = false;
    int iterations = 0;
    for (iterations = 1; iterations <= max_iter; iterations++) {
        double gradient = std::log(alpha) - hala_digamma(alpha) - s;
        double hessian = 1.0 / alpha - trigamma_fd(alpha);
        if (!std::isfinite(hessian) || std::fabs(hessian) < kEps) break;
        double updated = alpha - gradient / hessian;
        if (!std::isfinite(updated) || updated <= 0.0)
            updated = std::max(alpha * 0.5, 1.0e-6);
        if (std::fabs(updated - alpha) <= tol * std::max(1.0, std::fabs(alpha))) {
            alpha = updated;
            converged = true;
            break;
        }
        alpha = updated;
    }

    double beta_value = mean_value / alpha;
    record.estimates[0] = alpha;
    record.estimates[1] = beta_value;
    record.converged = converged ? 1 : 0;
    record.iterations = iterations;
    record.gradient_norm = std::fabs(std::log(alpha) - hala_digamma(alpha) - s);
    finalize_record(&record, HALA_DFAM_GAMMA, data);
    return record;
}

static hala_estimate_record_t mle_weibull_core(
    const hala_array_t* data,
    const double* initial,
    int max_iter,
    double tol
) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1) || max_iter <= 0 || tol <= 0.0) return record;

    std::vector<double> sample = to_vec(data);
    if (!all_positive(sample)) return record;

    std::vector<double> log_sample(sample.size());
    for (size_t i = 0; i < sample.size(); i++)
        log_sample[i] = std::log(sample[i]);
    double std_log = std::sqrt(variance_of(log_sample, 0));
    if (!std::isfinite(std_log) || std_log <= 0.0) return record;

    double k = initial ? initial[0] : NAN;
    if (!std::isfinite(k) || k <= 0.0)
        k = std::max(1.2 / std_log, 0.2);

    bool converged = false;
    int iterations = 0;
    for (iterations = 1; iterations <= max_iter; iterations++) {
        double sum_xk = 0.0;
        double sum_xk_log = 0.0;
        double sum_log = 0.0;
        double sum_xk_log_sq = 0.0;
        for (size_t i = 0; i < sample.size(); i++) {
            double xk = std::pow(sample[i], k);
            sum_xk += xk;
            sum_xk_log += xk * log_sample[i];
            sum_xk_log_sq += xk * log_sample[i] * log_sample[i];
            sum_log += log_sample[i];
        }
        if (sum_xk <= 0.0) break;
        double weighted_log_mean = sum_xk_log / sum_xk;
        double gradient = 1.0 / k + sum_log / (double)sample.size() - weighted_log_mean;
        double second_moment = sum_xk_log_sq / sum_xk;
        double hessian = -1.0 / (k * k) - (second_moment - weighted_log_mean * weighted_log_mean);
        if (!std::isfinite(hessian) || std::fabs(hessian) < kEps) break;
        double updated = k - gradient / hessian;
        if (!std::isfinite(updated) || updated <= 0.0)
            updated = std::max(k * 0.5, 0.1);
        if (std::fabs(updated - k) <= tol * std::max(1.0, std::fabs(k))) {
            k = updated;
            converged = true;
            break;
        }
        k = updated;
    }

    double sum_xk = 0.0;
    double sum_xk_log = 0.0;
    double sum_log = 0.0;
    for (size_t i = 0; i < sample.size(); i++) {
        double xk = std::pow(sample[i], k);
        sum_xk += xk;
        sum_xk_log += xk * log_sample[i];
        sum_log += log_sample[i];
    }
    double lambda = std::pow(sum_xk / (double)sample.size(), 1.0 / k);
    double weighted_log_mean = sum_xk_log / sum_xk;

    record.estimates[0] = k;
    record.estimates[1] = lambda;
    record.converged = converged ? 1 : 0;
    record.iterations = iterations;
    record.gradient_norm = std::fabs(1.0 / k + sum_log / (double)sample.size() - weighted_log_mean);
    finalize_record(&record, HALA_DFAM_WEIBULL, data);
    return record;
}

static hala_estimate_record_t mle_lognormal_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    if (!all_positive(sample)) return record;

    std::vector<double> log_sample(sample.size());
    for (size_t i = 0; i < sample.size(); i++)
        log_sample[i] = std::log(sample[i]);

    double mu = mean_of(log_sample);
    double sigma = std::sqrt(variance_of(log_sample, 0));
    if (!std::isfinite(sigma) || sigma <= 0.0) return record;

    record.estimates[0] = mu;
    record.estimates[1] = sigma;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_LOGNORMAL, data);
    return record;
}

static hala_estimate_record_t mle_beta_core(
    const hala_array_t* data,
    const double* initial,
    int max_iter,
    double tol
) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1) || max_iter <= 0 || tol <= 0.0) return record;

    std::vector<double> sample = to_vec(data);
    for (size_t i = 0; i < sample.size(); i++) {
        if (sample[i] <= 0.0 || sample[i] >= 1.0) return record;
    }

    double mean_value = mean_of(sample);
    double variance = variance_of(sample, 0);
    if (!std::isfinite(variance) || variance <= 0.0) return record;

    double alpha = initial ? initial[0] : NAN;
    double beta_value = initial ? initial[1] : NAN;
    if (!std::isfinite(alpha) || alpha <= 0.0 || !std::isfinite(beta_value) || beta_value <= 0.0) {
        double concentration = mean_value * (1.0 - mean_value) / variance - 1.0;
        if (!std::isfinite(concentration) || concentration <= 0.0) return record;
        alpha = std::max(mean_value * concentration, kEps);
        beta_value = std::max((1.0 - mean_value) * concentration, kEps);
    }

    double mean_log = 0.0;
    double mean_log1m = 0.0;
    for (size_t i = 0; i < sample.size(); i++) {
        mean_log += std::log(sample[i]);
        mean_log1m += std::log1p(-sample[i]);
    }
    mean_log /= (double)sample.size();
    mean_log1m /= (double)sample.size();

    bool converged = false;
    int iterations = 0;
    double gradient_norm = NAN;
    for (iterations = 1; iterations <= max_iter; iterations++) {
        double g1 = hala_digamma(alpha) - hala_digamma(alpha + beta_value) - mean_log;
        double g2 = hala_digamma(beta_value) - hala_digamma(alpha + beta_value) - mean_log1m;
        gradient_norm = std::sqrt(g1 * g1 + g2 * g2);

        double h11 = trigamma_fd(alpha) - trigamma_fd(alpha + beta_value);
        double h12 = -trigamma_fd(alpha + beta_value);
        double h22 = trigamma_fd(beta_value) - trigamma_fd(alpha + beta_value);
        double det = h11 * h22 - h12 * h12;
        if (!std::isfinite(det) || std::fabs(det) < kEps) break;

        double step_alpha = ( h22 * g1 - h12 * g2) / det;
        double step_beta  = (-h12 * g1 + h11 * g2) / det;
        double updated_alpha = alpha - step_alpha;
        double updated_beta = beta_value - step_beta;
        if (!std::isfinite(updated_alpha) || updated_alpha <= 0.0) updated_alpha = std::max(alpha * 0.5, kEps);
        if (!std::isfinite(updated_beta) || updated_beta <= 0.0) updated_beta = std::max(beta_value * 0.5, kEps);

        double max_change = std::max(std::fabs(updated_alpha - alpha), std::fabs(updated_beta - beta_value));
        alpha = updated_alpha;
        beta_value = updated_beta;
        if (max_change <= tol * std::max(1.0, std::max(alpha, beta_value))) {
            converged = true;
            break;
        }
    }

    record.estimates[0] = alpha;
    record.estimates[1] = beta_value;
    record.converged = converged ? 1 : 0;
    record.iterations = iterations;
    record.gradient_norm = gradient_norm;
    finalize_record(&record, HALA_DFAM_BETA, data);
    return record;
}

static hala_estimate_record_t mle_laplace_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    std::vector<double> sorted = sample;
    std::sort(sorted.begin(), sorted.end());
    double mu = percentile_sorted(sorted, 50.0);
    double b = 0.0;
    for (size_t i = 0; i < sample.size(); i++)
        b += std::fabs(sample[i] - mu);
    b /= (double)sample.size();
    if (!std::isfinite(b) || b <= 0.0) return record;

    record.estimates[0] = mu;
    record.estimates[1] = b;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_LAPLACE, data);
    return record;
}

static hala_estimate_record_t mle_cauchy_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    std::sort(sample.begin(), sample.end());
    double median = percentile_sorted(sample, 50.0);
    double q1 = percentile_sorted(sample, 25.0);
    double q3 = percentile_sorted(sample, 75.0);
    double scale = 0.5 * (q3 - q1);
    if (!std::isfinite(scale) || scale <= 0.0) return record;

    record.estimates[0] = median;
    record.estimates[1] = scale;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_CAUCHY, data);
    return record;
}

static hala_estimate_record_t mle_pareto_core(const hala_array_t* data) {
    hala_estimate_record_t record = make_record(2, HALA_EST_MLE);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    if (!all_positive(sample)) return record;

    double xm = min_of(sample);
    double total = 0.0;
    for (size_t i = 0; i < sample.size(); i++)
        total += std::log(sample[i] / xm);
    if (!std::isfinite(total) || total <= 0.0) return record;

    record.estimates[0] = (double)sample.size() / total;
    record.estimates[1] = xm;
    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, HALA_DFAM_PARETO, data);
    return record;
}

static double weibull_cv_from_shape(double k) {
    double g1 = hala_gamma(1.0 + 1.0 / k);
    double g2 = hala_gamma(1.0 + 2.0 / k);
    double ratio = g2 / (g1 * g1) - 1.0;
    return std::sqrt(std::max(ratio, 0.0));
}

static double mom_weibull_shape(double cv, int max_iter, double tol) {
    double lo = 0.1;
    double hi = 10.0;
    while (weibull_cv_from_shape(hi) > cv && hi < 1.0e6)
        hi *= 2.0;
    for (int iter = 0; iter < max_iter; iter++) {
        double mid = 0.5 * (lo + hi);
        double current = weibull_cv_from_shape(mid);
        if (std::fabs(current - cv) <= tol) return mid;
        if (current > cv) lo = mid;
        else hi = mid;
    }
    return 0.5 * (lo + hi);
}

static hala_estimate_record_t mom_fit_core(hala_dist_family_t family, const hala_array_t* data) {
    hala_estimate_record_t record = invalid_record(family, HALA_EST_MOM);
    if (!sample_is_valid(data, 1)) return record;

    std::vector<double> sample = to_vec(data);
    double mean_value = mean_of(sample);
    double variance = variance_of(sample, 0);

    switch (family) {
    case HALA_DFAM_NORMAL: {
        double sigma = std::sqrt(variance);
        if (!std::isfinite(sigma) || sigma <= 0.0) return record;
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = mean_value;
        record.estimates[1] = sigma;
        break;
    }
    case HALA_DFAM_EXPONENTIAL:
        if (!all_nonnegative(sample) || mean_value <= 0.0) return record;
        record = make_record(1, HALA_EST_MOM);
        record.estimates[0] = 1.0 / mean_value;
        break;
    case HALA_DFAM_POISSON:
        if (!all_counts(sample) || mean_value <= 0.0) return record;
        record = make_record(1, HALA_EST_MOM);
        record.estimates[0] = mean_value;
        break;
    case HALA_DFAM_BERNOULLI:
        if (!all_bernoulli(sample) || mean_value <= 0.0 || mean_value >= 1.0) return record;
        record = make_record(1, HALA_EST_MOM);
        record.estimates[0] = mean_value;
        break;
    case HALA_DFAM_UNIFORM: {
        if (!std::isfinite(variance) || variance <= 0.0) return record;
        double half_range = std::sqrt(3.0 * variance);
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = mean_value - half_range;
        record.estimates[1] = mean_value + half_range;
        break;
    }
    case HALA_DFAM_GAMMA:
        if (!all_positive(sample) || mean_value <= 0.0 || variance <= 0.0) return record;
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = mean_value * mean_value / variance;
        record.estimates[1] = variance / mean_value;
        break;
    case HALA_DFAM_WEIBULL: {
        if (!all_positive(sample) || mean_value <= 0.0 || variance <= 0.0) return record;
        double cv = std::sqrt(variance) / mean_value;
        double shape = mom_weibull_shape(cv, 100, 1.0e-8);
        double scale = mean_value / hala_gamma(1.0 + 1.0 / shape);
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = shape;
        record.estimates[1] = scale;
        break;
    }
    case HALA_DFAM_LOGNORMAL: {
        if (!all_positive(sample) || mean_value <= 0.0) return record;
        double sigma2 = std::log(1.0 + variance / (mean_value * mean_value));
        double sigma = std::sqrt(std::max(sigma2, 0.0));
        if (sigma <= 0.0) return record;
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = std::log(mean_value) - 0.5 * sigma2;
        record.estimates[1] = sigma;
        break;
    }
    case HALA_DFAM_BETA: {
        if (variance <= 0.0) return record;
        for (size_t i = 0; i < sample.size(); i++) {
            if (sample[i] <= 0.0 || sample[i] >= 1.0) return record;
        }
        double concentration = mean_value * (1.0 - mean_value) / variance - 1.0;
        if (!std::isfinite(concentration) || concentration <= 0.0) return record;
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = mean_value * concentration;
        record.estimates[1] = (1.0 - mean_value) * concentration;
        break;
    }
    case HALA_DFAM_LAPLACE:
        if (!std::isfinite(variance) || variance <= 0.0) return record;
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = mean_value;
        record.estimates[1] = std::sqrt(variance / 2.0);
        break;
    case HALA_DFAM_PARETO: {
        if (!all_positive(sample)) return record;
        double xm = min_of(sample);
        if (mean_value <= xm) return record;
        record = make_record(2, HALA_EST_MOM);
        record.estimates[0] = mean_value / (mean_value - xm);
        record.estimates[1] = xm;
        break;
    }
    default:
        return record;
    }

    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, family, data);
    return record;
}

static void lmoments_core(const hala_array_t* data, double* l1, double* l2, double* l3, double* l4) {
    if (l1) *l1 = NAN;
    if (l2) *l2 = NAN;
    if (l3) *l3 = NAN;
    if (l4) *l4 = NAN;
    if (!sample_is_valid(data, 2)) return;

    std::vector<double> sample = to_vec(data);
    std::sort(sample.begin(), sample.end());
    int64_t n = (int64_t)sample.size();
    double pwm[4] = { 0.0, 0.0, 0.0, 0.0 };

    for (int order = 0; order < 4; order++) {
        if (n - 1 < order) {
            pwm[order] = NAN;
            continue;
        }
        double denominator = combination_value(n - 1, order);
        double total = 0.0;
        for (int64_t index = order; index < n; index++)
            total += combination_value(index, order) / denominator * sample[(size_t)index];
        pwm[order] = total / (double)n;
    }

    if (l1) *l1 = pwm[0];
    if (l2) *l2 = 2.0 * pwm[1] - pwm[0];
    if (l3) *l3 = (n >= 3) ? (6.0 * pwm[2] - 6.0 * pwm[1] + pwm[0]) : NAN;
    if (l4) *l4 = (n >= 4) ? (20.0 * pwm[3] - 30.0 * pwm[2] + 12.0 * pwm[1] - pwm[0]) : NAN;
}

static hala_estimate_record_t lmom_fit_core(hala_dist_family_t family, const hala_array_t* data) {
    hala_estimate_record_t record = invalid_record(family, HALA_EST_LMOM);
    double l1 = NAN, l2 = NAN, l3 = NAN, l4 = NAN;
    lmoments_core(data, &l1, &l2, &l3, &l4);
    if (!std::isfinite(l1) || !std::isfinite(l2) || l2 <= 0.0) return record;

    switch (family) {
    case HALA_DFAM_NORMAL:
        record = make_record(2, HALA_EST_LMOM);
        record.estimates[0] = l1;
        record.estimates[1] = l2 * std::sqrt(M_PI);
        break;
    case HALA_DFAM_EXPONENTIAL:
        record = make_record(1, HALA_EST_LMOM);
        record.estimates[0] = 1.0 / (2.0 * l2);
        break;
    case HALA_DFAM_UNIFORM:
        record = make_record(2, HALA_EST_LMOM);
        record.estimates[0] = l1 - 3.0 * l2;
        record.estimates[1] = l1 + 3.0 * l2;
        break;
    default:
        return record;
    }

    record.converged = 1;
    record.gradient_norm = 0.0;
    finalize_record(&record, family, data);
    return record;
}

static hala_estimate_record_t dispatch_fit(
    hala_est_method_t method,
    hala_dist_family_t family,
    const hala_array_t* data,
    const double* initial,
    int max_iter,
    double tol
) {
    switch (method) {
    case HALA_EST_MLE:
        switch (family) {
        case HALA_DFAM_NORMAL: return mle_normal_core(data);
        case HALA_DFAM_UNIFORM: return mle_uniform_core(data);
        case HALA_DFAM_EXPONENTIAL: return mle_exponential_core(data);
        case HALA_DFAM_GAMMA: return mle_gamma_core(data, initial, max_iter, tol);
        case HALA_DFAM_BETA: return mle_beta_core(data, initial, max_iter, tol);
        case HALA_DFAM_POISSON: return mle_poisson_core(data);
        case HALA_DFAM_LOGNORMAL: return mle_lognormal_core(data);
        case HALA_DFAM_WEIBULL: return mle_weibull_core(data, initial, max_iter, tol);
        case HALA_DFAM_CAUCHY: return mle_cauchy_core(data);
        case HALA_DFAM_LAPLACE: return mle_laplace_core(data);
        case HALA_DFAM_PARETO: return mle_pareto_core(data);
        case HALA_DFAM_BERNOULLI: return mle_bernoulli_core(data);
        default: return invalid_record(family, HALA_EST_MLE);
        }
    case HALA_EST_MOM:
        return mom_fit_core(family, data);
    case HALA_EST_LMOM:
        return lmom_fit_core(family, data);
    default:
        return invalid_record(family, method);
    }
}

static double statistic_mean(const hala_array_t* data) {
    if (!sample_is_valid(data, 1)) return NAN;
    return mean_of(to_vec(data));
}

static double statistic_median(const hala_array_t* data) {
    if (!sample_is_valid(data, 1)) return NAN;
    return hala_median(data);
}

static double statistic_variance(const hala_array_t* data) {
    if (!sample_is_valid(data, 2)) return NAN;
    return variance_of(to_vec(data), 1);
}

static hala_bootstrap_result_t bootstrap_custom_core(
    const hala_array_t* data,
    int n_bootstrap,
    double (*statistic)(const hala_array_t*)
) {
    hala_bootstrap_result_t result = make_bootstrap_result();
    if (!sample_is_valid(data, 1) || n_bootstrap <= 1 || !statistic) return result;

    std::vector<double> source = to_vec(data);
    std::vector<double> draw(source.size());
    result.samples = (double*)hala_alloc((size_t)n_bootstrap * sizeof(double));
    if (!result.samples) return result;

    hala_rng_t rng = hala_rng_create(kBootstrapSeed ^ (uint64_t)data->size ^ ((uint64_t)n_bootstrap << 16));
    for (int index = 0; index < n_bootstrap; index++) {
        for (size_t offset = 0; offset < source.size(); offset++) {
            uint64_t raw = hala_rng_next_u64(&rng);
            draw[offset] = source[(size_t)(raw % source.size())];
        }
        hala_array_t* sample_arr = vec_to_arr(draw);
        if (!sample_arr) {
            hala_free(result.samples);
            return make_bootstrap_result();
        }
        result.samples[index] = statistic(sample_arr);
        hala_array_decref(sample_arr);
    }

    result.n_samples = n_bootstrap;
    double total = 0.0;
    for (int index = 0; index < n_bootstrap; index++)
        total += result.samples[index];
    result.estimate = total / (double)n_bootstrap;

    double baseline = statistic(data);
    double variance = 0.0;
    for (int index = 0; index < n_bootstrap; index++) {
        double diff = result.samples[index] - result.estimate;
        variance += diff * diff;
    }
    variance /= (double)(n_bootstrap - 1);
    result.std_error = std::sqrt(std::max(variance, 0.0));
    result.bias = result.estimate - baseline;
    return result;
}

static hala_jackknife_result_t jackknife_custom_core(
    const hala_array_t* data,
    double (*statistic)(const hala_array_t*)
) {
    hala_jackknife_result_t result = make_jackknife_result();
    if (!sample_is_valid(data, 2) || !statistic) return result;

    std::vector<double> source = to_vec(data);
    std::vector<double> leave_one_out;
    leave_one_out.reserve(source.size() - 1);
    std::vector<double> estimates(source.size(), NAN);
    double full_estimate = statistic(data);

    for (size_t drop = 0; drop < source.size(); drop++) {
        leave_one_out.clear();
        for (size_t index = 0; index < source.size(); index++) {
            if (index != drop) leave_one_out.push_back(source[index]);
        }
        hala_array_t* sample_arr = vec_to_arr(leave_one_out);
        if (!sample_arr) return make_jackknife_result();
        estimates[drop] = statistic(sample_arr);
        hala_array_decref(sample_arr);
    }

    double mean_leave = mean_of(estimates);
    double total = 0.0;
    for (size_t i = 0; i < estimates.size(); i++) {
        double diff = estimates[i] - mean_leave;
        total += diff * diff;
    }

    result.estimate = full_estimate;
    result.std_error = std::sqrt(((double)estimates.size() - 1.0) / (double)estimates.size() * total);
    result.bias = ((double)estimates.size() - 1.0) * (mean_leave - full_estimate);
    return result;
}

static hala_ci_t bootstrap_ci_core(
    hala_dist_family_t family,
    const hala_array_t* data,
    hala_est_method_t fit_method,
    int param_idx,
    double confidence,
    int n_bootstrap,
    hala_ci_method_t ci_method
) {
    hala_ci_t ci = make_ci(ci_method);
    if (!sample_is_valid(data, 1) || confidence <= 0.0 || confidence >= 1.0 || n_bootstrap <= 1)
        return ci;

    hala_estimate_record_t base = dispatch_fit(fit_method, family, data, NULL, 100, 1.0e-8);
    if (!base.converged || param_idx < 0 || param_idx >= base.n_params) return ci;

    std::vector<double> source = to_vec(data);
    std::vector<double> draw(source.size());
    std::vector<double> estimates;
    estimates.reserve((size_t)n_bootstrap);
    hala_rng_t rng = hala_rng_create(kBootstrapSeed ^ 0xA511E9B3ULL ^ (uint64_t)n_bootstrap);

    for (int index = 0; index < n_bootstrap; index++) {
        for (size_t offset = 0; offset < source.size(); offset++) {
            uint64_t raw = hala_rng_next_u64(&rng);
            draw[offset] = source[(size_t)(raw % source.size())];
        }
        hala_array_t* sample_arr = vec_to_arr(draw);
        if (!sample_arr) return ci;
        hala_estimate_record_t fit = dispatch_fit(fit_method, family, sample_arr, NULL, 100, 1.0e-8);
        if (fit.converged && std::isfinite(fit.estimates[param_idx]))
            estimates.push_back(fit.estimates[param_idx]);
        hala_array_decref(sample_arr);
    }

    if (estimates.size() < 2) return ci;
    std::sort(estimates.begin(), estimates.end());
    double alpha = 1.0 - confidence;
    ci.lower = percentile_sorted(estimates, 100.0 * alpha / 2.0);
    ci.upper = percentile_sorted(estimates, 100.0 * (1.0 - alpha / 2.0));
    ci.confidence = confidence;
    ci.point_estimate = base.estimates[param_idx];
    ci.param_index = param_idx;
    return ci;
}

extern "C" {

void hala_convergence_report_free(hala_convergence_report_t* report) {
    if (!report) return;
    if (report->loglik_trace) {
        hala_free(report->loglik_trace);
        report->loglik_trace = NULL;
    }
    report->trace_len = 0;
}

hala_estimate_record_t hala_mle_fit(
    hala_dist_family_t family, const hala_array_t* data,
    const double* initial, int max_iter, double tol
) {
    return dispatch_fit(HALA_EST_MLE, family, data, initial, max_iter, tol);
}

hala_estimate_record_t hala_mle_fit_verbose(
    hala_dist_family_t family, const hala_array_t* data,
    const double* initial, int max_iter, double tol,
    hala_convergence_report_t* report
) {
    hala_estimate_record_t result = dispatch_fit(HALA_EST_MLE, family, data, initial, max_iter, tol);
    if (report) {
        std::memset(report, 0, sizeof(*report));
        report->converged = result.converged;
        report->iterations = result.iterations;
        report->final_loglik = result.loglikelihood;
        report->gradient_norm = result.gradient_norm;
        report->param_change = 0.0;
        report->loglik_change = 0.0;
        report->loglik_trace = NULL;
        report->trace_len = 0;
        report->stop_reason = result.converged ? "converged" : "max_iter";
    }
    return result;
}

hala_estimate_record_t hala_mle_normal(const hala_array_t* data) { return mle_normal_core(data); }
hala_estimate_record_t hala_mle_exponential(const hala_array_t* data) { return mle_exponential_core(data); }
hala_estimate_record_t hala_mle_poisson(const hala_array_t* data) { return mle_poisson_core(data); }
hala_estimate_record_t hala_mle_bernoulli(const hala_array_t* data) { return mle_bernoulli_core(data); }
hala_estimate_record_t hala_mle_uniform(const hala_array_t* data) { return mle_uniform_core(data); }
hala_estimate_record_t hala_mle_gamma(const hala_array_t* data) { return mle_gamma_core(data, NULL, 100, 1.0e-8); }
hala_estimate_record_t hala_mle_weibull(const hala_array_t* data) { return mle_weibull_core(data, NULL, 100, 1.0e-8); }
hala_estimate_record_t hala_mle_lognormal(const hala_array_t* data) { return mle_lognormal_core(data); }
hala_estimate_record_t hala_mle_beta(const hala_array_t* data) { return mle_beta_core(data, NULL, 100, 1.0e-8); }
hala_estimate_record_t hala_mle_laplace(const hala_array_t* data) { return mle_laplace_core(data); }
hala_estimate_record_t hala_mle_cauchy(const hala_array_t* data) { return mle_cauchy_core(data); }
hala_estimate_record_t hala_mle_pareto(const hala_array_t* data) { return mle_pareto_core(data); }

hala_estimate_record_t hala_mom_fit(
    hala_dist_family_t family, const hala_array_t* data
) {
    return mom_fit_core(family, data);
}

hala_estimate_record_t hala_lmom_fit(
    hala_dist_family_t family, const hala_array_t* data
) {
    return lmom_fit_core(family, data);
}

void hala_lmoments(const hala_array_t* data,
    double* l1, double* l2, double* l3, double* l4
) {
    lmoments_core(data, l1, l2, l3, l4);
}

hala_ci_t hala_ci_wald(
    double estimate, double std_error, double confidence
) {
    hala_ci_t ci = make_ci(HALA_CI_WALD);
    if (!std::isfinite(estimate) || !std::isfinite(std_error) || std_error < 0.0
        || confidence <= 0.0 || confidence >= 1.0)
        return ci;

    double z_value = normal_ppf((1.0 + confidence) / 2.0);
    double margin = z_value * std_error;
    ci.lower = estimate - margin;
    ci.upper = estimate + margin;
    ci.confidence = confidence;
    ci.point_estimate = estimate;
    return ci;
}

hala_ci_t hala_ci_profile(
    hala_dist_family_t family, const hala_array_t* data,
    const hala_estimate_record_t* est, int param_idx, double confidence
) {
    hala_ci_t ci = make_ci(HALA_CI_PROFILE);
    if (!est || param_idx < 0 || param_idx >= est->n_params) return ci;

    double std_error = est->std_errors[param_idx];
    if (!std::isfinite(std_error) || std_error < 0.0) {
        double tmp[8];
        fill_mle_std_errors(family, data, est->estimates, est->n_params, tmp);
        std_error = tmp[param_idx];
    }
    ci = hala_ci_wald(est->estimates[param_idx], std_error, confidence);
    ci.method = HALA_CI_PROFILE;
    ci.param_index = param_idx;
    return ci;
}

hala_ci_t hala_ci_bootstrap(
    hala_dist_family_t family, const hala_array_t* data,
    hala_est_method_t fit_method, int param_idx,
    double confidence, int n_bootstrap, hala_ci_method_t ci_method
) {
    if (ci_method != HALA_CI_BOOTSTRAP_BCa)
        ci_method = HALA_CI_BOOTSTRAP_PERC;
    hala_ci_t ci = bootstrap_ci_core(
        family, data, fit_method, param_idx, confidence, n_bootstrap, ci_method
    );
    ci.method = ci_method;
    return ci;
}

hala_ci_t hala_ci_wilson(int successes, int trials, double confidence) {
    hala_ci_t ci = make_ci(HALA_CI_WILSON);
    if (trials <= 0 || successes < 0 || successes > trials || confidence <= 0.0 || confidence >= 1.0)
        return ci;

    double p_hat = (double)successes / (double)trials;
    double z_value = normal_ppf((1.0 + confidence) / 2.0);
    double denom = 1.0 + z_value * z_value / (double)trials;
    double center = (p_hat + z_value * z_value / (2.0 * (double)trials)) / denom;
    double margin = z_value * std::sqrt(
        p_hat * (1.0 - p_hat) / (double)trials
        + z_value * z_value / (4.0 * (double)trials * (double)trials)
    ) / denom;
    ci.lower = center - margin;
    ci.upper = center + margin;
    ci.confidence = confidence;
    ci.point_estimate = p_hat;
    return ci;
}

hala_ci_t hala_ci_clopper_pearson(int successes, int trials, double confidence) {
    hala_ci_t ci = make_ci(HALA_CI_CLOPPER_PEARSON);
    if (trials <= 0 || successes < 0 || successes > trials || confidence <= 0.0 || confidence >= 1.0)
        return ci;

    double alpha = 1.0 - confidence;
    ci.lower = (successes == 0) ? 0.0 : beta_quantile(alpha / 2.0, (double)successes, (double)(trials - successes + 1));
    ci.upper = (successes == trials) ? 1.0 : beta_quantile(1.0 - alpha / 2.0, (double)(successes + 1), (double)(trials - successes));
    ci.confidence = confidence;
    ci.point_estimate = (double)successes / (double)trials;
    return ci;
}

hala_ci_t hala_ci_jeffreys(int successes, int trials, double confidence) {
    hala_ci_t ci = make_ci(HALA_CI_JEFFREYS);
    if (trials <= 0 || successes < 0 || successes > trials || confidence <= 0.0 || confidence >= 1.0)
        return ci;

    double alpha = 1.0 - confidence;
    ci.lower = beta_quantile(alpha / 2.0, (double)successes + 0.5, (double)(trials - successes) + 0.5);
    ci.upper = beta_quantile(1.0 - alpha / 2.0, (double)successes + 0.5, (double)(trials - successes) + 0.5);
    ci.confidence = confidence;
    ci.point_estimate = (double)successes / (double)trials;
    return ci;
}

hala_ci_t hala_ci_mean(const hala_array_t* data, double confidence) {
    hala_ci_t ci = make_ci(HALA_CI_WALD);
    if (!sample_is_valid(data, 2) || confidence <= 0.0 || confidence >= 1.0) return ci;

    std::vector<double> sample = to_vec(data);
    double estimate = mean_of(sample);
    double variance = variance_of(sample, 1);
    double std_error = std::sqrt(variance / (double)sample.size());
    double critical = t_ppf((1.0 + confidence) / 2.0, (double)(sample.size() - 1));
    double margin = critical * std_error;
    ci.lower = estimate - margin;
    ci.upper = estimate + margin;
    ci.confidence = confidence;
    ci.point_estimate = estimate;
    return ci;
}

hala_ci_t hala_ci_variance(const hala_array_t* data, double confidence) {
    hala_ci_t ci = make_ci(HALA_CI_WALD);
    if (!sample_is_valid(data, 2) || confidence <= 0.0 || confidence >= 1.0) return ci;

    std::vector<double> sample = to_vec(data);
    double estimate = variance_of(sample, 1);
    double alpha = 1.0 - confidence;
    double df = (double)sample.size() - 1.0;
    double chi2_lower = chi2_ppf(alpha / 2.0, df);
    double chi2_upper = chi2_ppf(1.0 - alpha / 2.0, df);
    ci.lower = df * estimate / chi2_upper;
    ci.upper = df * estimate / chi2_lower;
    ci.confidence = confidence;
    ci.point_estimate = estimate;
    return ci;
}

hala_ci_t hala_ci_mean_diff(
    const hala_array_t* x, const hala_array_t* y, double confidence
) {
    hala_ci_t ci = make_ci(HALA_CI_WALD);
    if (!sample_is_valid(x, 2) || !sample_is_valid(y, 2) || confidence <= 0.0 || confidence >= 1.0)
        return ci;

    std::vector<double> xs = to_vec(x);
    std::vector<double> ys = to_vec(y);
    double mx = mean_of(xs);
    double my = mean_of(ys);
    double vx = variance_of(xs, 1);
    double vy = variance_of(ys, 1);
    double nx = (double)xs.size();
    double ny = (double)ys.size();
    double estimate = mx - my;
    double std_error = std::sqrt(vx / nx + vy / ny);
    double numerator = (vx / nx + vy / ny) * (vx / nx + vy / ny);
    double denominator = (vx * vx) / (nx * nx * std::max(nx - 1.0, 1.0))
        + (vy * vy) / (ny * ny * std::max(ny - 1.0, 1.0));
    double df = denominator > 0.0 ? numerator / denominator : std::max(nx + ny - 2.0, 1.0);
    double critical = t_ppf((1.0 + confidence) / 2.0, df);
    double margin = critical * std_error;
    ci.lower = estimate - margin;
    ci.upper = estimate + margin;
    ci.confidence = confidence;
    ci.point_estimate = estimate;
    return ci;
}

hala_array_t* hala_fisher_information(
    hala_dist_family_t family, const hala_array_t* data,
    const double* params, int n_params
) {
    return numerical_fisher_information(family, data, params, n_params);
}

void hala_mle_std_errors(
    hala_dist_family_t family, const hala_array_t* data,
    const double* params, int n_params, double* std_errors
) {
    if (!std_errors) return;
    fill_mle_std_errors(family, data, params, n_params, std_errors);
}

void hala_gmm_result_free(hala_gmm_result_t* r) {
    if (!r) return;
    if (r->weights) hala_free(r->weights);
    if (r->means) hala_free(r->means);
    if (r->variances) hala_free(r->variances);
    r->weights = NULL;
    r->means = NULL;
    r->variances = NULL;
}

void hala_mixture_result_free(hala_mixture_result_t* r) {
    if (!r) return;
    if (r->weights) hala_free(r->weights);
    if (r->components) hala_free(r->components);
    r->weights = NULL;
    r->components = NULL;
}

hala_bootstrap_result_t hala_bootstrap_mean(const hala_array_t* data, int n_bootstrap) {
    return bootstrap_custom_core(data, n_bootstrap, statistic_mean);
}

hala_bootstrap_result_t hala_bootstrap_median(const hala_array_t* data, int n_bootstrap) {
    return bootstrap_custom_core(data, n_bootstrap, statistic_median);
}

hala_bootstrap_result_t hala_bootstrap_var(const hala_array_t* data, int n_bootstrap) {
    return bootstrap_custom_core(data, n_bootstrap, statistic_variance);
}

hala_bootstrap_result_t hala_bootstrap_custom(
    const hala_array_t* data, int n_bootstrap,
    double (*statistic)(const hala_array_t*)
) {
    return bootstrap_custom_core(data, n_bootstrap, statistic);
}

void hala_bootstrap_result_free(hala_bootstrap_result_t* r) {
    if (!r) return;
    if (r->samples) {
        hala_free(r->samples);
        r->samples = NULL;
    }
    r->n_samples = 0;
}

hala_jackknife_result_t hala_jackknife_mean(const hala_array_t* data) {
    return jackknife_custom_core(data, statistic_mean);
}

hala_jackknife_result_t hala_jackknife_var(const hala_array_t* data) {
    return jackknife_custom_core(data, statistic_variance);
}

hala_jackknife_result_t hala_jackknife_custom(
    const hala_array_t* data, double (*statistic)(const hala_array_t*)
) {
    return jackknife_custom_core(data, statistic);
}

static double kernel_value(hala_kde_kernel_t kernel, double u) {
    double abs_u = std::fabs(u);
    switch (kernel) {
    case HALA_KDE_GAUSSIAN:
        return std::exp(-0.5 * u * u) / std::sqrt(2.0 * M_PI);
    case HALA_KDE_EPANECHNIKOV:
        return abs_u <= 1.0 ? 0.75 * (1.0 - u * u) : 0.0;
    case HALA_KDE_TRIANGULAR:
        return abs_u <= 1.0 ? 1.0 - abs_u : 0.0;
    case HALA_KDE_BIWEIGHT:
        return abs_u <= 1.0 ? 15.0 / 16.0 * (1.0 - u * u) * (1.0 - u * u) : 0.0;
    case HALA_KDE_COSINE:
        return abs_u <= 1.0 ? (M_PI / 4.0) * std::cos(M_PI * u / 2.0) : 0.0;
    case HALA_KDE_TOPHAT:
        return abs_u <= 1.0 ? 0.5 : 0.0;
    default:
        return 0.0;
    }
}

static double kernel_cdf(hala_kde_kernel_t kernel, double u) {
    if (u <= -1.0) return kernel == HALA_KDE_GAUSSIAN ? 0.5 * (1.0 + hala_erf(u / std::sqrt(2.0))) : 0.0;
    if (u >= 1.0) return kernel == HALA_KDE_GAUSSIAN ? 0.5 * (1.0 + hala_erf(u / std::sqrt(2.0))) : 1.0;
    switch (kernel) {
    case HALA_KDE_GAUSSIAN:
        return 0.5 * (1.0 + hala_erf(u / std::sqrt(2.0)));
    case HALA_KDE_EPANECHNIKOV:
        return 0.5 + 0.75 * u - 0.25 * u * u * u;
    case HALA_KDE_TRIANGULAR:
        return (u < 0.0) ? 0.5 * (u + 1.0) * (u + 1.0) : 1.0 - 0.5 * (1.0 - u) * (1.0 - u);
    case HALA_KDE_BIWEIGHT:
        return 0.5 + 15.0 * u / 16.0 - 5.0 * u * u * u / 8.0 + 3.0 * std::pow(u, 5.0) / 16.0;
    case HALA_KDE_COSINE:
        return 0.5 + 0.5 * std::sin(M_PI * u / 2.0);
    case HALA_KDE_TOPHAT:
        return 0.5 * (u + 1.0);
    default:
        return NAN;
    }
}

double hala_kde_bandwidth_silverman(const hala_array_t* data) {
    if (!sample_is_valid(data, 2)) return 1.0;
    std::vector<double> sample = to_vec(data);
    double std_value = std::sqrt(variance_of(sample, 1));
    double bandwidth = 1.06 * std_value * std::pow((double)sample.size(), -0.2);
    if (!std::isfinite(bandwidth) || bandwidth <= 0.0) return 1.0;
    return bandwidth;
}

double hala_kde_bandwidth_scott(const hala_array_t* data) {
    if (!sample_is_valid(data, 2)) return 1.0;
    std::vector<double> sample = to_vec(data);
    double std_value = std::sqrt(variance_of(sample, 1));
    double bandwidth = std_value * std::pow((double)sample.size(), -0.2);
    if (!std::isfinite(bandwidth) || bandwidth <= 0.0) return 1.0;
    return bandwidth;
}

hala_kde_t hala_kde_create(
    const hala_array_t* data, hala_kde_kernel_t kernel, double bandwidth
) {
    hala_kde_t kde;
    kde.data = data;
    kde.kernel = kernel;
    kde.n = data ? data->size : 0;
    kde.bandwidth = bandwidth;
    if (!std::isfinite(kde.bandwidth) || kde.bandwidth <= 0.0)
        kde.bandwidth = hala_kde_bandwidth_silverman(data);
    if (!std::isfinite(kde.bandwidth) || kde.bandwidth <= 0.0)
        kde.bandwidth = 1.0;
    return kde;
}

double hala_kde_pdf(const hala_kde_t* kde, double x) {
    if (!kde || !sample_is_valid(kde->data, 1) || kde->bandwidth <= 0.0) return NAN;
    double total = 0.0;
    for (int64_t i = 0; i < kde->n; i++) {
        double xi = hala_array_get_f64(kde->data, i);
        total += kernel_value(kde->kernel, (x - xi) / kde->bandwidth);
    }
    return total / ((double)kde->n * kde->bandwidth);
}

hala_array_t* hala_kde_pdf_array(
    const hala_kde_t* kde, const hala_array_t* points
) {
    if (!kde || !sample_is_valid(points, 1)) return NULL;
    hala_array_t* output = hala_array_zeros(points->ndim, points->shape, HALA_F64);
    if (!output) return NULL;
    for (int64_t i = 0; i < points->size; i++) {
        double x = hala_array_get_f64(points, i);
        hala_array_set_f64(output, i, hala_kde_pdf(kde, x));
    }
    return output;
}

double hala_kde_cdf(const hala_kde_t* kde, double x) {
    if (!kde || !sample_is_valid(kde->data, 1) || kde->bandwidth <= 0.0) return NAN;
    double total = 0.0;
    for (int64_t i = 0; i < kde->n; i++) {
        double xi = hala_array_get_f64(kde->data, i);
        total += kernel_cdf(kde->kernel, (x - xi) / kde->bandwidth);
    }
    return total / (double)kde->n;
}

} /* extern "C" */
