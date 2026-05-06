/* hala_stats_timeseries.c */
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

#define HALA_TS_MAX_ITER   1000
#define HALA_TS_EPS        1e-12
#define HALA_TS_LN2PI      1.8378770664093454836
#define HALA_TS_MAX_ORDER  20
#define HALA_TS_MAX_DIM    20

static unsigned long long hala_ts_rng_state = 88172645463325252ULL;

void hala_ts_seed(unsigned long long s) {
    if (s == 0) s = 88172645463325252ULL;
    hala_ts_rng_state = s;
}

static unsigned long long hala_ts_xorshift64(void) {
    unsigned long long x = hala_ts_rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    hala_ts_rng_state = x;
    return x;
}

static double hala_ts_rand_u01(void) {
    return (hala_ts_xorshift64() >> 11) * (1.0 / 9007199254740992.0);
}

static double hala_ts_rand_normal(void) {
    double u1 = hala_ts_rand_u01(), u2 = hala_ts_rand_u01();
    if (u1 < 1e-30) u1 = 1e-30;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* Special functions */

static double hala_ts_lgamma_internal(double x) {
    static const double c[8] = {
        676.5203681218851, -1259.1392167224028,
        771.32342877765313, -176.61502916214059,
        12.507343278686905, -0.13857109526572012,
        9.9843695780195716e-6, 1.5056327351493116e-7
    };
    if (x < 0.5)
        return log(M_PI / sin(M_PI * x)) - hala_ts_lgamma_internal(1.0 - x);
    x -= 1.0;
    double a = 0.99999999999980993;
    double t = x + 7.5;
    for (int i = 0; i < 8; i++)
        a += c[i] / (x + (double)(i + 1));
    return 0.5 * HALA_TS_LN2PI + (x + 0.5) * log(t) - t + log(a);
}

static double hala_ts_erf_internal(double x) {
    double sv = 1.0;
    if (x < 0.0) { sv = -1.0; x = -x; }
    double t = 1.0 / (1.0 + 0.3275911 * x);
    double y = 1.0 - (((((1.061405429*t - 1.453152027)*t) + 1.421413741)*t - 0.284496736)*t + 0.254829592)*t * exp(-x*x);
    return sv * y;
}

static double hala_ts_norm_cdf(double x) {
    return 0.5 * (1.0 + hala_ts_erf_internal(x / sqrt(2.0)));
}

static double hala_ts_norm_ppf(double q) {
    static const double a[] = {-3.969683028665376e+01, 2.209460984245205e+02,
        -2.759285104469687e+02, 1.383577518672690e+02,
        -3.066479806614716e+01, 2.506628277459239e+00};
    static const double b[] = {-5.447609879822406e+01, 1.615858368580409e+02,
        -1.556989798598866e+02, 6.680131188771972e+01,
        -1.328068155288572e+01};
    static const double cv[] = {-7.784894002430293e-03, -3.223964580411365e-01,
        -2.400758277161838e+00, -2.549732539343734e+00,
        4.374664141464968e+00, 2.938163982698783e+00};
    static const double dv[] = {7.784695709041462e-03, 3.224671290700398e-01,
        2.445134137142996e+00, 3.754408661907416e+00};
    double p_low = 0.02425, p_high = 1.0 - p_low;
    if (q < p_low) {
        double s = sqrt(-2.0 * log(q));
        return (((((cv[0]*s+cv[1])*s+cv[2])*s+cv[3])*s+cv[4])*s+cv[5]) /
               ((((dv[0]*s+dv[1])*s+dv[2])*s+dv[3])*s+1.0);
    } else if (q <= p_high) {
        double r = q - 0.5, r2 = r * r;
        return (((((a[0]*r2+a[1])*r2+a[2])*r2+a[3])*r2+a[4])*r2+a[5])*r /
               (((((b[0]*r2+b[1])*r2+b[2])*r2+b[3])*r2+b[4])*r2+1.0);
    } else {
        double s = sqrt(-2.0 * log(1.0 - q));
        return -(((((cv[0]*s+cv[1])*s+cv[2])*s+cv[3])*s+cv[4])*s+cv[5]) /
                ((((dv[0]*s+dv[1])*s+dv[2])*s+dv[3])*s+1.0);
    }
}

static double hala_ts_gammainc_lower(double a, double x) {
    if (x < 0.0 || a <= 0.0 || x == 0.0) return 0.0;
    if (x < a + 1.0) {
        double ap = a, sv = 1.0 / a, d = sv;
        for (int n = 1; n < 200; n++) {
            ap += 1.0; d *= x / ap; sv += d;
            if (fabs(d) < fabs(sv) * 1e-14) break;
        }
        return sv * exp(-x + a * log(x) - hala_ts_lgamma_internal(a));
    } else {
        double bb = x + 1.0 - a, cc = 1.0 / 1e-30, dd = 1.0 / bb, h = dd;
        for (int i = 1; i < 200; i++) {
            double an = -(double)i * ((double)i - a);
            bb += 2.0; dd = an * dd + bb;
            if (fabs(dd) < 1e-30) dd = 1e-30;
            cc = bb + an / cc;
            if (fabs(cc) < 1e-30) cc = 1e-30;
            dd = 1.0 / dd; h *= dd * cc;
            if (fabs(dd * cc - 1.0) < 1e-14) break;
        }
        return 1.0 - exp(-x + a * log(x) - hala_ts_lgamma_internal(a)) * h;
    }
}

static double hala_ts_chi2_cdf(double x, int df) {
    if (x <= 0.0) return 0.0;
    return hala_ts_gammainc_lower((double)df / 2.0, x / 2.0);
}

/* Matrix helpers (row-major, small matrices) */

static int hala_ts_solve(double *A, double *b, int n) {
    for (int col = 0; col < n; col++) {
        int piv = col;
        for (int row = col + 1; row < n; row++)
            if (fabs(A[row*n+col]) > fabs(A[piv*n+col])) piv = row;
        if (fabs(A[piv*n+col]) < 1e-30) return -1;
        if (piv != col) {
            for (int j = 0; j < n; j++) {
                double tmp = A[col*n+j]; A[col*n+j] = A[piv*n+j]; A[piv*n+j] = tmp;
            }
            double tmp = b[col]; b[col] = b[piv]; b[piv] = tmp;
        }
        for (int row = col + 1; row < n; row++) {
            double f = A[row*n+col] / A[col*n+col];
            for (int j = col; j < n; j++) A[row*n+j] -= f * A[col*n+j];
            b[row] -= f * b[col];
        }
    }
    for (int row = n - 1; row >= 0; row--) {
        for (int j = row + 1; j < n; j++) b[row] -= A[row*n+j] * b[j];
        b[row] /= A[row*n+row];
    }
    return 0;
}

static void hala_ts_matmul(const double *A, const double *B, double *C, int m, int k, int n) {
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++) {
            double s = 0.0;
            for (int l = 0; l < k; l++) s += A[i*k+l] * B[l*n+j];
            C[i*n+j] = s;
        }
}

static void hala_ts_transpose(const double *A, double *B, int m, int n) {
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++) B[j*m+i] = A[i*n+j];
}

static void hala_ts_matadd(const double *A, const double *B, double *C, int m, int n) {
    for (int i = 0; i < m*n; i++) C[i] = A[i] + B[i];
}

static void hala_ts_matsub(const double *A, const double *B, double *C, int m, int n) {
    for (int i = 0; i < m*n; i++) C[i] = A[i] - B[i];
}

static void hala_ts_eye(double *A, int n) {
    memset(A, 0, (size_t)(n*n) * sizeof(double));
    for (int i = 0; i < n; i++) A[i*n+i] = 1.0;
}

static int hala_ts_invert(const double *A, double *Ainv, int n) {
    double *aug = (double *)malloc((size_t)(n * 2 * n) * sizeof(double));
    if (!aug) return -1;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) aug[i*2*n+j] = A[i*n+j];
        for (int j = 0; j < n; j++) aug[i*2*n+n+j] = (i == j) ? 1.0 : 0.0;
    }
    for (int col = 0; col < n; col++) {
        int piv = col;
        for (int row = col+1; row < n; row++)
            if (fabs(aug[row*2*n+col]) > fabs(aug[piv*2*n+col])) piv = row;
        if (fabs(aug[piv*2*n+col]) < 1e-30) { free(aug); return -1; }
        if (piv != col)
            for (int j = 0; j < 2*n; j++) {
                double tmp = aug[col*2*n+j]; aug[col*2*n+j] = aug[piv*2*n+j]; aug[piv*2*n+j] = tmp;
            }
        double dg = aug[col*2*n+col];
        for (int j = 0; j < 2*n; j++) aug[col*2*n+j] /= dg;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double f = aug[row*2*n+col];
            for (int j = 0; j < 2*n; j++) aug[row*2*n+j] -= f * aug[col*2*n+j];
        }
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) Ainv[i*n+j] = aug[i*2*n+n+j];
    free(aug);
    return 0;
}

/* ========================================================================== */
/*  ACF / PACF / CCF                                                          */
/* ========================================================================== */

void hala_ts_acf(const double *y, int n, int nlags, double *out) {
    if (nlags >= n) nlags = n - 1;
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += y[i];
    mean /= (double)n;
    double var = 0.0;
    for (int i = 0; i < n; i++) var += (y[i] - mean) * (y[i] - mean);
    out[0] = 1.0;
    for (int lag = 1; lag <= nlags; lag++) {
        double cov = 0.0;
        for (int i = 0; i < n - lag; i++)
            cov += (y[i] - mean) * (y[i+lag] - mean);
        out[lag] = (var > 0.0) ? cov / var : 0.0;
    }
}

void hala_ts_pacf(const double *y, int n, int nlags, double *out) {
    if (nlags >= n) nlags = n - 1;
    double *acf_v = (double *)calloc((size_t)(nlags+1), sizeof(double));
    if (!acf_v) return;
    hala_ts_acf(y, n, nlags, acf_v);
    double *phi_p = (double *)calloc((size_t)(nlags+1), sizeof(double));
    double *phi_c = (double *)calloc((size_t)(nlags+1), sizeof(double));
    if (!phi_p || !phi_c) { free(acf_v); free(phi_p); free(phi_c); return; }
    out[0] = 1.0;
    if (nlags >= 1) { phi_c[1] = acf_v[1]; out[1] = acf_v[1]; }
    for (int k = 2; k <= nlags; k++) {
        memcpy(phi_p, phi_c, (size_t)(nlags+1) * sizeof(double));
        double num = acf_v[k], den = 1.0;
        for (int j = 1; j < k; j++) {
            num -= phi_p[j] * acf_v[k-j];
            den -= phi_p[j] * acf_v[j];
        }
        if (fabs(den) < 1e-10) { out[k] = 0.0; continue; }
        phi_c[k] = num / den;
        out[k] = phi_c[k];
        for (int j = 1; j < k; j++)
            phi_c[j] = phi_p[j] - phi_c[k] * phi_p[k-j];
    }
    free(acf_v); free(phi_p); free(phi_c);
}

void hala_ts_ccf(const double *x, const double *y, int n, int nlags, double *out) {
    double mx = 0.0, my = 0.0;
    for (int i = 0; i < n; i++) { mx += x[i]; my += y[i]; }
    mx /= (double)n; my /= (double)n;
    double sx = 0.0, sy = 0.0;
    for (int i = 0; i < n; i++) {
        sx += (x[i]-mx)*(x[i]-mx); sy += (y[i]-my)*(y[i]-my);
    }
    sx = sqrt(sx/(double)n); sy = sqrt(sy/(double)n);
    double denom = sx * sy * (double)n;
    if (denom < 1e-30) denom = 1e-30;
    for (int lag = -nlags; lag <= nlags; lag++) {
        double ccv = 0.0;
        for (int i = 0; i < n; i++) {
            int j = i + lag;
            if (j >= 0 && j < n) ccv += (x[i]-mx)*(y[j]-my);
        }
        out[lag+nlags] = ccv / denom;
    }
}

/* ========================================================================== */
/*  DIFFERENCING                                                              */
/* ========================================================================== */

void hala_ts_diff(const double *y, int n, int d, double *out, int *out_n) {
    if (d <= 0 || n <= d) { *out_n = 0; return; }
    double *tmp1 = (double *)malloc((size_t)n * sizeof(double));
    double *tmp2 = (double *)malloc((size_t)n * sizeof(double));
    if (!tmp1 || !tmp2) { free(tmp1); free(tmp2); *out_n = 0; return; }
    memcpy(tmp1, y, (size_t)n * sizeof(double));
    int cur_n = n;
    for (int dd = 0; dd < d; dd++) {
        for (int i = 0; i < cur_n - 1; i++) tmp2[i] = tmp1[i+1] - tmp1[i];
        cur_n--;
        memcpy(tmp1, tmp2, (size_t)cur_n * sizeof(double));
    }
    memcpy(out, tmp1, (size_t)cur_n * sizeof(double));
    *out_n = cur_n;
    free(tmp1); free(tmp2);
}

void hala_ts_seasonal_diff(const double *y, int n, int period, int D, double *out, int *out_n) {
    if (D <= 0 || period <= 0 || n <= period * D) { *out_n = 0; return; }
    double *tmp1 = (double *)malloc((size_t)n * sizeof(double));
    double *tmp2 = (double *)malloc((size_t)n * sizeof(double));
    if (!tmp1 || !tmp2) { free(tmp1); free(tmp2); *out_n = 0; return; }
    memcpy(tmp1, y, (size_t)n * sizeof(double));
    int cur_n = n;
    for (int dd = 0; dd < D; dd++) {
        for (int i = 0; i < cur_n - period; i++) tmp2[i] = tmp1[i+period] - tmp1[i];
        cur_n -= period;
        memcpy(tmp1, tmp2, (size_t)cur_n * sizeof(double));
    }
    memcpy(out, tmp1, (size_t)cur_n * sizeof(double));
    *out_n = cur_n;
    free(tmp1); free(tmp2);
}

/* ========================================================================== */
/*  AR MODEL (Yule-Walker)                                                    */
/* ========================================================================== */

typedef struct {
    int p;
    double phi[HALA_TS_MAX_ORDER];
    double intercept;
    double sigma2;
} hala_ts_ar_t;

int hala_ts_ar_fit(const double *y, int n, int p, hala_ts_ar_t *model) {
    if (p <= 0 || p >= n || p > HALA_TS_MAX_ORDER) return -1;
    model->p = p;
    double *acf_v = (double *)calloc((size_t)(p+1), sizeof(double));
    if (!acf_v) return -1;
    hala_ts_acf(y, n, p, acf_v);

    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += y[i];
    mean /= (double)n;
    double var = 0.0;
    for (int i = 0; i < n; i++) var += (y[i]-mean)*(y[i]-mean);
    var /= (double)n;

    double *R = (double *)malloc((size_t)(p*p) * sizeof(double));
    double *r = (double *)malloc((size_t)p * sizeof(double));
    if (!R || !r) { free(acf_v); free(R); free(r); return -1; }
    for (int i = 0; i < p; i++) {
        for (int j = 0; j < p; j++)
            R[i*p+j] = acf_v[abs(i-j)] * var;
        r[i] = acf_v[i+1] * var;
    }
    if (hala_ts_solve(R, r, p) != 0) { free(acf_v); free(R); free(r); return -1; }
    for (int i = 0; i < p; i++) model->phi[i] = r[i];

    model->intercept = mean;
    for (int i = 0; i < p; i++) model->intercept -= model->phi[i] * mean;

    double s2 = var;
    for (int i = 0; i < p; i++) s2 -= model->phi[i] * acf_v[i+1] * var;
    model->sigma2 = (s2 > 0.0) ? s2 : 1e-10;

    free(acf_v); free(R); free(r);
    return 0;
}

void hala_ts_ar_predict(const hala_ts_ar_t *model, const double *y, int n,
                        int steps, double *out) {
    double *buf = (double *)malloc((size_t)(n + steps) * sizeof(double));
    if (!buf) return;
    memcpy(buf, y, (size_t)n * sizeof(double));
    for (int t = 0; t < steps; t++) {
        double val = model->intercept;
        for (int i = 0; i < model->p; i++)
            val += model->phi[i] * buf[n + t - 1 - i];
        buf[n + t] = val;
        out[t] = val;
    }
    free(buf);
}

/* ========================================================================== */
/*  ARMA MODEL (CSS estimation)                                               */
/* ========================================================================== */

typedef struct {
    int p, q;
    double phi[HALA_TS_MAX_ORDER];
    double theta[HALA_TS_MAX_ORDER];
    double intercept;
    double sigma2;
    double aic, bic;
} hala_ts_arma_t;

static double hala_ts_arma_css(const double *y, int n, int p, int q,
                               const double *phi, const double *theta,
                               double mu, double *resid) {
    double *eps = resid ? resid : (double *)calloc((size_t)n, sizeof(double));
    int alloc_eps = (resid == NULL);
    if (!eps) return 1e30;
    memset(eps, 0, (size_t)n * sizeof(double));
    double css = 0.0;
    int start = (p > q) ? p : q;
    for (int t = start; t < n; t++) {
        double pred = mu;
        for (int i = 0; i < p; i++) pred += phi[i] * (y[t-1-i] - mu);
        for (int i = 0; i < q; i++) pred += theta[i] * eps[t-1-i];
        eps[t] = y[t] - pred;
        css += eps[t] * eps[t];
    }
    if (alloc_eps) free(eps);
    return css;
}

int hala_ts_arma_fit(const double *y, int n, int p, int q, hala_ts_arma_t *model) {
    if (p < 0 || q < 0 || (p+q) == 0 || (p+q) > HALA_TS_MAX_ORDER || n <= p+q)
        return -1;
    model->p = p; model->q = q;

    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += y[i];
    mean /= (double)n;

    double phi[HALA_TS_MAX_ORDER] = {0};
    double theta[HALA_TS_MAX_ORDER] = {0};
    if (p > 0) {
        hala_ts_ar_t ar_init;
        if (hala_ts_ar_fit(y, n, p, &ar_init) == 0)
            for (int i = 0; i < p; i++) phi[i] = ar_init.phi[i];
    }

    double best_css = hala_ts_arma_css(y, n, p, q, phi, theta, mean, NULL);
    double step = 0.05;
    for (int iter = 0; iter < HALA_TS_MAX_ITER; iter++) {
        int improved = 0;
        for (int i = 0; i < p; i++) {
            double orig = phi[i];
            phi[i] = orig + step;
            double css_p = hala_ts_arma_css(y, n, p, q, phi, theta, mean, NULL);
            if (css_p < best_css) { best_css = css_p; improved = 1; continue; }
            phi[i] = orig - step;
            double css_m = hala_ts_arma_css(y, n, p, q, phi, theta, mean, NULL);
            if (css_m < best_css) { best_css = css_m; improved = 1; continue; }
            phi[i] = orig;
        }
        for (int i = 0; i < q; i++) {
            double orig = theta[i];
            theta[i] = orig + step;
            double css_p = hala_ts_arma_css(y, n, p, q, phi, theta, mean, NULL);
            if (css_p < best_css) { best_css = css_p; improved = 1; continue; }
            theta[i] = orig - step;
            double css_m = hala_ts_arma_css(y, n, p, q, phi, theta, mean, NULL);
            if (css_m < best_css) { best_css = css_m; improved = 1; continue; }
            theta[i] = orig;
        }
        if (!improved) {
            step *= 0.5;
            if (step < 1e-10) break;
        }
    }

    for (int i = 0; i < p; i++) model->phi[i] = phi[i];
    for (int i = 0; i < q; i++) model->theta[i] = theta[i];
    model->intercept = mean;
    int neff = n - ((p > q) ? p : q);
    model->sigma2 = best_css / (double)neff;
    int k = p + q + 1;
    double ll = -0.5 * neff * (log(2.0 * M_PI * model->sigma2) + 1.0);
    model->aic = -2.0 * ll + 2.0 * k;
    model->bic = -2.0 * ll + k * log((double)neff);
    return 0;
}

void hala_ts_arma_predict(const hala_ts_arma_t *model, const double *y, int n,
                          int steps, double *out) {
    double *buf = (double *)malloc((size_t)(n + steps) * sizeof(double));
    double *eps = (double *)calloc((size_t)(n + steps), sizeof(double));
    if (!buf || !eps) { free(buf); free(eps); return; }
    memcpy(buf, y, (size_t)n * sizeof(double));
    hala_ts_arma_css(y, n, model->p, model->q, model->phi, model->theta,
                     model->intercept, eps);
    for (int t = 0; t < steps; t++) {
        double val = model->intercept;
        for (int i = 0; i < model->p; i++)
            val += model->phi[i] * (buf[n+t-1-i] - model->intercept);
        for (int i = 0; i < model->q; i++) {
            int idx = n + t - 1 - i;
            if (idx >= 0 && idx < n) val += model->theta[i] * eps[idx];
        }
        buf[n+t] = val;
        out[t] = val;
    }
    free(buf); free(eps);
}

/* ========================================================================== */
/*  ARIMA MODEL                                                               */
/* ========================================================================== */

typedef struct {
    int p, d, q;
    hala_ts_arma_t arma;
    double *orig_y;
    int orig_n;
} hala_ts_arima_t;

int hala_ts_arima_fit(const double *y, int n, int p, int d, int q,
                      hala_ts_arima_t *model) {
    model->p = p; model->d = d; model->q = q;
    model->orig_y = (double *)malloc((size_t)n * sizeof(double));
    if (!model->orig_y) return -1;
    memcpy(model->orig_y, y, (size_t)n * sizeof(double));
    model->orig_n = n;

    double *dy = (double *)malloc((size_t)n * sizeof(double));
    if (!dy) return -1;
    int dn = n;
    if (d > 0) {
        hala_ts_diff(y, n, d, dy, &dn);
    } else {
        memcpy(dy, y, (size_t)n * sizeof(double));
    }
    int ret = hala_ts_arma_fit(dy, dn, p, q, &model->arma);
    free(dy);
    return ret;
}

void hala_ts_arima_predict(const hala_ts_arima_t *model, int steps, double *out) {
    int n = model->orig_n, d = model->d;
    double *dy = (double *)malloc((size_t)n * sizeof(double));
    if (!dy) return;
    int dn = n;
    if (d > 0) {
        hala_ts_diff(model->orig_y, n, d, dy, &dn);
    } else {
        memcpy(dy, model->orig_y, (size_t)n * sizeof(double));
    }
    double *dpred = (double *)malloc((size_t)steps * sizeof(double));
    if (!dpred) { free(dy); return; }
    hala_ts_arma_predict(&model->arma, dy, dn, steps, dpred);

    if (d == 0) {
        memcpy(out, dpred, (size_t)steps * sizeof(double));
    } else {
        double *full = (double *)malloc((size_t)(n + steps) * sizeof(double));
        if (!full) { free(dy); free(dpred); return; }
        memcpy(full, model->orig_y, (size_t)n * sizeof(double));
        for (int t = 0; t < steps; t++)
            full[n + t] = full[n + t - 1] + dpred[t];
        for (int t = 0; t < steps; t++) out[t] = full[n + t];
        free(full);
    }
    free(dy); free(dpred);
}

void hala_ts_arima_free(hala_ts_arima_t *model) {
    if (model->orig_y) { free(model->orig_y); model->orig_y = NULL; }
}

/* ========================================================================== */
/*  EXPONENTIAL SMOOTHING (SES, Holt, Holt-Winters)                           */
/* ========================================================================== */

/* Simple Exponential Smoothing */
void hala_ts_ses(const double *y, int n, double alpha, double *fitted, double *forecast, int h) {
    if (n <= 0 || alpha <= 0.0 || alpha > 1.0) return;
    double level = y[0];
    if (fitted) fitted[0] = level;
    for (int t = 1; t < n; t++) {
        level = alpha * y[t] + (1.0 - alpha) * level;
        if (fitted) fitted[t] = level;
    }
    for (int t = 0; t < h; t++) forecast[t] = level;
}

/* Holt's linear trend method */
typedef struct {
    double alpha, beta;
    double level, trend;
} hala_ts_holt_t;

void hala_ts_holt_fit(const double *y, int n, double alpha, double beta,
                      hala_ts_holt_t *model, double *fitted) {
    if (n < 2) return;
    model->alpha = alpha; model->beta = beta;
    model->level = y[0];
    model->trend = y[1] - y[0];
    if (fitted) fitted[0] = model->level;
    for (int t = 1; t < n; t++) {
        double prev_level = model->level;
        model->level = alpha * y[t] + (1.0 - alpha) * (prev_level + model->trend);
        model->trend = beta * (model->level - prev_level) + (1.0 - beta) * model->trend;
        if (fitted) fitted[t] = model->level + model->trend;
    }
}

void hala_ts_holt_predict(const hala_ts_holt_t *model, int h, double *out) {
    for (int t = 1; t <= h; t++)
        out[t-1] = model->level + (double)t * model->trend;
}

/* Holt-Winters (additive seasonality) */
typedef struct {
    double alpha, beta, gamma;
    double level, trend;
    double season[52]; /* max period */
    int period;
} hala_ts_hw_t;

int hala_ts_hw_fit(const double *y, int n, int period, double alpha,
                   double beta, double gamma, hala_ts_hw_t *model, double *fitted) {
    if (n < 2 * period || period <= 0 || period > 52) return -1;
    model->alpha = alpha; model->beta = beta; model->gamma = gamma;
    model->period = period;

    /* Initialize level and trend from first two periods */
    double sum1 = 0.0, sum2 = 0.0;
    for (int i = 0; i < period; i++) { sum1 += y[i]; sum2 += y[period+i]; }
    model->level = sum1 / (double)period;
    model->trend = (sum2 - sum1) / (double)(period * period);

    /* Initialize seasonal components */
    for (int i = 0; i < period; i++)
        model->season[i] = y[i] - model->level;

    if (fitted) {
        for (int i = 0; i < period; i++)
            fitted[i] = model->level + model->trend + model->season[i];
    }

    for (int t = period; t < n; t++) {
        int si = t % period;
        double prev_level = model->level;
        model->level = alpha * (y[t] - model->season[si]) +
                       (1.0 - alpha) * (prev_level + model->trend);
        model->trend = beta * (model->level - prev_level) +
                       (1.0 - beta) * model->trend;
        model->season[si] = gamma * (y[t] - model->level) +
                            (1.0 - gamma) * model->season[si];
        if (fitted) fitted[t] = model->level + model->trend + model->season[si];
    }
    return 0;
}

void hala_ts_hw_predict(const hala_ts_hw_t *model, int n, int h, double *out) {
    for (int t = 1; t <= h; t++) {
        int si = (n + t - 1) % model->period;
        out[t-1] = model->level + (double)t * model->trend + model->season[si];
    }
}

/* ========================================================================== */
/*  KALMAN FILTER                                                             */
/* ========================================================================== */

typedef struct {
    int state_dim;   /* n */
    int obs_dim;     /* m */
    double *F;       /* n x n state transition */
    double *H;       /* m x n observation */
    double *Q;       /* n x n process noise cov */
    double *R;       /* m x m observation noise cov */
    double *x;       /* n x 1 state estimate */
    double *P;       /* n x n state covariance */
} hala_ts_kalman_t;

int hala_ts_kalman_init(hala_ts_kalman_t *kf, int state_dim, int obs_dim) {
    if (state_dim <= 0 || obs_dim <= 0 || state_dim > HALA_TS_MAX_DIM || obs_dim > HALA_TS_MAX_DIM)
        return -1;
    kf->state_dim = state_dim;
    kf->obs_dim = obs_dim;
    int n = state_dim, m = obs_dim;
    kf->F = (double *)calloc((size_t)(n*n), sizeof(double));
    kf->H = (double *)calloc((size_t)(m*n), sizeof(double));
    kf->Q = (double *)calloc((size_t)(n*n), sizeof(double));
    kf->R = (double *)calloc((size_t)(m*m), sizeof(double));
    kf->x = (double *)calloc((size_t)n, sizeof(double));
    kf->P = (double *)calloc((size_t)(n*n), sizeof(double));
    if (!kf->F || !kf->H || !kf->Q || !kf->R || !kf->x || !kf->P) return -1;
    hala_ts_eye(kf->F, n);
    hala_ts_eye(kf->P, n);
    for (int i = 0; i < n*n; i++) kf->Q[i] = (i%(n+1)==0) ? 0.01 : 0.0;
    for (int i = 0; i < m*m; i++) kf->R[i] = (i%(m+1)==0) ? 1.0 : 0.0;
    return 0;
}

void hala_ts_kalman_predict(hala_ts_kalman_t *kf) {
    int n = kf->state_dim;
    double *x_new = (double *)malloc((size_t)n * sizeof(double));
    double *P_new = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *tmp = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *Ft = (double *)malloc((size_t)(n*n) * sizeof(double));
    if (!x_new || !P_new || !tmp || !Ft) {
        free(x_new); free(P_new); free(tmp); free(Ft); return;
    }
    /* x = F * x */
    hala_ts_matmul(kf->F, kf->x, x_new, n, n, 1);
    memcpy(kf->x, x_new, (size_t)n * sizeof(double));
    /* P = F * P * F' + Q */
    hala_ts_matmul(kf->F, kf->P, tmp, n, n, n);
    hala_ts_transpose(kf->F, Ft, n, n);
    hala_ts_matmul(tmp, Ft, P_new, n, n, n);
    hala_ts_matadd(P_new, kf->Q, kf->P, n, n);
    free(x_new); free(P_new); free(tmp); free(Ft);
}

int hala_ts_kalman_update(hala_ts_kalman_t *kf, const double *z) {
    int n = kf->state_dim, m = kf->obs_dim;
    double *y_inn = (double *)malloc((size_t)m * sizeof(double));
    double *Hx = (double *)malloc((size_t)m * sizeof(double));
    double *S = (double *)malloc((size_t)(m*m) * sizeof(double));
    double *HPH = (double *)malloc((size_t)(m*m) * sizeof(double));
    double *HP = (double *)malloc((size_t)(m*n) * sizeof(double));
    double *Ht = (double *)malloc((size_t)(n*m) * sizeof(double));
    double *PHt = (double *)malloc((size_t)(n*m) * sizeof(double));
    double *Sinv = (double *)malloc((size_t)(m*m) * sizeof(double));
    double *K = (double *)malloc((size_t)(n*m) * sizeof(double));
    double *Ky = (double *)malloc((size_t)n * sizeof(double));
    double *KH = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *I_KH = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *newP = (double *)malloc((size_t)(n*n) * sizeof(double));
    if (!y_inn||!Hx||!S||!HPH||!HP||!Ht||!PHt||!Sinv||!K||!Ky||!KH||!I_KH||!newP) {
        free(y_inn);free(Hx);free(S);free(HPH);free(HP);free(Ht);free(PHt);
        free(Sinv);free(K);free(Ky);free(KH);free(I_KH);free(newP);
        return -1;
    }
    /* Innovation: y = z - H*x */
    hala_ts_matmul(kf->H, kf->x, Hx, m, n, 1);
    for (int i = 0; i < m; i++) y_inn[i] = z[i] - Hx[i];
    /* S = H*P*H' + R */
    hala_ts_matmul(kf->H, kf->P, HP, m, n, n);
    hala_ts_transpose(kf->H, Ht, m, n);
    hala_ts_matmul(HP, Ht, HPH, m, n, m);
    hala_ts_matadd(HPH, kf->R, S, m, m);
    /* K = P*H'*S^{-1} */
    if (hala_ts_invert(S, Sinv, m) != 0) {
        free(y_inn);free(Hx);free(S);free(HPH);free(HP);free(Ht);free(PHt);
        free(Sinv);free(K);free(Ky);free(KH);free(I_KH);free(newP);
        return -1;
    }
    hala_ts_matmul(kf->P, Ht, PHt, n, n, m);
    hala_ts_matmul(PHt, Sinv, K, n, m, m);
    /* x = x + K*y */
    hala_ts_matmul(K, y_inn, Ky, n, m, 1);
    for (int i = 0; i < n; i++) kf->x[i] += Ky[i];
    /* P = (I - K*H)*P */
    hala_ts_matmul(K, kf->H, KH, n, m, n);
    hala_ts_eye(I_KH, n);
    hala_ts_matsub(I_KH, KH, I_KH, n, n);
    hala_ts_matmul(I_KH, kf->P, newP, n, n, n);
    memcpy(kf->P, newP, (size_t)(n*n) * sizeof(double));

    free(y_inn);free(Hx);free(S);free(HPH);free(HP);free(Ht);free(PHt);
    free(Sinv);free(K);free(Ky);free(KH);free(I_KH);free(newP);
    return 0;
}

double hala_ts_kalman_filter(hala_ts_kalman_t *kf, const double *obs, int T,
                             double *filtered_states) {
    int n = kf->state_dim, m = kf->obs_dim;
    double loglik = 0.0;
    for (int t = 0; t < T; t++) {
        hala_ts_kalman_predict(kf);
        hala_ts_kalman_update(kf, obs + t * m);
        if (filtered_states)
            memcpy(filtered_states + t * n, kf->x, (size_t)n * sizeof(double));
    }
    return loglik;
}

void hala_ts_kalman_smooth(hala_ts_kalman_t *kf, const double *obs, int T,
                           double *smoothed_states) {
    int n = kf->state_dim, m = kf->obs_dim;
    /* Forward pass: store predicted and filtered states/covariances */
    double *xf = (double *)malloc((size_t)(T * n) * sizeof(double));
    double *Pf = (double *)malloc((size_t)(T * n * n) * sizeof(double));
    double *xp = (double *)malloc((size_t)(T * n) * sizeof(double));
    double *Pp = (double *)malloc((size_t)(T * n * n) * sizeof(double));
    if (!xf || !Pf || !xp || !Pp) {
        free(xf); free(Pf); free(xp); free(Pp); return;
    }

    /* Save initial state */
    double *x0 = (double *)malloc((size_t)n * sizeof(double));
    double *P0 = (double *)malloc((size_t)(n*n) * sizeof(double));
    if (!x0 || !P0) { free(xf);free(Pf);free(xp);free(Pp);free(x0);free(P0); return; }
    memcpy(x0, kf->x, (size_t)n * sizeof(double));
    memcpy(P0, kf->P, (size_t)(n*n) * sizeof(double));

    for (int t = 0; t < T; t++) {
        /* Predict */
        hala_ts_kalman_predict(kf);
        memcpy(xp + t*n, kf->x, (size_t)n * sizeof(double));
        memcpy(Pp + t*n*n, kf->P, (size_t)(n*n) * sizeof(double));
        /* Update */
        hala_ts_kalman_update(kf, obs + t*m);
        memcpy(xf + t*n, kf->x, (size_t)n * sizeof(double));
        memcpy(Pf + t*n*n, kf->P, (size_t)(n*n) * sizeof(double));
    }

    /* Backward pass (RTS smoother) */
    memcpy(smoothed_states + (T-1)*n, xf + (T-1)*n, (size_t)n * sizeof(double));

    double *Pp_inv = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *L = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *Ft = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *tmp1 = (double *)malloc((size_t)(n*n) * sizeof(double));
    double *diff = (double *)malloc((size_t)n * sizeof(double));
    double *corr = (double *)malloc((size_t)n * sizeof(double));
    if (!Pp_inv||!L||!Ft||!tmp1||!diff||!corr) {
        free(xf);free(Pf);free(xp);free(Pp);free(x0);free(P0);
        free(Pp_inv);free(L);free(Ft);free(tmp1);free(diff);free(corr);
        return;
    }

    hala_ts_transpose(kf->F, Ft, n, n);
    for (int t = T - 2; t >= 0; t--) {
        /* L = Pf[t] * F' * Pp[t+1]^{-1} */
        if (hala_ts_invert(Pp + (t+1)*n*n, Pp_inv, n) != 0) continue;
        hala_ts_matmul(Pf + t*n*n, Ft, tmp1, n, n, n);
        hala_ts_matmul(tmp1, Pp_inv, L, n, n, n);
        /* x_s[t] = xf[t] + L * (x_s[t+1] - xp[t+1]) */
        for (int i = 0; i < n; i++)
            diff[i] = smoothed_states[(t+1)*n+i] - xp[(t+1)*n+i];
        hala_ts_matmul(L, diff, corr, n, n, 1);
        for (int i = 0; i < n; i++)
            smoothed_states[t*n+i] = xf[t*n+i] + corr[i];
    }

    free(xf);free(Pf);free(xp);free(Pp);free(x0);free(P0);
    free(Pp_inv);free(L);free(Ft);free(tmp1);free(diff);free(corr);
}

void hala_ts_kalman_free(hala_ts_kalman_t *kf) {
    free(kf->F); free(kf->H); free(kf->Q); free(kf->R);
    free(kf->x); free(kf->P);
    kf->F = kf->H = kf->Q = kf->R = kf->x = kf->P = NULL;
}

/* ========================================================================== */
/*  VAR MODEL (Vector Autoregression)                                         */
/* ========================================================================== */

typedef struct {
    int k;  /* number of variables */
    int p;  /* lag order */
    double *coef; /* k x (k*p+1) coefficient matrix (intercept + lags) */
    double *sigma; /* k x k residual covariance */
} hala_ts_var_t;

int hala_ts_var_fit(const double *Y, int n, int k, int p, hala_ts_var_t *model) {
    if (k <= 0 || k > HALA_TS_MAX_DIM || p <= 0 || n <= k*p + 1) return -1;
    model->k = k; model->p = p;
    int T = n - p;
    int ncol = k * p + 1; /* intercept + k*p lagged values */

    /* Build design matrix X (T x ncol) and response Z (T x k) */
    double *X = (double *)calloc((size_t)(T * ncol), sizeof(double));
    double *Z = (double *)calloc((size_t)(T * k), sizeof(double));
    if (!X || !Z) { free(X); free(Z); return -1; }

    for (int t = 0; t < T; t++) {
        X[t * ncol + 0] = 1.0; /* intercept */
        for (int lag = 1; lag <= p; lag++)
            for (int j = 0; j < k; j++)
                X[t * ncol + (lag-1)*k + j + 1] = Y[(p + t - lag) * k + j];
        for (int j = 0; j < k; j++)
            Z[t * k + j] = Y[(p + t) * k + j];
    }

    /* OLS: coef = (X'X)^{-1} X'Z */
    double *XtX = (double *)calloc((size_t)(ncol * ncol), sizeof(double));
    double *XtZ = (double *)calloc((size_t)(ncol * k), sizeof(double));
    double *Xt = (double *)calloc((size_t)(ncol * T), sizeof(double));
    double *XtX_inv = (double *)calloc((size_t)(ncol * ncol), sizeof(double));
    model->coef = (double *)calloc((size_t)(ncol * k), sizeof(double));
    model->sigma = (double *)calloc((size_t)(k * k), sizeof(double));
    if (!XtX||!XtZ||!Xt||!XtX_inv||!model->coef||!model->sigma) {
        free(X);free(Z);free(XtX);free(XtZ);free(Xt);free(XtX_inv);
        return -1;
    }

    hala_ts_transpose(X, Xt, T, ncol);
    hala_ts_matmul(Xt, X, XtX, ncol, T, ncol);
    hala_ts_matmul(Xt, Z, XtZ, ncol, T, k);

    if (hala_ts_invert(XtX, XtX_inv, ncol) != 0) {
        free(X);free(Z);free(XtX);free(XtZ);free(Xt);free(XtX_inv);
        return -1;
    }
    hala_ts_matmul(XtX_inv, XtZ, model->coef, ncol, ncol, k);

    /* Residual covariance */
    double *resid = (double *)calloc((size_t)(T * k), sizeof(double));
    double *Xb = (double *)calloc((size_t)(T * k), sizeof(double));
    if (resid && Xb) {
        hala_ts_matmul(X, model->coef, Xb, T, ncol, k);
        hala_ts_matsub(Z, Xb, resid, T, k);
        double *rt = (double *)calloc((size_t)(k * T), sizeof(double));
        if (rt) {
            hala_ts_transpose(resid, rt, T, k);
            hala_ts_matmul(rt, resid, model->sigma, k, T, k);
            for (int i = 0; i < k*k; i++) model->sigma[i] /= (double)T;
            free(rt);
        }
    }
    free(resid); free(Xb);
    free(X);free(Z);free(XtX);free(XtZ);free(Xt);free(XtX_inv);
    return 0;
}

void hala_ts_var_predict(const hala_ts_var_t *model, const double *Y, int n,
                         int steps, double *out) {
    int k = model->k, p = model->p;
    int ncol = k * p + 1;
    double *buf = (double *)malloc((size_t)((n + steps) * k) * sizeof(double));
    if (!buf) return;
    memcpy(buf, Y, (size_t)(n * k) * sizeof(double));

    for (int t = 0; t < steps; t++) {
        double *xrow = (double *)calloc((size_t)ncol, sizeof(double));
        if (!xrow) { free(buf); return; }
        xrow[0] = 1.0;
        for (int lag = 1; lag <= p; lag++)
            for (int j = 0; j < k; j++)
                xrow[(lag-1)*k + j + 1] = buf[(n + t - lag) * k + j];
        /* out_row = xrow * coef */
        for (int j = 0; j < k; j++) {
            double val = 0.0;
            for (int c = 0; c < ncol; c++) val += xrow[c] * model->coef[c * k + j];
            buf[(n + t) * k + j] = val;
            out[t * k + j] = val;
        }
        free(xrow);
    }
    free(buf);
}

void hala_ts_var_free(hala_ts_var_t *model) {
    free(model->coef); free(model->sigma);
    model->coef = model->sigma = NULL;
}

/* ========================================================================== */
/*  STATIONARITY TESTS                                                        */
/* ========================================================================== */

/* Augmented Dickey-Fuller test */
typedef struct {
    double test_stat;
    double pvalue;
    int lags;
} hala_ts_adf_result_t;

int hala_ts_adf_test(const double *y, int n, int max_lags, hala_ts_adf_result_t *result) {
    if (n < 10 || max_lags < 0) return -1;
    if (max_lags == 0) max_lags = (int)(12.0 * pow((double)n / 100.0, 0.25));
    if (max_lags >= n / 2) max_lags = n / 2 - 1;
    result->lags = max_lags;

    /* dy[t] = alpha + beta*y[t-1] + sum(gamma_i * dy[t-i]) + eps */
    double *dy = (double *)malloc((size_t)(n-1) * sizeof(double));
    if (!dy) return -1;
    for (int i = 0; i < n - 1; i++) dy[i] = y[i+1] - y[i];

    int T = n - 1 - max_lags;
    if (T < 5) { free(dy); return -1; }
    int ncol = 2 + max_lags; /* intercept + y[t-1] + lagged dy */

    double *X = (double *)calloc((size_t)(T * ncol), sizeof(double));
    double *z = (double *)calloc((size_t)T, sizeof(double));
    if (!X || !z) { free(dy); free(X); free(z); return -1; }

    for (int t = 0; t < T; t++) {
        int idx = max_lags + t;
        z[t] = dy[idx];
        X[t * ncol + 0] = 1.0;
        X[t * ncol + 1] = y[idx];
        for (int lag = 1; lag <= max_lags; lag++)
            X[t * ncol + 1 + lag] = dy[idx - lag];
    }

    /* OLS */
    double *Xt = (double *)calloc((size_t)(ncol * T), sizeof(double));
    double *XtX = (double *)calloc((size_t)(ncol * ncol), sizeof(double));
    double *XtX_inv = (double *)calloc((size_t)(ncol * ncol), sizeof(double));
    double *Xtz = (double *)calloc((size_t)ncol, sizeof(double));
    double *beta_hat = (double *)calloc((size_t)ncol, sizeof(double));
    if (!Xt||!XtX||!XtX_inv||!Xtz||!beta_hat) {
        free(dy);free(X);free(z);free(Xt);free(XtX);free(XtX_inv);free(Xtz);free(beta_hat);
        return -1;
    }

    hala_ts_transpose(X, Xt, T, ncol);
    hala_ts_matmul(Xt, X, XtX, ncol, T, ncol);
    /* Xtz = Xt * z */
    for (int i = 0; i < ncol; i++) {
        double s = 0.0;
        for (int j = 0; j < T; j++) s += Xt[i*T+j] * z[j];
        Xtz[i] = s;
    }

    if (hala_ts_invert(XtX, XtX_inv, ncol) != 0) {
        free(dy);free(X);free(z);free(Xt);free(XtX);free(XtX_inv);free(Xtz);free(beta_hat);
        return -1;
    }
    for (int i = 0; i < ncol; i++) {
        double s = 0.0;
        for (int j = 0; j < ncol; j++) s += XtX_inv[i*ncol+j] * Xtz[j];
        beta_hat[i] = s;
    }

    /* Residual variance and SE of beta_hat[1] */
    double sse = 0.0;
    for (int t = 0; t < T; t++) {
        double pred = 0.0;
        for (int j = 0; j < ncol; j++) pred += X[t*ncol+j] * beta_hat[j];
        double e = z[t] - pred;
        sse += e * e;
    }
    double s2 = sse / (double)(T - ncol);
    double se_beta1 = sqrt(s2 * XtX_inv[1*ncol+1]);
    if (se_beta1 < 1e-30) se_beta1 = 1e-30;

    result->test_stat = beta_hat[1] / se_beta1;

    /* Approximate p-value using MacKinnon critical values (n=inf, constant) */
    /* tau_c: 1%=-3.43, 5%=-2.86, 10%=-2.57 */
    double tau = result->test_stat;
    if (tau < -3.43) result->pvalue = 0.005;
    else if (tau < -2.86) result->pvalue = 0.01 + (tau + 3.43) / (-2.86 + 3.43) * 0.04;
    else if (tau < -2.57) result->pvalue = 0.05 + (tau + 2.86) / (-2.57 + 2.86) * 0.05;
    else if (tau < -1.94) result->pvalue = 0.10 + (tau + 2.57) / (-1.94 + 2.57) * 0.15;
    else result->pvalue = 0.25 + 0.75 * hala_ts_norm_cdf(tau + 1.0);
    if (result->pvalue > 1.0) result->pvalue = 1.0;

    free(dy);free(X);free(z);free(Xt);free(XtX);free(XtX_inv);free(Xtz);free(beta_hat);
    return 0;
}

/* KPSS test */
typedef struct {
    double test_stat;
    double pvalue;
} hala_ts_kpss_result_t;

int hala_ts_kpss_test(const double *y, int n, int nlags, hala_ts_kpss_result_t *result) {
    if (n < 10) return -1;
    if (nlags <= 0) nlags = (int)(4.0 * pow((double)n / 100.0, 0.25));

    /* Regress y on constant, get residuals */
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += y[i];
    mean /= (double)n;

    double *e = (double *)malloc((size_t)n * sizeof(double));
    double *S = (double *)calloc((size_t)n, sizeof(double));
    if (!e || !S) { free(e); free(S); return -1; }
    for (int i = 0; i < n; i++) e[i] = y[i] - mean;

    /* Partial sums */
    S[0] = e[0];
    for (int i = 1; i < n; i++) S[i] = S[i-1] + e[i];

    /* Long-run variance (Newey-West) */
    double s2 = 0.0;
    for (int i = 0; i < n; i++) s2 += e[i] * e[i];
    s2 /= (double)n;
    for (int lag = 1; lag <= nlags; lag++) {
        double cv = 0.0;
        for (int i = lag; i < n; i++) cv += e[i] * e[i-lag];
        cv /= (double)n;
        double w = 1.0 - (double)lag / (double)(nlags + 1);
        s2 += 2.0 * w * cv;
    }
    if (s2 < 1e-30) s2 = 1e-30;

    /* Test statistic */
    double eta = 0.0;
    for (int i = 0; i < n; i++) eta += S[i] * S[i];
    eta /= ((double)n * (double)n * s2);
    result->test_stat = eta;

    /* Approximate p-value (level stationarity) */
    /* Critical values: 10%=0.347, 5%=0.463, 2.5%=0.574, 1%=0.739 */
    if (eta > 0.739) result->pvalue = 0.005;
    else if (eta > 0.574) result->pvalue = 0.01 + (0.739 - eta) / (0.739 - 0.574) * 0.015;
    else if (eta > 0.463) result->pvalue = 0.025 + (0.574 - eta) / (0.574 - 0.463) * 0.025;
    else if (eta > 0.347) result->pvalue = 0.05 + (0.463 - eta) / (0.463 - 0.347) * 0.05;
    else result->pvalue = 0.10 + 0.90 * (1.0 - eta / 0.347);
    if (result->pvalue > 1.0) result->pvalue = 1.0;
    if (result->pvalue < 0.0) result->pvalue = 0.0;

    free(e); free(S);
    return 0;
}

/* ========================================================================== */
/*  DIAGNOSTICS                                                               */
/* ========================================================================== */

/* Ljung-Box test */
typedef struct {
    double test_stat;
    double pvalue;
    int lags;
} hala_ts_ljungbox_result_t;

int hala_ts_ljungbox(const double *resid, int n, int nlags,
                     hala_ts_ljungbox_result_t *result) {
    if (n < 10 || nlags <= 0 || nlags >= n) return -1;
    result->lags = nlags;
    double *acf_v = (double *)calloc((size_t)(nlags+1), sizeof(double));
    if (!acf_v) return -1;
    hala_ts_acf(resid, n, nlags, acf_v);

    double Q = 0.0;
    for (int k = 1; k <= nlags; k++)
        Q += (acf_v[k] * acf_v[k]) / (double)(n - k);
    Q *= (double)n * (double)(n + 2);
    result->test_stat = Q;
    result->pvalue = 1.0 - hala_ts_chi2_cdf(Q, nlags);
    free(acf_v);
    return 0;
}

/* Durbin-Watson statistic */
double hala_ts_durbin_watson(const double *resid, int n) {
    if (n < 2) return 0.0;
    double num = 0.0, den = 0.0;
    for (int i = 0; i < n; i++) den += resid[i] * resid[i];
    for (int i = 1; i < n; i++) {
        double d = resid[i] - resid[i-1];
        num += d * d;
    }
    return (den > 0.0) ? num / den : 0.0;
}

/* Jarque-Bera normality test */
typedef struct {
    double test_stat;
    double pvalue;
    double skewness;
    double kurtosis;
} hala_ts_jb_result_t;

int hala_ts_jarque_bera(const double *resid, int n, hala_ts_jb_result_t *result) {
    if (n < 5) return -1;
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += resid[i];
    mean /= (double)n;
    double m2 = 0.0, m3 = 0.0, m4 = 0.0;
    for (int i = 0; i < n; i++) {
        double d = resid[i] - mean;
        double d2 = d * d;
        m2 += d2; m3 += d2 * d; m4 += d2 * d2;
    }
    m2 /= (double)n; m3 /= (double)n; m4 /= (double)n;
    if (m2 < 1e-30) return -1;
    double skew = m3 / pow(m2, 1.5);
    double kurt = m4 / (m2 * m2);
    result->skewness = skew;
    result->kurtosis = kurt;
    double jb = (double)n / 6.0 * (skew * skew + 0.25 * (kurt - 3.0) * (kurt - 3.0));
    result->test_stat = jb;
    result->pvalue = 1.0 - hala_ts_chi2_cdf(jb, 2);
    return 0;
}

/* ========================================================================== */
/*  INFORMATION CRITERIA (AIC, BIC, HQIC)                                     */
/* ========================================================================== */

double hala_ts_aic(double loglik, int k) {
    return -2.0 * loglik + 2.0 * (double)k;
}

double hala_ts_bic(double loglik, int k, int n) {
    return -2.0 * loglik + (double)k * log((double)n);
}

double hala_ts_hqic(double loglik, int k, int n) {
    return -2.0 * loglik + 2.0 * (double)k * log(log((double)n));
}

/* ========================================================================== */
/*  AUTO ARIMA (simple grid search)                                           */
/* ========================================================================== */

int hala_ts_auto_arima(const double *y, int n, int max_p, int max_d, int max_q,
                       int *best_p, int *best_d, int *best_q) {
    if (n < 10) return -1;
    if (max_p > 5) max_p = 5;
    if (max_d > 2) max_d = 2;
    if (max_q > 5) max_q = 5;

    double best_aic = 1e30;
    *best_p = 0; *best_d = 0; *best_q = 0;

    for (int d = 0; d <= max_d; d++) {
        double *dy = (double *)malloc((size_t)n * sizeof(double));
        if (!dy) return -1;
        int dn = n;
        if (d > 0) {
            hala_ts_diff(y, n, d, dy, &dn);
        } else {
            memcpy(dy, y, (size_t)n * sizeof(double));
        }
        if (dn < 10) { free(dy); continue; }

        for (int p = 0; p <= max_p; p++) {
            for (int q = 0; q <= max_q; q++) {
                if (p + q == 0) continue;
                if (p + q >= dn - 1) continue;
                hala_ts_arma_t arma;
                if (hala_ts_arma_fit(dy, dn, p, q, &arma) == 0) {
                    if (arma.aic < best_aic) {
                        best_aic = arma.aic;
                        *best_p = p; *best_d = d; *best_q = q;
                    }
                }
            }
        }
        free(dy);
    }
    return 0;
}

/* ========================================================================== */
/*  MOVING AVERAGE / ROLLING STATISTICS                                       */
/* ========================================================================== */

void hala_ts_rolling_mean(const double *y, int n, int window, double *out) {
    if (window <= 0 || window > n) return;
    double sum = 0.0;
    for (int i = 0; i < window; i++) sum += y[i];
    out[window - 1] = sum / (double)window;
    for (int i = window; i < n; i++) {
        sum += y[i] - y[i - window];
        out[i] = sum / (double)window;
    }
    for (int i = 0; i < window - 1; i++) out[i] = NAN;
}

void hala_ts_rolling_var(const double *y, int n, int window, double *out) {
    if (window <= 1 || window > n) return;
    for (int i = 0; i < window - 1; i++) out[i] = NAN;
    for (int i = window - 1; i < n; i++) {
        double m = 0.0;
        for (int j = i - window + 1; j <= i; j++) m += y[j];
        m /= (double)window;
        double v = 0.0;
        for (int j = i - window + 1; j <= i; j++) v += (y[j]-m)*(y[j]-m);
        out[i] = v / (double)(window - 1);
    }
}

void hala_ts_ewma(const double *y, int n, double alpha, double *out) {
    if (n <= 0 || alpha <= 0.0 || alpha > 1.0) return;
    out[0] = y[0];
    for (int i = 1; i < n; i++)
        out[i] = alpha * y[i] + (1.0 - alpha) * out[i-1];
}
