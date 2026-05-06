/**
 * regression.cpp - Linear regression (OLS)
 */
#define HALA_BUILDING
#include "hala_stats.h"
#include "hala_linalg.h"
#include <cmath>
#include <vector>

extern "C" {

void hala_regression_result_free(hala_regression_result_t* r) {
    if (!r) return;
    if (r->coeffs) { hala_array_decref(r->coeffs); r->coeffs = NULL; }
}

hala_regression_result_t hala_ols(const hala_array_t* X, const hala_array_t* y) {
    hala_regression_result_t res = {};
    if (!X || !y || X->ndim != 2 || y->ndim != 1) return res;

    int64_t n = X->shape[0], p = X->shape[1];
    if (n != y->size || n < p) return res;

    /* Solve normal equations: (X^T X) beta = X^T y */
    /* Using QR decomposition for numerical stability */
    /* beta = lstsq(X, y) */
    res.coeffs = hala_lstsq(X, y);
    if (!res.coeffs) return res;

    /* Compute R-squared */
    double y_mean = hala_mean_all(y);
    double ss_tot = 0.0, ss_res = 0.0;

    for (int64_t i = 0; i < n; i++) {
        double yi = hala_array_get_f64(y, i);
        double y_pred = 0.0;
        for (int64_t j = 0; j < p; j++) {
            y_pred += hala_array_get_f64(X, i * p + j) * hala_array_get_f64(res.coeffs, j);
        }
        double ei = yi - y_pred;
        ss_res += ei * ei;
        double di = yi - y_mean;
        ss_tot += di * di;
    }

    res.r_squared = (ss_tot > 1e-30) ? 1.0 - ss_res / ss_tot : 0.0;
    res.mse = ss_res / (double)n;
    return res;
}

} /* extern "C" */
