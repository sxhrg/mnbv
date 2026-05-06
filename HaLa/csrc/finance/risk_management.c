/**
 * risk_management.c -- Risk metrics and management
 *
 * VaR, CVaR, risk measures, stress testing
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Comparison function for qsort */
static int compare_double(const void *a, const void *b) {
    double diff = *(const double*)a - *(const double*)b;
    return (diff > 0) - (diff < 0);
}

/* Historical VaR */
double hala_fin_var_historical(const double *returns, int n, double confidence) {
    if (n <= 0) return 0.0;

    double *sorted = (double*)malloc(n * sizeof(double));
    if (!sorted) return 0.0;

    memcpy(sorted, returns, n * sizeof(double));
    qsort(sorted, n, sizeof(double), compare_double);

    int idx = (int)((1.0 - confidence) * n);
    if (idx >= n) idx = n - 1;
    if (idx < 0) idx = 0;

    double var = -sorted[idx];
    free(sorted);
    return var;
}

/* Parametric VaR (assumes normal distribution) */
double hala_fin_var_parametric(const double *returns, int n, double confidence) {
    if (n <= 0) return 0.0;

    /* Calculate mean and std */
    double sum = 0.0, sum_sq = 0.0;
    for (int i = 0; i < n; i++) {
        sum += returns[i];
        sum_sq += returns[i] * returns[i];
    }

    double mean = sum / n;
    double variance = sum_sq / n - mean * mean;
    double std = sqrt(variance);

    /* Z-score for confidence level (approximation) */
    double z;
    if (confidence >= 0.99) z = 2.326;
    else if (confidence >= 0.95) z = 1.645;
    else if (confidence >= 0.90) z = 1.282;
    else z = 1.645;

    return -(mean - z * std);
}

/* Conditional VaR (Expected Shortfall) */
double hala_fin_cvar(const double *returns, int n, double confidence) {
    if (n <= 0) return 0.0;

    double *sorted = (double*)malloc(n * sizeof(double));
    if (!sorted) return 0.0;

    memcpy(sorted, returns, n * sizeof(double));
    qsort(sorted, n, sizeof(double), compare_double);

    int cutoff = (int)((1.0 - confidence) * n);
    if (cutoff <= 0) cutoff = 1;

    double sum = 0.0;
    for (int i = 0; i < cutoff; i++) {
        sum += sorted[i];
    }

    double cvar = -sum / cutoff;
    free(sorted);
    return cvar;
}

/* Maximum drawdown */
double hala_fin_max_drawdown(const double *prices, int n) {
    if (n <= 0) return 0.0;

    double max_price = prices[0];
    double max_dd = 0.0;

    for (int i = 1; i < n; i++) {
        if (prices[i] > max_price) {
            max_price = prices[i];
        }

        double dd = (max_price - prices[i]) / max_price;
        if (dd > max_dd) {
            max_dd = dd;
        }
    }

    return max_dd;
}

/* Sharpe ratio */
double hala_fin_sharpe_ratio(const double *returns, int n, double rf) {
    if (n <= 0) return 0.0;

    double sum = 0.0, sum_sq = 0.0;
    for (int i = 0; i < n; i++) {
        double excess = returns[i] - rf;
        sum += excess;
        sum_sq += excess * excess;
    }

    double mean = sum / n;
    double variance = sum_sq / n - mean * mean;
    double std = sqrt(variance);

    return (std > 0.0) ? (mean / std) : 0.0;
}

/* Sortino ratio (downside deviation) */
double hala_fin_sortino_ratio(const double *returns, int n, double rf) {
    if (n <= 0) return 0.0;

    double sum = 0.0;
    double downside_sum = 0.0;
    int downside_count = 0;

    for (int i = 0; i < n; i++) {
        double excess = returns[i] - rf;
        sum += excess;

        if (excess < 0.0) {
            downside_sum += excess * excess;
            downside_count++;
        }
    }

    double mean = sum / n;
    double downside_std = (downside_count > 0) ?
                          sqrt(downside_sum / downside_count) : 0.0;

    return (downside_std > 0.0) ? (mean / downside_std) : 0.0;
}

/* Calmar ratio */
double hala_fin_calmar_ratio(const double *returns, int n, double rf) {
    if (n <= 0) return 0.0;

    /* Calculate cumulative returns to get prices */
    double *prices = (double*)malloc((n + 1) * sizeof(double));
    if (!prices) return 0.0;

    prices[0] = 1.0;
    for (int i = 0; i < n; i++) {
        prices[i + 1] = prices[i] * (1.0 + returns[i]);
    }

    double max_dd = hala_fin_max_drawdown(prices, n + 1);
    free(prices);

    /* Annualized return */
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        sum += returns[i] - rf;
    }
    double mean_excess = sum / n;

    return (max_dd > 0.0) ? (mean_excess / max_dd) : 0.0;
}

/* Beta */
double hala_fin_beta(const double *returns, const double *benchmark, int n) {
    if (n <= 0) return 0.0;

    double sum_r = 0.0, sum_b = 0.0;
    for (int i = 0; i < n; i++) {
        sum_r += returns[i];
        sum_b += benchmark[i];
    }

    double mean_r = sum_r / n;
    double mean_b = sum_b / n;

    double cov = 0.0, var_b = 0.0;
    for (int i = 0; i < n; i++) {
        double dr = returns[i] - mean_r;
        double db = benchmark[i] - mean_b;
        cov += dr * db;
        var_b += db * db;
    }

    cov /= n;
    var_b /= n;

    return (var_b > 0.0) ? (cov / var_b) : 0.0;
}

/* Tracking error */
double hala_fin_tracking_error(const double *returns, const double *benchmark, int n) {
    if (n <= 0) return 0.0;

    double sum = 0.0, sum_sq = 0.0;
    for (int i = 0; i < n; i++) {
        double diff = returns[i] - benchmark[i];
        sum += diff;
        sum_sq += diff * diff;
    }

    double mean = sum / n;
    double variance = sum_sq / n - mean * mean;

    return sqrt(variance);
}

/* Information ratio */
double hala_fin_information_ratio(const double *returns, const double *benchmark, int n) {
    if (n <= 0) return 0.0;

    double sum = 0.0, sum_sq = 0.0;
    for (int i = 0; i < n; i++) {
        double diff = returns[i] - benchmark[i];
        sum += diff;
        sum_sq += diff * diff;
    }

    double mean = sum / n;
    double variance = sum_sq / n - mean * mean;
    double std = sqrt(variance);

    return (std > 0.0) ? (mean / std) : 0.0;
}
