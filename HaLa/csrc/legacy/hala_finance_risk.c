/**
 * hala_finance_risk.c -- Risk metrics, portfolio optimization, time series
 *
 * Pure C11, no external dependencies.
 */
#include "../include/hala_finance.h"
#include "../include/hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

/* ── Internal helpers ─────────────────────────────────────────────── */

static int _cmp_dbl(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}

static double _mean(const double *x, int n) {
    double s = 0;
    for (int i = 0; i < n; i++) s += x[i];
    return s / n;
}

static double _variance(const double *x, int n) {
    double m = _mean(x, n), s = 0;
    for (int i = 0; i < n; i++) { double d = x[i] - m; s += d * d; }
    return s / (n - 1);
}

static double _std(const double *x, int n) {
    return sqrt(_variance(x, n));
}

static double _covariance(const double *a, const double *b, int n) {
    double ma = _mean(a, n), mb = _mean(b, n), s = 0;
    for (int i = 0; i < n; i++) s += (a[i] - ma) * (b[i] - mb);
    return s / (n - 1);
}

/* Rational approximation of inverse normal CDF (Abramowitz & Stegun) */
static double _norm_ppf(double p) {
    if (p <= 0) return -INFINITY;
    if (p >= 1) return INFINITY;
    if (p < 0.5) return -_norm_ppf(1.0 - p);
    double t = sqrt(-2.0 * log(1.0 - p));
    double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
    double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
    return t - (c0 + c1 * t + c2 * t * t) / (1.0 + d1 * t + d2 * t * t + d3 * t * t * t);
}

/* ── Risk Metrics ─────────────────────────────────────────────────── */

double hala_fin_var_historical(const double *returns, int n, double confidence) {
    if (n <= 0) return 0;
    double *sorted = (double *)malloc(n * sizeof(double));
    memcpy(sorted, returns, n * sizeof(double));
    qsort(sorted, n, sizeof(double), _cmp_dbl);
    int idx = (int)((1.0 - confidence) * n);
    if (idx < 0) idx = 0;
    if (idx >= n) idx = n - 1;
    double val = -sorted[idx];
    free(sorted);
    return val;
}

double hala_fin_var_parametric(const double *returns, int n, double confidence) {
    if (n <= 1) return 0;
    double m = _mean(returns, n);
    double s = _std(returns, n);
    double z = _norm_ppf(confidence);
    return -(m - z * s);
}

double hala_fin_cvar(const double *returns, int n, double confidence) {
    if (n <= 0) return 0;
    double *sorted = (double *)malloc(n * sizeof(double));
    memcpy(sorted, returns, n * sizeof(double));
    qsort(sorted, n, sizeof(double), _cmp_dbl);
    int cutoff = (int)((1.0 - confidence) * n);
    if (cutoff < 1) cutoff = 1;
    double sum = 0;
    for (int i = 0; i < cutoff; i++) sum += sorted[i];
    free(sorted);
    return -(sum / cutoff);
}

double hala_fin_max_drawdown(const double *prices, int n) {
    if (n <= 1) return 0;
    double peak = prices[0], max_dd = 0;
    for (int i = 1; i < n; i++) {
        if (prices[i] > peak) peak = prices[i];
        double dd = (peak - prices[i]) / peak;
        if (dd > max_dd) max_dd = dd;
    }
    return max_dd;
}

double hala_fin_sharpe_ratio(const double *returns, int n, double rf) {
    if (n <= 1) return 0;
    double m = _mean(returns, n);
    double s = _std(returns, n);
    return (s > 1e-15) ? (m - rf) / s : 0;
}

double hala_fin_sortino_ratio(const double *returns, int n, double rf) {
    if (n <= 1) return 0;
    double m = _mean(returns, n);
    double sum_sq = 0;
    int cnt = 0;
    for (int i = 0; i < n; i++) {
        double d = returns[i] - rf;
        if (d < 0) { sum_sq += d * d; cnt++; }
    }
    double ds = (cnt > 0) ? sqrt(sum_sq / cnt) : 0;
    return (ds > 1e-15) ? (m - rf) / ds : 0;
}

double hala_fin_calmar_ratio(const double *returns, int n, double rf) {
    if (n <= 1) return 0;
    /* Reconstruct prices from returns to compute drawdown */
    double *prices = (double *)malloc((n + 1) * sizeof(double));
    prices[0] = 100.0;
    for (int i = 0; i < n; i++) prices[i + 1] = prices[i] * (1.0 + returns[i]);
    double dd = hala_fin_max_drawdown(prices, n + 1);
    free(prices);
    double ann_ret = _mean(returns, n) * 252.0; /* assume daily */
    return (dd > 1e-15) ? (ann_ret - rf) / dd : 0;
}

double hala_fin_beta(const double *returns, const double *benchmark, int n) {
    if (n <= 1) return 0;
    double cov = _covariance(returns, benchmark, n);
    double var_b = _variance(benchmark, n);
    return (var_b > 1e-15) ? cov / var_b : 0;
}

double hala_fin_tracking_error(const double *returns, const double *benchmark, int n) {
    if (n <= 1) return 0;
    double *diff = (double *)malloc(n * sizeof(double));
    for (int i = 0; i < n; i++) diff[i] = returns[i] - benchmark[i];
    double te = _std(diff, n);
    free(diff);
    return te;
}

double hala_fin_information_ratio(const double *returns, const double *benchmark, int n) {
    if (n <= 1) return 0;
    double *diff = (double *)malloc(n * sizeof(double));
    for (int i = 0; i < n; i++) diff[i] = returns[i] - benchmark[i];
    double m = _mean(diff, n);
    double s = _std(diff, n);
    free(diff);
    return (s > 1e-15) ? m / s : 0;
}

/* ── Portfolio Optimization ───────────────────────────────────────── */

double hala_fin_portfolio_return(const double *weights, const double *returns, int n) {
    double s = 0;
    for (int i = 0; i < n; i++) s += weights[i] * returns[i];
    return s;
}

double hala_fin_portfolio_variance(const double *weights, const double *cov_matrix, int n) {
    double s = 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            s += weights[i] * weights[j] * cov_matrix[i * n + j];
    return s;
}

/* Gauss-Jordan inversion of n×n matrix (in-place augmented) */
static int _invert_matrix(const double *A, int n, double *inv) {
    double *aug = (double *)calloc(n * 2 * n, sizeof(double));
    for (int i = 0; i < n; i++) {
        memcpy(aug + i * 2 * n, A + i * n, n * sizeof(double));
        aug[i * 2 * n + n + i] = 1.0;
    }
    for (int col = 0; col < n; col++) {
        /* Partial pivoting */
        int pivot = col;
        double max_val = fabs(aug[col * 2 * n + col]);
        for (int row = col + 1; row < n; row++) {
            double v = fabs(aug[row * 2 * n + col]);
            if (v > max_val) { max_val = v; pivot = row; }
        }
        if (max_val < 1e-14) { free(aug); return -1; }
        if (pivot != col) {
            for (int k = 0; k < 2 * n; k++) {
                double tmp = aug[col * 2 * n + k];
                aug[col * 2 * n + k] = aug[pivot * 2 * n + k];
                aug[pivot * 2 * n + k] = tmp;
            }
        }
        double diag = aug[col * 2 * n + col];
        for (int k = 0; k < 2 * n; k++) aug[col * 2 * n + k] /= diag;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double factor = aug[row * 2 * n + col];
            for (int k = 0; k < 2 * n; k++)
                aug[row * 2 * n + k] -= factor * aug[col * 2 * n + k];
        }
    }
    for (int i = 0; i < n; i++)
        memcpy(inv + i * n, aug + i * 2 * n + n, n * sizeof(double));
    free(aug);
    return 0;
}

void hala_fin_min_variance_weights(const double *cov_matrix, int n, double *out_weights) {
    double *inv = (double *)malloc(n * n * sizeof(double));
    if (_invert_matrix(cov_matrix, n, inv) != 0) {
        /* Fallback: equal weights */
        for (int i = 0; i < n; i++) out_weights[i] = 1.0 / n;
        free(inv);
        return;
    }
    /* w = inv(Cov) * 1 / (1' * inv(Cov) * 1) */
    double *ones_inv = (double *)calloc(n, sizeof(double));
    double denom = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) ones_inv[i] += inv[i * n + j];
        denom += ones_inv[i];
    }
    for (int i = 0; i < n; i++)
        out_weights[i] = (fabs(denom) > 1e-15) ? ones_inv[i] / denom : 1.0 / n;
    free(inv);
    free(ones_inv);
}

void hala_fin_max_sharpe_weights(const double *expected_returns, const double *cov_matrix,
                                  int n, double rf, double *out_weights) {
    double *inv = (double *)malloc(n * n * sizeof(double));
    if (_invert_matrix(cov_matrix, n, inv) != 0) {
        for (int i = 0; i < n; i++) out_weights[i] = 1.0 / n;
        free(inv);
        return;
    }
    /* w = inv(Cov) * (mu - rf) / sum */
    double *excess = (double *)malloc(n * sizeof(double));
    for (int i = 0; i < n; i++) excess[i] = expected_returns[i] - rf;
    double sum = 0;
    for (int i = 0; i < n; i++) {
        out_weights[i] = 0;
        for (int j = 0; j < n; j++) out_weights[i] += inv[i * n + j] * excess[j];
        sum += out_weights[i];
    }
    if (fabs(sum) > 1e-15)
        for (int i = 0; i < n; i++) out_weights[i] /= sum;
    else
        for (int i = 0; i < n; i++) out_weights[i] = 1.0 / n;
    free(inv);
    free(excess);
}

void hala_fin_risk_parity_weights(const double *cov_matrix, int n, double *out_weights,
                                   double tol, int max_iter) {
    /* Initialize equal weights */
    for (int i = 0; i < n; i++) out_weights[i] = 1.0 / n;
    double *risk_contrib = (double *)malloc(n * sizeof(double));

    for (int iter = 0; iter < max_iter; iter++) {
        /* Compute sigma_p and marginal risk contributions */
        double port_var = hala_fin_portfolio_variance(out_weights, cov_matrix, n);
        double port_std = sqrt(port_var);
        if (port_std < 1e-15) break;

        /* Marginal risk: (Cov * w) / sigma_p */
        double target_rc = port_std / n;
        double max_diff = 0;
        for (int i = 0; i < n; i++) {
            double mrc = 0;
            for (int j = 0; j < n; j++) mrc += cov_matrix[i * n + j] * out_weights[j];
            risk_contrib[i] = out_weights[i] * mrc / port_std;
            double diff = fabs(risk_contrib[i] - target_rc);
            if (diff > max_diff) max_diff = diff;
        }
        if (max_diff < tol) break;

        /* Update: w_i *= target_rc / rc_i */
        double sum = 0;
        for (int i = 0; i < n; i++) {
            if (risk_contrib[i] > 1e-15)
                out_weights[i] *= target_rc / risk_contrib[i];
            sum += out_weights[i];
        }
        for (int i = 0; i < n; i++) out_weights[i] /= sum;
    }
    free(risk_contrib);
}

void hala_fin_efficient_frontier(const double *expected_returns, const double *cov_matrix,
                                  int n, int n_points, double *out_returns, double *out_risks) {
    /* Find min and max expected return */
    double min_r = expected_returns[0], max_r = expected_returns[0];
    for (int i = 1; i < n; i++) {
        if (expected_returns[i] < min_r) min_r = expected_returns[i];
        if (expected_returns[i] > max_r) max_r = expected_returns[i];
    }

    double *w = (double *)malloc(n * sizeof(double));
    for (int p = 0; p < n_points; p++) {
        double target = min_r + (max_r - min_r) * p / (n_points - 1);
        out_returns[p] = target;

        /* Simple: interpolate between min-var and max-return asset */
        hala_fin_min_variance_weights(cov_matrix, n, w);
        double mv_ret = hala_fin_portfolio_return(w, expected_returns, n);
        double mv_var = hala_fin_portfolio_variance(w, cov_matrix, n);

        /* Blend toward target */
        if (fabs(max_r - mv_ret) > 1e-15) {
            double alpha = (target - mv_ret) / (max_r - mv_ret);
            if (alpha < 0) alpha = 0;
            if (alpha > 1) alpha = 1;
            /* Find max-return asset */
            int max_idx = 0;
            for (int i = 1; i < n; i++)
                if (expected_returns[i] > expected_returns[max_idx]) max_idx = i;
            for (int i = 0; i < n; i++)
                w[i] = (1.0 - alpha) * w[i] + alpha * (i == max_idx ? 1.0 : 0.0);
        }
        out_risks[p] = sqrt(hala_fin_portfolio_variance(w, cov_matrix, n));
    }
    free(w);
}

/* ── Time Series ──────────────────────────────────────────────────── */

void hala_fin_log_returns(const double *prices, int n, double *out) {
    for (int i = 1; i < n; i++)
        out[i - 1] = log(prices[i] / prices[i - 1]);
}

void hala_fin_simple_returns(const double *prices, int n, double *out) {
    for (int i = 1; i < n; i++)
        out[i - 1] = (prices[i] - prices[i - 1]) / prices[i - 1];
}

void hala_fin_rolling_mean(const double *data, int n, int window, double *out) {
    if (window <= 0 || window > n) return;
    double sum = 0;
    for (int i = 0; i < window; i++) sum += data[i];
    out[0] = sum / window;
    for (int i = window; i < n; i++) {
        sum += data[i] - data[i - window];
        out[i - window + 1] = sum / window;
    }
}

void hala_fin_rolling_std(const double *data, int n, int window, double *out) {
    if (window <= 1 || window > n) return;
    for (int i = 0; i <= n - window; i++) {
        double m = 0;
        for (int j = 0; j < window; j++) m += data[i + j];
        m /= window;
        double s = 0;
        for (int j = 0; j < window; j++) {
            double d = data[i + j] - m;
            s += d * d;
        }
        out[i] = sqrt(s / (window - 1));
    }
}

void hala_fin_ewma(const double *data, int n, double alpha, double *out) {
    if (n <= 0) return;
    out[0] = data[0];
    for (int i = 1; i < n; i++)
        out[i] = alpha * data[i] + (1.0 - alpha) * out[i - 1];
}

double hala_fin_autocorrelation(const double *data, int n, int lag) {
    if (lag >= n || lag < 0 || n <= 1) return 0;
    double m = _mean(data, n);
    double num = 0, den = 0;
    for (int i = 0; i < n; i++) den += (data[i] - m) * (data[i] - m);
    for (int i = lag; i < n; i++) num += (data[i] - m) * (data[i - lag] - m);
    return (den > 1e-15) ? num / den : 0;
}

void hala_fin_garch11_fit(const double *returns, int n,
                           double *omega, double *alpha, double *beta,
                           int max_iter, double tol) {
    /* Variance targeting initialization */
    double var_r = _variance(returns, n);
    double a = 0.1, b = 0.85;
    double o = var_r * (1.0 - a - b);
    if (o < 1e-10) o = 1e-10;

    double *h = (double *)malloc(n * sizeof(double));
    double best_ll = -INFINITY;
    double best_o = o, best_a = a, best_b = b;

    /* Simple grid search + refinement */
    for (int iter = 0; iter < max_iter; iter++) {
        /* Compute conditional variances */
        h[0] = var_r;
        for (int t = 1; t < n; t++)
            h[t] = o + a * returns[t - 1] * returns[t - 1] + b * h[t - 1];

        /* Log-likelihood */
        double ll = 0;
        for (int t = 0; t < n; t++) {
            if (h[t] < 1e-15) h[t] = 1e-15;
            ll += -0.5 * (log(2.0 * M_PI) + log(h[t]) + returns[t] * returns[t] / h[t]);
        }

        if (ll > best_ll) {
            best_ll = ll;
            best_o = o; best_a = a; best_b = b;
        }

        /* Gradient-free: small perturbations */
        double step = 0.001 / (1.0 + iter * 0.01);
        double da = step * (2.0 * ((double)rand() / RAND_MAX) - 1.0);
        double db = step * (2.0 * ((double)rand() / RAND_MAX) - 1.0);

        double new_a = a + da, new_b = b + db;
        if (new_a < 0.001) new_a = 0.001;
        if (new_b < 0.001) new_b = 0.001;
        if (new_a + new_b >= 0.999) continue;

        a = new_a; b = new_b;
        o = var_r * (1.0 - a - b);
        if (o < 1e-10) o = 1e-10;
    }

    *omega = best_o;
    *alpha = best_a;
    *beta = best_b;
    free(h);
}

/* ── Self-tests ───────────────────────────────────────────────────── */

static int _tests_passed, _tests_failed;

static void _check(const char *name, int cond) {
    if (cond) { _tests_passed++; }
    else { _tests_failed++; printf("  FAIL: %s\n", name); }
}

void hala_finance_run_tests(void) {
    printf("=== hala_finance tests ===\n");
    _tests_passed = _tests_failed = 0;

    /* Test VaR */
    {
        double rets[] = {-0.05, -0.03, -0.01, 0.0, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06};
        double var_h = hala_fin_var_historical(rets, 10, 0.95);
        _check("VaR historical > 0", var_h > 0);
        double var_p = hala_fin_var_parametric(rets, 10, 0.95);
        _check("VaR parametric > 0", var_p > 0);
        double cvar = hala_fin_cvar(rets, 10, 0.95);
        _check("CVaR >= VaR", cvar >= var_h - 0.01);
    }

    /* Test Sharpe */
    {
        double rets[] = {0.01, 0.02, 0.015, 0.01, 0.025};
        double sr = hala_fin_sharpe_ratio(rets, 5, 0.0);
        _check("Sharpe > 0 for positive returns", sr > 0);
    }

    /* Test max drawdown */
    {
        double prices[] = {100, 110, 105, 95, 100, 90};
        double dd = hala_fin_max_drawdown(prices, 6);
        /* Peak 110, trough 90 => dd = 20/110 ≈ 0.1818 */
        _check("Max drawdown ~18%", fabs(dd - 20.0 / 110.0) < 0.01);
    }

    /* Test portfolio return */
    {
        double w[] = {0.5, 0.3, 0.2};
        double r[] = {0.10, 0.05, 0.08};
        double pr = hala_fin_portfolio_return(w, r, 3);
        _check("Portfolio return", fabs(pr - 0.081) < 0.001);
    }

    /* Test portfolio variance */
    {
        double w[] = {0.5, 0.5};
        double cov[] = {0.04, 0.01, 0.01, 0.09};
        double pv = hala_fin_portfolio_variance(w, cov, 2);
        /* 0.25*0.04 + 2*0.25*0.01 + 0.25*0.09 = 0.01+0.005+0.0225 = 0.0375 */
        _check("Portfolio variance", fabs(pv - 0.0375) < 0.001);
    }

    /* Test log returns */
    {
        double prices[] = {100, 105, 110};
        double lr[2];
        hala_fin_log_returns(prices, 3, lr);
        _check("Log return[0]", fabs(lr[0] - log(1.05)) < 1e-10);
    }

    /* Test rolling mean */
    {
        double data[] = {1, 2, 3, 4, 5};
        double rm[3];
        hala_fin_rolling_mean(data, 5, 3, rm);
        _check("Rolling mean[0] = 2", fabs(rm[0] - 2.0) < 1e-10);
        _check("Rolling mean[2] = 4", fabs(rm[2] - 4.0) < 1e-10);
    }

    /* Test EWMA */
    {
        double data[] = {1, 2, 3, 4, 5};
        double ew[5];
        hala_fin_ewma(data, 5, 0.5, ew);
        _check("EWMA[0] = 1", fabs(ew[0] - 1.0) < 1e-10);
        _check("EWMA monotone", ew[4] > ew[0]);
    }

    /* Test beta */
    {
        double r[] = {0.01, 0.02, -0.01, 0.03, 0.0};
        double b[] = {0.005, 0.01, -0.005, 0.015, 0.0};
        double beta = hala_fin_beta(r, b, 5);
        _check("Beta ~ 2", fabs(beta - 2.0) < 0.1);
    }

    /* Test BS call-put parity (from options file) */
    {
        double call = hala_fin_bs_price(100, 100, 1.0, 0.05, 0.2, 0.0, 1);
        double put  = hala_fin_bs_price(100, 100, 1.0, 0.05, 0.2, 0.0, 0);
        double parity = call - put - (100 - 100 * exp(-0.05));
        _check("BS call-put parity", fabs(parity) < 0.01);
    }

    /* Test bond price */
    {
        double bp = hala_fin_bond_price(1000, 0.05, 0.05, 10, 2);
        _check("Par bond price ~ 1000", fabs(bp - 1000.0) < 1.0);
    }

    printf("  Results: %d passed, %d failed\n", _tests_passed, _tests_failed);
    printf("=== hala_finance tests done ===\n");
}
