/**
 * arima.c -- ARIMA and SARIMA time series models
 *
 * Autoregressive Integrated Moving Average models
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ARIMA model structure */
typedef struct {
    int p;              /* AR order */
    int d;              /* Differencing order */
    int q;              /* MA order */
    double *ar_params;  /* AR coefficients */
    double *ma_params;  /* MA coefficients */
    double intercept;
    double *residuals;
    int n_obs;
} hala_arima_model_t;

/* Difference time series */
static void difference_series(const double *data, int n, int d, double *out) {
    if (d == 0) {
        memcpy(out, data, n * sizeof(double));
        return;
    }

    double *temp = (double*)malloc(n * sizeof(double));
    if (!temp) return;

    memcpy(temp, data, n * sizeof(double));

    for (int diff = 0; diff < d; diff++) {
        int new_n = n - diff - 1;
        for (int i = 0; i < new_n; i++) {
            out[i] = temp[i + 1] - temp[i];
        }
        if (diff < d - 1) {
            memcpy(temp, out, new_n * sizeof(double));
        }
    }

    free(temp);
}

/* Autocorrelation function */
static void compute_acf(const double *data, int n, int max_lag, double *acf) {
    double mean = 0.0;
    for (int i = 0; i < n; i++) {
        mean += data[i];
    }
    mean /= n;

    double c0 = 0.0;
    for (int i = 0; i < n; i++) {
        double dev = data[i] - mean;
        c0 += dev * dev;
    }

    acf[0] = 1.0;
    for (int lag = 1; lag <= max_lag; lag++) {
        double ck = 0.0;
        for (int i = 0; i < n - lag; i++) {
            ck += (data[i] - mean) * (data[i + lag] - mean);
        }
        acf[lag] = ck / c0;
    }
}

/* Partial autocorrelation function */
static void compute_pacf(const double *acf, int max_lag, double *pacf) {
    pacf[0] = 1.0;
    if (max_lag < 1) return;

    pacf[1] = acf[1];

    double *phi = (double*)malloc((max_lag + 1) * (max_lag + 1) * sizeof(double));
    if (!phi) return;

    phi[1 * (max_lag + 1) + 1] = acf[1];

    for (int k = 2; k <= max_lag; k++) {
        double num = acf[k];
        double den = 1.0;

        for (int j = 1; j < k; j++) {
            num -= phi[(k - 1) * (max_lag + 1) + j] * acf[k - j];
            den -= phi[(k - 1) * (max_lag + 1) + j] * acf[j];
        }

        phi[k * (max_lag + 1) + k] = num / den;
        pacf[k] = phi[k * (max_lag + 1) + k];

        for (int j = 1; j < k; j++) {
            phi[k * (max_lag + 1) + j] = phi[(k - 1) * (max_lag + 1) + j] -
                                         phi[k * (max_lag + 1) + k] *
                                         phi[(k - 1) * (max_lag + 1) + (k - j)];
        }
    }

    free(phi);
}

/* Fit AR model using Yule-Walker equations */
static void fit_ar_yule_walker(const double *data, int n, int p, double *ar_params) {
    double *acf = (double*)malloc((p + 1) * sizeof(double));
    if (!acf) return;

    compute_acf(data, n, p, acf);

    /* Solve Yule-Walker equations: R * phi = r */
    /* Simplified for small p */
    if (p == 1) {
        ar_params[0] = acf[1];
    } else if (p == 2) {
        double det = 1.0 - acf[1] * acf[1];
        if (fabs(det) > 1e-10) {
            ar_params[0] = (acf[1] - acf[1] * acf[2]) / det;
            ar_params[1] = (acf[2] - acf[1] * acf[1]) / det;
        }
    } else {
        /* For p > 2, use simplified estimation */
        compute_pacf(acf, p, ar_params);
    }

    free(acf);
}

/* Fit MA model using innovations algorithm */
static void fit_ma_innovations(const double *residuals, int n, int q, double *ma_params) {
    /* Simplified MA estimation using method of moments */
    double *acf = (double*)malloc((q + 1) * sizeof(double));
    if (!acf) return;

    compute_acf(residuals, n, q, acf);

    /* Approximate MA parameters from ACF */
    for (int i = 0; i < q; i++) {
        ma_params[i] = -acf[i + 1]; /* Simplified approximation */
    }

    free(acf);
}

/* ARIMA model fitting */
int hala_fin_arima_fit(const double *data, int n, int p, int d, int q,
                       double *ar_params, double *ma_params, double *intercept) {
    if (n <= p + d + q) return -1;

    /* Difference the series */
    int diff_n = n - d;
    double *diff_data = (double*)malloc(diff_n * sizeof(double));
    if (!diff_data) return -1;

    difference_series(data, n, d, diff_data);

    /* Compute mean */
    double mean = 0.0;
    for (int i = 0; i < diff_n; i++) {
        mean += diff_data[i];
    }
    mean /= diff_n;
    *intercept = mean;

    /* Center the data */
    for (int i = 0; i < diff_n; i++) {
        diff_data[i] -= mean;
    }

    /* Fit AR part */
    if (p > 0) {
        fit_ar_yule_walker(diff_data, diff_n, p, ar_params);
    }

    /* Compute residuals for MA fitting */
    double *residuals = (double*)malloc(diff_n * sizeof(double));
    if (!residuals) {
        free(diff_data);
        return -1;
    }

    for (int t = p; t < diff_n; t++) {
        double pred = 0.0;
        for (int i = 0; i < p; i++) {
            pred += ar_params[i] * diff_data[t - i - 1];
        }
        residuals[t] = diff_data[t] - pred;
    }

    /* Fit MA part */
    if (q > 0) {
        fit_ma_innovations(residuals + p, diff_n - p, q, ma_params);
    }

    free(diff_data);
    free(residuals);
    return 0;
}

/* ARIMA forecasting */
void hala_fin_arima_forecast(const double *data, int n,
                             const double *ar_params, int p,
                             const double *ma_params, int q,
                             double intercept, int h, double *forecast) {
    /* Allocate extended series */
    int total_n = n + h;
    double *extended = (double*)malloc(total_n * sizeof(double));
    double *residuals = (double*)malloc(total_n * sizeof(double));

    if (!extended || !residuals) {
        free(extended);
        free(residuals);
        return;
    }

    /* Copy historical data */
    memcpy(extended, data, n * sizeof(double));

    /* Initialize residuals to zero for forecast period */
    for (int i = 0; i < total_n; i++) {
        residuals[i] = 0.0;
    }

    /* Forecast */
    for (int t = n; t < total_n; t++) {
        double pred = intercept;

        /* AR component */
        for (int i = 0; i < p && t - i - 1 >= 0; i++) {
            pred += ar_params[i] * (extended[t - i - 1] - intercept);
        }

        /* MA component */
        for (int i = 0; i < q && t - i - 1 >= 0; i++) {
            pred += ma_params[i] * residuals[t - i - 1];
        }

        extended[t] = pred;
        forecast[t - n] = pred;
    }

    free(extended);
    free(residuals);
}

/* SARIMA (Seasonal ARIMA) structure */
typedef struct {
    int p, d, q;           /* Non-seasonal orders */
    int P, D, Q;           /* Seasonal orders */
    int s;                 /* Seasonal period */
    double *ar_params;
    double *ma_params;
    double *sar_params;    /* Seasonal AR */
    double *sma_params;    /* Seasonal MA */
    double intercept;
} hala_sarima_model_t;

/* SARIMA fitting (simplified) */
int hala_fin_sarima_fit(const double *data, int n,
                        int p, int d, int q,
                        int P, int D, int Q, int s,
                        double *ar_params, double *ma_params,
                        double *sar_params, double *sma_params,
                        double *intercept) {
    /* Apply seasonal differencing first */
    int sdiff_n = n - D * s;
    if (sdiff_n <= 0) return -1;

    double *sdiff_data = (double*)malloc(sdiff_n * sizeof(double));
    if (!sdiff_data) return -1;

    /* Seasonal differencing */
    for (int i = 0; i < sdiff_n; i++) {
        sdiff_data[i] = data[i + D * s];
        for (int j = 1; j <= D; j++) {
            sdiff_data[i] -= data[i + (D - j) * s];
        }
    }

    /* Apply non-seasonal differencing */
    int diff_n = sdiff_n - d;
    double *diff_data = (double*)malloc(diff_n * sizeof(double));
    if (!diff_data) {
        free(sdiff_data);
        return -1;
    }

    difference_series(sdiff_data, sdiff_n, d, diff_data);

    /* Fit non-seasonal ARIMA on differenced data */
    if (p > 0) {
        fit_ar_yule_walker(diff_data, diff_n, p, ar_params);
    }

    /* Fit seasonal components (simplified) */
    if (P > 0) {
        /* Extract seasonal lags */
        int n_seasonal = diff_n / s;
        double *seasonal_data = (double*)malloc(n_seasonal * sizeof(double));
        if (seasonal_data) {
            for (int i = 0; i < n_seasonal; i++) {
                seasonal_data[i] = diff_data[i * s];
            }
            fit_ar_yule_walker(seasonal_data, n_seasonal, P, sar_params);
            free(seasonal_data);
        }
    }

    /* Compute mean */
    double mean = 0.0;
    for (int i = 0; i < diff_n; i++) {
        mean += diff_data[i];
    }
    *intercept = mean / diff_n;

    free(sdiff_data);
    free(diff_data);
    return 0;
}
