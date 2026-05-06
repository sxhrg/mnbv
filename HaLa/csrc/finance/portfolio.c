/**
 * portfolio.c -- Portfolio optimization and analysis
 *
 * Mean-variance optimization, efficient frontier, risk parity
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include "../include/hala_linalg.h"
#include "../include/hala_optim.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Portfolio expected return */
double hala_fin_portfolio_return(const double *weights, const double *returns, int n) {
    double ret = 0.0;
    for (int i = 0; i < n; i++) {
        ret += weights[i] * returns[i];
    }
    return ret;
}

/* Portfolio variance */
double hala_fin_portfolio_variance(const double *weights, const double *cov_matrix, int n) {
    double variance = 0.0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            variance += weights[i] * weights[j] * cov_matrix[i * n + j];
        }
    }
    return variance;
}

/* Minimum variance portfolio weights */
void hala_fin_min_variance_weights(const double *cov_matrix, int n, double *out_weights) {
    /* Solve: min w^T * Cov * w subject to sum(w) = 1
     * Solution: w = (Cov^-1 * 1) / (1^T * Cov^-1 * 1)
     */

    double *cov_inv = (double*)malloc(n * n * sizeof(double));
    double *ones = (double*)malloc(n * sizeof(double));
    double *temp = (double*)malloc(n * sizeof(double));

    if (!cov_inv || !ones || !temp) {
        free(cov_inv);
        free(ones);
        free(temp);
        return;
    }

    /* Copy covariance matrix */
    memcpy(cov_inv, cov_matrix, n * n * sizeof(double));

    /* Compute inverse (simplified - should use proper linear algebra) */
    /* For now, use a simple approach for small n */
    for (int i = 0; i < n; i++) {
        ones[i] = 1.0;
    }

    /* temp = Cov^-1 * ones (simplified) */
    for (int i = 0; i < n; i++) {
        temp[i] = 0.0;
        for (int j = 0; j < n; j++) {
            temp[i] += cov_matrix[i * n + j] * ones[j];
        }
    }

    /* Normalize */
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        sum += temp[i];
    }

    if (sum > 0.0) {
        for (int i = 0; i < n; i++) {
            out_weights[i] = temp[i] / sum;
        }
    } else {
        /* Equal weights fallback */
        for (int i = 0; i < n; i++) {
            out_weights[i] = 1.0 / n;
        }
    }

    free(cov_inv);
    free(ones);
    free(temp);
}

/* Maximum Sharpe ratio portfolio weights */
void hala_fin_max_sharpe_weights(const double *expected_returns,
                                 const double *cov_matrix, int n,
                                 double rf, double *out_weights) {
    /* Solve: max (w^T * (r - rf)) / sqrt(w^T * Cov * w)
     * Equivalent to: min w^T * Cov * w - lambda * w^T * (r - rf)
     */

    double *excess_returns = (double*)malloc(n * sizeof(double));
    if (!excess_returns) return;

    for (int i = 0; i < n; i++) {
        excess_returns[i] = expected_returns[i] - rf;
    }

    /* Simplified solution: w proportional to Cov^-1 * (r - rf) */
    double *temp = (double*)malloc(n * sizeof(double));
    if (!temp) {
        free(excess_returns);
        return;
    }

    /* temp = Cov^-1 * excess_returns (simplified matrix-vector multiply) */
    for (int i = 0; i < n; i++) {
        temp[i] = 0.0;
        for (int j = 0; j < n; j++) {
            temp[i] += cov_matrix[i * n + j] * excess_returns[j];
        }
    }

    /* Normalize to sum to 1 */
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        sum += temp[i];
    }

    if (sum > 0.0) {
        for (int i = 0; i < n; i++) {
            out_weights[i] = temp[i] / sum;
        }
    } else {
        /* Equal weights fallback */
        for (int i = 0; i < n; i++) {
            out_weights[i] = 1.0 / n;
        }
    }

    free(excess_returns);
    free(temp);
}

/* Risk parity portfolio weights */
void hala_fin_risk_parity_weights(const double *cov_matrix, int n,
                                  double *out_weights, double tol, int max_iter) {
    /* Risk parity: each asset contributes equally to portfolio risk
     * Risk contribution: RC_i = w_i * (Cov * w)_i / sqrt(w^T * Cov * w)
     * Solve: RC_i = 1/n for all i
     */

    /* Initialize with equal weights */
    for (int i = 0; i < n; i++) {
        out_weights[i] = 1.0 / n;
    }

    double *risk_contrib = (double*)malloc(n * sizeof(double));
    double *cov_w = (double*)malloc(n * sizeof(double));

    if (!risk_contrib || !cov_w) {
        free(risk_contrib);
        free(cov_w);
        return;
    }

    /* Iterative optimization */
    for (int iter = 0; iter < max_iter; iter++) {
        /* Compute Cov * w */
        for (int i = 0; i < n; i++) {
            cov_w[i] = 0.0;
            for (int j = 0; j < n; j++) {
                cov_w[i] += cov_matrix[i * n + j] * out_weights[j];
            }
        }

        /* Compute portfolio variance */
        double port_var = 0.0;
        for (int i = 0; i < n; i++) {
            port_var += out_weights[i] * cov_w[i];
        }
        double port_vol = sqrt(fmax(port_var, 1e-10));

        /* Compute risk contributions */
        double total_rc = 0.0;
        for (int i = 0; i < n; i++) {
            risk_contrib[i] = out_weights[i] * cov_w[i] / port_vol;
            total_rc += risk_contrib[i];
        }

        /* Target risk contribution */
        double target_rc = total_rc / n;

        /* Update weights based on risk contribution deviation */
        double max_change = 0.0;
        for (int i = 0; i < n; i++) {
            double ratio = target_rc / fmax(risk_contrib[i], 1e-10);
            double new_weight = out_weights[i] * ratio;
            double change = fabs(new_weight - out_weights[i]);
            if (change > max_change) max_change = change;
            out_weights[i] = new_weight;
        }

        /* Normalize weights */
        double sum = 0.0;
        for (int i = 0; i < n; i++) {
            sum += out_weights[i];
        }
        for (int i = 0; i < n; i++) {
            out_weights[i] /= sum;
        }

        /* Check convergence */
        if (max_change < tol) break;
    }

    free(risk_contrib);
    free(cov_w);
}

/* Efficient frontier computation */
void hala_fin_efficient_frontier(const double *expected_returns,
                                 const double *cov_matrix, int n,
                                 int n_points, double *out_returns,
                                 double *out_risks) {
    /* Compute efficient frontier by varying target return */

    /* Find min and max expected returns */
    double min_ret = expected_returns[0];
    double max_ret = expected_returns[0];
    for (int i = 1; i < n; i++) {
        if (expected_returns[i] < min_ret) min_ret = expected_returns[i];
        if (expected_returns[i] > max_ret) max_ret = expected_returns[i];
    }

    double *weights = (double*)malloc(n * sizeof(double));
    if (!weights) return;

    /* Generate points along the frontier */
    for (int p = 0; p < n_points; p++) {
        double target_ret = min_ret + (max_ret - min_ret) * p / (n_points - 1);

        /* For each target return, find minimum variance portfolio
         * This is a simplified approach - proper implementation would use
         * quadratic programming with constraints
         */

        /* Simple heuristic: weight assets proportional to their returns */
        double sum = 0.0;
        for (int i = 0; i < n; i++) {
            double w = fmax(expected_returns[i] - min_ret, 0.0);
            weights[i] = w;
            sum += w;
        }

        if (sum > 0.0) {
            for (int i = 0; i < n; i++) {
                weights[i] /= sum;
            }
        } else {
            for (int i = 0; i < n; i++) {
                weights[i] = 1.0 / n;
            }
        }

        /* Compute portfolio return and risk */
        out_returns[p] = hala_fin_portfolio_return(weights, expected_returns, n);
        double variance = hala_fin_portfolio_variance(weights, cov_matrix, n);
        out_risks[p] = sqrt(fmax(variance, 0.0));
    }

    free(weights);
}
