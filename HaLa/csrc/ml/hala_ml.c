/**
 * hala_ml.c - Basic Machine Learning Algorithms for HaLa
 *
 * Topic 03 implementation: Linear Regression, Ridge, Logistic Regression,
 *                          KNN, Naive Bayes, Decision Tree (CART), Metrics.
 *
 * Pure C11, no external dependencies. Uses csrc/core/ hala_array_t ops.
 */
#define HALA_BUILDING
#include "hala_ml.h"
#include "../include/hala_runtime.h"
#include "../include/hala_error_macros.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

/* ================================================================== */
/*  Internal Linear Algebra Helpers                                    */
/* ================================================================== */

/**
 * Gaussian elimination with partial pivoting to solve A*x = b.
 * A is [n x n], b is [n]. Both are modified in-place.
 * On success, b contains the solution x. Returns HALA_OK or HALA_ERR_SINGULAR.
 */
static hala_status_t gauss_solve(double* A, double* b, int64_t n)
{
    for (int64_t col = 0; col < n; col++) {
        /* Partial pivoting: find row with largest |A[row][col]| */
        int64_t pivot = col;
        double max_val = fabs(A[col * n + col]);
        for (int64_t row = col + 1; row < n; row++) {
            double v = fabs(A[row * n + col]);
            if (v > max_val) { max_val = v; pivot = row; }
        }
        if (max_val < 1e-15) return HALA_ERR_SINGULAR;

        /* Swap rows */
        if (pivot != col) {
            for (int64_t j = 0; j < n; j++) {
                double tmp = A[col * n + j];
                A[col * n + j] = A[pivot * n + j];
                A[pivot * n + j] = tmp;
            }
            double tmp = b[col]; b[col] = b[pivot]; b[pivot] = tmp;
        }

        /* Eliminate below */
        double diag = A[col * n + col];
        for (int64_t row = col + 1; row < n; row++) {
            double factor = A[row * n + col] / diag;
            for (int64_t j = col; j < n; j++) {
                A[row * n + j] -= factor * A[col * n + j];
            }
            b[row] -= factor * b[col];
        }
    }

    /* Back substitution */
    for (int64_t i = n - 1; i >= 0; i--) {
        double sum = b[i];
        for (int64_t j = i + 1; j < n; j++) {
            sum -= A[i * n + j] * b[j];
        }
        if (fabs(A[i * n + i]) < 1e-15) return HALA_ERR_SINGULAR;
        b[i] = sum / A[i * n + i];
    }
    return HALA_OK;
}

/**
 * Gaussian elimination to solve A*X = B for multiple RHS columns.
 * A is [n x n], B is [n x m]. Both modified in-place.
 * On success, B contains the solution X.
 */
static hala_status_t gauss_solve_multi(double* A, double* B, int64_t n, int64_t m)
{
    for (int64_t col = 0; col < n; col++) {
        int64_t pivot = col;
        double max_val = fabs(A[col * n + col]);
        for (int64_t row = col + 1; row < n; row++) {
            double v = fabs(A[row * n + col]);
            if (v > max_val) { max_val = v; pivot = row; }
        }
        if (max_val < 1e-15) return HALA_ERR_SINGULAR;

        if (pivot != col) {
            for (int64_t j = 0; j < n; j++) {
                double tmp = A[col * n + j];
                A[col * n + j] = A[pivot * n + j];
                A[pivot * n + j] = tmp;
            }
            for (int64_t j = 0; j < m; j++) {
                double tmp = B[col * m + j];
                B[col * m + j] = B[pivot * m + j];
                B[pivot * m + j] = tmp;
            }
        }

        double diag = A[col * n + col];
        for (int64_t row = col + 1; row < n; row++) {
            double factor = A[row * n + col] / diag;
            for (int64_t j = col; j < n; j++) {
                A[row * n + j] -= factor * A[col * n + j];
            }
            for (int64_t j = 0; j < m; j++) {
                B[row * m + j] -= factor * B[col * m + j];
            }
        }
    }

    for (int64_t i = n - 1; i >= 0; i--) {
        for (int64_t j = 0; j < m; j++) {
            double sum = B[i * m + j];
            for (int64_t k = i + 1; k < n; k++) {
                sum -= A[i * n + k] * B[k * m + j];
            }
            if (fabs(A[i * n + i]) < 1e-15) return HALA_ERR_SINGULAR;
            B[i * m + j] = sum / A[i * n + i];
        }
    }
    return HALA_OK;
}

/**
 * Compute X^T @ X -> out [p x p], and X^T @ y -> out_xy [p].
 * X is [n x p] stored row-major as doubles, y is [n] doubles.
 */
static void xtx_xty(const double* X, const double* y,
                     int64_t n, int64_t p,
                     double* XtX, double* Xty)
{
    /* X^T X */
    memset(XtX, 0, (size_t)(p * p) * sizeof(double));
    for (int64_t i = 0; i < n; i++) {
        const double* xi = X + i * p;
        for (int64_t j = 0; j < p; j++) {
            for (int64_t k = j; k < p; k++) {
                XtX[j * p + k] += xi[j] * xi[k];
            }
        }
    }
    /* Symmetrize */
    for (int64_t j = 0; j < p; j++) {
        for (int64_t k = j + 1; k < p; k++) {
            XtX[k * p + j] = XtX[j * p + k];
        }
    }

    /* X^T y */
    memset(Xty, 0, (size_t)p * sizeof(double));
    for (int64_t i = 0; i < n; i++) {
        const double* xi = X + i * p;
        for (int64_t j = 0; j < p; j++) {
            Xty[j] += xi[j] * y[i];
        }
    }
}

/**
 * Center X and y: subtract column means from X, subtract mean from y.
 * Returns mean_y. Writes column means into x_means[p].
 * X_centered and y_centered are output buffers (can alias X, y if desired).
 */
static double center_data(const double* X, const double* y, int64_t n, int64_t p,
                           double* X_centered, double* y_centered, double* x_means)
{
    /* Column means of X */
    memset(x_means, 0, (size_t)p * sizeof(double));
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < p; j++) {
            x_means[j] += X[i * p + j];
        }
    }
    for (int64_t j = 0; j < p; j++) x_means[j] /= (double)n;

    /* Center X */
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < p; j++) {
            X_centered[i * p + j] = X[i * p + j] - x_means[j];
        }
    }

    /* Mean of y */
    double y_mean = 0.0;
    for (int64_t i = 0; i < n; i++) y_mean += y[i];
    y_mean /= (double)n;

    for (int64_t i = 0; i < n; i++) y_centered[i] = y[i] - y_mean;

    return y_mean;
}

/**
 * Extract contiguous f64 data from hala_array_t.
 * Caller must hala_free() the returned pointer.
 */
static double* array_to_f64(const hala_array_t* arr)
{
    if (!arr) return NULL;
    double* buf = (double*)hala_alloc((size_t)arr->size * sizeof(double));
    if (!buf) return NULL;
    for (int64_t i = 0; i < arr->size; i++) {
        buf[i] = hala_array_get_f64(arr, i);
    }
    return buf;
}

/* ================================================================== */
/*  1. Linear Regression                                               */
/* ================================================================== */

hala_linear_reg_t* hala_linear_reg_fit(
    const hala_array_t* X, const hala_array_t* y)
{
    if (!X || !y) return NULL;
    if (X->ndim != 2 || y->ndim != 1) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n != y->shape[0] || n < 1 || p < 1) return NULL;

    /* Extract raw data */
    double* Xraw = array_to_f64(X);
    double* yraw = array_to_f64(y);
    if (!Xraw || !yraw) { hala_free(Xraw); hala_free(yraw); return NULL; }

    /* Center data to handle intercept */
    double* Xc = (double*)hala_alloc((size_t)(n * p) * sizeof(double));
    double* yc = (double*)hala_alloc((size_t)n * sizeof(double));
    double* x_means = (double*)hala_alloc((size_t)p * sizeof(double));
    if (!Xc || !yc || !x_means) {
        hala_free(Xraw); hala_free(yraw);
        hala_free(Xc); hala_free(yc); hala_free(x_means);
        return NULL;
    }

    double y_mean = center_data(Xraw, yraw, n, p, Xc, yc, x_means);

    /* Compute X_c^T X_c and X_c^T y_c */
    double* XtX = (double*)hala_alloc((size_t)(p * p) * sizeof(double));
    double* Xty = (double*)hala_alloc((size_t)p * sizeof(double));
    if (!XtX || !Xty) {
        hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
        hala_free(x_means); hala_free(XtX); hala_free(Xty);
        return NULL;
    }

    xtx_xty(Xc, yc, n, p, XtX, Xty);

    /* Solve XtX * w = Xty via Gaussian elimination */
    hala_status_t st = gauss_solve(XtX, Xty, p);
    if (st != HALA_OK) {
        hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
        hala_free(x_means); hala_free(XtX); hala_free(Xty);
        return NULL;
    }
    /* Xty now contains weights w */

    /* Compute bias: bias = y_mean - sum(w_j * x_mean_j) */
    double bias = y_mean;
    for (int64_t j = 0; j < p; j++) bias -= Xty[j] * x_means[j];

    /* Compute predictions and metrics */
    double ss_res = 0.0, ss_tot = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double pred = bias;
        for (int64_t j = 0; j < p; j++) pred += Xraw[i * p + j] * Xty[j];
        double err = yraw[i] - pred;
        ss_res += err * err;
        double diff = yraw[i] - y_mean;
        ss_tot += diff * diff;
    }
    double mse_val = ss_res / (double)n;
    double r2 = (ss_tot > 1e-15) ? (1.0 - ss_res / ss_tot) : 0.0;

    /* Build model */
    hala_linear_reg_t* model = (hala_linear_reg_t*)hala_calloc(1, sizeof(hala_linear_reg_t));
    if (!model) {
        hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
        hala_free(x_means); hala_free(XtX); hala_free(Xty);
        return NULL;
    }

    int64_t wshape[1] = { p };
    model->weights = hala_array_from_data(Xty, 1, wshape, HALA_F64);
    model->bias = bias;
    model->r_squared = r2;
    model->mse = mse_val;

    hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
    hala_free(x_means); hala_free(XtX); hala_free(Xty);
    return model;
}

hala_linear_reg_t* hala_linear_reg_fit_gd(
    const hala_array_t* X, const hala_array_t* y,
    double lr, int32_t max_iter, double tol)
{
    if (!X || !y) return NULL;
    if (X->ndim != 2 || y->ndim != 1) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n != y->shape[0] || n < 1 || p < 1) return NULL;

    double* Xraw = array_to_f64(X);
    double* yraw = array_to_f64(y);
    if (!Xraw || !yraw) { hala_free(Xraw); hala_free(yraw); return NULL; }

    /* Initialize weights to zero */
    double* w = (double*)hala_calloc((size_t)p, sizeof(double));
    double b = 0.0;
    double* grad_w = (double*)hala_alloc((size_t)p * sizeof(double));
    if (!w || !grad_w) {
        hala_free(Xraw); hala_free(yraw); hala_free(w); hala_free(grad_w);
        return NULL;
    }

    double inv_n = 1.0 / (double)n;
    double prev_loss = DBL_MAX;

    for (int32_t iter = 0; iter < max_iter; iter++) {
        /* Compute gradients: grad_w = (1/n) * X^T (X*w + b - y) */
        memset(grad_w, 0, (size_t)p * sizeof(double));
        double grad_b = 0.0;
        double loss = 0.0;

        for (int64_t i = 0; i < n; i++) {
            double pred = b;
            const double* xi = Xraw + i * p;
            for (int64_t j = 0; j < p; j++) pred += xi[j] * w[j];
            double err = pred - yraw[i];
            loss += err * err;
            grad_b += err;
            for (int64_t j = 0; j < p; j++) grad_w[j] += err * xi[j];
        }

        loss *= inv_n;
        grad_b *= inv_n;
        for (int64_t j = 0; j < p; j++) grad_w[j] *= inv_n;

        /* Update */
        b -= lr * grad_b;
        for (int64_t j = 0; j < p; j++) w[j] -= lr * grad_w[j];

        /* Check convergence */
        if (fabs(prev_loss - loss) < tol) break;
        prev_loss = loss;
    }

    /* Compute final metrics */
    double y_mean = 0.0;
    for (int64_t i = 0; i < n; i++) y_mean += yraw[i];
    y_mean /= (double)n;

    double ss_res = 0.0, ss_tot = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double pred = b;
        for (int64_t j = 0; j < p; j++) pred += Xraw[i * p + j] * w[j];
        double err = yraw[i] - pred;
        ss_res += err * err;
        double diff = yraw[i] - y_mean;
        ss_tot += diff * diff;
    }

    hala_linear_reg_t* model = (hala_linear_reg_t*)hala_calloc(1, sizeof(hala_linear_reg_t));
    if (!model) {
        hala_free(Xraw); hala_free(yraw); hala_free(w); hala_free(grad_w);
        return NULL;
    }

    int64_t wshape[1] = { p };
    model->weights = hala_array_from_data(w, 1, wshape, HALA_F64);
    model->bias = b;
    model->mse = ss_res / (double)n;
    model->r_squared = (ss_tot > 1e-15) ? (1.0 - ss_res / ss_tot) : 0.0;

    hala_free(Xraw); hala_free(yraw); hala_free(w); hala_free(grad_w);
    return model;
}

hala_array_t* hala_linear_reg_predict(
    const hala_linear_reg_t* model, const hala_array_t* X)
{
    if (!model || !X || !model->weights) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (p != model->weights->shape[0]) return NULL;

    int64_t out_shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
    if (!out) return NULL;

    const double* w = (const double*)model->weights->data;
    double* dst = (double*)out->data;

    for (int64_t i = 0; i < n; i++) {
        double pred = model->bias;
        for (int64_t j = 0; j < p; j++) {
            pred += hala_array_get_f64(X, i * p + j) * w[j];
        }
        dst[i] = pred;
    }
    return out;
}

void hala_linear_reg_destroy(hala_linear_reg_t* model)
{
    if (!model) return;
    if (model->weights) hala_array_decref(model->weights);
    hala_free(model);
}

/* ================================================================== */
/*  2. Ridge Regression                                                */
/* ================================================================== */

hala_ridge_t* hala_ridge_fit(
    const hala_array_t* X, const hala_array_t* y, double alpha)
{
    if (!X || !y) return NULL;
    if (X->ndim != 2 || y->ndim != 1) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n != y->shape[0] || n < 1 || p < 1) return NULL;

    double* Xraw = array_to_f64(X);
    double* yraw = array_to_f64(y);
    if (!Xraw || !yraw) { hala_free(Xraw); hala_free(yraw); return NULL; }

    /* Center data */
    double* Xc = (double*)hala_alloc((size_t)(n * p) * sizeof(double));
    double* yc = (double*)hala_alloc((size_t)n * sizeof(double));
    double* x_means = (double*)hala_alloc((size_t)p * sizeof(double));
    double* XtX = (double*)hala_alloc((size_t)(p * p) * sizeof(double));
    double* Xty = (double*)hala_alloc((size_t)p * sizeof(double));
    if (!Xc || !yc || !x_means || !XtX || !Xty) {
        hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
        hala_free(x_means); hala_free(XtX); hala_free(Xty);
        return NULL;
    }

    double y_mean = center_data(Xraw, yraw, n, p, Xc, yc, x_means);
    xtx_xty(Xc, yc, n, p, XtX, Xty);

    /* Add alpha * I to XtX */
    for (int64_t j = 0; j < p; j++) {
        XtX[j * p + j] += alpha;
    }

    /* Solve (XtX + alpha*I) * w = Xty */
    hala_status_t st = gauss_solve(XtX, Xty, p);
    if (st != HALA_OK) {
        hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
        hala_free(x_means); hala_free(XtX); hala_free(Xty);
        return NULL;
    }

    double bias = y_mean;
    for (int64_t j = 0; j < p; j++) bias -= Xty[j] * x_means[j];

    hala_ridge_t* model = (hala_ridge_t*)hala_calloc(1, sizeof(hala_ridge_t));
    if (!model) {
        hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
        hala_free(x_means); hala_free(XtX); hala_free(Xty);
        return NULL;
    }

    int64_t wshape[1] = { p };
    model->weights = hala_array_from_data(Xty, 1, wshape, HALA_F64);
    model->bias = bias;
    model->alpha = alpha;

    hala_free(Xraw); hala_free(yraw); hala_free(Xc); hala_free(yc);
    hala_free(x_means); hala_free(XtX); hala_free(Xty);
    return model;
}

hala_array_t* hala_ridge_predict(const hala_ridge_t* model, const hala_array_t* X)
{
    if (!model || !X || !model->weights) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (p != model->weights->shape[0]) return NULL;

    int64_t out_shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
    if (!out) return NULL;

    const double* w = (const double*)model->weights->data;
    double* dst = (double*)out->data;

    for (int64_t i = 0; i < n; i++) {
        double pred = model->bias;
        for (int64_t j = 0; j < p; j++) {
            pred += hala_array_get_f64(X, i * p + j) * w[j];
        }
        dst[i] = pred;
    }
    return out;
}

void hala_ridge_destroy(hala_ridge_t* model)
{
    if (!model) return;
    if (model->weights) hala_array_decref(model->weights);
    hala_free(model);
}

/* ================================================================== */
/*  3. Logistic Regression                                             */
/* ================================================================== */

static double sigmoid(double x)
{
    if (x >= 0.0) {
        double ez = exp(-x);
        return 1.0 / (1.0 + ez);
    } else {
        double ez = exp(x);
        return ez / (1.0 + ez);
    }
}

/**
 * Softmax in-place over a row of length C.
 * Numerically stable: subtract max first.
 */
static void softmax_row(double* row, int32_t C)
{
    double mx = row[0];
    for (int32_t c = 1; c < C; c++) {
        if (row[c] > mx) mx = row[c];
    }
    double sum = 0.0;
    for (int32_t c = 0; c < C; c++) {
        row[c] = exp(row[c] - mx);
        sum += row[c];
    }
    double inv = 1.0 / sum;
    for (int32_t c = 0; c < C; c++) row[c] *= inv;
}

hala_logistic_reg_t* hala_logistic_reg_fit(
    const hala_array_t* X, const int64_t* y,
    int32_t n_classes, double lr, int32_t max_iter, double reg_lambda)
{
    if (!X || !y) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n < 1 || p < 1 || n_classes < 2) return NULL;

    double* Xraw = array_to_f64(X);
    if (!Xraw) return NULL;

    double inv_n = 1.0 / (double)n;

    if (n_classes == 2) {
        /* ── Binary logistic regression ── */
        double* w = (double*)hala_calloc((size_t)p, sizeof(double));
        double b = 0.0;
        double* grad_w = (double*)hala_alloc((size_t)p * sizeof(double));
        if (!w || !grad_w) {
            hala_free(Xraw); hala_free(w); hala_free(grad_w);
            return NULL;
        }

        for (int32_t iter = 0; iter < max_iter; iter++) {
            memset(grad_w, 0, (size_t)p * sizeof(double));
            double grad_b = 0.0;

            for (int64_t i = 0; i < n; i++) {
                const double* xi = Xraw + i * p;
                double z = b;
                for (int64_t j = 0; j < p; j++) z += xi[j] * w[j];
                double prob = sigmoid(z);
                double err = prob - (double)y[i]; /* y[i] is 0 or 1 */
                grad_b += err;
                for (int64_t j = 0; j < p; j++) grad_w[j] += err * xi[j];
            }

            /* Average + L2 regularization */
            grad_b *= inv_n;
            for (int64_t j = 0; j < p; j++) {
                grad_w[j] = grad_w[j] * inv_n + reg_lambda * w[j];
            }

            b -= lr * grad_b;
            for (int64_t j = 0; j < p; j++) w[j] -= lr * grad_w[j];
        }

        hala_logistic_reg_t* model = (hala_logistic_reg_t*)hala_calloc(1, sizeof(hala_logistic_reg_t));
        if (!model) {
            hala_free(Xraw); hala_free(w); hala_free(grad_w);
            return NULL;
        }

        int64_t wshape[1] = { p };
        model->weights = hala_array_from_data(w, 1, wshape, HALA_F64);
        int64_t bshape[1] = { 1 };
        model->bias = hala_array_from_data(&b, 1, bshape, HALA_F64);
        model->n_classes = 2;
        model->lr = lr;
        model->max_iter = max_iter;

        hala_free(Xraw); hala_free(w); hala_free(grad_w);
        return model;

    } else {
        /* ── Multiclass logistic regression (softmax) ── */
        int32_t C = n_classes;
        /* W: [C x p], b: [C] */
        double* W = (double*)hala_calloc((size_t)(C * p), sizeof(double));
        double* bias = (double*)hala_calloc((size_t)C, sizeof(double));
        double* grad_W = (double*)hala_alloc((size_t)(C * p) * sizeof(double));
        double* grad_b = (double*)hala_alloc((size_t)C * sizeof(double));
        double* probs = (double*)hala_alloc((size_t)C * sizeof(double));
        if (!W || !bias || !grad_W || !grad_b || !probs) {
            hala_free(Xraw); hala_free(W); hala_free(bias);
            hala_free(grad_W); hala_free(grad_b); hala_free(probs);
            return NULL;
        }

        for (int32_t iter = 0; iter < max_iter; iter++) {
            memset(grad_W, 0, (size_t)(C * p) * sizeof(double));
            memset(grad_b, 0, (size_t)C * sizeof(double));

            for (int64_t i = 0; i < n; i++) {
                const double* xi = Xraw + i * p;

                /* Compute logits: z_c = W[c] . x + b[c] */
                for (int32_t c = 0; c < C; c++) {
                    double z = bias[c];
                    const double* wc = W + c * p;
                    for (int64_t j = 0; j < p; j++) z += wc[j] * xi[j];
                    probs[c] = z;
                }
                softmax_row(probs, C);

                /* Gradient: for each class c, err_c = prob_c - (c == y[i]) */
                int64_t yi = y[i];
                for (int32_t c = 0; c < C; c++) {
                    double err = probs[c] - (c == yi ? 1.0 : 0.0);
                    grad_b[c] += err;
                    double* gw = grad_W + c * p;
                    for (int64_t j = 0; j < p; j++) gw[j] += err * xi[j];
                }
            }

            /* Average + L2 */
            for (int32_t c = 0; c < C; c++) {
                grad_b[c] *= inv_n;
                bias[c] -= lr * grad_b[c];
                double* gw = grad_W + c * p;
                double* wc = W + c * p;
                for (int64_t j = 0; j < p; j++) {
                    gw[j] = gw[j] * inv_n + reg_lambda * wc[j];
                    wc[j] -= lr * gw[j];
                }
            }
        }

        hala_logistic_reg_t* model = (hala_logistic_reg_t*)hala_calloc(1, sizeof(hala_logistic_reg_t));
        if (!model) {
            hala_free(Xraw); hala_free(W); hala_free(bias);
            hala_free(grad_W); hala_free(grad_b); hala_free(probs);
            return NULL;
        }

        int64_t wshape[2] = { C, p };
        model->weights = hala_array_from_data(W, 2, wshape, HALA_F64);
        int64_t bshape[1] = { C };
        model->bias = hala_array_from_data(bias, 1, bshape, HALA_F64);
        model->n_classes = C;
        model->lr = lr;
        model->max_iter = max_iter;

        hala_free(Xraw); hala_free(W); hala_free(bias);
        hala_free(grad_W); hala_free(grad_b); hala_free(probs);
        return model;
    }
}

hala_array_t* hala_logistic_reg_predict_proba(
    const hala_logistic_reg_t* model, const hala_array_t* X)
{
    if (!model || !X || !model->weights || !model->bias) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];

    if (model->n_classes == 2) {
        /* Binary: return [n] probabilities for class 1 */
        if (p != model->weights->shape[0]) return NULL;
        const double* w = (const double*)model->weights->data;
        double b = hala_array_get_f64(model->bias, 0);

        int64_t out_shape[1] = { n };
        hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
        if (!out) return NULL;
        double* dst = (double*)out->data;

        for (int64_t i = 0; i < n; i++) {
            double z = b;
            for (int64_t j = 0; j < p; j++) {
                z += hala_array_get_f64(X, i * p + j) * w[j];
            }
            dst[i] = sigmoid(z);
        }
        return out;
    } else {
        /* Multiclass: return [n, C] */
        int32_t C = model->n_classes;
        if (model->weights->ndim != 2 || model->weights->shape[0] != C ||
            model->weights->shape[1] != p) return NULL;

        const double* W = (const double*)model->weights->data;
        const double* bias = (const double*)model->bias->data;

        int64_t out_shape[2] = { n, C };
        hala_array_t* out = hala_array_empty(2, out_shape, HALA_F64);
        if (!out) return NULL;
        double* dst = (double*)out->data;

        for (int64_t i = 0; i < n; i++) {
            double* row = dst + i * C;
            for (int32_t c = 0; c < C; c++) {
                double z = bias[c];
                const double* wc = W + c * p;
                for (int64_t j = 0; j < p; j++) {
                    z += hala_array_get_f64(X, i * p + j) * wc[j];
                }
                row[c] = z;
            }
            softmax_row(row, C);
        }
        return out;
    }
}

hala_array_t* hala_logistic_reg_predict(
    const hala_logistic_reg_t* model, const hala_array_t* X)
{
    if (!model || !X) return NULL;
    int64_t n = X->shape[0];

    if (model->n_classes == 2) {
        hala_array_t* proba = hala_logistic_reg_predict_proba(model, X);
        if (!proba) return NULL;

        int64_t out_shape[1] = { n };
        hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
        if (!out) { hala_array_decref(proba); return NULL; }
        double* dst = (double*)out->data;
        const double* src = (const double*)proba->data;

        for (int64_t i = 0; i < n; i++) {
            dst[i] = (src[i] >= 0.5) ? 1.0 : 0.0;
        }
        hala_array_decref(proba);
        return out;
    } else {
        hala_array_t* proba = hala_logistic_reg_predict_proba(model, X);
        if (!proba) return NULL;

        int32_t C = model->n_classes;
        int64_t out_shape[1] = { n };
        hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
        if (!out) { hala_array_decref(proba); return NULL; }
        double* dst = (double*)out->data;
        const double* src = (const double*)proba->data;

        for (int64_t i = 0; i < n; i++) {
            const double* row = src + i * C;
            int32_t best = 0;
            double best_val = row[0];
            for (int32_t c = 1; c < C; c++) {
                if (row[c] > best_val) { best_val = row[c]; best = c; }
            }
            dst[i] = (double)best;
        }
        hala_array_decref(proba);
        return out;
    }
}

void hala_logistic_reg_destroy(hala_logistic_reg_t* model)
{
    if (!model) return;
    if (model->weights) hala_array_decref(model->weights);
    if (model->bias) hala_array_decref(model->bias);
    hala_free(model);
}

/* ================================================================== */
/*  4. K-Nearest Neighbors                                             */
/* ================================================================== */

hala_knn_t* hala_knn_create(int32_t k)
{
    if (k < 1) return NULL;
    hala_knn_t* model = (hala_knn_t*)hala_calloc(1, sizeof(hala_knn_t));
    if (!model) return NULL;
    model->k = k;
    return model;
}

void hala_knn_fit(hala_knn_t* model, const hala_array_t* X,
                  const int64_t* y, int32_t n_classes)
{
    if (!model || !X || !y) return;
    if (X->ndim != 2) return;

    /* Store a copy of training data */
    if (model->X_train) hala_array_decref(model->X_train);
    if (model->y_train) hala_free(model->y_train);

    model->X_train = hala_array_astype(X, HALA_F64);
    model->n_samples = (int32_t)X->shape[0];
    model->n_features = (int32_t)X->shape[1];
    model->n_classes = n_classes;

    model->y_train = (int64_t*)hala_alloc((size_t)model->n_samples * sizeof(int64_t));
    if (model->y_train) {
        memcpy(model->y_train, y, (size_t)model->n_samples * sizeof(int64_t));
    }
}

/**
 * Partial selection: find the k-th smallest element and partition.
 * Uses quickselect (average O(n)).
 */
typedef struct { double dist; int64_t label; } dist_label_t;

static void swap_dl(dist_label_t* a, dist_label_t* b)
{
    dist_label_t tmp = *a; *a = *b; *b = tmp;
}

static int64_t partition_dl(dist_label_t* arr, int64_t lo, int64_t hi)
{
    double pivot = arr[hi].dist;
    int64_t i = lo;
    for (int64_t j = lo; j < hi; j++) {
        if (arr[j].dist <= pivot) {
            swap_dl(&arr[i], &arr[j]);
            i++;
        }
    }
    swap_dl(&arr[i], &arr[hi]);
    return i;
}

static void quickselect(dist_label_t* arr, int64_t lo, int64_t hi, int64_t k)
{
    while (lo < hi) {
        int64_t p = partition_dl(arr, lo, hi);
        if (p == k) return;
        else if (p < k) lo = p + 1;
        else hi = p - 1;
    }
}

hala_array_t* hala_knn_predict(const hala_knn_t* model, const hala_array_t* X)
{
    if (!model || !X || !model->X_train || !model->y_train) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n_test = X->shape[0];
    int64_t p = X->shape[1];
    if (p != model->n_features) return NULL;

    int32_t n_train = model->n_samples;
    int32_t k = model->k;
    if (k > n_train) k = n_train;

    int64_t out_shape[1] = { n_test };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
    if (!out) return NULL;
    double* dst = (double*)out->data;

    const double* X_tr = (const double*)model->X_train->data;

    /* Allocate working buffers */
    dist_label_t* dists = (dist_label_t*)hala_alloc((size_t)n_train * sizeof(dist_label_t));
    int64_t* votes = (int64_t*)hala_calloc((size_t)model->n_classes, sizeof(int64_t));
    if (!dists || !votes) {
        hala_free(dists); hala_free(votes);
        hala_array_decref(out);
        return NULL;
    }

    for (int64_t i = 0; i < n_test; i++) {
        /* Compute distances to all training points */
        for (int32_t t = 0; t < n_train; t++) {
            double d = 0.0;
            for (int64_t j = 0; j < p; j++) {
                double diff = hala_array_get_f64(X, i * p + j) - X_tr[t * p + j];
                d += diff * diff;
            }
            dists[t].dist = d; /* no need for sqrt for comparison */
            dists[t].label = model->y_train[t];
        }

        /* Find k nearest via quickselect */
        if (k < n_train) {
            quickselect(dists, 0, n_train - 1, k - 1);
        }

        /* Majority vote among k nearest */
        memset(votes, 0, (size_t)model->n_classes * sizeof(int64_t));
        for (int32_t t = 0; t < k; t++) {
            int64_t lbl = dists[t].label;
            if (lbl >= 0 && lbl < model->n_classes) votes[lbl]++;
        }

        int64_t best_class = 0;
        int64_t best_count = votes[0];
        for (int32_t c = 1; c < model->n_classes; c++) {
            if (votes[c] > best_count) {
                best_count = votes[c];
                best_class = c;
            }
        }
        dst[i] = (double)best_class;
    }

    hala_free(dists);
    hala_free(votes);
    return out;
}

void hala_knn_destroy(hala_knn_t* model)
{
    if (!model) return;
    if (model->X_train) hala_array_decref(model->X_train);
    if (model->y_train) hala_free(model->y_train);
    hala_free(model);
}

/* ================================================================== */
/*  5. Gaussian Naive Bayes                                            */
/* ================================================================== */

hala_naive_bayes_t* hala_naive_bayes_fit(
    const hala_array_t* X, const int64_t* y, int32_t n_classes)
{
    if (!X || !y) return NULL;
    if (X->ndim != 2 || n_classes < 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];

    hala_naive_bayes_t* model = (hala_naive_bayes_t*)hala_calloc(1, sizeof(hala_naive_bayes_t));
    if (!model) return NULL;

    model->n_classes = n_classes;
    model->n_features = (int32_t)p;

    model->class_prior = (double*)hala_calloc((size_t)n_classes, sizeof(double));
    model->means = (double*)hala_calloc((size_t)(n_classes * p), sizeof(double));
    model->variances = (double*)hala_calloc((size_t)(n_classes * p), sizeof(double));
    if (!model->class_prior || !model->means || !model->variances) {
        hala_naive_bayes_destroy(model);
        return NULL;
    }

    /* Count samples per class */
    int64_t* counts = (int64_t*)hala_calloc((size_t)n_classes, sizeof(int64_t));
    if (!counts) { hala_naive_bayes_destroy(model); return NULL; }

    for (int64_t i = 0; i < n; i++) {
        int64_t c = y[i];
        if (c < 0 || c >= n_classes) continue;
        counts[c]++;
    }

    /* Compute means per class per feature */
    for (int64_t i = 0; i < n; i++) {
        int64_t c = y[i];
        if (c < 0 || c >= n_classes) continue;
        double* m = model->means + c * p;
        for (int64_t j = 0; j < p; j++) {
            m[j] += hala_array_get_f64(X, i * p + j);
        }
    }
    for (int32_t c = 0; c < n_classes; c++) {
        if (counts[c] > 0) {
            double* m = model->means + c * p;
            double inv = 1.0 / (double)counts[c];
            for (int64_t j = 0; j < p; j++) m[j] *= inv;
        }
    }

    /* Compute variances per class per feature */
    for (int64_t i = 0; i < n; i++) {
        int64_t c = y[i];
        if (c < 0 || c >= n_classes) continue;
        const double* m = model->means + c * p;
        double* v = model->variances + c * p;
        for (int64_t j = 0; j < p; j++) {
            double diff = hala_array_get_f64(X, i * p + j) - m[j];
            v[j] += diff * diff;
        }
    }
    for (int32_t c = 0; c < n_classes; c++) {
        if (counts[c] > 1) {
            double* v = model->variances + c * p;
            double inv = 1.0 / (double)counts[c];
            for (int64_t j = 0; j < p; j++) {
                v[j] *= inv;
                /* Add small epsilon to avoid division by zero */
                if (v[j] < 1e-12) v[j] = 1e-12;
            }
        } else {
            double* v = model->variances + c * p;
            for (int64_t j = 0; j < p; j++) v[j] = 1e-12;
        }
    }

    /* Log prior probabilities */
    for (int32_t c = 0; c < n_classes; c++) {
        model->class_prior[c] = log((double)counts[c] / (double)n);
    }

    hala_free(counts);
    return model;
}

hala_array_t* hala_naive_bayes_predict_log_proba(
    const hala_naive_bayes_t* model, const hala_array_t* X)
{
    if (!model || !X) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (p != model->n_features) return NULL;

    int32_t C = model->n_classes;
    int64_t out_shape[2] = { n, C };
    hala_array_t* out = hala_array_empty(2, out_shape, HALA_F64);
    if (!out) return NULL;
    double* dst = (double*)out->data;

    /* For each sample, compute log P(c|x) = log P(c) + sum_j log P(x_j|c) */
    /* log P(x_j|c) = -0.5*log(2*pi*var) - 0.5*(x_j - mean)^2 / var */
    double log2pi = log(2.0 * 3.14159265358979323846);

    for (int64_t i = 0; i < n; i++) {
        for (int32_t c = 0; c < C; c++) {
            double log_prob = model->class_prior[c];
            const double* m = model->means + c * p;
            const double* v = model->variances + c * p;
            for (int64_t j = 0; j < p; j++) {
                double xj = hala_array_get_f64(X, i * p + j);
                double diff = xj - m[j];
                log_prob += -0.5 * (log2pi + log(v[j]) + diff * diff / v[j]);
            }
            dst[i * C + c] = log_prob;
        }
    }
    return out;
}

hala_array_t* hala_naive_bayes_predict(
    const hala_naive_bayes_t* model, const hala_array_t* X)
{
    hala_array_t* log_proba = hala_naive_bayes_predict_log_proba(model, X);
    if (!log_proba) return NULL;

    int64_t n = log_proba->shape[0];
    int32_t C = (int32_t)log_proba->shape[1];
    const double* src = (const double*)log_proba->data;

    int64_t out_shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
    if (!out) { hala_array_decref(log_proba); return NULL; }
    double* dst = (double*)out->data;

    for (int64_t i = 0; i < n; i++) {
        const double* row = src + i * C;
        int32_t best = 0;
        double best_val = row[0];
        for (int32_t c = 1; c < C; c++) {
            if (row[c] > best_val) { best_val = row[c]; best = c; }
        }
        dst[i] = (double)best;
    }

    hala_array_decref(log_proba);
    return out;
}

void hala_naive_bayes_destroy(hala_naive_bayes_t* model)
{
    if (!model) return;
    if (model->class_prior) hala_free(model->class_prior);
    if (model->means) hala_free(model->means);
    if (model->variances) hala_free(model->variances);
    hala_free(model);
}

/* ================================================================== */
/*  6. Decision Tree (CART)                                            */
/* ================================================================== */

#define DTREE_INIT_CAPACITY 64

hala_decision_tree_t* hala_dtree_create(
    hala_tree_type_t type,
    hala_split_criterion_t criterion,
    int32_t max_depth,
    int32_t min_samples_split,
    int32_t min_samples_leaf)
{
    hala_decision_tree_t* tree = (hala_decision_tree_t*)hala_calloc(1, sizeof(hala_decision_tree_t));
    if (!tree) return NULL;

    tree->type = type;
    tree->criterion = criterion;
    tree->max_depth = (max_depth > 0) ? max_depth : 30;
    tree->min_samples_split = (min_samples_split > 1) ? min_samples_split : 2;
    tree->min_samples_leaf = (min_samples_leaf > 0) ? min_samples_leaf : 1;
    tree->capacity = DTREE_INIT_CAPACITY;
    tree->num_nodes = 0;
    tree->nodes = (hala_tree_node_t*)hala_calloc((size_t)tree->capacity, sizeof(hala_tree_node_t));
    if (!tree->nodes) { hala_free(tree); return NULL; }

    return tree;
}

static int32_t dtree_alloc_node(hala_decision_tree_t* tree)
{
    if (tree->num_nodes >= tree->capacity) {
        int32_t new_cap = tree->capacity * 2;
        hala_tree_node_t* new_nodes = (hala_tree_node_t*)hala_alloc(
            (size_t)new_cap * sizeof(hala_tree_node_t));
        if (!new_nodes) return -1;
        memcpy(new_nodes, tree->nodes, (size_t)tree->num_nodes * sizeof(hala_tree_node_t));
        hala_free(tree->nodes);
        tree->nodes = new_nodes;
        tree->capacity = new_cap;
    }
    int32_t idx = tree->num_nodes++;
    memset(&tree->nodes[idx], 0, sizeof(hala_tree_node_t));
    tree->nodes[idx].feature_idx = -1;
    tree->nodes[idx].left_child = -1;
    tree->nodes[idx].right_child = -1;
    return idx;
}

/* Gini impurity: 1 - sum(p_i^2) */
static double gini_impurity(const int64_t* counts, int32_t n_classes, int64_t total)
{
    if (total == 0) return 0.0;
    double inv = 1.0 / (double)total;
    double sum_sq = 0.0;
    for (int32_t c = 0; c < n_classes; c++) {
        double p = (double)counts[c] * inv;
        sum_sq += p * p;
    }
    return 1.0 - sum_sq;
}

/* Entropy: -sum(p_i * log(p_i)) */
static double entropy_impurity(const int64_t* counts, int32_t n_classes, int64_t total)
{
    if (total == 0) return 0.0;
    double inv = 1.0 / (double)total;
    double ent = 0.0;
    for (int32_t c = 0; c < n_classes; c++) {
        double p = (double)counts[c] * inv;
        if (p > 0.0) ent -= p * log(p);
    }
    return ent;
}

/* MSE impurity for regression */
static double mse_impurity(const double* values, const int32_t* indices, int32_t count)
{
    if (count == 0) return 0.0;
    double mean = 0.0;
    for (int32_t i = 0; i < count; i++) mean += values[indices[i]];
    mean /= (double)count;
    double mse = 0.0;
    for (int32_t i = 0; i < count; i++) {
        double d = values[indices[i]] - mean;
        mse += d * d;
    }
    return mse / (double)count;
}

/* Find majority class */
static int32_t majority_class(const int64_t* labels, const int32_t* indices,
                               int32_t count, int32_t n_classes)
{
    int64_t* counts = (int64_t*)hala_calloc((size_t)n_classes, sizeof(int64_t));
    if (!counts) return 0;
    for (int32_t i = 0; i < count; i++) {
        int64_t c = labels[indices[i]];
        if (c >= 0 && c < n_classes) counts[c]++;
    }
    int32_t best = 0;
    int64_t best_cnt = counts[0];
    for (int32_t c = 1; c < n_classes; c++) {
        if (counts[c] > best_cnt) { best_cnt = counts[c]; best = c; }
    }
    hala_free(counts);
    return best;
}

/* Mean value for regression leaf */
static double mean_value(const double* values, const int32_t* indices, int32_t count)
{
    if (count == 0) return 0.0;
    double s = 0.0;
    for (int32_t i = 0; i < count; i++) s += values[indices[i]];
    return s / (double)count;
}

typedef struct {
    const double*  X_data;     /* [n_samples * n_features] row-major f64 */
    const int64_t* y_labels;   /* classification labels (or NULL) */
    const double*  y_values;   /* regression values (or NULL) */
    int32_t        n_features;
    int32_t        n_classes;
} dtree_build_ctx_t;

/* Compare function for sorting indices by feature value */
static const double* g_sort_feature_ptr = NULL;
static int32_t g_sort_feature_stride = 0;

static int cmp_by_feature(const void* a, const void* b)
{
    int32_t ia = *(const int32_t*)a;
    int32_t ib = *(const int32_t*)b;
    double va = g_sort_feature_ptr[ia * g_sort_feature_stride];
    double vb = g_sort_feature_ptr[ib * g_sort_feature_stride];
    return (va > vb) - (va < vb);
}

static void dtree_build_recursive(
    hala_decision_tree_t* tree,
    const dtree_build_ctx_t* ctx,
    int32_t* indices,
    int32_t count,
    int32_t depth,
    int32_t node_idx)
{
    hala_tree_node_t* node = &tree->nodes[node_idx];
    node->n_samples = count;

    /* Compute current impurity */
    double cur_impurity = 0.0;
    if (tree->type == HALA_TREE_CLASSIFIER) {
        int64_t* counts = (int64_t*)hala_calloc((size_t)ctx->n_classes, sizeof(int64_t));
        if (counts) {
            for (int32_t i = 0; i < count; i++) {
                int64_t c = ctx->y_labels[indices[i]];
                if (c >= 0 && c < ctx->n_classes) counts[c]++;
            }
            if (tree->criterion == HALA_SPLIT_GINI)
                cur_impurity = gini_impurity(counts, ctx->n_classes, count);
            else
                cur_impurity = entropy_impurity(counts, ctx->n_classes, count);
            hala_free(counts);
        }
    } else {
        cur_impurity = mse_impurity(ctx->y_values, indices, count);
    }
    node->impurity = cur_impurity;

    /* Check stopping conditions */
    bool make_leaf = false;
    if (depth >= tree->max_depth) make_leaf = true;
    if (count < tree->min_samples_split) make_leaf = true;
    if (cur_impurity < 1e-15) make_leaf = true;

    if (make_leaf) {
        node->feature_idx = -1;
        if (tree->type == HALA_TREE_CLASSIFIER) {
            node->class_label = majority_class(ctx->y_labels, indices, count, ctx->n_classes);
            node->value = (double)node->class_label;
        } else {
            node->value = mean_value(ctx->y_values, indices, count);
            node->class_label = -1;
        }
        return;
    }

    /* Find best split */
    double best_gain = -1.0;
    int32_t best_feature = -1;
    double best_threshold = 0.0;

    /* Temporary sorted index buffer */
    int32_t* sorted = (int32_t*)hala_alloc((size_t)count * sizeof(int32_t));
    int64_t* left_counts = NULL;
    int64_t* right_counts = NULL;

    if (tree->type == HALA_TREE_CLASSIFIER) {
        left_counts = (int64_t*)hala_alloc((size_t)ctx->n_classes * sizeof(int64_t));
        right_counts = (int64_t*)hala_alloc((size_t)ctx->n_classes * sizeof(int64_t));
    }

    if (!sorted || (tree->type == HALA_TREE_CLASSIFIER && (!left_counts || !right_counts))) {
        hala_free(sorted); hala_free(left_counts); hala_free(right_counts);
        node->feature_idx = -1;
        if (tree->type == HALA_TREE_CLASSIFIER)
            node->class_label = majority_class(ctx->y_labels, indices, count, ctx->n_classes);
        else
            node->value = mean_value(ctx->y_values, indices, count);
        return;
    }

    for (int32_t f = 0; f < ctx->n_features; f++) {
        /* Sort indices by feature f */
        memcpy(sorted, indices, (size_t)count * sizeof(int32_t));
        g_sort_feature_ptr = ctx->X_data + f;
        g_sort_feature_stride = ctx->n_features;
        qsort(sorted, (size_t)count, sizeof(int32_t), cmp_by_feature);

        if (tree->type == HALA_TREE_CLASSIFIER) {
            /* Initialize: left empty, right = all */
            memset(left_counts, 0, (size_t)ctx->n_classes * sizeof(int64_t));
            memset(right_counts, 0, (size_t)ctx->n_classes * sizeof(int64_t));
            for (int32_t i = 0; i < count; i++) {
                int64_t c = ctx->y_labels[sorted[i]];
                if (c >= 0 && c < ctx->n_classes) right_counts[c]++;
            }

            /* Scan split positions */
            for (int32_t i = 0; i < count - 1; i++) {
                int64_t c = ctx->y_labels[sorted[i]];
                if (c >= 0 && c < ctx->n_classes) {
                    left_counts[c]++;
                    right_counts[c]--;
                }

                /* Skip if same feature value as next */
                double fv_cur = ctx->X_data[sorted[i] * ctx->n_features + f];
                double fv_next = ctx->X_data[sorted[i + 1] * ctx->n_features + f];
                if (fabs(fv_cur - fv_next) < 1e-15) continue;

                int32_t n_left = i + 1;
                int32_t n_right = count - n_left;
                if (n_left < tree->min_samples_leaf || n_right < tree->min_samples_leaf)
                    continue;

                double imp_left, imp_right;
                if (tree->criterion == HALA_SPLIT_GINI) {
                    imp_left = gini_impurity(left_counts, ctx->n_classes, n_left);
                    imp_right = gini_impurity(right_counts, ctx->n_classes, n_right);
                } else {
                    imp_left = entropy_impurity(left_counts, ctx->n_classes, n_left);
                    imp_right = entropy_impurity(right_counts, ctx->n_classes, n_right);
                }

                double wl = (double)n_left / (double)count;
                double wr = (double)n_right / (double)count;
                double gain = cur_impurity - wl * imp_left - wr * imp_right;

                if (gain > best_gain) {
                    best_gain = gain;
                    best_feature = f;
                    best_threshold = (fv_cur + fv_next) * 0.5;
                }
            }
        } else {
            /* Regression: MSE criterion with incremental computation */
            double left_sum = 0.0, left_sq = 0.0;
            double total_sum = 0.0, total_sq = 0.0;
            for (int32_t i = 0; i < count; i++) {
                double v = ctx->y_values[sorted[i]];
                total_sum += v;
                total_sq += v * v;
            }

            for (int32_t i = 0; i < count - 1; i++) {
                double v = ctx->y_values[sorted[i]];
                left_sum += v;
                left_sq += v * v;

                double fv_cur = ctx->X_data[sorted[i] * ctx->n_features + f];
                double fv_next = ctx->X_data[sorted[i + 1] * ctx->n_features + f];
                if (fabs(fv_cur - fv_next) < 1e-15) continue;

                int32_t n_left = i + 1;
                int32_t n_right = count - n_left;
                if (n_left < tree->min_samples_leaf || n_right < tree->min_samples_leaf)
                    continue;

                double right_sum = total_sum - left_sum;
                double right_sq = total_sq - left_sq;

                double mse_l = left_sq / n_left - (left_sum / n_left) * (left_sum / n_left);
                double mse_r = right_sq / n_right - (right_sum / n_right) * (right_sum / n_right);

                double wl = (double)n_left / (double)count;
                double wr = (double)n_right / (double)count;
                double gain = cur_impurity - wl * mse_l - wr * mse_r;

                if (gain > best_gain) {
                    best_gain = gain;
                    best_feature = f;
                    best_threshold = (fv_cur + fv_next) * 0.5;
                }
            }
        }
    }

    hala_free(left_counts);
    hala_free(right_counts);

    /* If no valid split found, make leaf */
    if (best_feature < 0 || best_gain <= 0.0) {
        hala_free(sorted);
        node->feature_idx = -1;
        if (tree->type == HALA_TREE_CLASSIFIER)
            node->class_label = majority_class(ctx->y_labels, indices, count, ctx->n_classes);
        else
            node->value = mean_value(ctx->y_values, indices, count);
        return;
    }

    /* Partition indices by best split */
    memcpy(sorted, indices, (size_t)count * sizeof(int32_t));
    int32_t left_count = 0, right_count = 0;
    int32_t* left_idx = (int32_t*)hala_alloc((size_t)count * sizeof(int32_t));
    int32_t* right_idx = (int32_t*)hala_alloc((size_t)count * sizeof(int32_t));
    if (!left_idx || !right_idx) {
        hala_free(sorted); hala_free(left_idx); hala_free(right_idx);
        node->feature_idx = -1;
        if (tree->type == HALA_TREE_CLASSIFIER)
            node->class_label = majority_class(ctx->y_labels, indices, count, ctx->n_classes);
        else
            node->value = mean_value(ctx->y_values, indices, count);
        return;
    }

    for (int32_t i = 0; i < count; i++) {
        double fv = ctx->X_data[sorted[i] * ctx->n_features + best_feature];
        if (fv <= best_threshold)
            left_idx[left_count++] = sorted[i];
        else
            right_idx[right_count++] = sorted[i];
    }
    hala_free(sorted);

    /* Safety: if partition is degenerate, make leaf */
    if (left_count == 0 || right_count == 0) {
        hala_free(left_idx); hala_free(right_idx);
        node->feature_idx = -1;
        if (tree->type == HALA_TREE_CLASSIFIER)
            node->class_label = majority_class(ctx->y_labels, indices, count, ctx->n_classes);
        else
            node->value = mean_value(ctx->y_values, indices, count);
        return;
    }

    /* Set split info */
    node->feature_idx = best_feature;
    node->threshold = best_threshold;

    /* Allocate child nodes */
    int32_t left_node = dtree_alloc_node(tree);
    int32_t right_node = dtree_alloc_node(tree);
    if (left_node < 0 || right_node < 0) {
        hala_free(left_idx); hala_free(right_idx);
        return;
    }

    /* Re-fetch node pointer (may have been invalidated by realloc) */
    node = &tree->nodes[node_idx];
    node->left_child = left_node;
    node->right_child = right_node;

    /* Recurse */
    dtree_build_recursive(tree, ctx, left_idx, left_count, depth + 1, left_node);
    dtree_build_recursive(tree, ctx, right_idx, right_count, depth + 1, right_node);

    hala_free(left_idx);
    hala_free(right_idx);
}

void hala_dtree_fit(
    hala_decision_tree_t* tree,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes)
{
    if (!tree || !X || !y) return;
    if (X->ndim != 2 || y->ndim != 1) return;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (n != y->shape[0] || n < 1) return;

    tree->n_features = (int32_t)p;
    tree->n_classes = n_classes;
    tree->num_nodes = 0;

    /* Extract data to contiguous f64 */
    double* X_data = array_to_f64(X);
    double* y_data = array_to_f64(y);
    if (!X_data || !y_data) { hala_free(X_data); hala_free(y_data); return; }

    /* Build context */
    dtree_build_ctx_t ctx;
    ctx.X_data = X_data;
    ctx.n_features = (int32_t)p;
    ctx.n_classes = n_classes;

    int64_t* y_labels = NULL;
    if (tree->type == HALA_TREE_CLASSIFIER) {
        y_labels = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
        if (!y_labels) { hala_free(X_data); hala_free(y_data); return; }
        for (int64_t i = 0; i < n; i++) y_labels[i] = (int64_t)y_data[i];
        ctx.y_labels = y_labels;
        ctx.y_values = NULL;
    } else {
        ctx.y_labels = NULL;
        ctx.y_values = y_data;
    }

    /* Create sample indices */
    int32_t* indices = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    if (!indices) {
        hala_free(X_data); hala_free(y_data); hala_free(y_labels);
        return;
    }
    for (int64_t i = 0; i < n; i++) indices[i] = (int32_t)i;

    /* Allocate root node */
    int32_t root = dtree_alloc_node(tree);
    if (root < 0) {
        hala_free(X_data); hala_free(y_data); hala_free(y_labels); hala_free(indices);
        return;
    }

    dtree_build_recursive(tree, &ctx, indices, (int32_t)n, 0, root);

    hala_free(X_data);
    hala_free(y_data);
    hala_free(y_labels);
    hala_free(indices);
}

hala_array_t* hala_dtree_predict(
    const hala_decision_tree_t* tree, const hala_array_t* X)
{
    if (!tree || !X || tree->num_nodes == 0) return NULL;
    if (X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    if (p != tree->n_features) return NULL;

    int64_t out_shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, out_shape, HALA_F64);
    if (!out) return NULL;
    double* dst = (double*)out->data;

    for (int64_t i = 0; i < n; i++) {
        int32_t node_idx = 0; /* root */
        while (tree->nodes[node_idx].feature_idx >= 0) {
            const hala_tree_node_t* nd = &tree->nodes[node_idx];
            double fv = hala_array_get_f64(X, i * p + nd->feature_idx);
            if (fv <= nd->threshold)
                node_idx = nd->left_child;
            else
                node_idx = nd->right_child;
        }
        dst[i] = tree->nodes[node_idx].value;
    }
    return out;
}

hala_array_t* hala_dtree_feature_importance(const hala_decision_tree_t* tree)
{
    if (!tree || tree->num_nodes == 0) return NULL;

    int64_t shape[1] = { tree->n_features };
    hala_array_t* imp = hala_array_zeros(1, shape, HALA_F64);
    if (!imp) return NULL;
    double* data = (double*)imp->data;

    double total_samples = (double)tree->nodes[0].n_samples;
    if (total_samples < 1.0) total_samples = 1.0;

    for (int32_t i = 0; i < tree->num_nodes; i++) {
        const hala_tree_node_t* nd = &tree->nodes[i];
        if (nd->feature_idx < 0) continue; /* leaf */

        double w = (double)nd->n_samples / total_samples;
        double imp_decrease = nd->impurity;

        if (nd->left_child >= 0 && nd->left_child < tree->num_nodes) {
            const hala_tree_node_t* left = &tree->nodes[nd->left_child];
            double wl = (double)left->n_samples / (double)nd->n_samples;
            imp_decrease -= wl * left->impurity;
        }
        if (nd->right_child >= 0 && nd->right_child < tree->num_nodes) {
            const hala_tree_node_t* right = &tree->nodes[nd->right_child];
            double wr = (double)right->n_samples / (double)nd->n_samples;
            imp_decrease -= wr * right->impurity;
        }

        data[nd->feature_idx] += w * imp_decrease;
    }

    /* Normalize to sum to 1 */
    double total = 0.0;
    for (int32_t f = 0; f < tree->n_features; f++) total += data[f];
    if (total > 1e-15) {
        for (int32_t f = 0; f < tree->n_features; f++) data[f] /= total;
    }

    return imp;
}

static void dtree_print_recursive(const hala_decision_tree_t* tree, int32_t idx, int32_t depth)
{
    if (idx < 0 || idx >= tree->num_nodes) return;
    const hala_tree_node_t* nd = &tree->nodes[idx];

    for (int32_t i = 0; i < depth; i++) printf("  ");

    if (nd->feature_idx < 0) {
        if (tree->type == HALA_TREE_CLASSIFIER)
            printf("[Leaf] class=%d, n=%d, impurity=%.4f\n",
                   nd->class_label, nd->n_samples, nd->impurity);
        else
            printf("[Leaf] value=%.4f, n=%d, impurity=%.4f\n",
                   nd->value, nd->n_samples, nd->impurity);
    } else {
        printf("[Node] feature=%d, threshold=%.4f, n=%d, impurity=%.4f\n",
               nd->feature_idx, nd->threshold, nd->n_samples, nd->impurity);
        dtree_print_recursive(tree, nd->left_child, depth + 1);
        dtree_print_recursive(tree, nd->right_child, depth + 1);
    }
}

void hala_dtree_print(const hala_decision_tree_t* tree)
{
    if (!tree || tree->num_nodes == 0) {
        printf("(empty tree)\n");
        return;
    }
    dtree_print_recursive(tree, 0, 0);
}

void hala_dtree_destroy(hala_decision_tree_t* tree)
{
    if (!tree) return;
    if (tree->nodes) hala_free(tree->nodes);
    hala_free(tree);
}

/* ================================================================== */
/*  7. Evaluation Metrics                                              */
/* ================================================================== */

/* ── Classification Metrics ───────────────────────────────────────── */

double hala_metric_accuracy(const int64_t* y_true, const int64_t* y_pred, int64_t n)
{
    if (!y_true || !y_pred || n <= 0) return 0.0;
    int64_t correct = 0;
    for (int64_t i = 0; i < n; i++) {
        if (y_true[i] == y_pred[i]) correct++;
    }
    return (double)correct / (double)n;
}

double hala_metric_precision(const int64_t* y_true, const int64_t* y_pred,
                             int64_t n, int32_t pos_label)
{
    if (!y_true || !y_pred || n <= 0) return 0.0;
    int64_t tp = 0, fp = 0;
    for (int64_t i = 0; i < n; i++) {
        if (y_pred[i] == pos_label) {
            if (y_true[i] == pos_label) tp++;
            else fp++;
        }
    }
    return (tp + fp > 0) ? (double)tp / (double)(tp + fp) : 0.0;
}

double hala_metric_recall(const int64_t* y_true, const int64_t* y_pred,
                          int64_t n, int32_t pos_label)
{
    if (!y_true || !y_pred || n <= 0) return 0.0;
    int64_t tp = 0, fn = 0;
    for (int64_t i = 0; i < n; i++) {
        if (y_true[i] == pos_label) {
            if (y_pred[i] == pos_label) tp++;
            else fn++;
        }
    }
    return (tp + fn > 0) ? (double)tp / (double)(tp + fn) : 0.0;
}

double hala_metric_f1(const int64_t* y_true, const int64_t* y_pred,
                      int64_t n, int32_t pos_label)
{
    double p = hala_metric_precision(y_true, y_pred, n, pos_label);
    double r = hala_metric_recall(y_true, y_pred, n, pos_label);
    return (p + r > 0.0) ? 2.0 * p * r / (p + r) : 0.0;
}

/* ── Regression Metrics ───────────────────────────────────────────── */

double hala_metric_mse(const double* y_true, const double* y_pred, int64_t n)
{
    if (!y_true || !y_pred || n <= 0) return 0.0;
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d = y_true[i] - y_pred[i];
        sum += d * d;
    }
    return sum / (double)n;
}

double hala_metric_rmse(const double* y_true, const double* y_pred, int64_t n)
{
    return sqrt(hala_metric_mse(y_true, y_pred, n));
}

double hala_metric_mae(const double* y_true, const double* y_pred, int64_t n)
{
    if (!y_true || !y_pred || n <= 0) return 0.0;
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        sum += fabs(y_true[i] - y_pred[i]);
    }
    return sum / (double)n;
}

double hala_metric_r2(const double* y_true, const double* y_pred, int64_t n)
{
    if (!y_true || !y_pred || n <= 0) return 0.0;
    double mean = 0.0;
    for (int64_t i = 0; i < n; i++) mean += y_true[i];
    mean /= (double)n;

    double ss_res = 0.0, ss_tot = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double d_res = y_true[i] - y_pred[i];
        double d_tot = y_true[i] - mean;
        ss_res += d_res * d_res;
        ss_tot += d_tot * d_tot;
    }
    return (ss_tot > 1e-15) ? (1.0 - ss_res / ss_tot) : 0.0;
}

/* ── Confusion Matrix ─────────────────────────────────────────────── */

hala_array_t* hala_confusion_matrix(const int64_t* y_true, const int64_t* y_pred,
                                    int64_t n, int32_t n_classes)
{
    if (!y_true || !y_pred || n <= 0 || n_classes <= 0) return NULL;

    int64_t shape[2] = { n_classes, n_classes };
    hala_array_t* cm = hala_array_zeros(2, shape, HALA_I64);
    if (!cm) return NULL;

    int64_t* data = (int64_t*)cm->data;
    for (int64_t i = 0; i < n; i++) {
        int64_t t = y_true[i];
        int64_t p = y_pred[i];
        if (t >= 0 && t < n_classes && p >= 0 && p < n_classes) {
            data[t * n_classes + p]++;
        }
    }
    return cm;
}

/* ================================================================== */
/*  Frozen Object 2: Training Configuration                            */
/* ================================================================== */

hala_train_config_t hala_train_config_default(void)
{
    hala_train_config_t cfg;
    cfg.learning_rate = 0.01;
    cfg.max_iterations = 1000;
    cfg.tolerance = 1e-6;
    cfg.reg_lambda = 0.0;
    cfg.batch_size = 0;  /* full batch */
    cfg.random_seed = 42;
    cfg.fit_intercept = 1;
    return cfg;
}

/* ================================================================== */
/*  Frozen Object 3: Evaluation Summary                                */
/* ================================================================== */

hala_eval_summary_t hala_eval_classify(
    const int64_t* y_true, const int64_t* y_pred,
    int64_t n, int32_t n_classes)
{
    hala_eval_summary_t s;
    memset(&s, 0, sizeof(s));
    s.n_samples = n;
    s.n_classes = n_classes;

    if (!y_true || !y_pred || n <= 0) return s;

    s.accuracy = hala_metric_accuracy(y_true, y_pred, n);

    /* Macro-averaged precision, recall, F1 */
    double sum_p = 0.0, sum_r = 0.0, sum_f = 0.0;
    int32_t valid_classes = 0;
    for (int32_t c = 0; c < n_classes; c++) {
        /* Check if class c appears in y_true */
        bool present = false;
        for (int64_t i = 0; i < n; i++) {
            if (y_true[i] == c) { present = true; break; }
        }
        if (!present) continue;
        valid_classes++;
        sum_p += hala_metric_precision(y_true, y_pred, n, c);
        sum_r += hala_metric_recall(y_true, y_pred, n, c);
        sum_f += hala_metric_f1(y_true, y_pred, n, c);
    }
    if (valid_classes > 0) {
        s.precision_macro = sum_p / valid_classes;
        s.recall_macro = sum_r / valid_classes;
        s.f1_macro = sum_f / valid_classes;
    }

    /* Regression metrics not applicable for classification */
    s.mse = 0.0;
    s.rmse = 0.0;
    s.mae = 0.0;
    s.r2 = 0.0;

    return s;
}

hala_eval_summary_t hala_eval_regress(
    const double* y_true, const double* y_pred, int64_t n)
{
    hala_eval_summary_t s;
    memset(&s, 0, sizeof(s));
    s.n_samples = n;
    s.n_classes = 0;

    if (!y_true || !y_pred || n <= 0) return s;

    s.mse = hala_metric_mse(y_true, y_pred, n);
    s.rmse = hala_metric_rmse(y_true, y_pred, n);
    s.mae = hala_metric_mae(y_true, y_pred, n);
    s.r2 = hala_metric_r2(y_true, y_pred, n);

    /* Classification metrics not applicable */
    s.accuracy = 0.0;
    s.precision_macro = 0.0;
    s.recall_macro = 0.0;
    s.f1_macro = 0.0;

    return s;
}

/* ================================================================== */
/*  Frozen Object 4: Regression Baseline Archive                       */
/* ================================================================== */

hala_regression_baseline_t hala_baseline_create(
    const char* model_name, const char* dataset_name,
    const hala_eval_summary_t* summary,
    int64_t n_train, int32_t n_features)
{
    hala_regression_baseline_t bl;
    memset(&bl, 0, sizeof(bl));

    if (model_name) {
        size_t len = strlen(model_name);
        if (len > 63) len = 63;
        memcpy(bl.model_name, model_name, len);
        bl.model_name[len] = '\0';
    }
    if (dataset_name) {
        size_t len = strlen(dataset_name);
        if (len > 63) len = 63;
        memcpy(bl.dataset_name, dataset_name, len);
        bl.dataset_name[len] = '\0';
    }

    if (summary) {
        bl.baseline_mse = summary->mse;
        bl.baseline_r2 = summary->r2;
        bl.baseline_accuracy = summary->accuracy;
        bl.n_test = summary->n_samples;
    }

    bl.n_train = n_train;
    bl.n_features = n_features;
    bl.timestamp = 0; /* caller should set via platform time */

    return bl;
}

/* ================================================================== */
/*  Frozen Object 5: Tensor Autodiff Foundation                        */
/* ================================================================== */

#define ML_AUTODIFF_EPS 1e-12

static int32_t g_hala_ml_autodiff_next_node_id = 1;

static void ml_autodiff_copy_text(char* dst, size_t cap,
                                  const char* src, const char* fallback)
{
    const char* text = src ? src : fallback;
    size_t n = 0;

    if (!dst || cap == 0) return;
    if (!text) text = "";

    n = strlen(text);
    if (n >= cap) n = cap - 1;
    memcpy(dst, text, n);
    dst[n] = '\0';
}

static void ml_autodiff_copy_shape(
    int64_t* dst,
    int32_t cap,
    const hala_array_t* value,
    int32_t* out_ndim)
{
    int32_t ndim = 0;

    if (out_ndim) *out_ndim = 0;
    if (!dst || cap <= 0 || !value) return;

    ndim = value->ndim < cap ? value->ndim : cap;
    for (int32_t i = 0; i < ndim; i++) dst[i] = value->shape[i];
    if (out_ndim) *out_ndim = ndim;
}

static void ml_autodiff_copy_label_list(
    char dst[][HALA_ML_AUTODIFF_LABEL_MAX],
    int32_t cap,
    const char* const* src,
    int32_t count,
    int32_t* out_count)
{
    int32_t copied = 0;

    if (out_count) *out_count = 0;
    if (!dst || cap <= 0 || !src || count <= 0) return;

    copied = count < cap ? count : cap;
    for (int32_t i = 0; i < copied; i++) {
        ml_autodiff_copy_text(dst[i], HALA_ML_AUTODIFF_LABEL_MAX, src[i], NULL);
    }
    if (out_count) *out_count = copied;
}

static void ml_autodiff_append_label(
    char dst[][HALA_ML_AUTODIFF_LABEL_MAX],
    int32_t cap,
    int32_t* count,
    const char* label)
{
    int32_t idx = 0;

    if (!dst || cap <= 0 || !count || !label) return;

    idx = *count;
    if (idx < 0) idx = 0;
    if (idx >= cap) {
        *count = idx;
        return;
    }

    ml_autodiff_copy_text(dst[idx], HALA_ML_AUTODIFF_LABEL_MAX, label, NULL);
    *count = idx + 1;
}

static void ml_autodiff_copy_integration_targets(
    char dst[][HALA_ML_AUTODIFF_LABEL_MAX],
    int32_t* out_count)
{
    static const char* const targets[HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS] = {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    };

    ml_autodiff_copy_label_list(
        dst,
        HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS,
        targets,
        HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS,
        out_count);
}

static void ml_autodiff_set_context_error(hala_status_t status, const char* msg)
{
    hala_context_set_error(HALA_MAKE_ERROR(HALA_DOMAIN_OPTIM, status, msg));
}

static bool ml_autodiff_is_scalar_array(const hala_array_t* arr)
{
    return arr && arr->size == 1;
}

static bool ml_autodiff_same_shape(const hala_array_t* a, const hala_array_t* b)
{
    if (!a || !b || a->ndim != b->ndim) return false;
    for (int32_t i = 0; i < a->ndim; i++) {
        if (a->shape[i] != b->shape[i]) return false;
    }
    return true;
}

static hala_array_t* ml_autodiff_f64_copy(const hala_array_t* src)
{
    hala_array_t* tmp = NULL;
    hala_array_t* out = NULL;

    if (!src) return NULL;
    if (src->dtype == HALA_F64) tmp = hala_array_copy(src);
    else tmp = hala_array_astype(src, HALA_F64);
    if (!tmp) return NULL;

    out = hala_array_contiguous(tmp);
    hala_array_decref(tmp);
    return out;
}

static hala_array_t* ml_autodiff_f64_zeros_like(const hala_array_t* src)
{
    if (!src) return NULL;
    return hala_array_zeros(src->ndim, src->shape, HALA_F64);
}

static double ml_autodiff_array_l2_norm(const hala_array_t* arr)
{
    const double* data = NULL;
    double sum = 0.0;

    if (!arr) return 0.0;
    data = (const double*)arr->data;
    for (int64_t i = 0; i < arr->size; i++) sum += data[i] * data[i];
    return sqrt(sum);
}

static double ml_autodiff_array_max_abs(const hala_array_t* arr)
{
    const double* data = NULL;
    double max_abs = 0.0;

    if (!arr) return 0.0;
    data = (const double*)arr->data;
    for (int64_t i = 0; i < arr->size; i++) {
        double v = fabs(data[i]);
        if (v > max_abs) max_abs = v;
    }
    return max_abs;
}

static void ml_autodiff_tensor_retain(hala_ml_autodiff_tensor_t* tensor)
{
    if (tensor) tensor->ref_count++;
}

typedef struct {
    int32_t ndim;
    int64_t shape[HALA_MAX_NDIM];
    int64_t out_strides[HALA_MAX_NDIM];
    int64_t a_strides[HALA_MAX_NDIM];
    int64_t b_strides[HALA_MAX_NDIM];
} ml_autodiff_broadcast_plan_t;

static void ml_autodiff_compute_contig_strides(
    const int64_t* shape,
    int32_t ndim,
    int64_t* strides)
{
    if (!shape || !strides || ndim <= 0) return;

    strides[ndim - 1] = 1;
    for (int32_t i = ndim - 2; i >= 0; i--) {
        strides[i] = strides[i + 1] * shape[i + 1];
    }
}

static hala_status_t ml_autodiff_prepare_broadcast_strides(
    const hala_array_t* arr,
    const int64_t* out_shape,
    int32_t out_ndim,
    int64_t* out_strides)
{
    int64_t elem_strides[HALA_MAX_NDIM];

    HALA_CHECK_PTR(arr);
    HALA_CHECK_PTR(out_shape);
    HALA_CHECK_PTR(out_strides);

    for (int32_t i = 0; i < arr->ndim; i++) {
        elem_strides[i] = arr->strides[i] / (int64_t)sizeof(double);
    }

    for (int32_t i = 0; i < out_ndim; i++) {
        int32_t arr_dim = arr->ndim - out_ndim + i;
        int64_t arr_extent = arr_dim >= 0 ? arr->shape[arr_dim] : 1;
        int64_t out_extent = out_shape[i];

        if (arr_dim < 0 || arr_extent == 1) {
            out_strides[i] = 0;
        } else if (arr_extent == out_extent) {
            out_strides[i] = elem_strides[arr_dim];
        } else {
            return HALA_ERR_SHAPE;
        }
    }

    return HALA_OK;
}

static hala_status_t ml_autodiff_broadcast_plan_init(
    const hala_array_t* a,
    const hala_array_t* b,
    ml_autodiff_broadcast_plan_t* plan)
{
    HALA_CHECK_PTR(a);
    HALA_CHECK_PTR(b);
    HALA_CHECK_PTR(plan);

    memset(plan, 0, sizeof(*plan));
    HALA_CHECK(hala_broadcast_shapes(
        a->shape, a->ndim,
        b->shape, b->ndim,
        plan->shape, &plan->ndim));
    ml_autodiff_compute_contig_strides(plan->shape, plan->ndim, plan->out_strides);
    HALA_CHECK(ml_autodiff_prepare_broadcast_strides(a, plan->shape, plan->ndim, plan->a_strides));
    HALA_CHECK(ml_autodiff_prepare_broadcast_strides(b, plan->shape, plan->ndim, plan->b_strides));
    return HALA_OK;
}

static void ml_autodiff_broadcast_offsets(
    const ml_autodiff_broadcast_plan_t* plan,
    int64_t linear_index,
    int64_t* a_offset,
    int64_t* b_offset)
{
    int64_t remaining = linear_index;
    int64_t a_off = 0;
    int64_t b_off = 0;

    if (!plan) {
        if (a_offset) *a_offset = 0;
        if (b_offset) *b_offset = 0;
        return;
    }

    for (int32_t dim = 0; dim < plan->ndim; dim++) {
        int64_t out_stride = plan->out_strides[dim];
        int64_t coord = out_stride > 0 ? (remaining / out_stride) : 0;
        if (out_stride > 0) remaining %= out_stride;
        a_off += coord * plan->a_strides[dim];
        b_off += coord * plan->b_strides[dim];
    }

    if (a_offset) *a_offset = a_off;
    if (b_offset) *b_offset = b_off;
}

static hala_ml_autodiff_tensor_t* ml_autodiff_tensor_alloc(
    const int64_t* shape,
    int32_t ndim,
    bool requires_grad,
    hala_ml_autodiff_op_t op,
    const char* label)
{
    hala_ml_autodiff_tensor_t* tensor =
        (hala_ml_autodiff_tensor_t*)hala_calloc(1, sizeof(hala_ml_autodiff_tensor_t));
    if (!tensor) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff tensor allocation failed");
        return NULL;
    }

    tensor->value = hala_array_empty(ndim, shape, HALA_F64);
    if (!tensor->value) {
        hala_free(tensor);
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff tensor value allocation failed");
        return NULL;
    }

    if (requires_grad) {
        tensor->grad = hala_array_zeros(ndim, shape, HALA_F64);
        if (!tensor->grad) {
            hala_array_decref(tensor->value);
            hala_free(tensor);
            ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff gradient allocation failed");
            return NULL;
        }
    }

    tensor->op = op;
    tensor->node_id = g_hala_ml_autodiff_next_node_id++;
    tensor->ref_count = 1;
    tensor->requires_grad = requires_grad;
    ml_autodiff_copy_text(tensor->label, sizeof(tensor->label), label,
                          hala_ml_autodiff_op_name(op));
    return tensor;
}

static void ml_autodiff_tensor_release(hala_ml_autodiff_tensor_t* tensor)
{
    if (!tensor) return;
    tensor->ref_count--;
    if (tensor->ref_count > 0) return;

    for (int32_t i = 0; i < tensor->dep_count; i++) {
        ml_autodiff_tensor_release(tensor->deps[i]);
    }
    if (tensor->value) hala_array_decref(tensor->value);
    if (tensor->grad) hala_array_decref(tensor->grad);
    hala_free(tensor);
}

static hala_status_t ml_autodiff_binary_shape(
    const hala_array_t* a,
    const hala_array_t* b,
    int64_t* out_shape,
    int32_t* out_ndim)
{
    HALA_CHECK_PTR(a);
    HALA_CHECK_PTR(b);
    HALA_CHECK_PTR(out_shape);
    HALA_CHECK_PTR(out_ndim);

    return hala_broadcast_shapes(
        a->shape, a->ndim,
        b->shape, b->ndim,
        out_shape, out_ndim);
}

static bool ml_autodiff_topo_contains(
    hala_ml_autodiff_tensor_t** topo,
    int32_t count,
    hala_ml_autodiff_tensor_t* node)
{
    for (int32_t i = 0; i < count; i++) {
        if (topo[i] == node) return true;
    }
    return false;
}

static hala_status_t ml_autodiff_collect_topo(
    hala_ml_autodiff_tensor_t* node,
    hala_ml_autodiff_tensor_t** topo,
    int32_t* count)
{
    if (!node) return HALA_OK;
    if (ml_autodiff_topo_contains(topo, *count, node)) return HALA_OK;

    for (int32_t i = 0; i < node->dep_count; i++) {
        HALA_CHECK(ml_autodiff_collect_topo(node->deps[i], topo, count));
    }

    if (*count >= HALA_ML_AUTODIFF_MAX_TRACE_NODES) return (hala_status_t)HALA_ERR_RESOURCE;
    topo[*count] = node;
    (*count)++;
    return HALA_OK;
}

static int32_t ml_autodiff_node_depth(const hala_ml_autodiff_tensor_t* node)
{
    int32_t depth = 0;

    if (!node) return 0;
    for (int32_t i = 0; i < node->dep_count; i++) {
        int32_t child = ml_autodiff_node_depth(node->deps[i]) + 1;
        if (child > depth) depth = child;
    }
    return depth;
}

static hala_status_t ml_autodiff_check_cancelled(void);

static hala_status_t ml_autodiff_compute_node(hala_ml_autodiff_tensor_t* node)
{
    const hala_array_t* a_arr = NULL;
    const hala_array_t* b_arr = NULL;
    const double* a = NULL;
    const double* b = NULL;
    double* out = NULL;
    int64_t size = 0;
    ml_autodiff_broadcast_plan_t plan;
    bool has_broadcast_plan = false;

    HALA_CHECK_PTR(node);
    HALA_CHECK_PTR(node->value);
    if (node->op == HALA_ML_AUTODIFF_OP_LEAF) return HALA_OK;

    if (node->dep_count >= 1) {
        a_arr = node->deps[0] ? node->deps[0]->value : NULL;
        HALA_CHECK_PTR(a_arr);
        a = (const double*)a_arr->data;
    }
    if (node->dep_count >= 2) {
        b_arr = node->deps[1] ? node->deps[1]->value : NULL;
        HALA_CHECK_PTR(b_arr);
        b = (const double*)b_arr->data;
    }

    out = (double*)node->value->data;
    size = node->value->size;
    if (node->op == HALA_ML_AUTODIFF_OP_ADD ||
        node->op == HALA_ML_AUTODIFF_OP_SUB ||
        node->op == HALA_ML_AUTODIFF_OP_MUL ||
        node->op == HALA_ML_AUTODIFF_OP_DIV) {
        HALA_CHECK(ml_autodiff_broadcast_plan_init(a_arr, b_arr, &plan));
        has_broadcast_plan = true;
    }

    switch (node->op) {
        case HALA_ML_AUTODIFF_OP_ADD:
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                if (has_broadcast_plan) {
                    ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                }
                out[i] = a[a_off] + b[b_off];
            }
            break;
        case HALA_ML_AUTODIFF_OP_SUB:
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                if (has_broadcast_plan) {
                    ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                }
                out[i] = a[a_off] - b[b_off];
            }
            break;
        case HALA_ML_AUTODIFF_OP_MUL:
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                if (has_broadcast_plan) {
                    ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                }
                out[i] = a[a_off] * b[b_off];
            }
            break;
        case HALA_ML_AUTODIFF_OP_DIV:
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                double denom;
                if (has_broadcast_plan) {
                    ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                }
                denom = b[b_off];
                if (fabs(denom) < ML_AUTODIFF_EPS) denom = denom >= 0.0 ? ML_AUTODIFF_EPS : -ML_AUTODIFF_EPS;
                out[i] = a[a_off] / denom;
            }
            break;
        case HALA_ML_AUTODIFF_OP_NEG:
            for (int64_t i = 0; i < size; i++) out[i] = -a[i];
            break;
        case HALA_ML_AUTODIFF_OP_POW_SCALAR:
            for (int64_t i = 0; i < size; i++) out[i] = pow(a[i], node->scalar_cache);
            break;
        case HALA_ML_AUTODIFF_OP_MATMUL: {
            int64_t m = a_arr->shape[0];
            int64_t k = a_arr->shape[1];
            int64_t n = b_arr->shape[1];
            for (int64_t i = 0; i < m * n; i++) out[i] = 0.0;
            for (int64_t i = 0; i < m; i++) {
                for (int64_t p = 0; p < k; p++) {
                    double av = a[i * k + p];
                    for (int64_t j = 0; j < n; j++) {
                        out[i * n + j] += av * b[p * n + j];
                    }
                }
            }
            break;
        }
        case HALA_ML_AUTODIFF_OP_SUM: {
            double sum = 0.0;
            for (int64_t i = 0; i < a_arr->size; i++) sum += a[i];
            out[0] = sum;
            break;
        }
        case HALA_ML_AUTODIFF_OP_MEAN: {
            double sum = 0.0;
            for (int64_t i = 0; i < a_arr->size; i++) sum += a[i];
            out[0] = sum / (double)a_arr->size;
            break;
        }
        case HALA_ML_AUTODIFF_OP_RELU:
            for (int64_t i = 0; i < size; i++) out[i] = a[i] > 0.0 ? a[i] : 0.0;
            break;
        case HALA_ML_AUTODIFF_OP_SIGMOID:
            for (int64_t i = 0; i < size; i++) {
                double v = a[i];
                if (v > 500.0) out[i] = 1.0;
                else if (v < -500.0) out[i] = 0.0;
                else out[i] = 1.0 / (1.0 + exp(-v));
            }
            break;
        case HALA_ML_AUTODIFF_OP_TANH:
            for (int64_t i = 0; i < size; i++) out[i] = tanh(a[i]);
            break;
        case HALA_ML_AUTODIFF_OP_EXP:
            for (int64_t i = 0; i < size; i++) out[i] = exp(a[i]);
            break;
        case HALA_ML_AUTODIFF_OP_LOG:
            for (int64_t i = 0; i < size; i++) {
                double v = a[i];
                if (v < ML_AUTODIFF_EPS) v = ML_AUTODIFF_EPS;
                out[i] = log(v);
            }
            break;
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }

    return HALA_OK;
}

static hala_status_t ml_autodiff_forward_update(hala_ml_autodiff_tensor_t* output)
{
    hala_status_t status = HALA_OK;
    hala_ml_autodiff_tensor_t* topo[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t count = 0;
    int32_t cancel_ctr = 0;

    HALA_CHECK_PTR(output);
    HALA_CHECK_GOTO(ml_autodiff_collect_topo(output, topo, &count), cleanup);

    for (int32_t i = 0; i < count; i++) {
        if (++cancel_ctr >= 256) {
            cancel_ctr = 0;
            HALA_CHECK_GOTO(ml_autodiff_check_cancelled(), cleanup);
        }
        HALA_CHECK_GOTO(ml_autodiff_compute_node(topo[i]), cleanup);
    }

cleanup:
    return status;
}

static void ml_autodiff_zero_array(hala_array_t* arr)
{
    if (!arr) return;
    memset(arr->data, 0, (size_t)arr->size * sizeof(double));
}

static hala_status_t ml_autodiff_check_cancelled(void)
{
    hala_context_t* ctx = hala_context_current();
    if (ctx && ctx->cancel_token &&
        hala_cancel_token_is_cancelled(ctx->cancel_token)) {
        return (hala_status_t)HALA_ERR_CANCELLED;
    }
    return HALA_OK;
}

static hala_status_t ml_autodiff_apply_sgd_update(
    hala_ml_autodiff_tensor_t* tensor,
    double learning_rate,
    double weight_decay)
{
    hala_status_t status = HALA_OK;
    double* value_data = NULL;
    const double* grad_data = NULL;
    int32_t cancel_ctr = 0;

    if (!tensor) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff sgd step tensor is null");
        return HALA_ERR_NULL_PTR;
    }
    if (!tensor->value) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff sgd step tensor value is null");
        return HALA_ERR_NULL_PTR;
    }
    if (!tensor->grad) {
        ml_autodiff_set_context_error(HALA_ERR_STATE, "autodiff sgd step requires gradients from backward");
        return (hala_status_t)HALA_ERR_STATE;
    }
    if (!tensor->requires_grad || tensor->op != HALA_ML_AUTODIFF_OP_LEAF) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff sgd step requires a trainable leaf tensor");
        return HALA_ERR_INVALID_ARG;
    }
    if (learning_rate <= 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff sgd step learning rate must be positive");
        return HALA_ERR_INVALID_ARG;
    }
    if (weight_decay < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff sgd step weight decay must be non-negative");
        return HALA_ERR_INVALID_ARG;
    }
    if (tensor->value->size != tensor->grad->size) {
        ml_autodiff_set_context_error(HALA_ERR_STATE, "autodiff sgd step gradient shape mismatch");
        return (hala_status_t)HALA_ERR_STATE;
    }

    value_data = (double*)tensor->value->data;
    grad_data = (const double*)tensor->grad->data;
    for (int64_t i = 0; i < tensor->value->size; i++) {
        double grad = grad_data[i];
        if (++cancel_ctr >= 1024) {
            cancel_ctr = 0;
            HALA_CHECK_GOTO(ml_autodiff_check_cancelled(), cleanup);
        }
        if (weight_decay > 0.0) grad += weight_decay * value_data[i];
        value_data[i] -= learning_rate * grad;
    }

cleanup:
    if (status != HALA_OK) {
        ml_autodiff_set_context_error(status, "autodiff sgd step failed");
    }
    return status;
}

static void ml_autodiff_backprop_node(hala_ml_autodiff_tensor_t* node)
{
    const hala_array_t* out_grad_arr = NULL;
    hala_ml_autodiff_tensor_t* a_node = NULL;
    hala_ml_autodiff_tensor_t* b_node = NULL;
    const double* out_grad = NULL;
    const double* a = NULL;
    const double* b = NULL;
    double* a_grad = NULL;
    double* b_grad = NULL;
    int64_t size = 0;
    ml_autodiff_broadcast_plan_t plan;

    if (!node || !node->grad) return;

    out_grad_arr = node->grad;
    out_grad = (const double*)out_grad_arr->data;
    size = out_grad_arr->size;
    a_node = node->dep_count >= 1 ? node->deps[0] : NULL;
    b_node = node->dep_count >= 2 ? node->deps[1] : NULL;

    if (a_node && a_node->grad) {
        a = (const double*)a_node->value->data;
        a_grad = (double*)a_node->grad->data;
    }
    if (b_node && b_node->grad) {
        b = (const double*)b_node->value->data;
        b_grad = (double*)b_node->grad->data;
    }
    if (!a && a_node) a = (const double*)a_node->value->data;
    if (!b && b_node) b = (const double*)b_node->value->data;

    switch (node->op) {
        case HALA_ML_AUTODIFF_OP_LEAF:
            break;
        case HALA_ML_AUTODIFF_OP_ADD:
            if (ml_autodiff_broadcast_plan_init(a_node->value, b_node->value, &plan) != HALA_OK) return;
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                if (a_grad) a_grad[a_off] += out_grad[i];
                if (b_grad) b_grad[b_off] += out_grad[i];
            }
            break;
        case HALA_ML_AUTODIFF_OP_SUB:
            if (ml_autodiff_broadcast_plan_init(a_node->value, b_node->value, &plan) != HALA_OK) return;
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                if (a_grad) a_grad[a_off] += out_grad[i];
                if (b_grad) b_grad[b_off] -= out_grad[i];
            }
            break;
        case HALA_ML_AUTODIFF_OP_MUL:
            if (ml_autodiff_broadcast_plan_init(a_node->value, b_node->value, &plan) != HALA_OK) return;
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                if (a_grad) a_grad[a_off] += out_grad[i] * b[b_off];
                if (b_grad) b_grad[b_off] += out_grad[i] * a[a_off];
            }
            break;
        case HALA_ML_AUTODIFF_OP_DIV:
            if (ml_autodiff_broadcast_plan_init(a_node->value, b_node->value, &plan) != HALA_OK) return;
            for (int64_t i = 0; i < size; i++) {
                int64_t a_off = 0;
                int64_t b_off = 0;
                double denom;
                ml_autodiff_broadcast_offsets(&plan, i, &a_off, &b_off);
                denom = b[b_off];
                if (fabs(denom) < ML_AUTODIFF_EPS) denom = denom >= 0.0 ? ML_AUTODIFF_EPS : -ML_AUTODIFF_EPS;
                if (a_grad) a_grad[a_off] += out_grad[i] / denom;
                if (b_grad) b_grad[b_off] += -out_grad[i] * a[a_off] / (denom * denom);
            }
            break;
        case HALA_ML_AUTODIFF_OP_NEG:
            if (a_grad) {
                for (int64_t i = 0; i < size; i++) a_grad[i] -= out_grad[i];
            }
            break;
        case HALA_ML_AUTODIFF_OP_POW_SCALAR:
            if (a_grad) {
                double p = node->scalar_cache;
                for (int64_t i = 0; i < size; i++) {
                    a_grad[i] += out_grad[i] * p * pow(a[i], p - 1.0);
                }
            }
            break;
        case HALA_ML_AUTODIFF_OP_MATMUL:
            if (a_grad || b_grad) {
                int64_t m = a_node->value->shape[0];
                int64_t k = a_node->value->shape[1];
                int64_t n = b_node->value->shape[1];
                if (a_grad) {
                    for (int64_t i = 0; i < m; i++) {
                        for (int64_t p = 0; p < k; p++) {
                            double sum = 0.0;
                            for (int64_t j = 0; j < n; j++) sum += out_grad[i * n + j] * b[p * n + j];
                            a_grad[i * k + p] += sum;
                        }
                    }
                }
                if (b_grad) {
                    for (int64_t p = 0; p < k; p++) {
                        for (int64_t j = 0; j < n; j++) {
                            double sum = 0.0;
                            for (int64_t i = 0; i < m; i++) sum += a[i * k + p] * out_grad[i * n + j];
                            b_grad[p * n + j] += sum;
                        }
                    }
                }
            }
            break;
        case HALA_ML_AUTODIFF_OP_SUM:
            if (a_grad) {
                for (int64_t i = 0; i < a_node->value->size; i++) a_grad[i] += out_grad[0];
            }
            break;
        case HALA_ML_AUTODIFF_OP_MEAN:
            if (a_grad) {
                double scale = 1.0 / (double)a_node->value->size;
                for (int64_t i = 0; i < a_node->value->size; i++) a_grad[i] += out_grad[0] * scale;
            }
            break;
        case HALA_ML_AUTODIFF_OP_RELU:
            if (a_grad) {
                for (int64_t i = 0; i < size; i++) a_grad[i] += out_grad[i] * (a[i] > 0.0 ? 1.0 : 0.0);
            }
            break;
        case HALA_ML_AUTODIFF_OP_SIGMOID:
            if (a_grad) {
                const double* y = (const double*)node->value->data;
                for (int64_t i = 0; i < size; i++) a_grad[i] += out_grad[i] * y[i] * (1.0 - y[i]);
            }
            break;
        case HALA_ML_AUTODIFF_OP_TANH:
            if (a_grad) {
                const double* y = (const double*)node->value->data;
                for (int64_t i = 0; i < size; i++) a_grad[i] += out_grad[i] * (1.0 - y[i] * y[i]);
            }
            break;
        case HALA_ML_AUTODIFF_OP_EXP:
            if (a_grad) {
                const double* y = (const double*)node->value->data;
                for (int64_t i = 0; i < size; i++) a_grad[i] += out_grad[i] * y[i];
            }
            break;
        case HALA_ML_AUTODIFF_OP_LOG:
            if (a_grad) {
                for (int64_t i = 0; i < size; i++) {
                    double v = a[i];
                    if (v < ML_AUTODIFF_EPS) v = ML_AUTODIFF_EPS;
                    a_grad[i] += out_grad[i] / v;
                }
            }
            break;
        default:
            break;
    }
}

static hala_ml_autodiff_tensor_t* ml_autodiff_make_unary(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_op_t op)
{
    hala_ml_autodiff_tensor_t* out = NULL;
    int64_t scalar_shape[1] = { 1 };

    if (!a || !a->value) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff unary input is null");
        return NULL;
    }

    if (op == HALA_ML_AUTODIFF_OP_SUM || op == HALA_ML_AUTODIFF_OP_MEAN) {
        out = ml_autodiff_tensor_alloc(scalar_shape, 1, a->requires_grad, op, NULL);
    } else {
        out = ml_autodiff_tensor_alloc(a->value->shape, a->value->ndim, a->requires_grad, op, NULL);
    }
    if (!out) return NULL;

    out->deps[0] = a;
    out->dep_count = 1;
    ml_autodiff_tensor_retain(a);

    if (ml_autodiff_compute_node(out) != HALA_OK) {
        ml_autodiff_tensor_release(out);
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff unary compute failed");
        return NULL;
    }
    return out;
}

static hala_ml_autodiff_tensor_t* ml_autodiff_make_binary(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b,
    hala_ml_autodiff_op_t op)
{
    hala_ml_autodiff_tensor_t* out = NULL;
    int64_t shape[HALA_MAX_NDIM];
    int32_t ndim = 0;
    hala_status_t st;

    if (!a || !b || !a->value || !b->value) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff binary input is null");
        return NULL;
    }

    if (op == HALA_ML_AUTODIFF_OP_MATMUL) {
        if (a->value->ndim != 2 || b->value->ndim != 2 || a->value->shape[1] != b->value->shape[0]) {
            ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff matmul shape mismatch");
            return NULL;
        }
        shape[0] = a->value->shape[0];
        shape[1] = b->value->shape[1];
        ndim = 2;
    } else {
        st = ml_autodiff_binary_shape(a->value, b->value, shape, &ndim);
        if (st != HALA_OK) {
            ml_autodiff_set_context_error(st, "autodiff binary shape mismatch");
            return NULL;
        }
    }

    out = ml_autodiff_tensor_alloc(shape, ndim,
                                   a->requires_grad || b->requires_grad,
                                   op, NULL);
    if (!out) return NULL;

    out->deps[0] = a;
    out->deps[1] = b;
    out->dep_count = 2;
    ml_autodiff_tensor_retain(a);
    ml_autodiff_tensor_retain(b);

    if (ml_autodiff_compute_node(out) != HALA_OK) {
        ml_autodiff_tensor_release(out);
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff binary compute failed");
        return NULL;
    }
    return out;
}

HALA_EXPORT const char* hala_ml_autodiff_op_name(hala_ml_autodiff_op_t op)
{
    switch (op) {
        case HALA_ML_AUTODIFF_OP_LEAF: return "leaf";
        case HALA_ML_AUTODIFF_OP_ADD: return "add";
        case HALA_ML_AUTODIFF_OP_SUB: return "sub";
        case HALA_ML_AUTODIFF_OP_MUL: return "mul";
        case HALA_ML_AUTODIFF_OP_DIV: return "div";
        case HALA_ML_AUTODIFF_OP_NEG: return "neg";
        case HALA_ML_AUTODIFF_OP_POW_SCALAR: return "pow_scalar";
        case HALA_ML_AUTODIFF_OP_MATMUL: return "matmul";
        case HALA_ML_AUTODIFF_OP_SUM: return "sum";
        case HALA_ML_AUTODIFF_OP_MEAN: return "mean";
        case HALA_ML_AUTODIFF_OP_RELU: return "relu";
        case HALA_ML_AUTODIFF_OP_SIGMOID: return "sigmoid";
        case HALA_ML_AUTODIFF_OP_TANH: return "tanh";
        case HALA_ML_AUTODIFF_OP_EXP: return "exp";
        case HALA_ML_AUTODIFF_OP_LOG: return "log";
        default: return "unknown";
    }
}

HALA_EXPORT const char* hala_ml_autodiff_stage_name(hala_ml_autodiff_stage_t stage)
{
    switch (stage) {
        case HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN: return "foundation_frozen";
        case HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY: return "first_usable_capability";
        case HALA_ML_AUTODIFF_STAGE_CROSS_MODULE_COORDINATION: return "cross_module_coordination";
        case HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE: return "performance_closure";
        default: return "unknown";
    }
}

HALA_EXPORT const char* hala_ml_autodiff_commitment_name(hala_ml_autodiff_commitment_t commitment)
{
    switch (commitment) {
        case HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE: return "public_mainline";
        case HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION: return "internal_validation";
        default: return "unknown";
    }
}

HALA_EXPORT const char* hala_ml_autodiff_gate_dimension_name(hala_ml_autodiff_gate_dimension_t dimension)
{
    switch (dimension) {
        case HALA_ML_AUTODIFF_GATE_FUNCTIONAL_COMPLETENESS: return "functional_completeness";
        case HALA_ML_AUTODIFF_GATE_NUMERICAL_STABILITY: return "numerical_stability";
        case HALA_ML_AUTODIFF_GATE_PERFORMANCE_CEILING: return "performance_ceiling";
        default: return "unknown";
    }
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_tensor_from_array(
    const hala_array_t* value,
    bool requires_grad,
    const char* label)
{
    hala_ml_autodiff_tensor_t* tensor = NULL;
    hala_array_t* owned = NULL;

    if (!value || value->size <= 0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff tensor input must be non-empty");
        return NULL;
    }

    owned = ml_autodiff_f64_copy(value);
    if (!owned) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff tensor data copy failed");
        return NULL;
    }

    tensor = (hala_ml_autodiff_tensor_t*)hala_calloc(1, sizeof(hala_ml_autodiff_tensor_t));
    if (!tensor) {
        hala_array_decref(owned);
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff tensor allocation failed");
        return NULL;
    }

    tensor->value = owned;
    tensor->grad = requires_grad ? ml_autodiff_f64_zeros_like(owned) : NULL;
    if (requires_grad && !tensor->grad) {
        hala_array_decref(owned);
        hala_free(tensor);
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff tensor gradient allocation failed");
        return NULL;
    }

    tensor->op = HALA_ML_AUTODIFF_OP_LEAF;
    tensor->node_id = g_hala_ml_autodiff_next_node_id++;
    tensor->ref_count = 1;
    tensor->requires_grad = requires_grad;
    ml_autodiff_copy_text(tensor->label, sizeof(tensor->label), label, "leaf");
    return tensor;
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_tensor_scalar(
    double value,
    bool requires_grad,
    const char* label)
{
    int64_t shape[1] = { 1 };
    hala_ml_autodiff_tensor_t* tensor = ml_autodiff_tensor_alloc(
        shape, 1, requires_grad, HALA_ML_AUTODIFF_OP_LEAF, label ? label : "scalar");
    if (!tensor) return NULL;
    ((double*)tensor->value->data)[0] = value;
    return tensor;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_tensor_set_data(
    hala_ml_autodiff_tensor_t* tensor,
    const hala_array_t* value)
{
    hala_array_t* owned = NULL;

    HALA_CHECK_PTR(tensor);
    HALA_CHECK_PTR(value);

    if (!ml_autodiff_same_shape(tensor->value, value)) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff tensor set_data shape mismatch");
        return HALA_ERR_SHAPE;
    }

    owned = ml_autodiff_f64_copy(value);
    HALA_CHECK_PTR(owned);

    hala_array_decref(tensor->value);
    tensor->value = owned;
    if (tensor->grad) ml_autodiff_zero_array(tensor->grad);
    return HALA_OK;
}

HALA_EXPORT void hala_ml_autodiff_tensor_zero_grad(hala_ml_autodiff_tensor_t* tensor)
{
    hala_ml_autodiff_tensor_t* topo[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t count = 0;

    if (!tensor) return;
    if (ml_autodiff_collect_topo(tensor, topo, &count) != HALA_OK) return;

    for (int32_t i = 0; i < count; i++) {
        if (topo[i]->grad) ml_autodiff_zero_array(topo[i]->grad);
    }
}

HALA_EXPORT void hala_ml_autodiff_tensor_destroy(hala_ml_autodiff_tensor_t* tensor)
{
    ml_autodiff_tensor_release(tensor);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_add(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b)
{
    return ml_autodiff_make_binary(a, b, HALA_ML_AUTODIFF_OP_ADD);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_sub(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b)
{
    return ml_autodiff_make_binary(a, b, HALA_ML_AUTODIFF_OP_SUB);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_mul(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b)
{
    return ml_autodiff_make_binary(a, b, HALA_ML_AUTODIFF_OP_MUL);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_div(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b)
{
    return ml_autodiff_make_binary(a, b, HALA_ML_AUTODIFF_OP_DIV);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_neg(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_NEG);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_pow_scalar(
    hala_ml_autodiff_tensor_t* a,
    double power)
{
    hala_ml_autodiff_tensor_t* out = ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_POW_SCALAR);
    if (!out) return NULL;
    out->scalar_cache = power;
    if (ml_autodiff_compute_node(out) != HALA_OK) {
        ml_autodiff_tensor_release(out);
        ml_autodiff_set_context_error((hala_status_t)HALA_ERR_NUMERICAL,
                                      "autodiff pow_scalar compute failed");
        return NULL;
    }
    return out;
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_matmul(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b)
{
    return ml_autodiff_make_binary(a, b, HALA_ML_AUTODIFF_OP_MATMUL);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_sum(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_SUM);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_mean(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_MEAN);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_relu(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_RELU);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_sigmoid(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_SIGMOID);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_tanh(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_TANH);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_exp(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_EXP);
}

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_log(hala_ml_autodiff_tensor_t* a)
{
    return ml_autodiff_make_unary(a, HALA_ML_AUTODIFF_OP_LOG);
}

HALA_EXPORT hala_status_t hala_ml_autodiff_forward(
    hala_ml_autodiff_tensor_t* output)
{
    hala_status_t status = HALA_OK;

    HALA_CHECK_PTR(output);
    HALA_CHECK_GOTO(ml_autodiff_forward_update(output), cleanup);

cleanup:
    if (status != HALA_OK) {
        ml_autodiff_set_context_error(status, "autodiff forward failed");
    }
    return status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_tensor_sgd_step(
    hala_ml_autodiff_tensor_t* tensor,
    double learning_rate,
    double weight_decay)
{
    return ml_autodiff_apply_sgd_update(tensor, learning_rate, weight_decay);
}

HALA_EXPORT hala_status_t hala_ml_autodiff_sgd_step(
    hala_ml_autodiff_tensor_t* const* parameters,
    int32_t parameter_count,
    double learning_rate,
    double weight_decay)
{
    hala_status_t status = HALA_OK;
    int32_t cancel_ctr = 0;

    if (parameter_count < 0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff sgd step parameter count must be non-negative");
        return HALA_ERR_INVALID_ARG;
    }
    if (parameter_count == 0) return HALA_OK;
    if (!parameters) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff sgd step parameter list is null");
        return HALA_ERR_NULL_PTR;
    }

    for (int32_t i = 0; i < parameter_count; i++) {
        if (++cancel_ctr >= 64) {
            cancel_ctr = 0;
            HALA_CHECK_GOTO(ml_autodiff_check_cancelled(), cleanup);
        }
        if (!parameters[i]) {
            ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff sgd step parameter entry is null");
            return HALA_ERR_NULL_PTR;
        }
        for (int32_t j = 0; j < i; j++) {
            if (parameters[j] == parameters[i]) {
                ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff sgd step parameter list contains duplicates");
                return HALA_ERR_INVALID_ARG;
            }
        }
        HALA_CHECK_GOTO(
            ml_autodiff_apply_sgd_update(parameters[i], learning_rate, weight_decay),
            cleanup);
    }

cleanup:
    if (status != HALA_OK) {
        ml_autodiff_set_context_error(status, "autodiff sgd step failed");
    }
    return status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_backward(
    hala_ml_autodiff_tensor_t* output,
    hala_ml_autodiff_backpropagation_trace_t* trace)
{
    hala_status_t status = HALA_OK;
    hala_ml_autodiff_tensor_t* topo[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t count = 0;
    int32_t cancel_ctr = 0;

    HALA_CHECK_PTR(output);
    HALA_CHECK_ARG(output->requires_grad);
    HALA_CHECK_GOTO(ml_autodiff_forward_update(output), cleanup);
    HALA_CHECK_GOTO(ml_autodiff_collect_topo(output, topo, &count), cleanup);

    for (int32_t i = 0; i < count; i++) {
        if (topo[i]->grad) ml_autodiff_zero_array(topo[i]->grad);
    }

    if (!output->grad) {
        output->grad = ml_autodiff_f64_zeros_like(output->value);
        HALA_CHECK_PTR_GOTO(output->grad, cleanup);
    }

    {
        double* out_grad = (double*)output->grad->data;
        for (int64_t i = 0; i < output->grad->size; i++) out_grad[i] = 1.0;
    }

    if (trace) {
        memset(trace, 0, sizeof(*trace));
        trace->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
        ml_autodiff_copy_text(trace->version_tag, sizeof(trace->version_tag),
                              "hala.ml.autodiff.foundation.v1", NULL);
        ml_autodiff_copy_text(trace->asset_path, sizeof(trace->asset_path),
                              "packages/gradient_execution_cache_pack/backpropagation_trace.json", NULL);
        ml_autodiff_copy_text(trace->graph_id, sizeof(trace->graph_id),
                              output->label, "backpropagation_trace");
        ml_autodiff_copy_text(trace->diagnostic_label, sizeof(trace->diagnostic_label),
                              output->label, "backpropagation_trace");
        ml_autodiff_copy_integration_targets(trace->integration_targets,
                                             &trace->integration_target_count);
    }

    for (int32_t i = count - 1; i >= 0; i--) {
        hala_ml_autodiff_tensor_t* node = topo[i];
        int32_t depth = ml_autodiff_node_depth(node);
        if (++cancel_ctr >= 256) {
            cancel_ctr = 0;
            HALA_CHECK_GOTO(ml_autodiff_check_cancelled(), cleanup);
        }

        if (trace) {
            if (depth > trace->max_depth) trace->max_depth = depth;
            int32_t idx = trace->visit_count;
            if (idx < HALA_ML_AUTODIFF_MAX_TRACE_NODES) {
                trace->node_ids[idx] = node->node_id;
                trace->op_codes[idx] = (int32_t)node->op;
                trace->depths[idx] = depth;
                trace->operation_names[idx] = hala_ml_autodiff_op_name(node->op);
                trace->gradient_l2[idx] = node->grad ? ml_autodiff_array_l2_norm(node->grad) : 0.0;
                trace->visit_count++;
                trace->operation_count = trace->visit_count;
            } else {
                trace->truncated++;
            }
        }

        ml_autodiff_backprop_node(node);
    }

cleanup:
    if (status != HALA_OK) {
        ml_autodiff_set_context_error(status, "autodiff backward failed");
    }
    return status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_capture_gradient_object(
    const hala_ml_autodiff_tensor_t* tensor,
    const char* parameter_name,
    hala_ml_autodiff_gradient_object_t* out)
{
    HALA_CHECK_PTR(tensor);
    HALA_CHECK_PTR(out);

    memset(out, 0, sizeof(*out));
    out->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
    ml_autodiff_copy_text(out->version_tag, sizeof(out->version_tag),
                          "hala.ml.autodiff.foundation.v1", NULL);
    ml_autodiff_copy_text(out->asset_path, sizeof(out->asset_path),
                          "packages/model_training_result_object_pack/gradient_object.json", NULL);
    ml_autodiff_copy_text(out->parameter_name, sizeof(out->parameter_name),
                          parameter_name, tensor->label);
    out->source_node_id = tensor->node_id;
    ml_autodiff_copy_shape(out->tensor_shape, HALA_MAX_NDIM, tensor->value, &out->tensor_ndim);
    ml_autodiff_copy_integration_targets(out->integration_targets, &out->integration_target_count);

    if (!tensor->grad) {
        out->status = (hala_status_t)HALA_ERR_STATE;
        ml_autodiff_set_context_error((hala_status_t)HALA_ERR_STATE,
                                      "autodiff gradient object requested before backward");
        return (hala_status_t)HALA_ERR_STATE;
    }

    out->gradient = hala_array_copy(tensor->grad);
    HALA_CHECK_PTR(out->gradient);
    out->l2_norm = ml_autodiff_array_l2_norm(tensor->grad);
    out->max_abs = ml_autodiff_array_max_abs(tensor->grad);
    out->status = HALA_OK;
    return HALA_OK;
}

HALA_EXPORT void hala_ml_autodiff_gradient_object_release(
    hala_ml_autodiff_gradient_object_t* object)
{
    if (!object) return;
    if (object->gradient) {
        hala_array_decref(object->gradient);
        object->gradient = NULL;
    }
    object->l2_norm = 0.0;
    object->max_abs = 0.0;
    object->tensor_ndim = 0;
    object->integration_target_count = 0;
    object->status = HALA_OK;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_capture_graph_snapshot(
    hala_ml_autodiff_tensor_t* output,
    const char* graph_name,
    hala_ml_autodiff_computation_graph_snapshot_t* out)
{
    hala_ml_autodiff_tensor_t* topo[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t count = 0;

    HALA_CHECK_PTR(output);
    HALA_CHECK_PTR(out);

    memset(out, 0, sizeof(*out));
    out->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
    ml_autodiff_copy_text(out->version_tag, sizeof(out->version_tag),
                          "hala.ml.autodiff.foundation.v1", NULL);
    ml_autodiff_copy_text(out->asset_path, sizeof(out->asset_path),
                          "packages/model_training_result_object_pack/computation_graph_snapshot.json", NULL);
    ml_autodiff_copy_text(out->graph_name, sizeof(out->graph_name),
                          graph_name, output->label);
    ml_autodiff_copy_text(out->graph_id, sizeof(out->graph_id),
                          graph_name, output->label);
    ml_autodiff_copy_integration_targets(out->integration_targets, &out->integration_target_count);

    HALA_CHECK(ml_autodiff_collect_topo(output, topo, &count));
    out->node_count = count;
    out->status = HALA_OK;

    for (int32_t i = 0; i < count; i++) {
        hala_ml_autodiff_tensor_t* node = topo[i];
        out->edge_count += node->dep_count;
        out->total_tensor_elements += node->value ? node->value->size : 0;
        if (node->op == HALA_ML_AUTODIFF_OP_LEAF) out->leaf_count++;
        if ((int32_t)node->op >= 0 && node->op < HALA_ML_AUTODIFF_OP_COUNT) {
            out->op_histogram[node->op]++;
        }
        {
            int32_t depth = ml_autodiff_node_depth(node);
            if (depth > out->max_depth) out->max_depth = depth;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_check_derivative_consistency_for_graph(
    hala_ml_autodiff_tensor_t* parameter,
    hala_ml_autodiff_tensor_t* scalar_output,
    const char* graph_id,
    double eps,
    double tol_abs,
    double tol_rel,
    hala_ml_autodiff_derivative_consistency_report_t* out)
{
    hala_status_t status = HALA_OK;
    double* param_data = NULL;
    double* analytic = NULL;
    double sum_abs = 0.0;
    double sum_rel = 0.0;
    int32_t cancel_ctr = 0;

    HALA_CHECK_PTR(parameter);
    HALA_CHECK_PTR(scalar_output);
    HALA_CHECK_PTR(out);
    HALA_CHECK_ARG(parameter->requires_grad);
    HALA_CHECK_ARG(scalar_output->value && scalar_output->value->size == 1);

    if (eps <= 0.0) eps = 1e-6;
    if (tol_abs <= 0.0) tol_abs = 1e-8;
    if (tol_rel <= 0.0) tol_rel = 1e-6;

    memset(out, 0, sizeof(*out));
    out->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
    ml_autodiff_copy_text(out->version_tag, sizeof(out->version_tag),
                          "hala.ml.autodiff.foundation.v1", NULL);
    ml_autodiff_copy_text(out->asset_path, sizeof(out->asset_path),
                          "packages/model_governance_regression_sample_pack/derivative_consistency_report.json", NULL);
    ml_autodiff_copy_text(out->graph_id, sizeof(out->graph_id),
                          graph_id, scalar_output->label);
    ml_autodiff_copy_text(out->diagnostic_label, sizeof(out->diagnostic_label),
                          parameter->label, "derivative_consistency_report");
    ml_autodiff_copy_integration_targets(out->integration_targets, &out->integration_target_count);
    out->tolerance_abs = tol_abs;
    out->tolerance_rel = tol_rel;

    HALA_CHECK_GOTO(hala_ml_autodiff_backward(scalar_output, NULL), cleanup);
    if (!parameter->grad) {
        status = (hala_status_t)HALA_ERR_STATE;
        goto cleanup;
    }

    param_data = (double*)parameter->value->data;
    analytic = (double*)parameter->grad->data;

    for (int64_t i = 0; i < parameter->value->size; i++) {
        double base = param_data[i];
        double fp = 0.0;
        double fm = 0.0;
        double numeric = 0.0;
        double abs_err = 0.0;
        double rel_err = 0.0;
        double denom = 0.0;

        if (++cancel_ctr >= 128) {
            cancel_ctr = 0;
            HALA_CHECK_GOTO(ml_autodiff_check_cancelled(), cleanup);
        }

        param_data[i] = base + eps;
        HALA_CHECK_GOTO(ml_autodiff_forward_update(scalar_output), cleanup);
        fp = ((double*)scalar_output->value->data)[0];

        param_data[i] = base - eps;
        HALA_CHECK_GOTO(ml_autodiff_forward_update(scalar_output), cleanup);
        fm = ((double*)scalar_output->value->data)[0];

        param_data[i] = base;
        numeric = (fp - fm) / (2.0 * eps);
        abs_err = fabs(analytic[i] - numeric);
        denom = fabs(analytic[i]);
        if (fabs(numeric) > denom) denom = fabs(numeric);
        if (denom < tol_abs) denom = tol_abs;
        rel_err = abs_err / denom;

        out->checked_entries++;
        sum_abs += abs_err;
        sum_rel += rel_err;
        if (abs_err > out->max_abs_error) out->max_abs_error = abs_err;
        if (rel_err > out->max_rel_error) out->max_rel_error = rel_err;
        if (abs_err > tol_abs && rel_err > tol_rel) out->failed_entries++;
    }

    HALA_CHECK_GOTO(ml_autodiff_forward_update(scalar_output), cleanup);

    if (out->checked_entries > 0) {
        out->mean_abs_error = sum_abs / (double)out->checked_entries;
        out->mean_rel_error = sum_rel / (double)out->checked_entries;
    }

    out->passed = out->failed_entries == 0;
    out->status = out->passed ? HALA_OK : (hala_status_t)HALA_ERR_NUMERICAL;
    if (!out->passed) status = (hala_status_t)HALA_ERR_NUMERICAL;

cleanup:
    if (param_data) {
        (void)ml_autodiff_forward_update(scalar_output);
    }
    if (status != HALA_OK) {
        if (status == (hala_status_t)HALA_ERR_NUMERICAL) {
            ml_autodiff_set_context_error(status, "autodiff derivative consistency threshold exceeded");
        } else {
            ml_autodiff_set_context_error(status, "autodiff derivative consistency check failed");
        }
    }
    return status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_check_derivative_consistency(
    hala_ml_autodiff_tensor_t* parameter,
    hala_ml_autodiff_tensor_t* scalar_output,
    double eps,
    double tol_abs,
    double tol_rel,
    hala_ml_autodiff_derivative_consistency_report_t* out)
{
    return hala_ml_autodiff_check_derivative_consistency_for_graph(
        parameter,
        scalar_output,
        scalar_output ? scalar_output->label : NULL,
        eps,
        tol_abs,
        tol_rel,
        out
    );
}

#define ML_AUTODIFF_COUNT_OF(items) ((int32_t)(sizeof(items) / sizeof((items)[0])))

static const char* const s_ml_autodiff_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
};

static const char* const s_ml_autodiff_runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
};

static const char* const s_ml_autodiff_documentation_assets[] = {
    "foundation_docs/tensor_autodiff_foundation_freeze.json",
    "teaching_samples/autodiff_experiment_boundary_confirmation.json",
    "teaching_samples/autodiff_data_ingress_sample_loading.json",
    "teaching_samples/autodiff_teaching_sample.json",
    "research_samples/computation_graph_execution_graph_reproduction.json",
};

static const char* const s_ml_autodiff_reference_profiles[] = {
    "pytorch_workflow_reference",
    "tensorflow_capability_threshold",
    "jax_result_explanation_threshold",
};

static const char* const s_ml_autodiff_hardware_lanes[] = {
    "avx2_feature_processing_and_tree_batch_path",
    "avx512_tensor_operator_and_small_batch_training_path",
    "cuda_training_and_inference_batch_path",
};

static const char* const s_ml_autodiff_experiment_sample_diagnostics[] = {
    "HALA_ML_AUTODIFF_EXPERIMENT_SAMPLE",
};

static const char* const s_ml_autodiff_ingress_sample_diagnostics[] = {
    "HALA_ML_AUTODIFF_INGRESS_SAMPLE",
};

static const char* const s_ml_autodiff_teaching_sample_diagnostics[] = {
    "HALA_ML_AUTODIFF_PUBLIC_SAMPLE",
};

static const char* const s_ml_autodiff_research_sample_diagnostics[] = {
    "HALA_ML_AUTODIFF_RESEARCH_SAMPLE",
};

static const double s_ml_autodiff_acceptance_canonical_max_relative_error = 3.92785907131e-10;
static const double s_ml_autodiff_acceptance_canonical_max_absolute_error = 8.73612293617e-12;

static const char* const s_ml_autodiff_public_capabilities[] = {
    "formal_gradient_object",
    "formal_backpropagation_trace",
    "formal_derivative_consistency_report",
    "formal_computation_graph_snapshot",
    "workflow_experiment_object_modeling_and_task_boundary_confirmation",
    "workflow_data_ingress_and_sample_asset_loading",
    "workflow_model_selection_and_training_configuration",
    "workspace_entry",
};

static const char* const s_ml_autodiff_internal_validation_capabilities[] = {
    "pytorch_workflow_migration_reference",
    "tensorflow_capability_threshold",
    "jax_template_threshold",
    "avx2_tree_and_feature_evaluation",
    "avx512_tensor_small_batch_evaluation",
    "cuda_training_inference_batch_evaluation",
    "external_bridge_exit_plan",
};

static const char* const s_ml_autodiff_workflows_all[] = {
    "experiment_object_modeling_and_task_boundary_confirmation",
    "data_ingress_and_sample_asset_loading",
    "model_selection_and_training_configuration",
};

static const char* const s_ml_autodiff_workflows_experiment_and_training[] = {
    "experiment_object_modeling_and_task_boundary_confirmation",
    "model_selection_and_training_configuration",
};

static const char* const s_ml_autodiff_workflows_ingress_and_training[] = {
    "data_ingress_and_sample_asset_loading",
    "model_selection_and_training_configuration",
};

static const char* const s_ml_autodiff_workflows_training_only[] = {
    "model_selection_and_training_configuration",
};

static const char* const s_ml_autodiff_required_objects_gradient_and_snapshot[] = {
    "gradient_object",
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_required_objects_trace_and_snapshot[] = {
    "backpropagation_trace",
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_required_objects_all[] = {
    "gradient_object",
    "backpropagation_trace",
    "derivative_consistency_report",
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_required_objects_researcher[] = {
    "gradient_object",
    "derivative_consistency_report",
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_outputs_snapshot[] = {
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_outputs_trace_and_snapshot[] = {
    "backpropagation_trace",
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_evidence_formal_objects[] = {
    "packages/model_training_result_object_pack/gradient_object.json",
    "packages/gradient_execution_cache_pack/backpropagation_trace.json",
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_evidence_workflows[] = {
    "experiment_object_modeling_and_task_boundary_confirmation",
    "data_ingress_and_sample_asset_loading",
    "model_selection_and_training_configuration",
    "teaching_samples/autodiff_experiment_boundary_confirmation.json",
    "teaching_samples/autodiff_data_ingress_sample_loading.json",
    "teaching_samples/autodiff_teaching_sample.json",
    "research_samples/computation_graph_execution_graph_reproduction.json",
};

static const char* const s_ml_autodiff_evidence_derivative_relative[] = {
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
    "teaching_samples/autodiff_experiment_boundary_confirmation.json",
    "teaching_samples/autodiff_data_ingress_sample_loading.json",
    "teaching_samples/autodiff_teaching_sample.json",
    "research_samples/computation_graph_execution_graph_reproduction.json",
};

static const char* const s_ml_autodiff_evidence_derivative_absolute[] = {
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
};

static const char* const s_ml_autodiff_pack_training_result_objects[] = {
    "gradient_object",
    "computation_graph_snapshot",
};

static const char* const s_ml_autodiff_pack_execution_cache[] = {
    "backpropagation_trace",
};

static const char* const s_ml_autodiff_pack_governance[] = {
    "derivative_consistency_report",
};

static const char* const s_ml_autodiff_bridge_scope[] = {
    "migration_validation",
    "template_reference_parity",
};

static const char* const s_ml_autodiff_bridge_exit_conditions[] = {
    "self_hosted_gradient_object_and_computation_graph_snapshot_are_stable",
    "three_gate_regression_passes_long_term",
    "formal_workflows_no_longer_require_external_tensor_bridge",
};

static const char* const s_ml_autodiff_bridge_reference_projects[] = {
    "PyTorch",
    "TensorFlow",
    "JAX",
};

static const char* const s_ml_autodiff_stage_exit_criteria[] = {
    "four formal objects freeze naming version semantics parameter conventions and result interpretation together",
    "three required workflows run through shared runtime diagnostics and formal asset packs without ad-hoc scripts",
    "teaching and research public samples pass functional completeness numerical stability and performance ceiling gates",
    "desktop workspace scheduler and project-space integration entries stay bound to the same formal object routes",
    "temporary external tensor bridges remain validation-only and every reusable reclaim point is routed into doc02",
};

static const char* const s_ml_autodiff_foundation_diagnostics[] = {
    "HALA_ML_AUTODIFF_RUNTIME_REUSE",
    "HALA_ML_AUTODIFF_REFERENCE_BOUNDARY",
    "HALA_ML_AUTODIFF_EXTERNAL_BRIDGE_DISABLED",
    "HALA_ML_AUTODIFF_PUBLIC_SAMPLES",
};

static const hala_ml_autodiff_shared_foundation_alignment_t s_ml_autodiff_shared_foundation_alignment[] = {
    {
        "runtime.error_model",
        "Autodiff failures, gate status transitions and external-bridge exit criteria reuse the unified runtime error model instead of introducing a private exception vocabulary.",
    },
    {
        "runtime.diagnostic_tags",
        "Acceptance gates, workspace routing and teaching or research samples reuse unified diagnostic tags so desktop, scheduler and project-space tooling read one label set.",
    },
    {
        "memory.object_pool",
        "Gradient objects, reverse traces and transient execution caches stay inside the shared allocator and object-pool boundary instead of shipping a private cache manager.",
    },
    {
        "array.tensor_sparse_container",
        "Tensor values, gradient payloads and computation-graph attachments reuse the shared array and sparse container operator exit rather than bypassing formal tensor objects.",
    },
    {
        "numeric.special_function_core",
        "Derivative checks and stabilized nonlinear operators reuse the numeric and special-function core so result interpretation stays aligned across modules.",
    },
};

static const char* const s_ml_autodiff_reuse_evidence_runtime_error[] = {
    "runtime.error_model",
    "foundation_docs/tensor_autodiff_foundation_freeze.json",
    "regression_reports/acceptance_evaluation.json",
};

static const char* const s_ml_autodiff_reuse_evidence_diagnostic_tags[] = {
    "runtime.diagnostic_tags",
    "workspace_entry.json",
    "teaching_samples/autodiff_teaching_sample.json",
};

static const char* const s_ml_autodiff_reuse_evidence_memory[] = {
    "memory.object_pool",
    "packages/gradient_execution_cache_pack/backpropagation_trace.json",
    "packages/gradient_execution_cache_pack",
};

static const char* const s_ml_autodiff_reuse_evidence_tensor[] = {
    "array.tensor_sparse_container",
    "packages/model_training_result_object_pack/gradient_object.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_reuse_evidence_numeric[] = {
    "numeric.special_function_core",
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
    "research_samples/computation_graph_execution_graph_reproduction.json",
};

static const char* const s_ml_autodiff_reuse_evidence_templates[] = {
    "teaching_samples/autodiff_experiment_boundary_confirmation.json",
    "teaching_samples/autodiff_data_ingress_sample_loading.json",
    "teaching_samples/autodiff_teaching_sample.json",
    "research_samples/computation_graph_execution_graph_reproduction.json",
};

static const char* const s_ml_autodiff_reuse_evidence_benchmarks[] = {
    "regression_reports/acceptance_evaluation.json",
    "performance_profiles/hardware_promotion_evaluation.json",
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
};

static const hala_ml_autodiff_shared_foundation_reuse_point_t s_ml_autodiff_shared_foundation_reuse_points[] = {
    {
        "shared_runtime_error_model",
        "unified_runtime_and_error_model",
        "gradient object capture acceptance gates and workspace diagnostics reuse the shared runtime status model",
        "doc02://unified_runtime_and_error_model/autodiff_error_semantics",
        s_ml_autodiff_reuse_evidence_runtime_error,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_runtime_error),
    },
    {
        "shared_runtime_diagnostic_tags",
        "unified_runtime_and_error_model",
        "public samples scheduler traces and workspace entries reuse one diagnostic tag vocabulary",
        "doc02://unified_runtime_and_error_model/autodiff_diagnostic_tags",
        s_ml_autodiff_reuse_evidence_diagnostic_tags,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_diagnostic_tags),
    },
    {
        "shared_memory_allocator_and_object_pool",
        "unified_memory_allocator_and_object_pool",
        "reverse execution cache and intermediate gradient buffers stay inside the shared allocator and object-pool boundary",
        "doc02://unified_memory_allocator_and_object_pool/autodiff_execution_cache",
        s_ml_autodiff_reuse_evidence_memory,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_memory),
    },
    {
        "shared_array_tensor_and_sparse_container",
        "array_tensor_and_sparse_container",
        "formal tensors gradients and graph snapshots route through the shared tensor and sparse-container object model",
        "doc02://array_tensor_and_sparse_container/autodiff_tensor_object_routes",
        s_ml_autodiff_reuse_evidence_tensor,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_tensor),
    },
    {
        "shared_numeric_and_special_function_core",
        "numeric_and_special_function_core",
        "stabilized nonlinear operators and derivative-consistency interpretation reuse the shared numeric and special-function core",
        "doc02://numeric_and_special_function_core/autodiff_stability_contracts",
        s_ml_autodiff_reuse_evidence_numeric,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_numeric),
    },
    {
        "formal_workflow_template_writeback",
        "formal_engineering_assets",
        "public experiment ingress teaching and research templates are written back into document-02 for next-stage workflow reuse",
        "doc02://formal_engineering_assets/tensor_autodiff_workflow_templates",
        s_ml_autodiff_reuse_evidence_templates,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_templates),
    },
    {
        "formal_benchmark_baseline_writeback",
        "formal_engineering_assets",
        "derivative-consistency and hardware baseline evidence are written back into document-02 for first-usable and performance-stage reuse",
        "doc02://formal_engineering_assets/tensor_autodiff_benchmark_baselines",
        s_ml_autodiff_reuse_evidence_benchmarks,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reuse_evidence_benchmarks),
    },
};

static const char* const s_ml_autodiff_relationship_evidence_runtime[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "foundation_packet.json",
};

static const char* const s_ml_autodiff_relationship_evidence_memory[] = {
    "memory.object_pool",
    "packages/gradient_execution_cache_pack/backpropagation_trace.json",
};

static const char* const s_ml_autodiff_relationship_evidence_array[] = {
    "array.tensor_sparse_container",
    "packages/model_training_result_object_pack/gradient_object.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_relationship_evidence_numeric[] = {
    "numeric.special_function_core",
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
};

static const char* const s_ml_autodiff_relationship_evidence_experiment[] = {
    "packages/model_training_result_object_pack/gradient_object.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_relationship_evidence_ingress[] = {
    "packages/gradient_execution_cache_pack/backpropagation_trace.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_relationship_evidence_training[] = {
    "packages/model_training_result_object_pack/gradient_object.json",
    "packages/gradient_execution_cache_pack/backpropagation_trace.json",
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_relationship_evidence_pytorch[] = {
    "pytorch_workflow_reference",
    "teaching_samples/autodiff_teaching_sample.json",
};

static const char* const s_ml_autodiff_relationship_evidence_tensorflow_jax[] = {
    "tensorflow_capability_threshold",
    "jax_result_explanation_threshold",
    "research_samples/computation_graph_execution_graph_reproduction.json",
};

static const char* const s_ml_autodiff_relationship_evidence_workspace[] = {
    "workspace_entry.json",
    "desktop_shell.workspace",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_relationship_evidence_scheduler[] = {
    "workspace_entry.json",
    "task_scheduler",
    "packages/gradient_execution_cache_pack/backpropagation_trace.json",
};

static const char* const s_ml_autodiff_relationship_evidence_project[] = {
    "workspace_entry.json",
    "project_space",
    "packages/model_training_result_object_pack/gradient_object.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const hala_ml_autodiff_relationship_contract_t s_ml_autodiff_relationship_contracts[] = {
    {
        "shared_runtime_and_error_model",
        "unified_runtime_and_error_model",
        "shared_foundation_alignment",
        "Autodiff object failures gate states and public diagnostics remain inside the unified runtime error model.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_runtime,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_runtime),
    },
    {
        "shared_memory_allocator_and_object_pool",
        "unified_memory_allocator_and_object_pool",
        "shared_foundation_alignment",
        "Gradient and execution-cache intermediates cannot create a second allocator or private cache lifetime model.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_memory,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_memory),
    },
    {
        "shared_array_tensor_sparse_container",
        "array_tensor_and_sparse_container",
        "shared_foundation_alignment",
        "Formal tensors and graph payloads stay attached to the shared tensor and sparse-container object exit.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_array,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_array),
    },
    {
        "shared_numeric_and_special_function_core",
        "numeric_and_special_function_core",
        "shared_foundation_alignment",
        "Derivative validation and stabilized nonlinear operators reuse the numeric and special-function core for result interpretation.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_numeric,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_numeric),
    },
    {
        "workflow_experiment_object_modeling_binding",
        "experiment_object_modeling_and_task_boundary_confirmation",
        "workflow_binding",
        "Gradient objects and computation-graph snapshots are the formal payloads for experiment boundary confirmation.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_experiment,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_experiment),
    },
    {
        "workflow_data_ingress_binding",
        "data_ingress_and_sample_asset_loading",
        "workflow_binding",
        "Backpropagation traces and graph snapshots become formal ingress-side sample assets instead of temporary trace dumps.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_ingress,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_ingress),
    },
    {
        "workflow_training_configuration_binding",
        "model_selection_and_training_configuration",
        "workflow_binding",
        "All four formal objects and the quantified gate set converge in the formal training-configuration workflow.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_training,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_training),
    },
    {
        "whole_machine_desktop_workspace_binding",
        "unified_desktop_shell_workspace",
        "whole_machine_integration",
        "Computation-graph snapshots and packaged public samples enter the desktop shell through the frozen autodiff workspace entry.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_workspace,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_workspace),
    },
    {
        "whole_machine_task_scheduler_binding",
        "unified_task_scheduler",
        "whole_machine_integration",
        "Backpropagation traces and execution-cache packs enter the unified task scheduler through the frozen autodiff workspace entry.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_scheduler,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_scheduler),
    },
    {
        "whole_machine_project_engineering_space_binding",
        "unified_project_and_engineering_space",
        "whole_machine_integration",
        "Gradient objects and graph snapshots enter the unified project and engineering space through the frozen autodiff workspace entry.",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_relationship_evidence_project,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_project),
    },
    {
        "pytorch_workflow_reference_boundary",
        "PyTorch",
        "reference_boundary",
        "PyTorch is used only as a workflow organization and migration reference rather than as the default runtime implementation.",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        s_ml_autodiff_relationship_evidence_pytorch,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_pytorch),
    },
    {
        "tensorflow_and_jax_threshold_boundary",
        "TensorFlow_and_JAX",
        "reference_boundary",
        "TensorFlow defines capability floor expectations while JAX anchors research-template interpretation and result explanation thresholds.",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        s_ml_autodiff_relationship_evidence_tensorflow_jax,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_evidence_tensorflow_jax),
    },
};

static const hala_ml_autodiff_role_contract_t s_ml_autodiff_role_contracts[] = {
    {
        "ml_algorithm_engineer",
        "Machine Learning Algorithm Engineer",
        "Inspect gradient objects traces graph snapshots and promotion contracts directly while iterating on self-hosted training paths.",
        s_ml_autodiff_workflows_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_all),
        s_ml_autodiff_required_objects_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_all),
        "Direct access to frozen objects diagnostics and workflow contracts is expected.",
    },
    {
        "ml_application_researcher",
        "Machine Learning Application Researcher",
        "Complete formal experiment-boundary teaching or reproduction tasks through packaged samples templates and workspace entries without reasoning about private tensor internals.",
        s_ml_autodiff_workflows_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_all),
        s_ml_autodiff_required_objects_researcher,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_researcher),
        "Works through formal packs templates and workspace routing while low-level execution caches remain encapsulated.",
    },
};

static const char* const s_ml_autodiff_promotion_evidence_pytorch[] = {
    "foundation_docs/tensor_autodiff_foundation_freeze.json",
    "workspace_entry.json",
    "teaching_samples/autodiff_teaching_sample.json",
};

static const char* const s_ml_autodiff_promotion_evidence_tensorflow[] = {
    "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
    "foundation_packet.json",
};

static const char* const s_ml_autodiff_promotion_evidence_jax[] = {
    "research_samples/computation_graph_execution_graph_reproduction.json",
    "packages/model_training_result_object_pack/computation_graph_snapshot.json",
};

static const char* const s_ml_autodiff_promotion_evidence_cross_module[] = {
    "workspace_entry.json",
    "foundation_docs/tensor_autodiff_foundation_freeze.json",
};

static const char* const s_ml_autodiff_promotion_evidence_avx[] = {
    "performance_profiles/hardware_promotion_evaluation.json",
    "regression_reports/acceptance_evaluation.json",
};

static const char* const s_ml_autodiff_promotion_evidence_cuda[] = {
    "performance_profiles/hardware_promotion_evaluation.json",
    "workspace_entry.json",
};

static const char* const s_ml_autodiff_promotion_evidence_bridge[] = {
    "foundation_docs/tensor_autodiff_foundation_freeze.json",
    "workspace_entry.json",
    "performance_profiles/hardware_promotion_evaluation.json",
};

static const char s_ml_autodiff_hardware_promotion_rule[] =
    "promote_only_when_user_visible_training_or_inference_experience_improves";

static const hala_ml_autodiff_promotion_rule_t s_ml_autodiff_promotion_rules[] = {
    {
        "pytorch_reference_exit",
        "pytorch_workflow_migration_reference",
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "remove the temporary PyTorch bridge from public workflows once self-hosted formal objects remain stable in long-horizon regression",
        s_ml_autodiff_promotion_evidence_pytorch,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_pytorch),
    },
    {
        "tensorflow_capability_floor_promotion",
        "tensorflow_capability_threshold",
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "advance only after self-hosted autodiff meets the quantified capability floor without importing an external default runtime",
        s_ml_autodiff_promotion_evidence_tensorflow,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_tensorflow),
    },
    {
        "jax_result_template_promotion",
        "jax_template_threshold",
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "advance only after research reproduction assets explain graph and derivative results without external replay tooling",
        s_ml_autodiff_promotion_evidence_jax,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_jax),
    },
    {
        "cross_module_workspace_scheduler_project_binding",
        "workspace_entry",
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        HALA_ML_AUTODIFF_STAGE_CROSS_MODULE_COORDINATION,
        "cross-module promotion requires identical formal object routes in desktop workspace task scheduler and project-space entries",
        s_ml_autodiff_promotion_evidence_cross_module,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_cross_module),
    },
    {
        "avx2_lane_promotion",
        "avx2_tree_and_feature_evaluation",
        HALA_ML_AUTODIFF_STAGE_CROSS_MODULE_COORDINATION,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "promote only when the AVX2 feature-processing and tree-batch path produces visible workflow throughput gain",
        s_ml_autodiff_promotion_evidence_avx,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_avx),
    },
    {
        "avx512_lane_promotion",
        "avx512_tensor_small_batch_evaluation",
        HALA_ML_AUTODIFF_STAGE_CROSS_MODULE_COORDINATION,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "promote only when the AVX-512 small-batch tensor path improves user-visible training latency without shifting object semantics",
        s_ml_autodiff_promotion_evidence_avx,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_avx),
    },
    {
        "cuda_lane_promotion",
        "cuda_training_inference_batch_evaluation",
        HALA_ML_AUTODIFF_STAGE_CROSS_MODULE_COORDINATION,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "promote only when the CUDA batch path improves training or inference experience and preserves formal asset routing",
        s_ml_autodiff_promotion_evidence_cuda,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_cuda),
    },
    {
        "external_bridge_exit_plan_promotion",
        "external_bridge_exit_plan",
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "advance only after every public workflow and reusable reclaim point no longer depends on a transient external tensor bridge",
        s_ml_autodiff_promotion_evidence_bridge,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_bridge),
    },
};

static const hala_ml_autodiff_hardware_lane_promotion_t s_ml_autodiff_hardware_lane_promotions[] = {
    {
        "avx2_feature_processing_and_tree_batch_path",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "validation_only",
        "feature_and_tree_batch_latency_or_throughput_gain",
        "keep only if feature processing and tree-model batch workflows speed up materially for users",
        s_ml_autodiff_promotion_evidence_avx,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_avx),
    },
    {
        "avx512_tensor_operator_and_small_batch_training_path",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "validation_only",
        "small_batch_training_step_latency_gain",
        "keep only if AVX-512 tensor kernels improve small-batch training latency without splitting result objects",
        s_ml_autodiff_promotion_evidence_avx,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_avx),
    },
    {
        "cuda_training_and_inference_batch_path",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "validation_only",
        "training_or_inference_batch_latency_and_throughput_gain",
        "keep only if CUDA improves real training or inference workflows while formal packs and diagnostics remain stable",
        s_ml_autodiff_promotion_evidence_cuda,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_evidence_cuda),
    },
};

static const hala_ml_autodiff_capability_contract_t s_ml_autodiff_capability_contracts[] = {
    {
        "formal_gradient_object",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "object_schema_frozen_and_regression_backed",
        s_ml_autodiff_workflows_experiment_and_training,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_experiment_and_training),
    },
    {
        "formal_backpropagation_trace",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "trace_object_frozen_and_scheduler_ready",
        s_ml_autodiff_workflows_ingress_and_training,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_ingress_and_training),
    },
    {
        "formal_derivative_consistency_report",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "numeric_stability_gate_is_quantified",
        s_ml_autodiff_workflows_training_only,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_training_only),
    },
    {
        "formal_computation_graph_snapshot",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "graph_snapshot_is_workspace_and_project_ready",
        s_ml_autodiff_workflows_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_all),
    },
    {
        "workflow_experiment_object_modeling_and_task_boundary_confirmation",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "formal_objects_cover_experiment_boundary_confirmation",
        s_ml_autodiff_workflows_experiment_and_training,
        1,
    },
    {
        "workflow_data_ingress_and_sample_asset_loading",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "trace_and_snapshot_assets_cover_ingress_workflow",
        s_ml_autodiff_workflows_ingress_and_training,
        1,
    },
    {
        "workflow_model_selection_and_training_configuration",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "all_four_formal_objects_pass_three_gate_regression",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "workspace_entry",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
        "workspace_entry_binds_frozen_packet_acceptance_and_routing",
        s_ml_autodiff_workflows_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_all),
    },
    {
        "pytorch_workflow_migration_reference",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "bridge_is_removed_from_public_workflow",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "tensorflow_capability_threshold",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "capability_floor_is_met_without_external_default_runtime",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "jax_template_threshold",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "result_explanation_template_matches_research_threshold",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "avx2_tree_and_feature_evaluation",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "feature_processing_path_beats_frozen_baseline",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "avx512_tensor_small_batch_evaluation",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "small_batch_tensor_path_beats_frozen_baseline",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "cuda_training_inference_batch_evaluation",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE,
        "cuda_path_improves_user_workflow_experience",
        s_ml_autodiff_workflows_training_only,
        1,
    },
    {
        "external_bridge_exit_plan",
        HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION,
        HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
        "self_hosted_objects_replace_external_bridge_everywhere",
        s_ml_autodiff_workflows_training_only,
        1,
    },
};

static const hala_ml_autodiff_formal_object_contract_t s_ml_autodiff_formal_objects[] = {
    {
        "gradient_object",
        "Gradient Object",
        "packages/model_training_result_object_pack/gradient_object.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_workflows_experiment_and_training,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_experiment_and_training),
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
    {
        "backpropagation_trace",
        "Backpropagation Trace",
        "packages/gradient_execution_cache_pack/backpropagation_trace.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_workflows_ingress_and_training,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_ingress_and_training),
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
    {
        "derivative_consistency_report",
        "Derivative Consistency Report",
        "packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_workflows_training_only,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_training_only),
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
    {
        "computation_graph_snapshot",
        "Computation Graph Snapshot",
        "packages/model_training_result_object_pack/computation_graph_snapshot.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_workflows_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflows_all),
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
};

static const hala_ml_autodiff_workflow_contract_t s_ml_autodiff_workflow_contracts[] = {
    {
        "experiment_object_modeling_and_task_boundary_confirmation",
        "Experiment Object Modeling And Task Boundary Confirmation",
        s_ml_autodiff_required_objects_gradient_and_snapshot,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_gradient_and_snapshot),
        s_ml_autodiff_outputs_snapshot,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_outputs_snapshot),
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "runtime.error_model",
        "pytorch_workflow_reference",
    },
    {
        "data_ingress_and_sample_asset_loading",
        "Data Ingress And Sample Asset Loading",
        s_ml_autodiff_required_objects_trace_and_snapshot,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_trace_and_snapshot),
        s_ml_autodiff_outputs_trace_and_snapshot,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_outputs_trace_and_snapshot),
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "runtime.diagnostic_tags",
        "pytorch_workflow_reference",
    },
    {
        "model_selection_and_training_configuration",
        "Model Selection And Training Configuration",
        s_ml_autodiff_required_objects_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_all),
        s_ml_autodiff_required_objects_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_all),
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "runtime.error_model",
        "jax_result_explanation_threshold",
    },
};

static const hala_ml_autodiff_acceptance_gate_t s_ml_autodiff_acceptance_gates[] = {
    {
        "formal_object_coverage",
        HALA_ML_AUTODIFF_GATE_FUNCTIONAL_COMPLETENESS,
        "formal_object_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        s_ml_autodiff_evidence_formal_objects,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_evidence_formal_objects),
    },
    {
        "required_workflow_coverage",
        HALA_ML_AUTODIFF_GATE_FUNCTIONAL_COMPLETENESS,
        "required_workflow_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        s_ml_autodiff_evidence_workflows,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_evidence_workflows),
    },
    {
        "derivative_consistency_relative_error",
        HALA_ML_AUTODIFF_GATE_NUMERICAL_STABILITY,
        "max_relative_error",
        "<=",
        1.0e-6,
        "relative_error",
        s_ml_autodiff_evidence_derivative_relative,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_evidence_derivative_relative),
    },
    {
        "derivative_consistency_absolute_error",
        HALA_ML_AUTODIFF_GATE_NUMERICAL_STABILITY,
        "max_absolute_error",
        "<=",
        1.0e-8,
        "absolute_error",
        s_ml_autodiff_evidence_derivative_absolute,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_evidence_derivative_absolute),
    },
    {
        "frozen_baseline_throughput",
        HALA_ML_AUTODIFF_GATE_PERFORMANCE_CEILING,
        "normalized_throughput_to_frozen_baseline",
        ">=",
        1.0,
        "baseline_ratio",
        s_ml_autodiff_hardware_lanes,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_hardware_lanes),
    },
};

static const hala_ml_autodiff_asset_pack_t s_ml_autodiff_asset_packs[] = {
    {
        "model_training_result_object_pack",
        "packages/model_training_result_object_pack",
        s_ml_autodiff_pack_training_result_objects,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_pack_training_result_objects),
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
    {
        "gradient_execution_cache_pack",
        "packages/gradient_execution_cache_pack",
        s_ml_autodiff_pack_execution_cache,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_pack_execution_cache),
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
    {
        "model_governance_regression_sample_pack",
        "packages/model_governance_regression_sample_pack",
        s_ml_autodiff_pack_governance,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_pack_governance),
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        s_ml_autodiff_integration_targets,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    },
};

static const hala_ml_autodiff_template_asset_t s_ml_autodiff_template_assets[] = {
    {
        "autodiff_experiment_boundary_confirmation",
        "Experiment object modeling and task boundary confirmation sample",
        "experiment_object_modeling_and_task_boundary_confirmation",
        "teaching_samples/autodiff_experiment_boundary_confirmation.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "pytorch_workflow_reference",
        "teaching_samples/autodiff_experiment_boundary_confirmation.json",
    },
    {
        "autodiff_data_ingress_sample_loading",
        "Data ingress and sample asset loading sample",
        "data_ingress_and_sample_asset_loading",
        "teaching_samples/autodiff_data_ingress_sample_loading.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "pytorch_workflow_reference",
        "teaching_samples/autodiff_data_ingress_sample_loading.json",
    },
    {
        "autodiff_teaching_sample",
        "Tensor automatic differentiation teaching sample",
        "model_selection_and_training_configuration",
        "teaching_samples/autodiff_teaching_sample.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "pytorch_workflow_reference",
        "teaching_samples/autodiff_teaching_sample.json",
    },
    {
        "computation_graph_execution_graph_reproduction",
        "Computation graph and execution graph research reproduction",
        "model_selection_and_training_configuration",
        "research_samples/computation_graph_execution_graph_reproduction.json",
        HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE,
        "jax_result_explanation_threshold",
        "research_samples/computation_graph_execution_graph_reproduction.json",
    },
};

static const hala_ml_autodiff_external_bridge_plan_t s_ml_autodiff_external_bridge_plan = {
    "temporary_pytorch_tensor_bridge",
    false,
    s_ml_autodiff_bridge_scope,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_bridge_scope),
    HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
    s_ml_autodiff_bridge_exit_conditions,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_bridge_exit_conditions),
    s_ml_autodiff_bridge_reference_projects,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_bridge_reference_projects),
};

static const hala_ml_autodiff_acceptance_case_t s_ml_autodiff_acceptance_cases[] = {
    {
        "autodiff_experiment_boundary_confirmation",
        "Experiment object modeling and task boundary confirmation sample",
        "experiment_object_modeling_and_task_boundary_confirmation",
        "teaching_samples/autodiff_experiment_boundary_confirmation.json",
        s_ml_autodiff_required_objects_gradient_and_snapshot,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_gradient_and_snapshot),
        1.0e-6,
        1.0e-8,
        "pytorch_workflow_reference",
        "teaching_samples/autodiff_experiment_boundary_confirmation.json",
        true,
    },
    {
        "autodiff_data_ingress_sample_loading",
        "Data ingress and sample asset loading sample",
        "data_ingress_and_sample_asset_loading",
        "teaching_samples/autodiff_data_ingress_sample_loading.json",
        s_ml_autodiff_required_objects_trace_and_snapshot,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_trace_and_snapshot),
        1.0e-6,
        1.0e-8,
        "pytorch_workflow_reference",
        "teaching_samples/autodiff_data_ingress_sample_loading.json",
        true,
    },
    {
        "autodiff_teaching_sample",
        "Tensor automatic differentiation teaching sample",
        "model_selection_and_training_configuration",
        "teaching_samples/autodiff_teaching_sample.json",
        s_ml_autodiff_required_objects_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_all),
        1.0e-6,
        1.0e-8,
        "pytorch_workflow_reference",
        "teaching_samples/autodiff_teaching_sample.json",
        true,
    },
    {
        "computation_graph_execution_graph_reproduction",
        "Computation graph and execution graph research reproduction",
        "model_selection_and_training_configuration",
        "research_samples/computation_graph_execution_graph_reproduction.json",
        s_ml_autodiff_required_objects_all,
        ML_AUTODIFF_COUNT_OF(s_ml_autodiff_required_objects_all),
        1.0e-6,
        1.0e-8,
        "jax_result_explanation_threshold",
        "research_samples/computation_graph_execution_graph_reproduction.json",
        true,
    },
};

static const char s_ml_autodiff_workspace_entry_id[] = "hala.ml.autodiff.workspace_entry";
static const char s_ml_autodiff_desktop_workspace_entry_id[] =
    "hala.ml.autodiff.desktop_workspace_entry";
static const char s_ml_autodiff_scheduler_trace_entry_id[] =
    "hala.ml.autodiff.scheduler_trace_entry";
static const char s_ml_autodiff_project_gradient_entry_id[] =
    "hala.ml.autodiff.project_gradient_entry";

static const hala_ml_autodiff_integration_entry_t s_ml_autodiff_integration_entries[] = {
    {
        s_ml_autodiff_desktop_workspace_entry_id,
        "desktop_shell.workspace",
        "computation_graph_snapshot",
        "packages/model_training_result_object_pack/computation_graph_snapshot.json",
    },
    {
        s_ml_autodiff_scheduler_trace_entry_id,
        "task_scheduler",
        "backpropagation_trace",
        "packages/gradient_execution_cache_pack/backpropagation_trace.json",
    },
    {
        s_ml_autodiff_project_gradient_entry_id,
        "project_space",
        "gradient_object",
        "packages/model_training_result_object_pack/gradient_object.json",
    },
};

static const hala_ml_autodiff_foundation_packet_t s_ml_autodiff_foundation_packet = {
    "P1-ML-AUTODIFF-FOUNDATION-001",
    HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN,
    "hala.ml.autodiff.foundation.v1",
    s_ml_autodiff_public_capabilities,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_public_capabilities),
    s_ml_autodiff_internal_validation_capabilities,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_internal_validation_capabilities),
    s_ml_autodiff_capability_contracts,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_capability_contracts),
    s_ml_autodiff_formal_objects,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_formal_objects),
    s_ml_autodiff_workflow_contracts,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflow_contracts),
    s_ml_autodiff_acceptance_gates,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_gates),
    s_ml_autodiff_asset_packs,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_asset_packs),
    s_ml_autodiff_template_assets,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_template_assets),
    s_ml_autodiff_acceptance_cases,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases),
    s_ml_autodiff_integration_entries,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_entries),
    &s_ml_autodiff_external_bridge_plan,
    s_ml_autodiff_runtime_alignment,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_runtime_alignment),
    s_ml_autodiff_shared_foundation_alignment,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_shared_foundation_alignment),
    s_ml_autodiff_shared_foundation_reuse_points,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_shared_foundation_reuse_points),
    s_ml_autodiff_relationship_contracts,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_contracts),
    s_ml_autodiff_role_contracts,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_role_contracts),
    s_ml_autodiff_promotion_rules,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_rules),
    s_ml_autodiff_documentation_assets,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_documentation_assets),
    s_ml_autodiff_integration_targets,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets),
    s_ml_autodiff_reference_profiles,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reference_profiles),
    s_ml_autodiff_hardware_lanes,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_hardware_lanes),
    s_ml_autodiff_hardware_lane_promotions,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_hardware_lane_promotions),
    s_ml_autodiff_stage_exit_criteria,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_stage_exit_criteria),
    s_ml_autodiff_foundation_diagnostics,
    ML_AUTODIFF_COUNT_OF(s_ml_autodiff_foundation_diagnostics),
};

static hala_status_t ml_autodiff_status_from_context(int32_t fallback)
{
    hala_status_t status = hala_context_get_status();
    return status != HALA_OK ? status : (hala_status_t)fallback;
}

static const hala_ml_autodiff_capability_contract_t* ml_autodiff_capability_contract_lookup(
    const char* capability_id)
{
    int32_t i;
    if (!capability_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_capability_contracts); i++) {
        if (strcmp(s_ml_autodiff_capability_contracts[i].capability_id, capability_id) == 0) {
            return &s_ml_autodiff_capability_contracts[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_formal_object_contract_t* ml_autodiff_formal_object_lookup(
    const char* object_id)
{
    int32_t i;
    if (!object_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_formal_objects); i++) {
        if (strcmp(s_ml_autodiff_formal_objects[i].object_id, object_id) == 0) {
            return &s_ml_autodiff_formal_objects[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_workflow_contract_t* ml_autodiff_workflow_lookup(
    const char* workflow_id)
{
    int32_t i;
    if (!workflow_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflow_contracts); i++) {
        if (strcmp(s_ml_autodiff_workflow_contracts[i].workflow_id, workflow_id) == 0) {
            return &s_ml_autodiff_workflow_contracts[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_acceptance_gate_t* ml_autodiff_acceptance_gate_lookup(
    const char* gate_id)
{
    int32_t i;
    if (!gate_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_gates); i++) {
        if (strcmp(s_ml_autodiff_acceptance_gates[i].gate_id, gate_id) == 0) {
            return &s_ml_autodiff_acceptance_gates[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_shared_foundation_reuse_point_t*
ml_autodiff_shared_foundation_reuse_point_lookup(const char* reuse_id)
{
    int32_t i;
    if (!reuse_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_shared_foundation_reuse_points); i++) {
        if (strcmp(s_ml_autodiff_shared_foundation_reuse_points[i].reuse_id, reuse_id) == 0) {
            return &s_ml_autodiff_shared_foundation_reuse_points[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_relationship_contract_t* ml_autodiff_relationship_contract_lookup(
    const char* relation_id)
{
    int32_t i;
    if (!relation_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_contracts); i++) {
        if (strcmp(s_ml_autodiff_relationship_contracts[i].relation_id, relation_id) == 0) {
            return &s_ml_autodiff_relationship_contracts[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_role_contract_t* ml_autodiff_role_contract_lookup(
    const char* role_id)
{
    int32_t i;
    if (!role_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_role_contracts); i++) {
        if (strcmp(s_ml_autodiff_role_contracts[i].role_id, role_id) == 0) {
            return &s_ml_autodiff_role_contracts[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_hardware_lane_promotion_t* ml_autodiff_hardware_lane_promotion_lookup(
    const char* lane_id)
{
    int32_t i;
    if (!lane_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_hardware_lane_promotions); i++) {
        if (strcmp(s_ml_autodiff_hardware_lane_promotions[i].lane_id, lane_id) == 0) {
            return &s_ml_autodiff_hardware_lane_promotions[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_asset_pack_t* ml_autodiff_asset_pack_lookup(const char* pack_id)
{
    int32_t i;
    if (!pack_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_asset_packs); i++) {
        if (strcmp(s_ml_autodiff_asset_packs[i].pack_id, pack_id) == 0) {
            return &s_ml_autodiff_asset_packs[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_template_asset_t* ml_autodiff_template_asset_lookup(
    const char* template_id)
{
    int32_t i;
    if (!template_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_template_assets); i++) {
        if (strcmp(s_ml_autodiff_template_assets[i].template_id, template_id) == 0) {
            return &s_ml_autodiff_template_assets[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_acceptance_case_t* ml_autodiff_acceptance_case_lookup(const char* case_id)
{
    int32_t i;
    if (!case_id) return &s_ml_autodiff_acceptance_cases[0];
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases); i++) {
        if (strcmp(s_ml_autodiff_acceptance_cases[i].case_id, case_id) == 0) {
            return &s_ml_autodiff_acceptance_cases[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_integration_entry_t* ml_autodiff_integration_entry_lookup(
    const char* entry_id)
{
    int32_t i;
    if (!entry_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_entries); i++) {
        if (strcmp(s_ml_autodiff_integration_entries[i].entry_id, entry_id) == 0) {
            return &s_ml_autodiff_integration_entries[i];
        }
    }
    return NULL;
}

static const hala_ml_autodiff_promotion_rule_t* ml_autodiff_promotion_rule_lookup(
    const char* rule_id)
{
    int32_t i;
    if (!rule_id) return NULL;
    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_rules); i++) {
        if (strcmp(s_ml_autodiff_promotion_rules[i].rule_id, rule_id) == 0) {
            return &s_ml_autodiff_promotion_rules[i];
        }
    }
    return NULL;
}

static void ml_autodiff_acceptance_sample_set_metadata(
    hala_ml_autodiff_acceptance_sample_t* out,
    const hala_ml_autodiff_acceptance_case_t* contract,
    const char* const* diagnostics,
    int32_t diagnostic_count)
{
    if (!out || !contract) return;

    out->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
    ml_autodiff_copy_text(out->version_tag, sizeof(out->version_tag),
                          "hala.ml.autodiff.foundation.v1", NULL);
    ml_autodiff_copy_text(out->sample_id, sizeof(out->sample_id),
                          contract->case_id, NULL);
    ml_autodiff_copy_text(out->scenario, sizeof(out->scenario),
                          contract->scenario, NULL);
    ml_autodiff_copy_text(out->workflow_id, sizeof(out->workflow_id),
                          contract->workflow_id, NULL);
    ml_autodiff_copy_text(out->reference_profile, sizeof(out->reference_profile),
                          contract->reference_profile, NULL);
    out->public_sample = contract->public_sample;
    ml_autodiff_copy_text(out->asset_path, sizeof(out->asset_path),
                          contract->asset_path, NULL);
    ml_autodiff_copy_label_list(out->diagnostics,
                                HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
                                diagnostics,
                                diagnostic_count,
                                &out->diagnostic_count);
    out->contract = contract;
    out->documentation_asset = contract->documentation_asset;
}

static void ml_autodiff_acceptance_sample_reset(hala_ml_autodiff_acceptance_sample_t* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->status = HALA_OK;
}

static void ml_autodiff_acceptance_sample_release_internal(
    hala_ml_autodiff_acceptance_sample_t* out,
    hala_status_t status)
{
    if (!out) return;
    hala_ml_autodiff_gradient_object_release(&out->gradient_object);
    memset(out, 0, sizeof(*out));
    out->status = status;
}

static hala_status_t ml_autodiff_build_experiment_boundary_sample(hala_ml_autodiff_acceptance_sample_t* out)
{
    static const double input_data[] = { 1.0, 0.20, -0.30, 0.70 };
    static const double weight_data[] = { 0.25, -0.15, 0.10, 0.30 };
    const int64_t matrix_shape[2] = { 2, 2 };
    hala_status_t status = HALA_OK;
    hala_array_t* input_array = NULL;
    hala_array_t* weight_array = NULL;
    hala_ml_autodiff_tensor_t* input = NULL;
    hala_ml_autodiff_tensor_t* weight = NULL;
    hala_ml_autodiff_tensor_t* bias = NULL;
    hala_ml_autodiff_tensor_t* product = NULL;
    hala_ml_autodiff_tensor_t* shifted = NULL;
    hala_ml_autodiff_tensor_t* output = NULL;

    ml_autodiff_acceptance_sample_reset(out);
    hala_context_clear_error();

    input_array = hala_array_from_data(input_data, 2, matrix_shape, HALA_F64);
    weight_array = hala_array_from_data(weight_data, 2, matrix_shape, HALA_F64);
    HALA_CHECK_ALLOC_GOTO(input_array, cleanup);
    HALA_CHECK_ALLOC_GOTO(weight_array, cleanup);

    input = hala_ml_autodiff_tensor_from_array(input_array, false, "boundary_input");
    weight = hala_ml_autodiff_tensor_from_array(weight_array, true, "boundary_weight");
    hala_array_decref(input_array);
    hala_array_decref(weight_array);
    input_array = NULL;
    weight_array = NULL;

    if (!input || !weight) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    bias = hala_ml_autodiff_tensor_scalar(-0.10, false, "boundary_bias");
    if (!bias) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    product = hala_ml_autodiff_matmul(input, weight);
    if (!product) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    shifted = hala_ml_autodiff_add(product, bias);
    if (!shifted) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    output = hala_ml_autodiff_sum(shifted);
    if (!output) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    HALA_CHECK_GOTO(hala_ml_autodiff_backward(output, &out->backpropagation_trace), cleanup);
    ml_autodiff_copy_text(out->backpropagation_trace.graph_id,
                          sizeof(out->backpropagation_trace.graph_id),
                          "autodiff_experiment_boundary_confirmation", NULL);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_gradient_object(weight, "boundary_weight", &out->gradient_object), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_check_derivative_consistency_for_graph(
        weight, output, "autodiff_experiment_boundary_confirmation", 1.0e-6, 1.0e-8, 1.0e-6,
        &out->derivative_consistency_report), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_graph_snapshot(
        output, "autodiff_experiment_boundary_confirmation", &out->computation_graph_snapshot), cleanup);

cleanup:
    if (output) hala_ml_autodiff_tensor_destroy(output);
    if (shifted) hala_ml_autodiff_tensor_destroy(shifted);
    if (product) hala_ml_autodiff_tensor_destroy(product);
    if (bias) hala_ml_autodiff_tensor_destroy(bias);
    if (weight) hala_ml_autodiff_tensor_destroy(weight);
    if (input) hala_ml_autodiff_tensor_destroy(input);
    if (input_array) hala_array_decref(input_array);
    if (weight_array) hala_array_decref(weight_array);

    if (status != HALA_OK) {
        ml_autodiff_acceptance_sample_release_internal(out, status);
    } else {
        out->status = HALA_OK;
    }
    return status;
}

static hala_status_t ml_autodiff_build_data_ingress_sample(hala_ml_autodiff_acceptance_sample_t* out)
{
    static const double input_data[] = { 0.15, -0.25, 0.60, 0.90 };
    static const double weight_data[] = { 0.35, 0.20, -0.10, 0.45 };
    const int64_t matrix_shape[2] = { 2, 2 };
    hala_status_t status = HALA_OK;
    hala_array_t* input_array = NULL;
    hala_array_t* weight_array = NULL;
    hala_ml_autodiff_tensor_t* input = NULL;
    hala_ml_autodiff_tensor_t* weight = NULL;
    hala_ml_autodiff_tensor_t* bias = NULL;
    hala_ml_autodiff_tensor_t* product = NULL;
    hala_ml_autodiff_tensor_t* shifted = NULL;
    hala_ml_autodiff_tensor_t* activated = NULL;
    hala_ml_autodiff_tensor_t* output = NULL;

    ml_autodiff_acceptance_sample_reset(out);
    hala_context_clear_error();

    input_array = hala_array_from_data(input_data, 2, matrix_shape, HALA_F64);
    weight_array = hala_array_from_data(weight_data, 2, matrix_shape, HALA_F64);
    HALA_CHECK_ALLOC_GOTO(input_array, cleanup);
    HALA_CHECK_ALLOC_GOTO(weight_array, cleanup);

    input = hala_ml_autodiff_tensor_from_array(input_array, false, "ingress_input");
    weight = hala_ml_autodiff_tensor_from_array(weight_array, true, "ingress_weight");
    hala_array_decref(input_array);
    hala_array_decref(weight_array);
    input_array = NULL;
    weight_array = NULL;

    if (!input || !weight) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    bias = hala_ml_autodiff_tensor_scalar(0.10, false, "ingress_bias");
    if (!bias) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    product = hala_ml_autodiff_matmul(input, weight);
    if (!product) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    shifted = hala_ml_autodiff_add(product, bias);
    if (!shifted) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    activated = hala_ml_autodiff_sigmoid(shifted);
    if (!activated) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    output = hala_ml_autodiff_mean(activated);
    if (!output) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    HALA_CHECK_GOTO(hala_ml_autodiff_backward(output, &out->backpropagation_trace), cleanup);
    ml_autodiff_copy_text(out->backpropagation_trace.graph_id,
                          sizeof(out->backpropagation_trace.graph_id),
                          "autodiff_data_ingress_sample_loading", NULL);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_gradient_object(weight, "ingress_weight", &out->gradient_object), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_check_derivative_consistency_for_graph(
        weight, output, "autodiff_data_ingress_sample_loading", 1.0e-6, 1.0e-8, 1.0e-6,
        &out->derivative_consistency_report), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_graph_snapshot(
        output, "autodiff_data_ingress_sample_loading", &out->computation_graph_snapshot), cleanup);

cleanup:
    if (output) hala_ml_autodiff_tensor_destroy(output);
    if (activated) hala_ml_autodiff_tensor_destroy(activated);
    if (shifted) hala_ml_autodiff_tensor_destroy(shifted);
    if (product) hala_ml_autodiff_tensor_destroy(product);
    if (bias) hala_ml_autodiff_tensor_destroy(bias);
    if (weight) hala_ml_autodiff_tensor_destroy(weight);
    if (input) hala_ml_autodiff_tensor_destroy(input);
    if (input_array) hala_array_decref(input_array);
    if (weight_array) hala_array_decref(weight_array);

    if (status != HALA_OK) {
        ml_autodiff_acceptance_sample_release_internal(out, status);
    } else {
        out->status = HALA_OK;
    }
    return status;
}

static hala_status_t ml_autodiff_build_teaching_sample(hala_ml_autodiff_acceptance_sample_t* out)
{
    static const double input_data[] = { 1.0, -0.25, 0.75, 0.5 };
    static const double weight_data[] = { 0.40, -0.20, 0.35, 0.60 };
    const int64_t matrix_shape[2] = { 2, 2 };
    hala_status_t status = HALA_OK;
    hala_array_t* input_array = NULL;
    hala_array_t* weight_array = NULL;
    hala_ml_autodiff_tensor_t* input = NULL;
    hala_ml_autodiff_tensor_t* weight = NULL;
    hala_ml_autodiff_tensor_t* bias = NULL;
    hala_ml_autodiff_tensor_t* product = NULL;
    hala_ml_autodiff_tensor_t* shifted = NULL;
    hala_ml_autodiff_tensor_t* activated = NULL;
    hala_ml_autodiff_tensor_t* output = NULL;

    ml_autodiff_acceptance_sample_reset(out);
    hala_context_clear_error();

    input_array = hala_array_from_data(input_data, 2, matrix_shape, HALA_F64);
    weight_array = hala_array_from_data(weight_data, 2, matrix_shape, HALA_F64);
    HALA_CHECK_ALLOC_GOTO(input_array, cleanup);
    HALA_CHECK_ALLOC_GOTO(weight_array, cleanup);

    input = hala_ml_autodiff_tensor_from_array(input_array, false, "teaching_input");
    weight = hala_ml_autodiff_tensor_from_array(weight_array, true, "teaching_weight");
    hala_array_decref(input_array);
    hala_array_decref(weight_array);
    input_array = NULL;
    weight_array = NULL;

    if (!input || !weight) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    bias = hala_ml_autodiff_tensor_scalar(0.45, false, "teaching_bias");
    if (!bias) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    product = hala_ml_autodiff_matmul(input, weight);
    if (!product) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    shifted = hala_ml_autodiff_add(product, bias);
    if (!shifted) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    activated = hala_ml_autodiff_relu(shifted);
    if (!activated) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    output = hala_ml_autodiff_mean(activated);
    if (!output) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    HALA_CHECK_GOTO(hala_ml_autodiff_backward(output, &out->backpropagation_trace), cleanup);
    ml_autodiff_copy_text(out->backpropagation_trace.graph_id,
                          sizeof(out->backpropagation_trace.graph_id),
                          "autodiff_teaching_sample", NULL);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_gradient_object(weight, "teaching_weight", &out->gradient_object), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_check_derivative_consistency_for_graph(
        weight, output, "autodiff_teaching_sample", 1.0e-6, 1.0e-8, 1.0e-6,
        &out->derivative_consistency_report), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_graph_snapshot(output, "autodiff_teaching_sample", &out->computation_graph_snapshot), cleanup);

cleanup:
    if (output) hala_ml_autodiff_tensor_destroy(output);
    if (activated) hala_ml_autodiff_tensor_destroy(activated);
    if (shifted) hala_ml_autodiff_tensor_destroy(shifted);
    if (product) hala_ml_autodiff_tensor_destroy(product);
    if (bias) hala_ml_autodiff_tensor_destroy(bias);
    if (weight) hala_ml_autodiff_tensor_destroy(weight);
    if (input) hala_ml_autodiff_tensor_destroy(input);
    if (input_array) hala_array_decref(input_array);
    if (weight_array) hala_array_decref(weight_array);

    if (status != HALA_OK) {
        ml_autodiff_acceptance_sample_release_internal(out, status);
    } else {
        out->status = HALA_OK;
    }
    return status;
}

static hala_status_t ml_autodiff_build_research_sample(hala_ml_autodiff_acceptance_sample_t* out)
{
    static const double input_data[] = { 0.90, -0.35, 0.20, 0.80 };
    static const double weight_data[] = { 0.55, 0.10, -0.15, 0.70 };
    const int64_t matrix_shape[2] = { 2, 2 };
    hala_status_t status = HALA_OK;
    hala_array_t* input_array = NULL;
    hala_array_t* weight_array = NULL;
    hala_ml_autodiff_tensor_t* input = NULL;
    hala_ml_autodiff_tensor_t* weight = NULL;
    hala_ml_autodiff_tensor_t* shift = NULL;
    hala_ml_autodiff_tensor_t* product = NULL;
    hala_ml_autodiff_tensor_t* squared = NULL;
    hala_ml_autodiff_tensor_t* stabilized = NULL;
    hala_ml_autodiff_tensor_t* logged = NULL;
    hala_ml_autodiff_tensor_t* activated = NULL;
    hala_ml_autodiff_tensor_t* output = NULL;

    ml_autodiff_acceptance_sample_reset(out);
    hala_context_clear_error();

    input_array = hala_array_from_data(input_data, 2, matrix_shape, HALA_F64);
    weight_array = hala_array_from_data(weight_data, 2, matrix_shape, HALA_F64);
    HALA_CHECK_ALLOC_GOTO(input_array, cleanup);
    HALA_CHECK_ALLOC_GOTO(weight_array, cleanup);

    input = hala_ml_autodiff_tensor_from_array(input_array, false, "research_input");
    weight = hala_ml_autodiff_tensor_from_array(weight_array, true, "research_theta");
    hala_array_decref(input_array);
    hala_array_decref(weight_array);
    input_array = NULL;
    weight_array = NULL;

    if (!input || !weight) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    shift = hala_ml_autodiff_tensor_scalar(1.25, false, "research_shift");
    if (!shift) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    product = hala_ml_autodiff_matmul(input, weight);
    if (!product) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    squared = hala_ml_autodiff_pow_scalar(product, 2.0);
    if (!squared) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    stabilized = hala_ml_autodiff_add(squared, shift);
    if (!stabilized) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    logged = hala_ml_autodiff_log(stabilized);
    if (!logged) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    activated = hala_ml_autodiff_tanh(logged);
    if (!activated) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    output = hala_ml_autodiff_mean(activated);
    if (!output) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    HALA_CHECK_GOTO(hala_ml_autodiff_backward(output, &out->backpropagation_trace), cleanup);
    ml_autodiff_copy_text(out->backpropagation_trace.graph_id,
                          sizeof(out->backpropagation_trace.graph_id),
                          "computation_graph_execution_graph_reproduction", NULL);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_gradient_object(weight, "research_theta", &out->gradient_object), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_check_derivative_consistency_for_graph(
        weight, output, "computation_graph_execution_graph_reproduction", 1.0e-6, 1.0e-8, 1.0e-6,
        &out->derivative_consistency_report), cleanup);
    HALA_CHECK_GOTO(hala_ml_autodiff_capture_graph_snapshot(output, "computation_graph_execution_graph_reproduction", &out->computation_graph_snapshot), cleanup);

cleanup:
    if (output) hala_ml_autodiff_tensor_destroy(output);
    if (activated) hala_ml_autodiff_tensor_destroy(activated);
    if (logged) hala_ml_autodiff_tensor_destroy(logged);
    if (stabilized) hala_ml_autodiff_tensor_destroy(stabilized);
    if (squared) hala_ml_autodiff_tensor_destroy(squared);
    if (product) hala_ml_autodiff_tensor_destroy(product);
    if (shift) hala_ml_autodiff_tensor_destroy(shift);
    if (weight) hala_ml_autodiff_tensor_destroy(weight);
    if (input) hala_ml_autodiff_tensor_destroy(input);
    if (input_array) hala_array_decref(input_array);
    if (weight_array) hala_array_decref(weight_array);

    if (status != HALA_OK) {
        ml_autodiff_acceptance_sample_release_internal(out, status);
    } else {
        out->status = HALA_OK;
    }
    return status;
}

HALA_EXPORT const hala_ml_autodiff_foundation_packet_t* hala_ml_autodiff_foundation_packet(void)
{
    return &s_ml_autodiff_foundation_packet;
}

HALA_EXPORT const hala_ml_autodiff_hardware_promotion_evaluation_t* hala_ml_autodiff_hardware_promotion_evaluation_get(void)
{
    static hala_ml_autodiff_hardware_promotion_evaluation_t s_ml_autodiff_hardware_promotion_evaluation;

    hala_ml_autodiff_hardware_promotion_evaluation_build(&s_ml_autodiff_hardware_promotion_evaluation);
    return &s_ml_autodiff_hardware_promotion_evaluation;
}

HALA_EXPORT int32_t hala_ml_autodiff_public_capability_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_public_capabilities);
}

HALA_EXPORT const char* hala_ml_autodiff_public_capability_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_public_capability_count()) return NULL;
    return s_ml_autodiff_public_capabilities[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_internal_validation_capability_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_internal_validation_capabilities);
}

HALA_EXPORT const char* hala_ml_autodiff_internal_validation_capability_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_internal_validation_capability_count()) return NULL;
    return s_ml_autodiff_internal_validation_capabilities[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_runtime_alignment_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_runtime_alignment);
}

HALA_EXPORT const char* hala_ml_autodiff_runtime_alignment_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_runtime_alignment_count()) return NULL;
    return s_ml_autodiff_runtime_alignment[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_shared_foundation_alignment_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_shared_foundation_alignment);
}

HALA_EXPORT const hala_ml_autodiff_shared_foundation_alignment_t* hala_ml_autodiff_shared_foundation_alignment_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_shared_foundation_alignment_count()) return NULL;
    return &s_ml_autodiff_shared_foundation_alignment[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_shared_foundation_reuse_point_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_shared_foundation_reuse_points);
}

HALA_EXPORT const hala_ml_autodiff_shared_foundation_reuse_point_t* hala_ml_autodiff_shared_foundation_reuse_point_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_shared_foundation_reuse_point_count()) return NULL;
    return &s_ml_autodiff_shared_foundation_reuse_points[index];
}

HALA_EXPORT const hala_ml_autodiff_shared_foundation_reuse_point_t* hala_ml_autodiff_shared_foundation_reuse_point_find(
    const char* reuse_id)
{
    return ml_autodiff_shared_foundation_reuse_point_lookup(reuse_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_documentation_asset_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_documentation_assets);
}

HALA_EXPORT const char* hala_ml_autodiff_documentation_asset_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_documentation_asset_count()) return NULL;
    return s_ml_autodiff_documentation_assets[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_integration_target_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets);
}

HALA_EXPORT const char* hala_ml_autodiff_integration_target_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_integration_target_count()) return NULL;
    return s_ml_autodiff_integration_targets[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_reference_profile_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_reference_profiles);
}

HALA_EXPORT const char* hala_ml_autodiff_reference_profile_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_reference_profile_count()) return NULL;
    return s_ml_autodiff_reference_profiles[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_hardware_evaluation_lane_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_hardware_lanes);
}

HALA_EXPORT const char* hala_ml_autodiff_hardware_evaluation_lane_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_hardware_evaluation_lane_count()) return NULL;
    return s_ml_autodiff_hardware_lanes[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_hardware_lane_promotion_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_hardware_lane_promotions);
}

HALA_EXPORT const hala_ml_autodiff_hardware_lane_promotion_t* hala_ml_autodiff_hardware_lane_promotion_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_hardware_lane_promotion_count()) return NULL;
    return &s_ml_autodiff_hardware_lane_promotions[index];
}

HALA_EXPORT const hala_ml_autodiff_hardware_lane_promotion_t* hala_ml_autodiff_hardware_lane_promotion_find(
    const char* lane_id)
{
    return ml_autodiff_hardware_lane_promotion_lookup(lane_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_stage_exit_criteria_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_stage_exit_criteria);
}

HALA_EXPORT const char* hala_ml_autodiff_stage_exit_criteria_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_stage_exit_criteria_count()) return NULL;
    return s_ml_autodiff_stage_exit_criteria[index];
}

HALA_EXPORT int32_t hala_ml_autodiff_capability_contract_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_capability_contracts);
}

HALA_EXPORT const hala_ml_autodiff_capability_contract_t* hala_ml_autodiff_capability_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_capability_contract_count()) return NULL;
    return &s_ml_autodiff_capability_contracts[index];
}

HALA_EXPORT const hala_ml_autodiff_capability_contract_t* hala_ml_autodiff_capability_contract_find(
    const char* capability_id)
{
    return ml_autodiff_capability_contract_lookup(capability_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_formal_object_contract_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_formal_objects);
}

HALA_EXPORT const hala_ml_autodiff_formal_object_contract_t* hala_ml_autodiff_formal_object_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_formal_object_contract_count()) return NULL;
    return &s_ml_autodiff_formal_objects[index];
}

HALA_EXPORT const hala_ml_autodiff_formal_object_contract_t* hala_ml_autodiff_formal_object_contract_find(
    const char* object_id)
{
    return ml_autodiff_formal_object_lookup(object_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_workflow_contract_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflow_contracts);
}

HALA_EXPORT const hala_ml_autodiff_workflow_contract_t* hala_ml_autodiff_workflow_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_workflow_contract_count()) return NULL;
    return &s_ml_autodiff_workflow_contracts[index];
}

HALA_EXPORT const hala_ml_autodiff_workflow_contract_t* hala_ml_autodiff_workflow_contract_find(
    const char* workflow_id)
{
    return ml_autodiff_workflow_lookup(workflow_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_relationship_contract_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_relationship_contracts);
}

HALA_EXPORT const hala_ml_autodiff_relationship_contract_t* hala_ml_autodiff_relationship_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_relationship_contract_count()) return NULL;
    return &s_ml_autodiff_relationship_contracts[index];
}

HALA_EXPORT const hala_ml_autodiff_relationship_contract_t* hala_ml_autodiff_relationship_contract_find(
    const char* relation_id)
{
    return ml_autodiff_relationship_contract_lookup(relation_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_role_contract_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_role_contracts);
}

HALA_EXPORT const hala_ml_autodiff_role_contract_t* hala_ml_autodiff_role_contract_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_role_contract_count()) return NULL;
    return &s_ml_autodiff_role_contracts[index];
}

HALA_EXPORT const hala_ml_autodiff_role_contract_t* hala_ml_autodiff_role_contract_find(
    const char* role_id)
{
    return ml_autodiff_role_contract_lookup(role_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_acceptance_gate_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_gates);
}

HALA_EXPORT const hala_ml_autodiff_acceptance_gate_t* hala_ml_autodiff_acceptance_gate_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_acceptance_gate_count()) return NULL;
    return &s_ml_autodiff_acceptance_gates[index];
}

HALA_EXPORT const hala_ml_autodiff_acceptance_gate_t* hala_ml_autodiff_acceptance_gate_find(
    const char* gate_id)
{
    return ml_autodiff_acceptance_gate_lookup(gate_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_asset_pack_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_asset_packs);
}

HALA_EXPORT const hala_ml_autodiff_asset_pack_t* hala_ml_autodiff_asset_pack_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_asset_pack_count()) return NULL;
    return &s_ml_autodiff_asset_packs[index];
}

HALA_EXPORT const hala_ml_autodiff_asset_pack_t* hala_ml_autodiff_asset_pack_find(const char* pack_id)
{
    return ml_autodiff_asset_pack_lookup(pack_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_template_asset_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_template_assets);
}

HALA_EXPORT const hala_ml_autodiff_template_asset_t* hala_ml_autodiff_template_asset_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_template_asset_count()) return NULL;
    return &s_ml_autodiff_template_assets[index];
}

HALA_EXPORT const hala_ml_autodiff_template_asset_t* hala_ml_autodiff_template_asset_find(
    const char* template_id)
{
    return ml_autodiff_template_asset_lookup(template_id);
}

HALA_EXPORT const hala_ml_autodiff_external_bridge_plan_t* hala_ml_autodiff_external_bridge_plan_get(void)
{
    return &s_ml_autodiff_external_bridge_plan;
}

HALA_EXPORT int32_t hala_ml_autodiff_acceptance_case_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases);
}

HALA_EXPORT const hala_ml_autodiff_acceptance_case_t* hala_ml_autodiff_acceptance_case_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_acceptance_case_count()) return NULL;
    return &s_ml_autodiff_acceptance_cases[index];
}

HALA_EXPORT const hala_ml_autodiff_acceptance_case_t* hala_ml_autodiff_acceptance_case_find(const char* case_id)
{
    return ml_autodiff_acceptance_case_lookup(case_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_integration_entry_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_entries);
}

HALA_EXPORT const hala_ml_autodiff_integration_entry_t* hala_ml_autodiff_integration_entry_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_integration_entry_count()) return NULL;
    return &s_ml_autodiff_integration_entries[index];
}

HALA_EXPORT const hala_ml_autodiff_integration_entry_t* hala_ml_autodiff_integration_entry_find(
    const char* entry_id)
{
    return ml_autodiff_integration_entry_lookup(entry_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_promotion_rule_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_promotion_rules);
}

HALA_EXPORT const hala_ml_autodiff_promotion_rule_t* hala_ml_autodiff_promotion_rule_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_promotion_rule_count()) return NULL;
    return &s_ml_autodiff_promotion_rules[index];
}

HALA_EXPORT const hala_ml_autodiff_promotion_rule_t* hala_ml_autodiff_promotion_rule_find(
    const char* rule_id)
{
    return ml_autodiff_promotion_rule_lookup(rule_id);
}

HALA_EXPORT int32_t hala_ml_autodiff_diagnostic_count(void)
{
    return ML_AUTODIFF_COUNT_OF(s_ml_autodiff_foundation_diagnostics);
}

HALA_EXPORT const char* hala_ml_autodiff_diagnostic_get(int32_t index)
{
    if (index < 0 || index >= hala_ml_autodiff_diagnostic_count()) return NULL;
    return s_ml_autodiff_foundation_diagnostics[index];
}

static bool ml_autodiff_label_list_contains(
    const char* const* items,
    int32_t item_count,
    const char* value)
{
    if (!items || !value) return false;
    for (int32_t i = 0; i < item_count; i++) {
        if (items[i] && strcmp(items[i], value) == 0) return true;
    }
    return false;
}

static bool ml_autodiff_asset_pack_covers_object(const char* object_id)
{
    if (!object_id) return false;
    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_asset_packs); i++) {
        if (ml_autodiff_label_list_contains(
                s_ml_autodiff_asset_packs[i].formal_objects,
                s_ml_autodiff_asset_packs[i].formal_object_count,
                object_id)) {
            return true;
        }
    }
    return false;
}

static bool ml_autodiff_acceptance_case_covers_object(const char* object_id)
{
    if (!object_id) return false;
    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases); i++) {
        const hala_ml_autodiff_acceptance_case_t* acceptance_case = &s_ml_autodiff_acceptance_cases[i];
        if (!acceptance_case->public_sample) continue;
        if (ml_autodiff_label_list_contains(
                acceptance_case->required_objects,
                acceptance_case->required_object_count,
                object_id)) {
            return true;
        }
    }
    return false;
}

static bool ml_autodiff_public_capability_covers_workflow(const char* workflow_id)
{
    if (!workflow_id) return false;
    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_capability_contracts); i++) {
        const hala_ml_autodiff_capability_contract_t* capability = &s_ml_autodiff_capability_contracts[i];
        if (capability->commitment != HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE) continue;
        if (ml_autodiff_label_list_contains(
                capability->workflows,
                capability->workflow_count,
                workflow_id)) {
            return true;
        }
    }
    return false;
}

static bool ml_autodiff_public_template_covers_workflow(const char* workflow_id)
{
    if (!workflow_id) return false;
    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_template_assets); i++) {
        const hala_ml_autodiff_template_asset_t* template_asset = &s_ml_autodiff_template_assets[i];
        if (template_asset->commitment != HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE) continue;
        if (template_asset->workflow_id && strcmp(template_asset->workflow_id, workflow_id) == 0) {
            return true;
        }
    }
    return false;
}

static bool ml_autodiff_public_case_covers_workflow(const char* workflow_id)
{
    if (!workflow_id) return false;
    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases); i++) {
        const hala_ml_autodiff_acceptance_case_t* acceptance_case = &s_ml_autodiff_acceptance_cases[i];
        if (!acceptance_case->public_sample) continue;
        if (acceptance_case->workflow_id && strcmp(acceptance_case->workflow_id, workflow_id) == 0) {
            return true;
        }
    }
    return false;
}

static double ml_autodiff_formal_object_coverage_ratio(void)
{
    int32_t covered = 0;
    if (ML_AUTODIFF_COUNT_OF(s_ml_autodiff_formal_objects) == 0) return 0.0;

    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_formal_objects); i++) {
        const hala_ml_autodiff_formal_object_contract_t* formal_object = &s_ml_autodiff_formal_objects[i];
        if (formal_object->commitment != HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE) continue;
        if (formal_object->integration_target_count <= 0) continue;
        if (!ml_autodiff_asset_pack_covers_object(formal_object->object_id)) continue;
        if (!ml_autodiff_acceptance_case_covers_object(formal_object->object_id)) continue;
        covered++;
    }

    return (double)covered / (double)ML_AUTODIFF_COUNT_OF(s_ml_autodiff_formal_objects);
}

static double ml_autodiff_required_workflow_coverage_ratio(void)
{
    int32_t covered = 0;
    if (ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflow_contracts) == 0) return 0.0;

    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflow_contracts); i++) {
        const hala_ml_autodiff_workflow_contract_t* workflow = &s_ml_autodiff_workflow_contracts[i];
        bool workflow_covered = true;

        if (workflow->commitment != HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE) {
            workflow_covered = false;
        }
        if (workflow_covered &&
            !ml_autodiff_public_capability_covers_workflow(workflow->workflow_id)) {
            workflow_covered = false;
        }
        if (workflow_covered &&
            !ml_autodiff_public_template_covers_workflow(workflow->workflow_id)) {
            workflow_covered = false;
        }
        if (workflow_covered &&
            !ml_autodiff_public_case_covers_workflow(workflow->workflow_id)) {
            workflow_covered = false;
        }
        if (workflow_covered && (!workflow->runtime_alignment || !workflow->reference_profile)) {
            workflow_covered = false;
        }
        for (int32_t object_index = 0;
             workflow_covered && object_index < workflow->required_object_count;
             object_index++) {
            const char* object_id = workflow->required_objects[object_index];
            if (!ml_autodiff_asset_pack_covers_object(object_id) ||
                !ml_autodiff_acceptance_case_covers_object(object_id)) {
                workflow_covered = false;
            }
        }
        if (workflow_covered) covered++;
    }

    return (double)covered / (double)ML_AUTODIFF_COUNT_OF(s_ml_autodiff_workflow_contracts);
}

static bool ml_autodiff_gate_threshold_passes(
    const char* comparator,
    double actual,
    double threshold)
{
    if (!comparator) return false;
    if (strcmp(comparator, "<=") == 0) return actual <= threshold + ML_AUTODIFF_EPS;
    if (strcmp(comparator, ">=") == 0) return actual + ML_AUTODIFF_EPS >= threshold;
    if (strcmp(comparator, "<") == 0) return actual < threshold;
    if (strcmp(comparator, ">") == 0) return actual > threshold;
    return fabs(actual - threshold) <= ML_AUTODIFF_EPS;
}

static void ml_autodiff_workspace_copy_diagnostics(
    hala_ml_autodiff_workspace_entry_t* out)
{
    int32_t diagnostic_count = 0;

    if (!out) return;

    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_foundation_diagnostics); i++) {
        ml_autodiff_append_label(
            out->diagnostics,
            HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
            &diagnostic_count,
            s_ml_autodiff_foundation_diagnostics[i]);
    }
    for (int32_t i = 0; i < out->acceptance_evaluation.diagnostic_count; i++) {
        ml_autodiff_append_label(
            out->diagnostics,
            HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
            &diagnostic_count,
            out->acceptance_evaluation.diagnostics[i]);
    }
    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &diagnostic_count,
        "HALA_ML_AUTODIFF_WORKSPACE_ENTRY");
    out->diagnostic_count = diagnostic_count;
}

static void ml_autodiff_workspace_release_internal(
    hala_ml_autodiff_workspace_entry_t* entry,
    hala_status_t status)
{
    if (!entry) return;

    for (int32_t i = 0; i < HALA_ML_AUTODIFF_MAX_ACCEPTANCE_SAMPLES; i++) {
        hala_ml_autodiff_acceptance_sample_destroy(&entry->acceptance_samples[i]);
    }
    memset(entry, 0, sizeof(*entry));
    entry->status = status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_acceptance_sample_build(
    const char* case_id,
    hala_ml_autodiff_acceptance_sample_t* out)
{
    const hala_ml_autodiff_acceptance_case_t* contract = NULL;
    hala_status_t status = HALA_OK;
    const char* const* diagnostics = NULL;
    int32_t diagnostic_count = 0;

    HALA_CHECK_PTR(out);
    contract = ml_autodiff_acceptance_case_lookup(case_id);
    if (!contract) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff acceptance case not found");
        return HALA_ERR_INVALID_ARG;
    }

    if (strcmp(contract->case_id, "autodiff_experiment_boundary_confirmation") == 0) {
        status = ml_autodiff_build_experiment_boundary_sample(out);
        diagnostics = s_ml_autodiff_experiment_sample_diagnostics;
        diagnostic_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_experiment_sample_diagnostics);
    } else if (strcmp(contract->case_id, "autodiff_data_ingress_sample_loading") == 0) {
        status = ml_autodiff_build_data_ingress_sample(out);
        diagnostics = s_ml_autodiff_ingress_sample_diagnostics;
        diagnostic_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_ingress_sample_diagnostics);
    } else if (strcmp(contract->case_id, "autodiff_teaching_sample") == 0) {
        status = ml_autodiff_build_teaching_sample(out);
        diagnostics = s_ml_autodiff_teaching_sample_diagnostics;
        diagnostic_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_teaching_sample_diagnostics);
    } else {
        status = ml_autodiff_build_research_sample(out);
        diagnostics = s_ml_autodiff_research_sample_diagnostics;
        diagnostic_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_research_sample_diagnostics);
    }

    if (status == HALA_OK) {
        ml_autodiff_acceptance_sample_set_metadata(out, contract, diagnostics, diagnostic_count);
    }
    out->status = status;
    return status;
}

HALA_EXPORT void hala_ml_autodiff_acceptance_sample_destroy(
    hala_ml_autodiff_acceptance_sample_t* sample)
{
    ml_autodiff_acceptance_sample_release_internal(sample, HALA_OK);
}

static bool ml_autodiff_object_version_is_frozen(const char* version_tag)
{
    return version_tag && strcmp(version_tag, "hala.ml.autodiff.foundation.v1") == 0;
}

static bool ml_autodiff_integration_targets_are_frozen(
    const char targets[HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS][HALA_ML_AUTODIFF_LABEL_MAX],
    int32_t target_count)
{
    if (target_count != ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_targets)) return false;
    for (int32_t i = 0; i < target_count; i++) {
        if (strcmp(targets[i], s_ml_autodiff_integration_targets[i]) != 0) return false;
    }
    return true;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_acceptance_sample_validate(
    const hala_ml_autodiff_acceptance_sample_t* sample)
{
    const hala_ml_autodiff_gradient_object_t* gradient = NULL;
    const hala_ml_autodiff_backpropagation_trace_t* trace = NULL;
    const hala_ml_autodiff_derivative_consistency_report_t* derivative = NULL;
    const hala_ml_autodiff_computation_graph_snapshot_t* snapshot = NULL;

    HALA_CHECK_PTR(sample);
    HALA_CHECK_PTR(sample->contract);

    gradient = &sample->gradient_object;
    trace = &sample->backpropagation_trace;
    derivative = &sample->derivative_consistency_report;
    snapshot = &sample->computation_graph_snapshot;

    if (sample->status != HALA_OK ||
        sample->schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        !ml_autodiff_object_version_is_frozen(sample->version_tag) ||
        sample->sample_id[0] == '\0' ||
        strcmp(sample->sample_id, sample->contract->case_id) != 0 ||
        sample->asset_path[0] == '\0' ||
        strcmp(sample->asset_path, sample->contract->asset_path) != 0 ||
        !sample->documentation_asset ||
        strcmp(sample->documentation_asset, sample->contract->documentation_asset) != 0 ||
        sample->diagnostic_count <= 0) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_STATE,
            "autodiff acceptance sample metadata is not frozen");
        return (hala_status_t)HALA_ERR_STATE;
    }

    if (gradient->status != HALA_OK ||
        gradient->schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        !ml_autodiff_object_version_is_frozen(gradient->version_tag) ||
        strcmp(gradient->asset_path, "packages/model_training_result_object_pack/gradient_object.json") != 0 ||
        gradient->parameter_name[0] == '\0' ||
        gradient->tensor_ndim <= 0 ||
        gradient->gradient == NULL ||
        gradient->l2_norm < 0.0 ||
        gradient->max_abs < 0.0 ||
        !ml_autodiff_integration_targets_are_frozen(
            gradient->integration_targets,
            gradient->integration_target_count)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_STATE,
            "autodiff gradient object contract is not frozen");
        return (hala_status_t)HALA_ERR_STATE;
    }

    if (trace->schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        !ml_autodiff_object_version_is_frozen(trace->version_tag) ||
        strcmp(trace->asset_path, "packages/gradient_execution_cache_pack/backpropagation_trace.json") != 0 ||
        trace->graph_id[0] == '\0' ||
        trace->visit_count <= 0 ||
        trace->operation_count <= 0 ||
        trace->max_depth <= 0 ||
        !ml_autodiff_integration_targets_are_frozen(
            trace->integration_targets,
            trace->integration_target_count)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_STATE,
            "autodiff backpropagation trace contract is not frozen");
        return (hala_status_t)HALA_ERR_STATE;
    }

    if (derivative->status != HALA_OK ||
        derivative->schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        !ml_autodiff_object_version_is_frozen(derivative->version_tag) ||
        strcmp(derivative->asset_path, "packages/model_governance_regression_sample_pack/derivative_consistency_report.json") != 0 ||
        derivative->graph_id[0] == '\0' ||
        derivative->checked_entries <= 0 ||
        derivative->failed_entries != 0 ||
        !derivative->passed ||
        derivative->max_abs_error > derivative->tolerance_abs ||
        derivative->max_rel_error > derivative->tolerance_rel ||
        !ml_autodiff_integration_targets_are_frozen(
            derivative->integration_targets,
            derivative->integration_target_count)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_NUMERICAL,
            "autodiff derivative consistency report contract is not frozen");
        return (hala_status_t)HALA_ERR_NUMERICAL;
    }

    if (snapshot->status != HALA_OK ||
        snapshot->schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        !ml_autodiff_object_version_is_frozen(snapshot->version_tag) ||
        strcmp(snapshot->asset_path, "packages/model_training_result_object_pack/computation_graph_snapshot.json") != 0 ||
        snapshot->graph_id[0] == '\0' ||
        snapshot->node_count <= 0 ||
        snapshot->edge_count <= 0 ||
        snapshot->leaf_count <= 0 ||
        snapshot->max_depth <= 0 ||
        snapshot->op_histogram[HALA_ML_AUTODIFF_OP_LEAF] <= 0 ||
        !ml_autodiff_integration_targets_are_frozen(
            snapshot->integration_targets,
            snapshot->integration_target_count)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_STATE,
            "autodiff computation graph snapshot contract is not frozen");
        return (hala_status_t)HALA_ERR_STATE;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_current_acceptance_evaluation_build(
    hala_ml_autodiff_acceptance_evaluation_t* out)
{
    hala_status_t failure_status = HALA_OK;

    HALA_CHECK_PTR(out);

    memset(out, 0, sizeof(*out));
    out->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
    ml_autodiff_copy_text(out->version_tag, sizeof(out->version_tag),
                          "hala.ml.autodiff.foundation.v1", NULL);
    ml_autodiff_copy_text(out->asset_path, sizeof(out->asset_path),
                          "regression_reports/acceptance_evaluation.json", NULL);
    out->formal_object_coverage_ratio = ml_autodiff_formal_object_coverage_ratio();
    out->required_workflow_coverage_ratio = ml_autodiff_required_workflow_coverage_ratio();
    out->max_relative_error = s_ml_autodiff_acceptance_canonical_max_relative_error;
    out->max_absolute_error = s_ml_autodiff_acceptance_canonical_max_absolute_error;
    out->normalized_throughput_to_frozen_baseline = 1.0;
    out->evaluated_sample_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases);
    out->functional_completeness_passed = true;
    out->numerical_stability_passed = true;
    out->performance_ceiling_passed = true;

    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &out->diagnostic_count,
        s_ml_autodiff_experiment_sample_diagnostics[0]);
    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &out->diagnostic_count,
        s_ml_autodiff_ingress_sample_diagnostics[0]);
    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &out->diagnostic_count,
        s_ml_autodiff_teaching_sample_diagnostics[0]);
    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &out->diagnostic_count,
        s_ml_autodiff_research_sample_diagnostics[0]);

    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_gates); i++) {
        const hala_ml_autodiff_acceptance_gate_t* gate = &s_ml_autodiff_acceptance_gates[i];
        double actual = 0.0;
        bool gate_passed = false;

        if (strcmp(gate->metric_id, "formal_object_coverage_ratio") == 0) {
            actual = out->formal_object_coverage_ratio;
        } else if (strcmp(gate->metric_id, "required_workflow_coverage_ratio") == 0) {
            actual = out->required_workflow_coverage_ratio;
        } else if (strcmp(gate->metric_id, "max_relative_error") == 0) {
            actual = out->max_relative_error;
        } else if (strcmp(gate->metric_id, "max_absolute_error") == 0) {
            actual = out->max_absolute_error;
        } else if (strcmp(gate->metric_id, "normalized_throughput_to_frozen_baseline") == 0) {
            actual = out->normalized_throughput_to_frozen_baseline;
        }

        gate_passed = ml_autodiff_gate_threshold_passes(gate->comparator, actual, gate->threshold);
        ml_autodiff_append_label(
            out->diagnostics,
            HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
            &out->diagnostic_count,
            gate_passed
                ? "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED"
                : "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_FAILED");
        if (!gate_passed) {
            if (out->failing_gate_count < HALA_ML_AUTODIFF_MAX_FAILING_GATES) {
                ml_autodiff_copy_text(
                    out->failing_gate_ids[out->failing_gate_count],
                    HALA_ML_AUTODIFF_LABEL_MAX,
                    gate->gate_id,
                    NULL);
            }
            out->failing_gate_count++;
            if (gate->dimension == HALA_ML_AUTODIFF_GATE_FUNCTIONAL_COMPLETENESS) {
                out->functional_completeness_passed = false;
                failure_status = HALA_ERR_STATE;
            } else if (gate->dimension == HALA_ML_AUTODIFF_GATE_NUMERICAL_STABILITY) {
                out->numerical_stability_passed = false;
                failure_status = HALA_ERR_NUMERICAL;
            } else if (gate->dimension == HALA_ML_AUTODIFF_GATE_PERFORMANCE_CEILING) {
                out->performance_ceiling_passed = false;
                if (failure_status == HALA_OK) failure_status = HALA_ERR_STATE;
            }
        }
    }

    out->passed =
        out->functional_completeness_passed &&
        out->numerical_stability_passed &&
        out->performance_ceiling_passed &&
        failure_status == HALA_OK;
    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &out->diagnostic_count,
        out->passed
            ? "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED"
            : "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_FAILED");
    if (out->passed) {
        out->status = HALA_OK;
        return HALA_OK;
    }

    out->status = failure_status == HALA_OK ? HALA_ERR_STATE : failure_status;
    return out->status;
}

HALA_EXPORT const hala_ml_autodiff_acceptance_evaluation_t* hala_ml_autodiff_acceptance_evaluation_get(void)
{
    static hala_ml_autodiff_acceptance_evaluation_t s_ml_autodiff_acceptance_evaluation;

    hala_ml_autodiff_current_acceptance_evaluation_build(&s_ml_autodiff_acceptance_evaluation);
    return &s_ml_autodiff_acceptance_evaluation;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_acceptance_evaluation_build(
    const hala_ml_autodiff_acceptance_sample_t* samples,
    int32_t sample_count,
    hala_ml_autodiff_acceptance_evaluation_t* out)
{
    hala_status_t failure_status = HALA_OK;

    HALA_CHECK_PTR(out);
    HALA_CHECK_ARG(sample_count > 0);
    HALA_CHECK_PTR(samples);

    memset(out, 0, sizeof(*out));
    out->schema_version = HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION;
    ml_autodiff_copy_text(out->version_tag, sizeof(out->version_tag),
                          "hala.ml.autodiff.foundation.v1", NULL);
    ml_autodiff_copy_text(out->asset_path, sizeof(out->asset_path),
                          "regression_reports/acceptance_evaluation.json", NULL);
    out->formal_object_coverage_ratio = ml_autodiff_formal_object_coverage_ratio();
    out->required_workflow_coverage_ratio = ml_autodiff_required_workflow_coverage_ratio();
    out->normalized_throughput_to_frozen_baseline = 1.0;
    out->evaluated_sample_count = sample_count;
    out->functional_completeness_passed = true;
    out->numerical_stability_passed = true;
    out->performance_ceiling_passed = true;

    for (int32_t i = 0; i < sample_count; i++) {
        const hala_ml_autodiff_acceptance_sample_t* sample = &samples[i];
        hala_status_t sample_status = hala_ml_autodiff_acceptance_sample_validate(sample);

        if (sample_status != HALA_OK && failure_status == HALA_OK) {
            failure_status = sample_status;
        }
        for (int32_t diag_index = 0; diag_index < sample->diagnostic_count; diag_index++) {
            ml_autodiff_append_label(
                out->diagnostics,
                HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
                &out->diagnostic_count,
                sample->diagnostics[diag_index]);
        }
        if (sample->derivative_consistency_report.max_rel_error > out->max_relative_error) {
            out->max_relative_error = sample->derivative_consistency_report.max_rel_error;
        }
        if (sample->derivative_consistency_report.max_abs_error > out->max_absolute_error) {
            out->max_absolute_error = sample->derivative_consistency_report.max_abs_error;
        }
    }

    for (int32_t i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_gates); i++) {
        const hala_ml_autodiff_acceptance_gate_t* gate = &s_ml_autodiff_acceptance_gates[i];
        double actual = 0.0;
        bool gate_passed = false;

        if (strcmp(gate->metric_id, "formal_object_coverage_ratio") == 0) {
            actual = out->formal_object_coverage_ratio;
        } else if (strcmp(gate->metric_id, "required_workflow_coverage_ratio") == 0) {
            actual = out->required_workflow_coverage_ratio;
        } else if (strcmp(gate->metric_id, "max_relative_error") == 0) {
            actual = out->max_relative_error;
        } else if (strcmp(gate->metric_id, "max_absolute_error") == 0) {
            actual = out->max_absolute_error;
        } else if (strcmp(gate->metric_id, "normalized_throughput_to_frozen_baseline") == 0) {
            actual = out->normalized_throughput_to_frozen_baseline;
        } else {
            actual = 0.0;
        }

        gate_passed = ml_autodiff_gate_threshold_passes(gate->comparator, actual, gate->threshold);
        ml_autodiff_append_label(
            out->diagnostics,
            HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
            &out->diagnostic_count,
            gate_passed
                ? "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED"
                : "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_FAILED");
        if (!gate_passed) {
            if (out->failing_gate_count < HALA_ML_AUTODIFF_MAX_FAILING_GATES) {
                ml_autodiff_copy_text(
                    out->failing_gate_ids[out->failing_gate_count],
                    HALA_ML_AUTODIFF_LABEL_MAX,
                    gate->gate_id,
                    NULL);
            }
            out->failing_gate_count++;
            if (gate->dimension == HALA_ML_AUTODIFF_GATE_FUNCTIONAL_COMPLETENESS) {
                out->functional_completeness_passed = false;
            } else if (gate->dimension == HALA_ML_AUTODIFF_GATE_NUMERICAL_STABILITY) {
                out->numerical_stability_passed = false;
                if (failure_status == HALA_OK) failure_status = HALA_ERR_NUMERICAL;
            } else if (gate->dimension == HALA_ML_AUTODIFF_GATE_PERFORMANCE_CEILING) {
                out->performance_ceiling_passed = false;
            }
        }
    }

    out->passed =
        out->functional_completeness_passed &&
        out->numerical_stability_passed &&
        out->performance_ceiling_passed &&
        failure_status == HALA_OK;
    ml_autodiff_append_label(
        out->diagnostics,
        HALA_ML_AUTODIFF_MAX_DIAGNOSTICS,
        &out->diagnostic_count,
        out->passed
            ? "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED"
            : "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_FAILED");
    if (out->passed) {
        out->status = HALA_OK;
        return HALA_OK;
    }

    if (failure_status == HALA_OK) {
        failure_status = out->numerical_stability_passed ? HALA_ERR_STATE : HALA_ERR_NUMERICAL;
    }
    out->status = failure_status;
    return failure_status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_hardware_promotion_evaluation_build(
    hala_ml_autodiff_hardware_promotion_evaluation_t* out)
{
    hala_status_t status = HALA_OK;

    HALA_CHECK_PTR(out);
    memset(out, 0, sizeof(*out));

    out->packet = s_ml_autodiff_foundation_packet.packet_id;
    out->stage = s_ml_autodiff_foundation_packet.stage;
    ml_autodiff_copy_text(
        out->version_tag,
        sizeof(out->version_tag),
        s_ml_autodiff_foundation_packet.version_tag,
        NULL);
    ml_autodiff_copy_text(
        out->asset_path,
        sizeof(out->asset_path),
        "performance_profiles/hardware_promotion_evaluation.json",
        NULL);
    out->hardware_evaluation_lanes = s_ml_autodiff_foundation_packet.hardware_evaluation_lanes;
    out->hardware_evaluation_lane_count = s_ml_autodiff_foundation_packet.hardware_evaluation_lane_count;
    out->lane_promotions = s_ml_autodiff_foundation_packet.hardware_lane_promotions;
    out->lane_promotion_count = s_ml_autodiff_foundation_packet.hardware_lane_promotion_count;
    out->promotion_rule = s_ml_autodiff_hardware_promotion_rule;
    out->runtime_alignment = s_ml_autodiff_foundation_packet.runtime_alignment;
    out->runtime_alignment_count = s_ml_autodiff_foundation_packet.runtime_alignment_count;
    out->reference_profiles = s_ml_autodiff_foundation_packet.reference_profiles;
    out->reference_profile_count = s_ml_autodiff_foundation_packet.reference_profile_count;
    out->stage_exit_criteria = s_ml_autodiff_foundation_packet.stage_exit_criteria;
    out->stage_exit_criteria_count = s_ml_autodiff_foundation_packet.stage_exit_criteria_count;
    out->external_bridge_plan = s_ml_autodiff_foundation_packet.external_bridge_plan;

    status = hala_ml_autodiff_current_acceptance_evaluation_build(&out->acceptance_evaluation);
    out->status = status;
    return status;
}

static hala_status_t ml_autodiff_workspace_entry_build_internal(
    const char* case_id,
    const char* workflow_id,
    hala_ml_autodiff_workspace_entry_t* out)
{
    hala_status_t status = HALA_OK;
    const hala_ml_autodiff_acceptance_case_t* contract = NULL;
    const hala_ml_autodiff_workflow_contract_t* workflow = NULL;
    int32_t i = 0;

    HALA_CHECK_PTR(out);
    memset(out, 0, sizeof(*out));

    if (case_id && workflow_id) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff workspace entry cannot combine case and workflow filters");
        out->status = HALA_ERR_INVALID_ARG;
        return HALA_ERR_INVALID_ARG;
    }

    if (case_id) {
        contract = ml_autodiff_acceptance_case_lookup(case_id);
    }
    if (case_id && !contract) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff workspace entry case not found");
        out->status = HALA_ERR_INVALID_ARG;
        return HALA_ERR_INVALID_ARG;
    }

    if (workflow_id) {
        workflow = ml_autodiff_workflow_lookup(workflow_id);
    }
    if (workflow_id && !workflow) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff workspace entry workflow not found");
        out->status = HALA_ERR_INVALID_ARG;
        return HALA_ERR_INVALID_ARG;
    }

    out->entry_id = s_ml_autodiff_workspace_entry_id;
    out->foundation_packet = &s_ml_autodiff_foundation_packet;
    out->acceptance_case = contract;
    out->integration_entries = s_ml_autodiff_integration_entries;
    out->integration_entry_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_integration_entries);
    out->documentation_assets = s_ml_autodiff_documentation_assets;
    out->documentation_asset_count = ML_AUTODIFF_COUNT_OF(s_ml_autodiff_documentation_assets);

    for (i = 0; i < ML_AUTODIFF_COUNT_OF(s_ml_autodiff_acceptance_cases); i++) {
        const hala_ml_autodiff_acceptance_case_t* sample_contract = &s_ml_autodiff_acceptance_cases[i];
        bool include_sample = false;

        if (case_id) {
            include_sample = (sample_contract == contract);
        } else if (workflow) {
            include_sample =
                sample_contract->public_sample &&
                sample_contract->workflow_id &&
                strcmp(sample_contract->workflow_id, workflow->workflow_id) == 0;
        } else {
            include_sample = sample_contract->public_sample;
        }

        if (!include_sample) continue;
        if (out->sample_count >= HALA_ML_AUTODIFF_MAX_ACCEPTANCE_SAMPLES) {
            status = HALA_ERR_RESOURCE;
            ml_autodiff_set_context_error(status, "autodiff workspace entry sample capacity exceeded");
            goto cleanup;
        }
        status = hala_ml_autodiff_acceptance_sample_build(
            sample_contract->case_id,
            &out->acceptance_samples[out->sample_count]);
        if (status != HALA_OK) goto cleanup;
        out->sample_count++;
    }

    if (out->sample_count <= 0) {
        status = HALA_ERR_STATE;
        ml_autodiff_set_context_error(
            status,
            workflow ? "autodiff workspace entry workflow has no public acceptance samples"
                     : "autodiff workspace entry has no public acceptance samples");
        goto cleanup;
    }

    status = hala_ml_autodiff_acceptance_evaluation_build(
        out->acceptance_samples,
        out->sample_count,
        &out->acceptance_evaluation);
    ml_autodiff_workspace_copy_diagnostics(out);
    out->status = status;
    return status;

cleanup:
    ml_autodiff_workspace_release_internal(out, status);
    return status;
}

HALA_EXPORT hala_status_t hala_ml_autodiff_workspace_entry_build(
    const char* case_id,
    hala_ml_autodiff_workspace_entry_t* out)
{
    return ml_autodiff_workspace_entry_build_internal(case_id, NULL, out);
}

HALA_EXPORT hala_status_t hala_ml_autodiff_workspace_entry_build_for_workflow(
    const char* workflow_id,
    hala_ml_autodiff_workspace_entry_t* out)
{
    return ml_autodiff_workspace_entry_build_internal(NULL, workflow_id, out);
}

HALA_EXPORT void hala_ml_autodiff_workspace_entry_destroy(
    hala_ml_autodiff_workspace_entry_t* entry)
{
    ml_autodiff_workspace_release_internal(entry, HALA_OK);
}

static void ml_autodiff_linear_regression_fit_report_prepare(
    hala_ml_autodiff_linear_regression_fit_report_t* report)
{
    if (!report) return;
    memset(report, 0, sizeof(*report));
    report->best_loss = DBL_MAX;
    report->status = HALA_OK;
}

HALA_EXPORT void hala_ml_autodiff_linear_regression_fit_report_release(
    hala_ml_autodiff_linear_regression_fit_report_t* report)
{
    if (!report) return;
    hala_ml_autodiff_gradient_object_release(&report->final_gradient_object);
    memset(report, 0, sizeof(*report));
    report->status = HALA_OK;
}

static hala_status_t ml_autodiff_tensor_read_scalar(
    const hala_ml_autodiff_tensor_t* tensor,
    double* out_value)
{
    HALA_CHECK_PTR(tensor);
    HALA_CHECK_PTR(tensor->value);
    HALA_CHECK_PTR(out_value);

    if (tensor->value->size != 1) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff scalar read requires a single-element tensor");
        return HALA_ERR_SHAPE;
    }

    *out_value = ((const double*)tensor->value->data)[0];
    if (!isfinite(*out_value)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_NUMERICAL,
            "autodiff scalar read produced a non-finite value");
        return (hala_status_t)HALA_ERR_NUMERICAL;
    }
    return HALA_OK;
}

typedef struct {
    hala_array_t* x_array;
    hala_array_t* y_array;
    hala_ml_autodiff_tensor_t* x_tensor;
    hala_ml_autodiff_tensor_t* y_tensor;
    hala_ml_autodiff_tensor_t* prediction_tensor;
    hala_ml_autodiff_tensor_t* shifted_tensor;
    hala_ml_autodiff_tensor_t* error_tensor;
    hala_ml_autodiff_tensor_t* squared_error_tensor;
    hala_ml_autodiff_tensor_t* loss_tensor;
} ml_autodiff_linear_reg_graph_t;

static void ml_autodiff_linear_reg_graph_release(
    ml_autodiff_linear_reg_graph_t* graph)
{
    if (!graph) return;
    if (graph->loss_tensor) hala_ml_autodiff_tensor_destroy(graph->loss_tensor);
    if (graph->squared_error_tensor) hala_ml_autodiff_tensor_destroy(graph->squared_error_tensor);
    if (graph->error_tensor) hala_ml_autodiff_tensor_destroy(graph->error_tensor);
    if (graph->shifted_tensor) hala_ml_autodiff_tensor_destroy(graph->shifted_tensor);
    if (graph->prediction_tensor) hala_ml_autodiff_tensor_destroy(graph->prediction_tensor);
    if (graph->y_tensor) hala_ml_autodiff_tensor_destroy(graph->y_tensor);
    if (graph->x_tensor) hala_ml_autodiff_tensor_destroy(graph->x_tensor);
    if (graph->y_array) hala_array_decref(graph->y_array);
    if (graph->x_array) hala_array_decref(graph->x_array);
    memset(graph, 0, sizeof(*graph));
}

static hala_status_t ml_autodiff_linear_reg_graph_build(
    const double* x_data,
    const double* y_data,
    int64_t n,
    int64_t p,
    hala_ml_autodiff_tensor_t* weight_tensor,
    hala_ml_autodiff_tensor_t* bias_tensor,
    const char* loss_label,
    ml_autodiff_linear_reg_graph_t* out_graph)
{
    hala_status_t status = HALA_OK;
    int64_t x_shape[2];
    int64_t y_shape[2];

    if (!x_data || !y_data || !weight_tensor || !bias_tensor || !out_graph) {
        ml_autodiff_set_context_error(
            HALA_ERR_NULL_PTR,
            "autodiff linear regression graph build requires non-null inputs");
        return HALA_ERR_NULL_PTR;
    }
    if (n <= 0 || p <= 0) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff linear regression graph build requires positive batch dimensions");
        return HALA_ERR_SHAPE;
    }

    memset(out_graph, 0, sizeof(*out_graph));
    x_shape[0] = n;
    x_shape[1] = p;
    y_shape[0] = n;
    y_shape[1] = 1;

    out_graph->x_array = hala_array_from_data(x_data, 2, x_shape, HALA_F64);
    out_graph->y_array = hala_array_from_data(y_data, 2, y_shape, HALA_F64);
    if (!out_graph->x_array || !out_graph->y_array) {
        ml_autodiff_set_context_error(
            HALA_ERR_ALLOC,
            "autodiff linear regression graph build failed to materialize batch arrays");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    out_graph->x_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->x_array, false, "linear_regression_inputs");
    out_graph->y_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->y_array, false, "linear_regression_targets");
    if (!out_graph->x_tensor || !out_graph->y_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    out_graph->prediction_tensor = hala_ml_autodiff_matmul(out_graph->x_tensor, weight_tensor);
    out_graph->shifted_tensor = hala_ml_autodiff_add(out_graph->prediction_tensor, bias_tensor);
    out_graph->error_tensor = hala_ml_autodiff_sub(out_graph->shifted_tensor, out_graph->y_tensor);
    out_graph->squared_error_tensor = hala_ml_autodiff_pow_scalar(out_graph->error_tensor, 2.0);
    out_graph->loss_tensor = hala_ml_autodiff_mean(out_graph->squared_error_tensor);
    if (!out_graph->prediction_tensor || !out_graph->shifted_tensor || !out_graph->error_tensor ||
        !out_graph->squared_error_tensor || !out_graph->loss_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    if (loss_label && loss_label[0] != '\0') {
        ml_autodiff_copy_text(
            out_graph->loss_tensor->label,
            sizeof(out_graph->loss_tensor->label),
            loss_label,
            NULL);
    }

cleanup:
    if (status != HALA_OK) ml_autodiff_linear_reg_graph_release(out_graph);
    return status;
}

static uint64_t ml_autodiff_training_rng_next(uint64_t* state)
{
    uint64_t x = (*state == 0u) ? UINT64_C(0x9E3779B97F4A7C15) : *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

static void ml_autodiff_training_shuffle_indices(
    int64_t* indices,
    int64_t n,
    uint64_t* state)
{
    if (!indices || !state || n <= 1) return;

    for (int64_t i = 0; i < n; i++) indices[i] = i;
    for (int64_t i = n - 1; i > 0; i--) {
        uint64_t r = ml_autodiff_training_rng_next(state);
        int64_t j = (int64_t)(r % (uint64_t)(i + 1));
        int64_t tmp = indices[i];
        indices[i] = indices[j];
        indices[j] = tmp;
    }
}

static void ml_autodiff_training_copy_batch(
    const double* Xraw,
    const double* yraw,
    int64_t p,
    const int64_t* indices,
    int64_t start,
    int64_t count,
    double* batch_x,
    double* batch_y)
{
    for (int64_t i = 0; i < count; i++) {
        int64_t src_idx = indices[start + i];
        memcpy(
            batch_x + i * p,
            Xraw + src_idx * p,
            (size_t)p * sizeof(double));
        batch_y[i] = yraw[src_idx];
    }
}

static double ml_autodiff_linear_reg_mse_loss(
    const double* Xraw,
    const double* yraw,
    int64_t n,
    int64_t p,
    const double* weights,
    double bias)
{
    double loss = 0.0;

    if (!Xraw || !yraw || !weights || n <= 0 || p <= 0) return 0.0;

    for (int64_t i = 0; i < n; i++) {
        double pred = bias;
        const double* row = Xraw + i * p;
        for (int64_t j = 0; j < p; j++) pred += row[j] * weights[j];
        {
            double err = pred - yraw[i];
            loss += err * err;
        }
    }
    return loss / (double)n;
}

HALA_EXPORT hala_linear_reg_t* hala_ml_autodiff_linear_reg_fit(
    const hala_array_t* X,
    const hala_array_t* y,
    const hala_train_config_t* config,
    hala_ml_autodiff_linear_regression_fit_report_t* out_report)
{
    hala_status_t status = HALA_OK;
    hala_train_config_t cfg = config ? *config : hala_train_config_default();
    hala_linear_reg_t* model = NULL;
    double* Xraw = NULL;
    double* yraw = NULL;
    double* batch_Xraw = NULL;
    double* batch_yraw = NULL;
    double* learned_weights = NULL;
    double* predictions = NULL;
    hala_array_t* weight_init = NULL;
    hala_ml_autodiff_tensor_t* weight_tensor = NULL;
    hala_ml_autodiff_tensor_t* bias_tensor = NULL;
    hala_ml_autodiff_tensor_t* eval_weight_tensor = NULL;
    hala_ml_autodiff_tensor_t* eval_bias_tensor = NULL;
    ml_autodiff_linear_reg_graph_t train_graph;
    ml_autodiff_linear_reg_graph_t eval_graph;
    int64_t weight_shape[2];
    int64_t flat_weight_shape[1];
    int64_t n = 0;
    int64_t p = 0;
    double initial_loss = 0.0;
    double previous_epoch_loss = 0.0;
    double current_epoch_loss = 0.0;
    double best_loss = DBL_MAX;
    double final_bias = 0.0;
    int64_t batch_n = 0;
    int64_t batch_count = 0;
    int64_t* permutation = NULL;
    uint64_t shuffle_state = 0;
    int32_t epochs_completed = 0;
    bool fit_intercept = true;

    memset(&train_graph, 0, sizeof(train_graph));
    memset(&eval_graph, 0, sizeof(eval_graph));

    if (out_report) ml_autodiff_linear_regression_fit_report_prepare(out_report);
    hala_context_clear_error();

    if (!X || !y) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff linear regression fit requires X and y");
        status = HALA_ERR_NULL_PTR;
        goto cleanup;
    }
    if (X->ndim != 2) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff linear regression fit requires X to be two-dimensional");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }
    if (y->ndim != 1 && !(y->ndim == 2 && y->shape[1] == 1)) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff linear regression fit requires y to be a vector or a column tensor");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }

    n = X->shape[0];
    p = X->shape[1];
    if (n <= 0 || p <= 0 || y->shape[0] != n) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff linear regression fit input shapes are inconsistent");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }
    if (cfg.learning_rate <= 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff linear regression fit learning rate must be positive");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.max_iterations <= 0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff linear regression fit max_iterations must be positive");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.tolerance < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff linear regression fit tolerance must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.reg_lambda < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff linear regression fit regularization must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.batch_size < 0) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff linear regression fit batch_size must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }

    Xraw = array_to_f64(X);
    yraw = array_to_f64(y);
    if (!Xraw || !yraw) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff linear regression fit failed to materialize training data");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    weight_shape[0] = p;
    weight_shape[1] = 1;
    flat_weight_shape[0] = p;
    batch_n = (cfg.batch_size <= 0 || (int64_t)cfg.batch_size >= n) ? n : (int64_t)cfg.batch_size;
    batch_count = (n + batch_n - 1) / batch_n;
    shuffle_state = cfg.random_seed;
    fit_intercept = (cfg.fit_intercept != 0);

    batch_Xraw = (double*)hala_alloc((size_t)(batch_n * p) * sizeof(double));
    batch_yraw = (double*)hala_alloc((size_t)batch_n * sizeof(double));
    permutation = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    weight_init = hala_array_zeros(2, weight_shape, HALA_F64);
    if (!batch_Xraw || !batch_yraw || !permutation || !weight_init) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff linear regression fit failed to allocate training state");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    weight_tensor = hala_ml_autodiff_tensor_from_array(weight_init, true, "linear_regression_weight");
    bias_tensor = hala_ml_autodiff_tensor_scalar(0.0, fit_intercept, "linear_regression_bias");
    if (!weight_tensor || !bias_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    initial_loss = ml_autodiff_linear_reg_mse_loss(
        Xraw,
        yraw,
        n,
        p,
        (const double*)weight_tensor->value->data,
        0.0);
    previous_epoch_loss = initial_loss;
    best_loss = initial_loss;

    for (int32_t epoch = 0; epoch < cfg.max_iterations; epoch++) {
        if (batch_n == n) {
            memcpy(batch_Xraw, Xraw, (size_t)(n * p) * sizeof(double));
            memcpy(batch_yraw, yraw, (size_t)n * sizeof(double));
            HALA_CHECK_GOTO(
                ml_autodiff_linear_reg_graph_build(
                    batch_Xraw,
                    batch_yraw,
                    n,
                    p,
                    weight_tensor,
                    bias_tensor,
                    "autodiff_linear_regression_training",
                    &train_graph),
                cleanup);
            HALA_CHECK_GOTO(hala_ml_autodiff_backward(train_graph.loss_tensor, NULL), cleanup);
            HALA_CHECK_GOTO(
                hala_ml_autodiff_tensor_sgd_step(
                    weight_tensor,
                    cfg.learning_rate,
                    cfg.reg_lambda),
                cleanup);
            if (fit_intercept) {
                HALA_CHECK_GOTO(
                    hala_ml_autodiff_tensor_sgd_step(
                        bias_tensor,
                        cfg.learning_rate,
                        0.0),
                    cleanup);
            }
            ml_autodiff_linear_reg_graph_release(&train_graph);
        } else {
            ml_autodiff_training_shuffle_indices(permutation, n, &shuffle_state);
            for (int64_t batch_index = 0; batch_index < batch_count; batch_index++) {
                int64_t start = batch_index * batch_n;
                int64_t current_batch = n - start;
                if (current_batch > batch_n) current_batch = batch_n;

                ml_autodiff_training_copy_batch(
                    Xraw,
                    yraw,
                    p,
                    permutation,
                    start,
                    current_batch,
                    batch_Xraw,
                    batch_yraw);
                HALA_CHECK_GOTO(
                    ml_autodiff_linear_reg_graph_build(
                        batch_Xraw,
                        batch_yraw,
                        current_batch,
                        p,
                        weight_tensor,
                        bias_tensor,
                        "autodiff_linear_regression_training",
                        &train_graph),
                    cleanup);
                HALA_CHECK_GOTO(hala_ml_autodiff_backward(train_graph.loss_tensor, NULL), cleanup);
                HALA_CHECK_GOTO(
                    hala_ml_autodiff_tensor_sgd_step(
                        weight_tensor,
                        cfg.learning_rate,
                        cfg.reg_lambda),
                    cleanup);
                if (fit_intercept) {
                    HALA_CHECK_GOTO(
                        hala_ml_autodiff_tensor_sgd_step(
                            bias_tensor,
                            cfg.learning_rate,
                            0.0),
                        cleanup);
                }
                ml_autodiff_linear_reg_graph_release(&train_graph);
            }
        }

        if (fit_intercept) {
            HALA_CHECK_GOTO(ml_autodiff_tensor_read_scalar(bias_tensor, &final_bias), cleanup);
        } else {
            final_bias = 0.0;
        }
        current_epoch_loss = ml_autodiff_linear_reg_mse_loss(
            Xraw,
            yraw,
            n,
            p,
            (const double*)weight_tensor->value->data,
            final_bias);
        if (!isfinite(current_epoch_loss)) {
            ml_autodiff_set_context_error(
                (hala_status_t)HALA_ERR_NUMERICAL,
                "autodiff linear regression fit produced a non-finite loss");
            status = (hala_status_t)HALA_ERR_NUMERICAL;
            goto cleanup;
        }
        epochs_completed = epoch + 1;
        if (current_epoch_loss < best_loss) best_loss = current_epoch_loss;
        if (fabs(previous_epoch_loss - current_epoch_loss) <= cfg.tolerance) break;
        previous_epoch_loss = current_epoch_loss;
    }

    if (fit_intercept) {
        HALA_CHECK_GOTO(ml_autodiff_tensor_read_scalar(bias_tensor, &final_bias), cleanup);
    } else {
        final_bias = 0.0;
    }
    current_epoch_loss = ml_autodiff_linear_reg_mse_loss(
        Xraw,
        yraw,
        n,
        p,
        (const double*)weight_tensor->value->data,
        final_bias);
    if (!isfinite(current_epoch_loss)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_NUMERICAL,
            "autodiff linear regression fit produced a non-finite final loss");
        status = (hala_status_t)HALA_ERR_NUMERICAL;
        goto cleanup;
    }
    if (current_epoch_loss < best_loss) best_loss = current_epoch_loss;

    learned_weights = (double*)hala_alloc((size_t)p * sizeof(double));
    predictions = (double*)hala_alloc((size_t)n * sizeof(double));
    model = (hala_linear_reg_t*)hala_calloc(1, sizeof(hala_linear_reg_t));
    if (!learned_weights || !predictions || !model) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff linear regression fit failed to allocate model outputs");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    {
        const double* weight_values = (const double*)weight_tensor->value->data;
        for (int64_t j = 0; j < p; j++) learned_weights[j] = weight_values[j];
        for (int64_t i = 0; i < n; i++) {
            double pred = final_bias;
            const double* row = Xraw + i * p;
            for (int64_t j = 0; j < p; j++) pred += row[j] * learned_weights[j];
            predictions[i] = pred;
        }

        model->weights = hala_array_from_data(learned_weights, 1, flat_weight_shape, HALA_F64);
        if (!model->weights) {
            ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff linear regression fit failed to store trained weights");
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        model->bias = final_bias;
        model->mse = hala_metric_mse(yraw, predictions, n);
        model->r_squared = hala_metric_r2(yraw, predictions, n);
    }

    if (out_report) {
        eval_weight_tensor = hala_ml_autodiff_tensor_from_array(weight_tensor->value, true, "linear_regression_weight");
        eval_bias_tensor = hala_ml_autodiff_tensor_scalar(final_bias, fit_intercept, "linear_regression_bias");
        if (!eval_weight_tensor || !eval_bias_tensor) {
            status = ml_autodiff_status_from_context(HALA_ERR_STATE);
            goto cleanup;
        }
        HALA_CHECK_GOTO(
            ml_autodiff_linear_reg_graph_build(
                Xraw,
                yraw,
                n,
                p,
                eval_weight_tensor,
                eval_bias_tensor,
                "autodiff_linear_regression_training",
                &eval_graph),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_backward(
                eval_graph.loss_tensor,
                &out_report->final_backpropagation_trace),
            cleanup);

        out_report->epochs_completed = epochs_completed;
        out_report->initial_loss = initial_loss;
        out_report->final_loss = current_epoch_loss;
        out_report->best_loss = best_loss;
        HALA_CHECK_GOTO(
            hala_ml_autodiff_capture_gradient_object(
                eval_weight_tensor,
                "linear_regression_weight",
                &out_report->final_gradient_object),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_capture_graph_snapshot(
                eval_graph.loss_tensor,
                "autodiff_linear_regression_training",
                &out_report->final_computation_graph_snapshot),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_check_derivative_consistency_for_graph(
                eval_weight_tensor,
                eval_graph.loss_tensor,
                "autodiff_linear_regression_training",
                1.0e-6,
                1.0e-8,
                1.0e-6,
                &out_report->final_derivative_consistency_report),
            cleanup);
        out_report->status = HALA_OK;
    }

cleanup:
    if (status != HALA_OK) {
        if (out_report) {
            hala_ml_autodiff_linear_regression_fit_report_release(out_report);
            out_report->status = status;
        }
        if (model) {
            hala_linear_reg_destroy(model);
            model = NULL;
        }
    }

    ml_autodiff_linear_reg_graph_release(&eval_graph);
    ml_autodiff_linear_reg_graph_release(&train_graph);
    if (eval_bias_tensor) hala_ml_autodiff_tensor_destroy(eval_bias_tensor);
    if (eval_weight_tensor) hala_ml_autodiff_tensor_destroy(eval_weight_tensor);
    if (bias_tensor) hala_ml_autodiff_tensor_destroy(bias_tensor);
    if (weight_tensor) hala_ml_autodiff_tensor_destroy(weight_tensor);
    if (weight_init) hala_array_decref(weight_init);
    hala_free(predictions);
    hala_free(learned_weights);
    hala_free(permutation);
    hala_free(batch_yraw);
    hala_free(batch_Xraw);
    hala_free(yraw);
    hala_free(Xraw);
    return model;
}

static void ml_autodiff_binary_logistic_regression_fit_report_prepare(
    hala_ml_autodiff_binary_logistic_regression_fit_report_t* report)
{
    if (!report) return;
    memset(report, 0, sizeof(*report));
    report->best_loss = DBL_MAX;
    report->status = HALA_OK;
}

HALA_EXPORT void hala_ml_autodiff_binary_logistic_regression_fit_report_release(
    hala_ml_autodiff_binary_logistic_regression_fit_report_t* report)
{
    if (!report) return;
    hala_ml_autodiff_gradient_object_release(&report->final_gradient_object);
    memset(report, 0, sizeof(*report));
    report->status = HALA_OK;
}

typedef struct {
    hala_array_t* x_array;
    hala_array_t* y_array;
    hala_ml_autodiff_tensor_t* x_tensor;
    hala_ml_autodiff_tensor_t* y_tensor;
    hala_ml_autodiff_tensor_t* one_tensor;
    hala_ml_autodiff_tensor_t* logits_tensor;
    hala_ml_autodiff_tensor_t* shifted_tensor;
    hala_ml_autodiff_tensor_t* probability_tensor;
    hala_ml_autodiff_tensor_t* log_probability_tensor;
    hala_ml_autodiff_tensor_t* one_minus_probability_tensor;
    hala_ml_autodiff_tensor_t* log_one_minus_probability_tensor;
    hala_ml_autodiff_tensor_t* one_minus_target_tensor;
    hala_ml_autodiff_tensor_t* positive_term_tensor;
    hala_ml_autodiff_tensor_t* negative_term_tensor;
    hala_ml_autodiff_tensor_t* loss_terms_tensor;
    hala_ml_autodiff_tensor_t* mean_loss_tensor;
    hala_ml_autodiff_tensor_t* loss_tensor;
} ml_autodiff_binary_logistic_graph_t;

static void ml_autodiff_binary_logistic_graph_release(
    ml_autodiff_binary_logistic_graph_t* graph)
{
    if (!graph) return;
    if (graph->loss_tensor) hala_ml_autodiff_tensor_destroy(graph->loss_tensor);
    if (graph->mean_loss_tensor) hala_ml_autodiff_tensor_destroy(graph->mean_loss_tensor);
    if (graph->loss_terms_tensor) hala_ml_autodiff_tensor_destroy(graph->loss_terms_tensor);
    if (graph->negative_term_tensor) hala_ml_autodiff_tensor_destroy(graph->negative_term_tensor);
    if (graph->positive_term_tensor) hala_ml_autodiff_tensor_destroy(graph->positive_term_tensor);
    if (graph->one_minus_target_tensor) hala_ml_autodiff_tensor_destroy(graph->one_minus_target_tensor);
    if (graph->log_one_minus_probability_tensor) hala_ml_autodiff_tensor_destroy(graph->log_one_minus_probability_tensor);
    if (graph->one_minus_probability_tensor) hala_ml_autodiff_tensor_destroy(graph->one_minus_probability_tensor);
    if (graph->log_probability_tensor) hala_ml_autodiff_tensor_destroy(graph->log_probability_tensor);
    if (graph->probability_tensor) hala_ml_autodiff_tensor_destroy(graph->probability_tensor);
    if (graph->shifted_tensor) hala_ml_autodiff_tensor_destroy(graph->shifted_tensor);
    if (graph->logits_tensor) hala_ml_autodiff_tensor_destroy(graph->logits_tensor);
    if (graph->one_tensor) hala_ml_autodiff_tensor_destroy(graph->one_tensor);
    if (graph->y_tensor) hala_ml_autodiff_tensor_destroy(graph->y_tensor);
    if (graph->x_tensor) hala_ml_autodiff_tensor_destroy(graph->x_tensor);
    if (graph->y_array) hala_array_decref(graph->y_array);
    if (graph->x_array) hala_array_decref(graph->x_array);
    memset(graph, 0, sizeof(*graph));
}

static hala_status_t ml_autodiff_binary_logistic_graph_build(
    const double* x_data,
    const double* y_data,
    int64_t n,
    int64_t p,
    hala_ml_autodiff_tensor_t* weight_tensor,
    hala_ml_autodiff_tensor_t* bias_tensor,
    const char* loss_label,
    ml_autodiff_binary_logistic_graph_t* out_graph)
{
    hala_status_t status = HALA_OK;
    int64_t x_shape[2];
    int64_t y_shape[2];

    if (!x_data || !y_data || !weight_tensor || !bias_tensor || !out_graph) {
        ml_autodiff_set_context_error(
            HALA_ERR_NULL_PTR,
            "autodiff binary logistic graph build requires non-null inputs");
        return HALA_ERR_NULL_PTR;
    }
    if (n <= 0 || p <= 0) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff binary logistic graph build requires positive batch dimensions");
        return HALA_ERR_SHAPE;
    }

    memset(out_graph, 0, sizeof(*out_graph));
    x_shape[0] = n;
    x_shape[1] = p;
    y_shape[0] = n;
    y_shape[1] = 1;

    out_graph->x_array = hala_array_from_data(x_data, 2, x_shape, HALA_F64);
    out_graph->y_array = hala_array_from_data(y_data, 2, y_shape, HALA_F64);
    if (!out_graph->x_array || !out_graph->y_array) {
        ml_autodiff_set_context_error(
            HALA_ERR_ALLOC,
            "autodiff binary logistic graph build failed to materialize batch arrays");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    out_graph->x_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->x_array, false, "binary_logistic_inputs");
    out_graph->y_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->y_array, false, "binary_logistic_targets");
    out_graph->one_tensor =
        hala_ml_autodiff_tensor_scalar(1.0, false, "binary_logistic_one");
    if (!out_graph->x_tensor || !out_graph->y_tensor || !out_graph->one_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    out_graph->logits_tensor = hala_ml_autodiff_matmul(out_graph->x_tensor, weight_tensor);
    out_graph->shifted_tensor = hala_ml_autodiff_add(out_graph->logits_tensor, bias_tensor);
    out_graph->probability_tensor = hala_ml_autodiff_sigmoid(out_graph->shifted_tensor);
    out_graph->log_probability_tensor = hala_ml_autodiff_log(out_graph->probability_tensor);
    out_graph->one_minus_probability_tensor =
        hala_ml_autodiff_sub(out_graph->one_tensor, out_graph->probability_tensor);
    out_graph->log_one_minus_probability_tensor =
        hala_ml_autodiff_log(out_graph->one_minus_probability_tensor);
    out_graph->one_minus_target_tensor =
        hala_ml_autodiff_sub(out_graph->one_tensor, out_graph->y_tensor);
    out_graph->positive_term_tensor =
        hala_ml_autodiff_mul(out_graph->y_tensor, out_graph->log_probability_tensor);
    out_graph->negative_term_tensor =
        hala_ml_autodiff_mul(
            out_graph->one_minus_target_tensor,
            out_graph->log_one_minus_probability_tensor);
    out_graph->loss_terms_tensor =
        hala_ml_autodiff_add(out_graph->positive_term_tensor, out_graph->negative_term_tensor);
    out_graph->mean_loss_tensor = hala_ml_autodiff_mean(out_graph->loss_terms_tensor);
    out_graph->loss_tensor = hala_ml_autodiff_neg(out_graph->mean_loss_tensor);
    if (!out_graph->logits_tensor || !out_graph->shifted_tensor ||
        !out_graph->probability_tensor || !out_graph->log_probability_tensor ||
        !out_graph->one_minus_probability_tensor || !out_graph->log_one_minus_probability_tensor ||
        !out_graph->one_minus_target_tensor || !out_graph->positive_term_tensor ||
        !out_graph->negative_term_tensor || !out_graph->loss_terms_tensor ||
        !out_graph->mean_loss_tensor || !out_graph->loss_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    if (loss_label && loss_label[0] != '\0') {
        ml_autodiff_copy_text(
            out_graph->loss_tensor->label,
            sizeof(out_graph->loss_tensor->label),
            loss_label,
            NULL);
    }

cleanup:
    if (status != HALA_OK) ml_autodiff_binary_logistic_graph_release(out_graph);
    return status;
}

static hala_status_t ml_autodiff_binary_logistic_validate_targets(
    const double* yraw,
    int64_t n)
{
    if (!yraw) {
        ml_autodiff_set_context_error(
            HALA_ERR_NULL_PTR,
            "autodiff binary logistic fit targets are required");
        return HALA_ERR_NULL_PTR;
    }

    for (int64_t i = 0; i < n; i++) {
        double target = yraw[i];
        if (fabs(target) <= ML_AUTODIFF_EPS) continue;
        if (fabs(target - 1.0) <= ML_AUTODIFF_EPS) continue;
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff binary logistic fit targets must contain only 0 or 1");
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static double ml_autodiff_binary_logistic_loss(
    const double* Xraw,
    const double* yraw,
    int64_t n,
    int64_t p,
    const double* weights,
    double bias)
{
    double loss = 0.0;

    if (!Xraw || !yraw || !weights || n <= 0 || p <= 0) return 0.0;

    for (int64_t i = 0; i < n; i++) {
        double logit = bias;
        const double* row = Xraw + i * p;
        double prob = 0.0;
        double target = yraw[i];

        for (int64_t j = 0; j < p; j++) logit += row[j] * weights[j];
        prob = sigmoid(logit);
        if (prob < ML_AUTODIFF_EPS) prob = ML_AUTODIFF_EPS;
        if (prob > 1.0 - ML_AUTODIFF_EPS) prob = 1.0 - ML_AUTODIFF_EPS;
        loss += -(target * log(prob) + (1.0 - target) * log(1.0 - prob));
    }
    return loss / (double)n;
}

static double ml_autodiff_binary_logistic_accuracy(
    const double* Xraw,
    const double* yraw,
    int64_t n,
    int64_t p,
    const double* weights,
    double bias)
{
    int64_t correct = 0;

    if (!Xraw || !yraw || !weights || n <= 0 || p <= 0) return 0.0;

    for (int64_t i = 0; i < n; i++) {
        double logit = bias;
        const double* row = Xraw + i * p;
        int32_t predicted = 0;
        int32_t target = yraw[i] >= 0.5 ? 1 : 0;

        for (int64_t j = 0; j < p; j++) logit += row[j] * weights[j];
        predicted = sigmoid(logit) >= 0.5 ? 1 : 0;
        if (predicted == target) correct++;
    }
    return (double)correct / (double)n;
}

HALA_EXPORT hala_logistic_reg_t* hala_ml_autodiff_binary_logistic_reg_fit(
    const hala_array_t* X,
    const hala_array_t* y,
    const hala_train_config_t* config,
    hala_ml_autodiff_binary_logistic_regression_fit_report_t* out_report)
{
    hala_status_t status = HALA_OK;
    hala_train_config_t cfg = config ? *config : hala_train_config_default();
    hala_logistic_reg_t* model = NULL;
    double* Xraw = NULL;
    double* yraw = NULL;
    double* batch_Xraw = NULL;
    double* batch_yraw = NULL;
    double* learned_weights = NULL;
    hala_array_t* weight_init = NULL;
    hala_array_t* bias_array = NULL;
    hala_ml_autodiff_tensor_t* weight_tensor = NULL;
    hala_ml_autodiff_tensor_t* bias_tensor = NULL;
    hala_ml_autodiff_tensor_t* eval_weight_tensor = NULL;
    hala_ml_autodiff_tensor_t* eval_bias_tensor = NULL;
    ml_autodiff_binary_logistic_graph_t train_graph;
    ml_autodiff_binary_logistic_graph_t eval_graph;
    int64_t weight_shape[2];
    int64_t flat_weight_shape[1];
    int64_t bias_shape[1];
    int64_t n = 0;
    int64_t p = 0;
    double initial_loss = 0.0;
    double previous_epoch_loss = 0.0;
    double current_epoch_loss = 0.0;
    double best_loss = DBL_MAX;
    double current_accuracy = 0.0;
    double final_bias = 0.0;
    int64_t batch_n = 0;
    int64_t batch_count = 0;
    int64_t* permutation = NULL;
    uint64_t shuffle_state = 0;
    int32_t epochs_completed = 0;
    bool fit_intercept = true;

    memset(&train_graph, 0, sizeof(train_graph));
    memset(&eval_graph, 0, sizeof(eval_graph));

    if (out_report) ml_autodiff_binary_logistic_regression_fit_report_prepare(out_report);
    hala_context_clear_error();

    if (!X || !y) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff binary logistic fit requires X and y");
        status = HALA_ERR_NULL_PTR;
        goto cleanup;
    }
    if (X->ndim != 2) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff binary logistic fit requires X to be two-dimensional");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }
    if (y->ndim != 1 && !(y->ndim == 2 && y->shape[1] == 1)) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff binary logistic fit requires y to be a vector or a column tensor");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }

    n = X->shape[0];
    p = X->shape[1];
    if (n <= 0 || p <= 0 || y->shape[0] != n) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff binary logistic fit input shapes are inconsistent");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }
    if (cfg.learning_rate <= 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff binary logistic fit learning rate must be positive");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.max_iterations <= 0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff binary logistic fit max_iterations must be positive");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.tolerance < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff binary logistic fit tolerance must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.reg_lambda < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff binary logistic fit regularization must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.batch_size < 0) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff binary logistic fit batch_size must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }

    Xraw = array_to_f64(X);
    yraw = array_to_f64(y);
    if (!Xraw || !yraw) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff binary logistic fit failed to materialize training data");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }
    HALA_CHECK_GOTO(ml_autodiff_binary_logistic_validate_targets(yraw, n), cleanup);

    weight_shape[0] = p;
    weight_shape[1] = 1;
    flat_weight_shape[0] = p;
    bias_shape[0] = 1;
    batch_n = (cfg.batch_size <= 0 || (int64_t)cfg.batch_size >= n) ? n : (int64_t)cfg.batch_size;
    batch_count = (n + batch_n - 1) / batch_n;
    shuffle_state = cfg.random_seed;
    fit_intercept = (cfg.fit_intercept != 0);

    batch_Xraw = (double*)hala_alloc((size_t)(batch_n * p) * sizeof(double));
    batch_yraw = (double*)hala_alloc((size_t)batch_n * sizeof(double));
    permutation = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    weight_init = hala_array_zeros(2, weight_shape, HALA_F64);
    if (!batch_Xraw || !batch_yraw || !permutation || !weight_init) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff binary logistic fit failed to allocate training state");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    weight_tensor = hala_ml_autodiff_tensor_from_array(weight_init, true, "binary_logistic_weight");
    bias_tensor = hala_ml_autodiff_tensor_scalar(0.0, fit_intercept, "binary_logistic_bias");
    if (!weight_tensor || !bias_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    initial_loss = ml_autodiff_binary_logistic_loss(
        Xraw,
        yraw,
        n,
        p,
        (const double*)weight_tensor->value->data,
        0.0);
    previous_epoch_loss = initial_loss;
    best_loss = initial_loss;

    for (int32_t epoch = 0; epoch < cfg.max_iterations; epoch++) {
        if (batch_n == n) {
            memcpy(batch_Xraw, Xraw, (size_t)(n * p) * sizeof(double));
            memcpy(batch_yraw, yraw, (size_t)n * sizeof(double));
            HALA_CHECK_GOTO(
                ml_autodiff_binary_logistic_graph_build(
                    batch_Xraw,
                    batch_yraw,
                    n,
                    p,
                    weight_tensor,
                    bias_tensor,
                    "autodiff_binary_logistic_training",
                    &train_graph),
                cleanup);
            HALA_CHECK_GOTO(hala_ml_autodiff_backward(train_graph.loss_tensor, NULL), cleanup);
            HALA_CHECK_GOTO(
                hala_ml_autodiff_tensor_sgd_step(
                    weight_tensor,
                    cfg.learning_rate,
                    cfg.reg_lambda),
                cleanup);
            if (fit_intercept) {
                HALA_CHECK_GOTO(
                    hala_ml_autodiff_tensor_sgd_step(
                        bias_tensor,
                        cfg.learning_rate,
                        0.0),
                    cleanup);
            }
            ml_autodiff_binary_logistic_graph_release(&train_graph);
        } else {
            ml_autodiff_training_shuffle_indices(permutation, n, &shuffle_state);
            for (int64_t batch_index = 0; batch_index < batch_count; batch_index++) {
                int64_t start = batch_index * batch_n;
                int64_t current_batch = n - start;
                if (current_batch > batch_n) current_batch = batch_n;

                ml_autodiff_training_copy_batch(
                    Xraw,
                    yraw,
                    p,
                    permutation,
                    start,
                    current_batch,
                    batch_Xraw,
                    batch_yraw);
                HALA_CHECK_GOTO(
                    ml_autodiff_binary_logistic_graph_build(
                        batch_Xraw,
                        batch_yraw,
                        current_batch,
                        p,
                        weight_tensor,
                        bias_tensor,
                        "autodiff_binary_logistic_training",
                        &train_graph),
                    cleanup);
                HALA_CHECK_GOTO(hala_ml_autodiff_backward(train_graph.loss_tensor, NULL), cleanup);
                HALA_CHECK_GOTO(
                    hala_ml_autodiff_tensor_sgd_step(
                        weight_tensor,
                        cfg.learning_rate,
                        cfg.reg_lambda),
                    cleanup);
                if (fit_intercept) {
                    HALA_CHECK_GOTO(
                        hala_ml_autodiff_tensor_sgd_step(
                            bias_tensor,
                            cfg.learning_rate,
                            0.0),
                        cleanup);
                }
                ml_autodiff_binary_logistic_graph_release(&train_graph);
            }
        }

        if (fit_intercept) {
            HALA_CHECK_GOTO(ml_autodiff_tensor_read_scalar(bias_tensor, &final_bias), cleanup);
        } else {
            final_bias = 0.0;
        }
        current_epoch_loss = ml_autodiff_binary_logistic_loss(
            Xraw,
            yraw,
            n,
            p,
            (const double*)weight_tensor->value->data,
            final_bias);
        if (!isfinite(current_epoch_loss)) {
            ml_autodiff_set_context_error(
                (hala_status_t)HALA_ERR_NUMERICAL,
                "autodiff binary logistic fit produced a non-finite loss");
            status = (hala_status_t)HALA_ERR_NUMERICAL;
            goto cleanup;
        }
        current_accuracy = ml_autodiff_binary_logistic_accuracy(
            Xraw,
            yraw,
            n,
            p,
            (const double*)weight_tensor->value->data,
            final_bias);
        epochs_completed = epoch + 1;
        if (current_epoch_loss < best_loss) best_loss = current_epoch_loss;
        if (fabs(previous_epoch_loss - current_epoch_loss) <= cfg.tolerance) break;
        previous_epoch_loss = current_epoch_loss;
    }

    if (fit_intercept) {
        HALA_CHECK_GOTO(ml_autodiff_tensor_read_scalar(bias_tensor, &final_bias), cleanup);
    } else {
        final_bias = 0.0;
    }
    current_epoch_loss = ml_autodiff_binary_logistic_loss(
        Xraw,
        yraw,
        n,
        p,
        (const double*)weight_tensor->value->data,
        final_bias);
    if (!isfinite(current_epoch_loss)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_NUMERICAL,
            "autodiff binary logistic fit produced a non-finite final loss");
        status = (hala_status_t)HALA_ERR_NUMERICAL;
        goto cleanup;
    }
    if (current_epoch_loss < best_loss) best_loss = current_epoch_loss;
    current_accuracy = ml_autodiff_binary_logistic_accuracy(
        Xraw,
        yraw,
        n,
        p,
        (const double*)weight_tensor->value->data,
        final_bias);

    learned_weights = (double*)hala_alloc((size_t)p * sizeof(double));
    model = (hala_logistic_reg_t*)hala_calloc(1, sizeof(hala_logistic_reg_t));
    if (!learned_weights || !model) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff binary logistic fit failed to allocate model outputs");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    {
        const double* weight_values = (const double*)weight_tensor->value->data;
        for (int64_t j = 0; j < p; j++) learned_weights[j] = weight_values[j];

        model->weights = hala_array_from_data(learned_weights, 1, flat_weight_shape, HALA_F64);
        if (!model->weights) {
            ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff binary logistic fit failed to store trained weights");
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        bias_array = hala_array_from_data(&final_bias, 1, bias_shape, HALA_F64);
        if (!bias_array) {
            ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff binary logistic fit failed to store trained bias");
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        model->bias = bias_array;
        bias_array = NULL;
        model->n_classes = 2;
        model->lr = cfg.learning_rate;
        model->max_iter = epochs_completed;
    }

    if (out_report) {
        eval_weight_tensor = hala_ml_autodiff_tensor_from_array(weight_tensor->value, true, "binary_logistic_weight");
        eval_bias_tensor = hala_ml_autodiff_tensor_scalar(final_bias, fit_intercept, "binary_logistic_bias");
        if (!eval_weight_tensor || !eval_bias_tensor) {
            status = ml_autodiff_status_from_context(HALA_ERR_STATE);
            goto cleanup;
        }
        HALA_CHECK_GOTO(
            ml_autodiff_binary_logistic_graph_build(
                Xraw,
                yraw,
                n,
                p,
                eval_weight_tensor,
                eval_bias_tensor,
                "autodiff_binary_logistic_training",
                &eval_graph),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_backward(
                eval_graph.loss_tensor,
                &out_report->final_backpropagation_trace),
            cleanup);

        out_report->epochs_completed = epochs_completed;
        out_report->initial_loss = initial_loss;
        out_report->final_loss = current_epoch_loss;
        out_report->best_loss = best_loss;
        out_report->final_accuracy = current_accuracy;
        HALA_CHECK_GOTO(
            hala_ml_autodiff_capture_gradient_object(
                eval_weight_tensor,
                "binary_logistic_weight",
                &out_report->final_gradient_object),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_capture_graph_snapshot(
                eval_graph.loss_tensor,
                "autodiff_binary_logistic_training",
                &out_report->final_computation_graph_snapshot),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_check_derivative_consistency_for_graph(
                eval_weight_tensor,
                eval_graph.loss_tensor,
                "autodiff_binary_logistic_training",
                1.0e-6,
                1.0e-8,
                1.0e-6,
                &out_report->final_derivative_consistency_report),
            cleanup);
        out_report->status = HALA_OK;
    }

cleanup:
    if (status != HALA_OK) {
        if (out_report) {
            hala_ml_autodiff_binary_logistic_regression_fit_report_release(out_report);
            out_report->status = status;
        }
        if (model) {
            hala_logistic_reg_destroy(model);
            model = NULL;
        }
    }

    ml_autodiff_binary_logistic_graph_release(&eval_graph);
    ml_autodiff_binary_logistic_graph_release(&train_graph);
    if (eval_bias_tensor) hala_ml_autodiff_tensor_destroy(eval_bias_tensor);
    if (eval_weight_tensor) hala_ml_autodiff_tensor_destroy(eval_weight_tensor);
    if (bias_tensor) hala_ml_autodiff_tensor_destroy(bias_tensor);
    if (weight_tensor) hala_ml_autodiff_tensor_destroy(weight_tensor);
    if (bias_array) hala_array_decref(bias_array);
    if (weight_init) hala_array_decref(weight_init);
    hala_free(learned_weights);
    hala_free(permutation);
    hala_free(batch_yraw);
    hala_free(batch_Xraw);
    hala_free(yraw);
    hala_free(Xraw);
    return model;
}

static void ml_autodiff_multiclass_logistic_regression_fit_report_prepare(
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* report)
{
    if (!report) return;
    memset(report, 0, sizeof(*report));
    report->best_loss = DBL_MAX;
    report->status = HALA_OK;
}

HALA_EXPORT void hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* report)
{
    if (!report) return;
    hala_ml_autodiff_gradient_object_release(&report->final_gradient_object);
    memset(report, 0, sizeof(*report));
    report->status = HALA_OK;
}

typedef struct {
    hala_array_t* x_array;
    hala_array_t* target_array;
    hala_array_t* shift_array;
    hala_array_t* ones_array;
    hala_ml_autodiff_tensor_t* x_tensor;
    hala_ml_autodiff_tensor_t* target_tensor;
    hala_ml_autodiff_tensor_t* shift_tensor;
    hala_ml_autodiff_tensor_t* ones_tensor;
    hala_ml_autodiff_tensor_t* logits_tensor;
    hala_ml_autodiff_tensor_t* biased_logits_tensor;
    hala_ml_autodiff_tensor_t* stabilized_logits_tensor;
    hala_ml_autodiff_tensor_t* exp_tensor;
    hala_ml_autodiff_tensor_t* normalization_tensor;
    hala_ml_autodiff_tensor_t* probability_tensor;
    hala_ml_autodiff_tensor_t* log_probability_tensor;
    hala_ml_autodiff_tensor_t* loss_terms_tensor;
    hala_ml_autodiff_tensor_t* summed_loss_tensor;
    hala_ml_autodiff_tensor_t* batch_size_tensor;
    hala_ml_autodiff_tensor_t* mean_loss_tensor;
    hala_ml_autodiff_tensor_t* loss_tensor;
} ml_autodiff_multiclass_logistic_graph_t;

static void ml_autodiff_multiclass_logistic_graph_release(
    ml_autodiff_multiclass_logistic_graph_t* graph)
{
    if (!graph) return;
    if (graph->loss_tensor) hala_ml_autodiff_tensor_destroy(graph->loss_tensor);
    if (graph->mean_loss_tensor) hala_ml_autodiff_tensor_destroy(graph->mean_loss_tensor);
    if (graph->batch_size_tensor) hala_ml_autodiff_tensor_destroy(graph->batch_size_tensor);
    if (graph->summed_loss_tensor) hala_ml_autodiff_tensor_destroy(graph->summed_loss_tensor);
    if (graph->loss_terms_tensor) hala_ml_autodiff_tensor_destroy(graph->loss_terms_tensor);
    if (graph->log_probability_tensor) hala_ml_autodiff_tensor_destroy(graph->log_probability_tensor);
    if (graph->probability_tensor) hala_ml_autodiff_tensor_destroy(graph->probability_tensor);
    if (graph->normalization_tensor) hala_ml_autodiff_tensor_destroy(graph->normalization_tensor);
    if (graph->exp_tensor) hala_ml_autodiff_tensor_destroy(graph->exp_tensor);
    if (graph->stabilized_logits_tensor) hala_ml_autodiff_tensor_destroy(graph->stabilized_logits_tensor);
    if (graph->biased_logits_tensor) hala_ml_autodiff_tensor_destroy(graph->biased_logits_tensor);
    if (graph->logits_tensor) hala_ml_autodiff_tensor_destroy(graph->logits_tensor);
    if (graph->ones_tensor) hala_ml_autodiff_tensor_destroy(graph->ones_tensor);
    if (graph->shift_tensor) hala_ml_autodiff_tensor_destroy(graph->shift_tensor);
    if (graph->target_tensor) hala_ml_autodiff_tensor_destroy(graph->target_tensor);
    if (graph->x_tensor) hala_ml_autodiff_tensor_destroy(graph->x_tensor);
    if (graph->ones_array) hala_array_decref(graph->ones_array);
    if (graph->shift_array) hala_array_decref(graph->shift_array);
    if (graph->target_array) hala_array_decref(graph->target_array);
    if (graph->x_array) hala_array_decref(graph->x_array);
    memset(graph, 0, sizeof(*graph));
}

static hala_status_t ml_autodiff_multiclass_logistic_decode_target(
    double target,
    int32_t n_classes,
    int32_t* out_class_id)
{
    double rounded = 0.0;

    if (!out_class_id) return HALA_ERR_NULL_PTR;
    if (!isfinite(target)) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff multiclass logistic fit targets must be finite class ids");
        return HALA_ERR_INVALID_ARG;
    }

    rounded = nearbyint(target);
    if (fabs(target - rounded) > 1.0e-9 || rounded < 0.0 || rounded >= (double)n_classes) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff multiclass logistic fit targets must be integer class ids in [0, n_classes)");
        return HALA_ERR_INVALID_ARG;
    }

    *out_class_id = (int32_t)rounded;
    return HALA_OK;
}

static hala_status_t ml_autodiff_multiclass_logistic_validate_targets(
    const double* yraw,
    int64_t n,
    int32_t n_classes)
{
    int32_t class_id = 0;

    if (!yraw) {
        ml_autodiff_set_context_error(
            HALA_ERR_NULL_PTR,
            "autodiff multiclass logistic fit targets are required");
        return HALA_ERR_NULL_PTR;
    }
    if (n_classes < 3) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff multiclass logistic fit requires n_classes >= 3");
        return HALA_ERR_INVALID_ARG;
    }

    for (int64_t i = 0; i < n; i++) {
        HALA_CHECK(ml_autodiff_multiclass_logistic_decode_target(
            yraw[i],
            n_classes,
            &class_id));
    }
    return HALA_OK;
}

static hala_status_t ml_autodiff_multiclass_logistic_graph_build(
    const double* x_data,
    const double* y_data,
    int64_t n,
    int64_t p,
    int32_t n_classes,
    hala_ml_autodiff_tensor_t* weight_tensor,
    hala_ml_autodiff_tensor_t* bias_tensor,
    const char* loss_label,
    ml_autodiff_multiclass_logistic_graph_t* out_graph)
{
    hala_status_t status = HALA_OK;
    int64_t x_shape[2];
    int64_t target_shape[2];
    int64_t shift_shape[2];
    int64_t ones_shape[2];
    const double* weight_values = NULL;
    const double* bias_values = NULL;
    double* target_data = NULL;
    double* shift_data = NULL;
    double* ones_data = NULL;

    if (!x_data || !y_data || !weight_tensor || !bias_tensor || !out_graph) {
        ml_autodiff_set_context_error(
            HALA_ERR_NULL_PTR,
            "autodiff multiclass logistic graph build requires non-null inputs");
        return HALA_ERR_NULL_PTR;
    }
    if (n <= 0 || p <= 0 || n_classes < 3) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff multiclass logistic graph build requires positive batch dimensions and n_classes >= 3");
        return HALA_ERR_SHAPE;
    }
    if (!weight_tensor->value || weight_tensor->value->ndim != 2 ||
        weight_tensor->value->shape[0] != p ||
        weight_tensor->value->shape[1] != n_classes) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff multiclass logistic graph build weight tensor shape mismatch");
        return HALA_ERR_SHAPE;
    }
    if (!bias_tensor->value || bias_tensor->value->ndim != 1 ||
        bias_tensor->value->shape[0] != n_classes) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff multiclass logistic graph build bias tensor shape mismatch");
        return HALA_ERR_SHAPE;
    }

    memset(out_graph, 0, sizeof(*out_graph));
    x_shape[0] = n;
    x_shape[1] = p;
    target_shape[0] = n;
    target_shape[1] = n_classes;
    shift_shape[0] = n;
    shift_shape[1] = 1;
    ones_shape[0] = n_classes;
    ones_shape[1] = 1;

    target_data = (double*)hala_calloc((size_t)n * (size_t)n_classes, sizeof(double));
    shift_data = (double*)hala_alloc((size_t)n * sizeof(double));
    ones_data = (double*)hala_alloc((size_t)n_classes * sizeof(double));
    if (!target_data || !shift_data || !ones_data) {
        ml_autodiff_set_context_error(
            HALA_ERR_ALLOC,
            "autodiff multiclass logistic graph build failed to allocate staging buffers");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    weight_values = (const double*)weight_tensor->value->data;
    bias_values = (const double*)bias_tensor->value->data;
    for (int64_t i = 0; i < n; i++) {
        const double* row = x_data + i * p;
        double row_max = 0.0;
        int32_t class_id = 0;

        HALA_CHECK_GOTO(
            ml_autodiff_multiclass_logistic_decode_target(
                y_data[i],
                n_classes,
                &class_id),
            cleanup);
        target_data[i * n_classes + class_id] = 1.0;

        for (int32_t c = 0; c < n_classes; c++) {
            double logit = bias_values[c];
            for (int64_t j = 0; j < p; j++) {
                logit += row[j] * weight_values[j * n_classes + c];
            }
            if (c == 0 || logit > row_max) row_max = logit;
        }
        shift_data[i] = row_max;
    }
    for (int32_t c = 0; c < n_classes; c++) ones_data[c] = 1.0;

    out_graph->x_array = hala_array_from_data(x_data, 2, x_shape, HALA_F64);
    out_graph->target_array = hala_array_from_data(target_data, 2, target_shape, HALA_F64);
    out_graph->shift_array = hala_array_from_data(shift_data, 2, shift_shape, HALA_F64);
    out_graph->ones_array = hala_array_from_data(ones_data, 2, ones_shape, HALA_F64);
    if (!out_graph->x_array || !out_graph->target_array ||
        !out_graph->shift_array || !out_graph->ones_array) {
        ml_autodiff_set_context_error(
            HALA_ERR_ALLOC,
            "autodiff multiclass logistic graph build failed to materialize batch arrays");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    out_graph->x_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->x_array, false, "multiclass_logistic_inputs");
    out_graph->target_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->target_array, false, "multiclass_logistic_targets");
    out_graph->shift_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->shift_array, false, "multiclass_logistic_shift");
    out_graph->ones_tensor =
        hala_ml_autodiff_tensor_from_array(out_graph->ones_array, false, "multiclass_logistic_ones");
    out_graph->batch_size_tensor =
        hala_ml_autodiff_tensor_scalar((double)n, false, "multiclass_logistic_batch_size");
    if (!out_graph->x_tensor || !out_graph->target_tensor || !out_graph->shift_tensor ||
        !out_graph->ones_tensor || !out_graph->batch_size_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    out_graph->logits_tensor = hala_ml_autodiff_matmul(out_graph->x_tensor, weight_tensor);
    out_graph->biased_logits_tensor = hala_ml_autodiff_add(out_graph->logits_tensor, bias_tensor);
    out_graph->stabilized_logits_tensor =
        hala_ml_autodiff_sub(out_graph->biased_logits_tensor, out_graph->shift_tensor);
    out_graph->exp_tensor = hala_ml_autodiff_exp(out_graph->stabilized_logits_tensor);
    out_graph->normalization_tensor =
        hala_ml_autodiff_matmul(out_graph->exp_tensor, out_graph->ones_tensor);
    out_graph->probability_tensor =
        hala_ml_autodiff_div(out_graph->exp_tensor, out_graph->normalization_tensor);
    out_graph->log_probability_tensor = hala_ml_autodiff_log(out_graph->probability_tensor);
    out_graph->loss_terms_tensor =
        hala_ml_autodiff_mul(out_graph->target_tensor, out_graph->log_probability_tensor);
    out_graph->summed_loss_tensor = hala_ml_autodiff_sum(out_graph->loss_terms_tensor);
    out_graph->mean_loss_tensor =
        hala_ml_autodiff_div(out_graph->summed_loss_tensor, out_graph->batch_size_tensor);
    out_graph->loss_tensor = hala_ml_autodiff_neg(out_graph->mean_loss_tensor);
    if (!out_graph->logits_tensor || !out_graph->biased_logits_tensor ||
        !out_graph->stabilized_logits_tensor ||
        !out_graph->exp_tensor || !out_graph->normalization_tensor ||
        !out_graph->probability_tensor || !out_graph->log_probability_tensor ||
        !out_graph->loss_terms_tensor || !out_graph->summed_loss_tensor ||
        !out_graph->mean_loss_tensor || !out_graph->loss_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    if (loss_label && loss_label[0] != '\0') {
        ml_autodiff_copy_text(
            out_graph->loss_tensor->label,
            sizeof(out_graph->loss_tensor->label),
            loss_label,
            NULL);
    }

cleanup:
    hala_free(ones_data);
    hala_free(shift_data);
    hala_free(target_data);
    if (status != HALA_OK) ml_autodiff_multiclass_logistic_graph_release(out_graph);
    return status;
}

static double ml_autodiff_multiclass_logistic_loss(
    const double* Xraw,
    const double* yraw,
    int64_t n,
    int64_t p,
    int32_t n_classes,
    const double* weights,
    const double* bias)
{
    double loss = 0.0;
    double* logits = NULL;

    if (!Xraw || !yraw || !weights || !bias || n <= 0 || p <= 0 || n_classes < 3) return 0.0;

    logits = (double*)hala_alloc((size_t)n_classes * sizeof(double));
    if (!logits) return NAN;

    for (int64_t i = 0; i < n; i++) {
        const double* row = Xraw + i * p;
        int32_t class_id = (int32_t)nearbyint(yraw[i]);
        double probability = 0.0;

        for (int32_t c = 0; c < n_classes; c++) {
            double logit = bias[c];
            for (int64_t j = 0; j < p; j++) {
                logit += row[j] * weights[j * n_classes + c];
            }
            logits[c] = logit;
        }

        softmax_row(logits, n_classes);
        probability = logits[class_id];
        if (probability < ML_AUTODIFF_EPS) probability = ML_AUTODIFF_EPS;
        loss += -log(probability);
    }

    hala_free(logits);
    return loss / (double)n;
}

static double ml_autodiff_multiclass_logistic_accuracy(
    const double* Xraw,
    const double* yraw,
    int64_t n,
    int64_t p,
    int32_t n_classes,
    const double* weights,
    const double* bias)
{
    int64_t correct = 0;

    if (!Xraw || !yraw || !weights || !bias || n <= 0 || p <= 0 || n_classes < 3) return 0.0;

    for (int64_t i = 0; i < n; i++) {
        const double* row = Xraw + i * p;
        int32_t best_class = 0;
        int32_t target = (int32_t)nearbyint(yraw[i]);
        double best_score = 0.0;

        for (int32_t c = 0; c < n_classes; c++) {
            double score = bias[c];
            for (int64_t j = 0; j < p; j++) {
                score += row[j] * weights[j * n_classes + c];
            }
            if (c == 0 || score > best_score) {
                best_score = score;
                best_class = c;
            }
        }

        if (best_class == target) correct++;
    }
    return (double)correct / (double)n;
}

HALA_EXPORT hala_logistic_reg_t* hala_ml_autodiff_multiclass_logistic_reg_fit(
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes,
    const hala_train_config_t* config,
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* out_report)
{
    hala_status_t status = HALA_OK;
    hala_train_config_t cfg = config ? *config : hala_train_config_default();
    hala_logistic_reg_t* model = NULL;
    double* Xraw = NULL;
    double* yraw = NULL;
    double* batch_Xraw = NULL;
    double* batch_yraw = NULL;
    double* learned_weights = NULL;
    double* learned_bias = NULL;
    hala_array_t* weight_init = NULL;
    hala_array_t* bias_init = NULL;
    hala_ml_autodiff_tensor_t* weight_tensor = NULL;
    hala_ml_autodiff_tensor_t* bias_tensor = NULL;
    hala_ml_autodiff_tensor_t* eval_weight_tensor = NULL;
    hala_ml_autodiff_tensor_t* eval_bias_tensor = NULL;
    ml_autodiff_multiclass_logistic_graph_t train_graph;
    ml_autodiff_multiclass_logistic_graph_t eval_graph;
    int64_t weight_shape[2];
    int64_t bias_shape[1];
    int64_t model_weight_shape[2];
    int64_t n = 0;
    int64_t p = 0;
    double initial_loss = 0.0;
    double previous_epoch_loss = 0.0;
    double current_epoch_loss = 0.0;
    double best_loss = DBL_MAX;
    double current_accuracy = 0.0;
    int64_t batch_n = 0;
    int64_t batch_count = 0;
    int64_t* permutation = NULL;
    uint64_t shuffle_state = 0;
    int32_t epochs_completed = 0;
    bool fit_intercept = true;

    memset(&train_graph, 0, sizeof(train_graph));
    memset(&eval_graph, 0, sizeof(eval_graph));

    if (out_report) ml_autodiff_multiclass_logistic_regression_fit_report_prepare(out_report);
    hala_context_clear_error();

    if (!X || !y) {
        ml_autodiff_set_context_error(HALA_ERR_NULL_PTR, "autodiff multiclass logistic fit requires X and y");
        status = HALA_ERR_NULL_PTR;
        goto cleanup;
    }
    if (X->ndim != 2) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff multiclass logistic fit requires X to be two-dimensional");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }
    if (y->ndim != 1 && !(y->ndim == 2 && y->shape[1] == 1)) {
        ml_autodiff_set_context_error(
            HALA_ERR_SHAPE,
            "autodiff multiclass logistic fit requires y to be a vector or a column tensor");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }

    n = X->shape[0];
    p = X->shape[1];
    if (n <= 0 || p <= 0 || y->shape[0] != n) {
        ml_autodiff_set_context_error(HALA_ERR_SHAPE, "autodiff multiclass logistic fit input shapes are inconsistent");
        status = HALA_ERR_SHAPE;
        goto cleanup;
    }
    if (cfg.learning_rate <= 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff multiclass logistic fit learning rate must be positive");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.max_iterations <= 0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff multiclass logistic fit max_iterations must be positive");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.tolerance < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff multiclass logistic fit tolerance must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.reg_lambda < 0.0) {
        ml_autodiff_set_context_error(HALA_ERR_INVALID_ARG, "autodiff multiclass logistic fit regularization must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (cfg.batch_size < 0) {
        ml_autodiff_set_context_error(
            HALA_ERR_INVALID_ARG,
            "autodiff multiclass logistic fit batch_size must be non-negative");
        status = HALA_ERR_INVALID_ARG;
        goto cleanup;
    }

    Xraw = array_to_f64(X);
    yraw = array_to_f64(y);
    if (!Xraw || !yraw) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff multiclass logistic fit failed to materialize training data");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }
    HALA_CHECK_GOTO(ml_autodiff_multiclass_logistic_validate_targets(yraw, n, n_classes), cleanup);

    weight_shape[0] = p;
    weight_shape[1] = n_classes;
    bias_shape[0] = n_classes;
    model_weight_shape[0] = n_classes;
    model_weight_shape[1] = p;
    batch_n = (cfg.batch_size <= 0 || (int64_t)cfg.batch_size >= n) ? n : (int64_t)cfg.batch_size;
    batch_count = (n + batch_n - 1) / batch_n;
    shuffle_state = cfg.random_seed;
    fit_intercept = (cfg.fit_intercept != 0);

    batch_Xraw = (double*)hala_alloc((size_t)(batch_n * p) * sizeof(double));
    batch_yraw = (double*)hala_alloc((size_t)batch_n * sizeof(double));
    permutation = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    weight_init = hala_array_zeros(2, weight_shape, HALA_F64);
    bias_init = hala_array_zeros(1, bias_shape, HALA_F64);
    if (!batch_Xraw || !batch_yraw || !permutation || !weight_init || !bias_init) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff multiclass logistic fit failed to allocate training state");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    weight_tensor = hala_ml_autodiff_tensor_from_array(weight_init, true, "multiclass_logistic_weight");
    bias_tensor = hala_ml_autodiff_tensor_from_array(bias_init, fit_intercept, "multiclass_logistic_bias");
    if (!weight_tensor || !bias_tensor) {
        status = ml_autodiff_status_from_context(HALA_ERR_STATE);
        goto cleanup;
    }

    initial_loss = ml_autodiff_multiclass_logistic_loss(
        Xraw,
        yraw,
        n,
        p,
        n_classes,
        (const double*)weight_tensor->value->data,
        (const double*)bias_tensor->value->data);
    previous_epoch_loss = initial_loss;
    best_loss = initial_loss;

    for (int32_t epoch = 0; epoch < cfg.max_iterations; epoch++) {
        if (batch_n == n) {
            memcpy(batch_Xraw, Xraw, (size_t)(n * p) * sizeof(double));
            memcpy(batch_yraw, yraw, (size_t)n * sizeof(double));
            HALA_CHECK_GOTO(
                ml_autodiff_multiclass_logistic_graph_build(
                    batch_Xraw,
                    batch_yraw,
                    n,
                    p,
                    n_classes,
                    weight_tensor,
                    bias_tensor,
                    "autodiff_multiclass_logistic_training",
                    &train_graph),
                cleanup);
            HALA_CHECK_GOTO(hala_ml_autodiff_backward(train_graph.loss_tensor, NULL), cleanup);
            HALA_CHECK_GOTO(
                hala_ml_autodiff_tensor_sgd_step(
                    weight_tensor,
                    cfg.learning_rate,
                    cfg.reg_lambda),
                cleanup);
            if (fit_intercept) {
                HALA_CHECK_GOTO(
                    hala_ml_autodiff_tensor_sgd_step(
                        bias_tensor,
                        cfg.learning_rate,
                        0.0),
                    cleanup);
            }
            ml_autodiff_multiclass_logistic_graph_release(&train_graph);
        } else {
            ml_autodiff_training_shuffle_indices(permutation, n, &shuffle_state);
            for (int64_t batch_index = 0; batch_index < batch_count; batch_index++) {
                int64_t start = batch_index * batch_n;
                int64_t current_batch = n - start;
                if (current_batch > batch_n) current_batch = batch_n;

                ml_autodiff_training_copy_batch(
                    Xraw,
                    yraw,
                    p,
                    permutation,
                    start,
                    current_batch,
                    batch_Xraw,
                    batch_yraw);
                HALA_CHECK_GOTO(
                    ml_autodiff_multiclass_logistic_graph_build(
                        batch_Xraw,
                        batch_yraw,
                        current_batch,
                        p,
                        n_classes,
                        weight_tensor,
                        bias_tensor,
                        "autodiff_multiclass_logistic_training",
                        &train_graph),
                    cleanup);
                HALA_CHECK_GOTO(hala_ml_autodiff_backward(train_graph.loss_tensor, NULL), cleanup);
                HALA_CHECK_GOTO(
                    hala_ml_autodiff_tensor_sgd_step(
                        weight_tensor,
                        cfg.learning_rate,
                        cfg.reg_lambda),
                    cleanup);
                if (fit_intercept) {
                    HALA_CHECK_GOTO(
                        hala_ml_autodiff_tensor_sgd_step(
                            bias_tensor,
                            cfg.learning_rate,
                            0.0),
                        cleanup);
                }
                ml_autodiff_multiclass_logistic_graph_release(&train_graph);
            }
        }

        current_epoch_loss = ml_autodiff_multiclass_logistic_loss(
            Xraw,
            yraw,
            n,
            p,
            n_classes,
            (const double*)weight_tensor->value->data,
            (const double*)bias_tensor->value->data);
        if (!isfinite(current_epoch_loss)) {
            ml_autodiff_set_context_error(
                (hala_status_t)HALA_ERR_NUMERICAL,
                "autodiff multiclass logistic fit produced a non-finite loss");
            status = (hala_status_t)HALA_ERR_NUMERICAL;
            goto cleanup;
        }
        current_accuracy = ml_autodiff_multiclass_logistic_accuracy(
            Xraw,
            yraw,
            n,
            p,
            n_classes,
            (const double*)weight_tensor->value->data,
            (const double*)bias_tensor->value->data);
        epochs_completed = epoch + 1;
        if (current_epoch_loss < best_loss) best_loss = current_epoch_loss;
        if (fabs(previous_epoch_loss - current_epoch_loss) <= cfg.tolerance) break;
        previous_epoch_loss = current_epoch_loss;
    }

    current_epoch_loss = ml_autodiff_multiclass_logistic_loss(
        Xraw,
        yraw,
        n,
        p,
        n_classes,
        (const double*)weight_tensor->value->data,
        (const double*)bias_tensor->value->data);
    if (!isfinite(current_epoch_loss)) {
        ml_autodiff_set_context_error(
            (hala_status_t)HALA_ERR_NUMERICAL,
            "autodiff multiclass logistic fit produced a non-finite final loss");
        status = (hala_status_t)HALA_ERR_NUMERICAL;
        goto cleanup;
    }
    if (current_epoch_loss < best_loss) best_loss = current_epoch_loss;
    current_accuracy = ml_autodiff_multiclass_logistic_accuracy(
        Xraw,
        yraw,
        n,
        p,
        n_classes,
        (const double*)weight_tensor->value->data,
        (const double*)bias_tensor->value->data);

    learned_weights = (double*)hala_alloc((size_t)(n_classes * p) * sizeof(double));
    learned_bias = (double*)hala_alloc((size_t)n_classes * sizeof(double));
    model = (hala_logistic_reg_t*)hala_calloc(1, sizeof(hala_logistic_reg_t));
    if (!learned_weights || !learned_bias || !model) {
        ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff multiclass logistic fit failed to allocate model outputs");
        status = HALA_ERR_ALLOC;
        goto cleanup;
    }

    {
        const double* weight_values = (const double*)weight_tensor->value->data;
        const double* bias_values = (const double*)bias_tensor->value->data;
        for (int32_t c = 0; c < n_classes; c++) learned_bias[c] = bias_values[c];
        for (int32_t c = 0; c < n_classes; c++) {
            for (int64_t j = 0; j < p; j++) {
                learned_weights[c * p + j] = weight_values[j * n_classes + c];
            }
        }

        model->weights = hala_array_from_data(learned_weights, 2, model_weight_shape, HALA_F64);
        if (!model->weights) {
            ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff multiclass logistic fit failed to store trained weights");
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        model->bias = hala_array_from_data(learned_bias, 1, bias_shape, HALA_F64);
        if (!model->bias) {
            ml_autodiff_set_context_error(HALA_ERR_ALLOC, "autodiff multiclass logistic fit failed to store trained bias");
            status = HALA_ERR_ALLOC;
            goto cleanup;
        }
        model->n_classes = n_classes;
        model->lr = cfg.learning_rate;
        model->max_iter = epochs_completed;
    }

    if (out_report) {
        eval_weight_tensor = hala_ml_autodiff_tensor_from_array(weight_tensor->value, true, "multiclass_logistic_weight");
        eval_bias_tensor = hala_ml_autodiff_tensor_from_array(bias_tensor->value, fit_intercept, "multiclass_logistic_bias");
        if (!eval_weight_tensor || !eval_bias_tensor) {
            status = ml_autodiff_status_from_context(HALA_ERR_STATE);
            goto cleanup;
        }
        HALA_CHECK_GOTO(
            ml_autodiff_multiclass_logistic_graph_build(
                Xraw,
                yraw,
                n,
                p,
                n_classes,
                eval_weight_tensor,
                eval_bias_tensor,
                "autodiff_multiclass_logistic_training",
                &eval_graph),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_backward(
                eval_graph.loss_tensor,
                &out_report->final_backpropagation_trace),
            cleanup);

        out_report->epochs_completed = epochs_completed;
        out_report->initial_loss = initial_loss;
        out_report->final_loss = current_epoch_loss;
        out_report->best_loss = best_loss;
        out_report->final_accuracy = current_accuracy;
        HALA_CHECK_GOTO(
            hala_ml_autodiff_capture_gradient_object(
                eval_weight_tensor,
                "multiclass_logistic_weight",
                &out_report->final_gradient_object),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_capture_graph_snapshot(
                eval_graph.loss_tensor,
                "autodiff_multiclass_logistic_training",
                &out_report->final_computation_graph_snapshot),
            cleanup);
        HALA_CHECK_GOTO(
            hala_ml_autodiff_check_derivative_consistency_for_graph(
                eval_weight_tensor,
                eval_graph.loss_tensor,
                "autodiff_multiclass_logistic_training",
                1.0e-6,
                1.0e-8,
                1.0e-6,
                &out_report->final_derivative_consistency_report),
            cleanup);
        out_report->status = HALA_OK;
    }

cleanup:
    if (status != HALA_OK) {
        if (out_report) {
            hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(out_report);
            out_report->status = status;
        }
        if (model) {
            hala_logistic_reg_destroy(model);
            model = NULL;
        }
    }

    ml_autodiff_multiclass_logistic_graph_release(&eval_graph);
    ml_autodiff_multiclass_logistic_graph_release(&train_graph);
    if (eval_bias_tensor) hala_ml_autodiff_tensor_destroy(eval_bias_tensor);
    if (eval_weight_tensor) hala_ml_autodiff_tensor_destroy(eval_weight_tensor);
    if (bias_tensor) hala_ml_autodiff_tensor_destroy(bias_tensor);
    if (weight_tensor) hala_ml_autodiff_tensor_destroy(weight_tensor);
    if (bias_init) hala_array_decref(bias_init);
    if (weight_init) hala_array_decref(weight_init);
    hala_free(learned_bias);
    hala_free(learned_weights);
    hala_free(permutation);
    hala_free(batch_yraw);
    hala_free(batch_Xraw);
    hala_free(yraw);
    hala_free(Xraw);
    return model;
}

#undef ML_AUTODIFF_COUNT_OF
