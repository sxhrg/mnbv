/**
 * hala_ml_advanced.c - Advanced ML Algorithms for HaLa
 *
 * Topic 05: Lasso, Elastic Net, Polynomial Regression
 * Topic 06: SVM (SMO), Kernel PCA
 * Topic 07: KMeans, DBSCAN, GMM (EM), PCA, Agglomerative Clustering
 *
 * Pure C11, no external dependencies.
 */

#define HALA_BUILDING
#include "hala_ml_advanced.h"
#include "../include/hala_memory.h"
#include <math.h>
#include <float.h>
#include <string.h>

/* ================================================================== */
/*  Internal helpers                                                    */
/* ================================================================== */

#define ML_PI 3.14159265358979323846
#define ML_LOG2PI 1.8378770664093454836

/* Simple xorshift64 PRNG */
static uint64_t ml_rng_next(uint64_t* state) {
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

/* Uniform [0, 1) */
static double ml_rng_uniform(uint64_t* state) {
    return (double)(ml_rng_next(state) >> 11) / (double)(1ULL << 53);
}

/* Access element (i, j) of a row-major [rows, cols] F64 matrix */
static double mat_get(const double* m, int64_t cols, int64_t i, int64_t j) {
    return m[i * cols + j];
}

static void mat_set(double* m, int64_t cols, int64_t i, int64_t j, double v) {
    m[i * cols + j] = v;
}

/* Get raw F64 pointer from hala_array_t (assumes contiguous F64) */
static double* arr_f64(const hala_array_t* a) {
    return (double*)a->data;
}

/* Euclidean distance squared between two vectors */
static double vec_dist_sq(const double* a, const double* b, int64_t d) {
    double s = 0.0;
    for (int64_t i = 0; i < d; i++) {
        double diff = a[i] - b[i];
        s += diff * diff;
    }
    return s;
}

/* Dot product of two vectors */
static double vec_dot(const double* a, const double* b, int64_t n) {
    double s = 0.0;
    for (int64_t i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

/* Soft threshold: sign(x) * max(|x| - lambda, 0) */
static double soft_threshold(double x, double lambda) {
    if (x > lambda) return x - lambda;
    if (x < -lambda) return x + lambda;
    return 0.0;
}

/* ================================================================== */
/*  Topic 05: Linear Model Extensions                                  */
/* ================================================================== */

/* ── 1. Lasso Regression (Coordinate Descent) ────────────────────── */

HALA_EXPORT hala_lasso_t* hala_lasso_fit(
    const hala_array_t* X, const hala_array_t* y,
    double alpha, int32_t max_iter, double tol)
{
    if (!X || !y || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* yd = arr_f64(y);

    /* Allocate model */
    hala_lasso_t* model = (hala_lasso_t*)hala_calloc(1, sizeof(hala_lasso_t));
    if (!model) return NULL;

    int64_t wshape[1] = { p };
    model->weights = hala_array_zeros(1, wshape, HALA_F64);
    if (!model->weights) { hala_free(model); return NULL; }

    double* w = arr_f64(model->weights);
    double bias = 0.0;

    /* Precompute column norms: X_j^T X_j */
    double* col_norm = (double*)hala_calloc((size_t)p, sizeof(double));
    if (!col_norm) { hala_lasso_destroy(model); return NULL; }

    for (int64_t j = 0; j < p; j++) {
        double s = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double xij = mat_get(Xd, p, i, j);
            s += xij * xij;
        }
        col_norm[j] = s;
    }

    /* Residual: r = y - X*w - bias */
    double* r = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!r) { hala_free(col_norm); hala_lasso_destroy(model); return NULL; }

    for (int64_t i = 0; i < n; i++)
        r[i] = yd[i];

    int32_t iter;
    for (iter = 0; iter < max_iter; iter++) {
        double max_change = 0.0;

        /* Update bias */
        double r_sum = 0.0;
        for (int64_t i = 0; i < n; i++) r_sum += r[i];
        double bias_new = bias + r_sum / (double)n;
        double bias_diff = bias_new - bias;
        if (fabs(bias_diff) > 0.0) {
            for (int64_t i = 0; i < n; i++) r[i] -= bias_diff;
            bias = bias_new;
        }

        /* Coordinate descent over each feature */
        for (int64_t j = 0; j < p; j++) {
            if (col_norm[j] < 1e-15) continue;

            /* rho_j = X_j^T * (r + X_j * w_j) = X_j^T * r + col_norm[j] * w_j */
            double rho = 0.0;
            for (int64_t i = 0; i < n; i++)
                rho += mat_get(Xd, p, i, j) * r[i];
            rho += col_norm[j] * w[j];

            double w_new = soft_threshold(rho, alpha * (double)n) / col_norm[j];
            double dw = w_new - w[j];

            if (fabs(dw) > 1e-15) {
                /* Update residual */
                for (int64_t i = 0; i < n; i++)
                    r[i] -= mat_get(Xd, p, i, j) * dw;
                w[j] = w_new;
                if (fabs(dw) > max_change) max_change = fabs(dw);
            }
        }

        if (max_change < tol) { iter++; break; }
    }

    model->bias = bias;
    model->alpha = alpha;
    model->n_iter = iter;

    hala_free(r);
    hala_free(col_norm);
    return model;
}

HALA_EXPORT hala_array_t* hala_lasso_predict(const hala_lasso_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* w = arr_f64(model->weights);

    int64_t shape[1] = { n };
    hala_array_t* pred = hala_array_empty(1, shape, HALA_F64);
    if (!pred) return NULL;
    double* pd = arr_f64(pred);

    for (int64_t i = 0; i < n; i++) {
        pd[i] = model->bias + vec_dot(&Xd[i * p], w, p);
    }
    return pred;
}

HALA_EXPORT void hala_lasso_destroy(hala_lasso_t* model) {
    if (!model) return;
    if (model->weights) hala_array_decref(model->weights);
    hala_free(model);
}

/* ── 2. Elastic Net (Coordinate Descent) ─────────────────────────── */

HALA_EXPORT hala_elastic_net_t* hala_elastic_net_fit(
    const hala_array_t* X, const hala_array_t* y,
    double alpha, double l1_ratio,
    int32_t max_iter, double tol)
{
    if (!X || !y || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* yd = arr_f64(y);

    double l1_pen = alpha * l1_ratio;
    double l2_pen = alpha * (1.0 - l1_ratio);

    hala_elastic_net_t* model = (hala_elastic_net_t*)hala_calloc(1, sizeof(hala_elastic_net_t));
    if (!model) return NULL;

    int64_t wshape[1] = { p };
    model->weights = hala_array_zeros(1, wshape, HALA_F64);
    if (!model->weights) { hala_free(model); return NULL; }

    double* w = arr_f64(model->weights);
    double bias = 0.0;

    double* col_norm = (double*)hala_calloc((size_t)p, sizeof(double));
    double* r = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!col_norm || !r) {
        hala_free(col_norm); hala_free(r);
        hala_elastic_net_destroy(model);
        return NULL;
    }

    for (int64_t j = 0; j < p; j++) {
        double s = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double xij = mat_get(Xd, p, i, j);
            s += xij * xij;
        }
        col_norm[j] = s;
    }

    for (int64_t i = 0; i < n; i++)
        r[i] = yd[i];

    for (int32_t iter = 0; iter < max_iter; iter++) {
        double max_change = 0.0;

        /* Update bias */
        double r_sum = 0.0;
        for (int64_t i = 0; i < n; i++) r_sum += r[i];
        double bias_new = bias + r_sum / (double)n;
        double bias_diff = bias_new - bias;
        if (fabs(bias_diff) > 0.0) {
            for (int64_t i = 0; i < n; i++) r[i] -= bias_diff;
            bias = bias_new;
        }

        for (int64_t j = 0; j < p; j++) {
            double denom = col_norm[j] + l2_pen * (double)n;
            if (denom < 1e-15) continue;

            double rho = 0.0;
            for (int64_t i = 0; i < n; i++)
                rho += mat_get(Xd, p, i, j) * r[i];
            rho += col_norm[j] * w[j];

            double w_new = soft_threshold(rho, l1_pen * (double)n) / denom;
            double dw = w_new - w[j];

            if (fabs(dw) > 1e-15) {
                for (int64_t i = 0; i < n; i++)
                    r[i] -= mat_get(Xd, p, i, j) * dw;
                w[j] = w_new;
                if (fabs(dw) > max_change) max_change = fabs(dw);
            }
        }

        if (max_change < tol) break;
    }

    model->bias = bias;
    model->alpha = alpha;
    model->l1_ratio = l1_ratio;

    hala_free(r);
    hala_free(col_norm);
    return model;
}

HALA_EXPORT hala_array_t* hala_elastic_net_predict(const hala_elastic_net_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t p = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* w = arr_f64(model->weights);

    int64_t shape[1] = { n };
    hala_array_t* pred = hala_array_empty(1, shape, HALA_F64);
    if (!pred) return NULL;
    double* pd = arr_f64(pred);

    for (int64_t i = 0; i < n; i++)
        pd[i] = model->bias + vec_dot(&Xd[i * p], w, p);
    return pred;
}

HALA_EXPORT void hala_elastic_net_destroy(hala_elastic_net_t* model) {
    if (!model) return;
    if (model->weights) hala_array_decref(model->weights);
    hala_free(model);
}

/* ── 3. Polynomial Regression ────────────────────────────────────── */

/* Count polynomial features for given n_features and degree.
 * For degree=2, features=[1, x1, x2, x1^2, x1*x2, x2^2] minus the bias.
 * We generate all monomials of degree 1..degree. */
static int32_t poly_feature_count(int32_t n_feat, int32_t degree) {
    /* C(n_feat + degree, degree) - 1  (exclude the constant term) */
    /* Use iterative computation to avoid overflow */
    /* Total = sum_{d=1}^{degree} C(n_feat+d-1, d) */
    int32_t total = 0;
    for (int32_t d = 1; d <= degree; d++) {
        /* C(n_feat + d - 1, d) */
        int64_t c = 1;
        for (int32_t i = 0; i < d; i++) {
            c = c * (int64_t)(n_feat + d - 1 - i) / (int64_t)(i + 1);
        }
        total += (int32_t)c;
    }
    return total;
}

/* Recursive helper to generate polynomial features for one sample */
static void poly_gen_recursive(const double* x, int32_t n_feat, int32_t degree,
                                int32_t start_feat, double current_val,
                                int32_t current_degree, double* out, int32_t* idx)
{
    if (current_degree == degree) {
        out[(*idx)++] = current_val;
        return;
    }
    for (int32_t f = start_feat; f < n_feat; f++) {
        poly_gen_recursive(x, n_feat, degree, f, current_val * x[f],
                           current_degree + 1, out, idx);
    }
}

HALA_EXPORT hala_array_t* hala_poly_features(const hala_array_t* X, int32_t degree) {
    if (!X || X->ndim != 2 || degree < 1) return NULL;

    int64_t n = X->shape[0];
    int32_t p = (int32_t)X->shape[1];
    int32_t n_poly = poly_feature_count(p, degree);
    const double* Xd = arr_f64(X);

    int64_t shape[2] = { n, (int64_t)n_poly };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    for (int64_t i = 0; i < n; i++) {
        const double* xi = &Xd[i * p];
        int32_t idx = 0;
        /* Generate monomials of degree 1, 2, ..., degree */
        for (int32_t d = 1; d <= degree; d++) {
            poly_gen_recursive(xi, p, d, 0, 1.0, 0, &od[i * n_poly], &idx);
        }
    }
    return out;
}

HALA_EXPORT hala_poly_reg_t* hala_poly_reg_fit(
    const hala_array_t* X, const hala_array_t* y, int32_t degree)
{
    if (!X || !y || X->ndim != 2 || degree < 1) return NULL;

    int32_t p = (int32_t)X->shape[1];
    int32_t n_poly = poly_feature_count(p, degree);

    /* Generate polynomial features */
    hala_array_t* Xp = hala_poly_features(X, degree);
    if (!Xp) return NULL;

    int64_t n = Xp->shape[0];
    int64_t pp = Xp->shape[1];
    const double* Xpd = arr_f64(Xp);
    const double* yd = arr_f64(y);

    /* Fit via normal equation on polynomial features:
     * w = (Xp^T Xp)^{-1} Xp^T y  with bias */
    hala_poly_reg_t* model = (hala_poly_reg_t*)hala_calloc(1, sizeof(hala_poly_reg_t));
    if (!model) { hala_array_decref(Xp); return NULL; }

    model->degree = degree;
    model->n_original_features = p;
    model->n_poly_features = n_poly;

    /* Compute mean of y for bias initialization */
    double y_mean = 0.0;
    for (int64_t i = 0; i < n; i++) y_mean += yd[i];
    y_mean /= (double)n;

    /* Use gradient descent for stability */
    int64_t wshape[1] = { pp };
    model->weights = hala_array_zeros(1, wshape, HALA_F64);
    if (!model->weights) { hala_array_decref(Xp); hala_free(model); return NULL; }

    double* w = arr_f64(model->weights);
    double bias = y_mean;
    double lr = 0.001;
    int32_t max_iter = 2000;

    /* Adaptive learning rate: scale by 1/(n * max_feature_norm) */
    double max_norm = 0.0;
    for (int64_t j = 0; j < pp; j++) {
        double col_sq = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double v = mat_get(Xpd, pp, i, j);
            col_sq += v * v;
        }
        if (col_sq > max_norm) max_norm = col_sq;
    }
    if (max_norm > 0.0) lr = 1.0 / (max_norm + 1e-8);

    for (int32_t iter = 0; iter < max_iter; iter++) {
        /* Compute gradients */
        double grad_bias = 0.0;
        double* grad_w = (double*)hala_calloc((size_t)pp, sizeof(double));
        if (!grad_w) break;

        for (int64_t i = 0; i < n; i++) {
            double pred = bias + vec_dot(&Xpd[i * pp], w, pp);
            double err = pred - yd[i];
            grad_bias += err;
            for (int64_t j = 0; j < pp; j++)
                grad_w[j] += err * mat_get(Xpd, pp, i, j);
        }

        double inv_n = 1.0 / (double)n;
        bias -= lr * grad_bias * inv_n;
        double max_g = 0.0;
        for (int64_t j = 0; j < pp; j++) {
            w[j] -= lr * grad_w[j] * inv_n;
            if (fabs(grad_w[j] * inv_n) > max_g) max_g = fabs(grad_w[j] * inv_n);
        }
        hala_free(grad_w);

        if (max_g < 1e-8) break;
    }

    model->bias = bias;
    hala_array_decref(Xp);
    return model;
}

HALA_EXPORT hala_array_t* hala_poly_reg_predict(const hala_poly_reg_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    hala_array_t* Xp = hala_poly_features(X, model->degree);
    if (!Xp) return NULL;

    int64_t n = Xp->shape[0];
    int64_t pp = Xp->shape[1];
    const double* Xpd = arr_f64(Xp);
    const double* w = arr_f64(model->weights);

    int64_t shape[1] = { n };
    hala_array_t* pred = hala_array_empty(1, shape, HALA_F64);
    if (!pred) { hala_array_decref(Xp); return NULL; }
    double* pd = arr_f64(pred);

    for (int64_t i = 0; i < n; i++)
        pd[i] = model->bias + vec_dot(&Xpd[i * pp], w, pp);

    hala_array_decref(Xp);
    return pred;
}

HALA_EXPORT void hala_poly_reg_destroy(hala_poly_reg_t* model) {
    if (!model) return;
    if (model->weights) hala_array_decref(model->weights);
    hala_free(model);
}

/* ================================================================== */
/*  Topic 06: Kernel Methods                                           */
/* ================================================================== */

/* ── Kernel computation helpers ──────────────────────────────────── */

static double kernel_eval(const double* x, const double* y, int64_t d,
                           const hala_kernel_params_t* kp)
{
    switch (kp->kernel) {
    case HALA_KERNEL_LINEAR:
        return vec_dot(x, y, d);
    case HALA_KERNEL_RBF: {
        double dist = vec_dist_sq(x, y, d);
        return exp(-kp->gamma * dist);
    }
    case HALA_KERNEL_POLY: {
        double dot = vec_dot(x, y, d);
        double base = kp->gamma * dot + kp->coef0;
        double result = 1.0;
        for (int32_t i = 0; i < kp->degree; i++) result *= base;
        return result;
    }
    default:
        return vec_dot(x, y, d);
    }
}

/* Compute full kernel matrix K[i,j] = kernel(X[i], X[j]) */
static double* compute_kernel_matrix(const double* X, int64_t n, int64_t d,
                                      const hala_kernel_params_t* kp)
{
    double* K = (double*)hala_alloc((size_t)(n * n) * sizeof(double));
    if (!K) return NULL;
    for (int64_t i = 0; i < n; i++) {
        K[i * n + i] = kernel_eval(&X[i * d], &X[i * d], d, kp);
        for (int64_t j = i + 1; j < n; j++) {
            double v = kernel_eval(&X[i * d], &X[j * d], d, kp);
            K[i * n + j] = v;
            K[j * n + i] = v;
        }
    }
    return K;
}

/* ── 4. SVM (Simplified SMO) ────────────────────────────────────── */

HALA_EXPORT hala_svm_t* hala_svm_fit(
    const hala_array_t* X, const int64_t* y,
    double C, hala_kernel_params_t kernel,
    int32_t max_iter, double tol)
{
    if (!X || !y || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);

    /* Precompute kernel matrix */
    double* K = compute_kernel_matrix(Xd, n, d, &kernel);
    if (!K) return NULL;

    /* Initialize alphas and bias */
    double* alpha = (double*)hala_calloc((size_t)n, sizeof(double));
    double b = 0.0;

    if (!alpha) { hala_free(K); return NULL; }

    /* Simplified SMO */
    uint64_t rng = 42;
    for (int32_t pass = 0; pass < max_iter; pass++) {
        int32_t num_changed = 0;

        for (int64_t i = 0; i < n; i++) {
            /* Compute f(x_i) = sum_j alpha_j * y_j * K(x_j, x_i) + b */
            double fi = b;
            for (int64_t k = 0; k < n; k++)
                fi += alpha[k] * (double)y[k] * K[k * n + i];

            double Ei = fi - (double)y[i];

            /* Check KKT violation */
            double ai_yi = alpha[i] * (double)y[i];
            bool violates = false;
            if ((double)y[i] * Ei < -tol && alpha[i] < C) violates = true;
            if ((double)y[i] * Ei > tol && alpha[i] > 0) violates = true;

            if (!violates) continue;

            /* Select j != i randomly */
            int64_t j;
            do {
                j = (int64_t)(ml_rng_next(&rng) % (uint64_t)n);
            } while (j == i);

            /* Compute f(x_j) */
            double fj = b;
            for (int64_t k = 0; k < n; k++)
                fj += alpha[k] * (double)y[k] * K[k * n + j];
            double Ej = fj - (double)y[j];

            double ai_old = alpha[i];
            double aj_old = alpha[j];

            /* Compute bounds L, H */
            double L, H;
            if (y[i] != y[j]) {
                L = HALA_MAX(0.0, alpha[j] - alpha[i]);
                H = HALA_MIN(C, C + alpha[j] - alpha[i]);
            } else {
                L = HALA_MAX(0.0, alpha[i] + alpha[j] - C);
                H = HALA_MIN(C, alpha[i] + alpha[j]);
            }
            if (fabs(L - H) < 1e-15) continue;

            /* Compute eta = 2*K(i,j) - K(i,i) - K(j,j) */
            double eta = 2.0 * K[i * n + j] - K[i * n + i] - K[j * n + j];
            if (eta >= 0.0) continue;

            /* Update alpha_j */
            alpha[j] = aj_old - (double)y[j] * (Ei - Ej) / eta;

            /* Clip */
            if (alpha[j] > H) alpha[j] = H;
            if (alpha[j] < L) alpha[j] = L;

            if (fabs(alpha[j] - aj_old) < 1e-5) continue;

            /* Update alpha_i */
            alpha[i] = ai_old + (double)y[i] * (double)y[j] * (aj_old - alpha[j]);

            /* Update bias */
            double b1 = b - Ei
                       - (double)y[i] * (alpha[i] - ai_old) * K[i * n + i]
                       - (double)y[j] * (alpha[j] - aj_old) * K[i * n + j];
            double b2 = b - Ej
                       - (double)y[i] * (alpha[i] - ai_old) * K[i * n + j]
                       - (double)y[j] * (alpha[j] - aj_old) * K[j * n + j];

            if (alpha[i] > 0 && alpha[i] < C)
                b = b1;
            else if (alpha[j] > 0 && alpha[j] < C)
                b = b2;
            else
                b = (b1 + b2) / 2.0;

            num_changed++;
        }

        if (num_changed == 0) break;
    }

    /* Extract support vectors (alpha > 0) */
    int32_t n_sv = 0;
    for (int64_t i = 0; i < n; i++) {
        if (alpha[i] > 1e-8) n_sv++;
    }

    hala_svm_t* model = (hala_svm_t*)hala_calloc(1, sizeof(hala_svm_t));
    if (!model) { hala_free(K); hala_free(alpha); return NULL; }

    int64_t sv_shape[2] = { n_sv, d };
    model->support_vectors = hala_array_empty(2, sv_shape, HALA_F64);
    model->alpha = (double*)hala_alloc((size_t)n_sv * sizeof(double));
    model->sv_labels = (int64_t*)hala_alloc((size_t)n_sv * sizeof(int64_t));

    if (!model->support_vectors || !model->alpha || !model->sv_labels) {
        hala_free(K); hala_free(alpha);
        hala_svm_destroy(model);
        return NULL;
    }

    double* sv_data = arr_f64(model->support_vectors);
    int32_t si = 0;
    for (int64_t i = 0; i < n; i++) {
        if (alpha[i] > 1e-8) {
            memcpy(&sv_data[si * d], &Xd[i * d], (size_t)d * sizeof(double));
            model->alpha[si] = alpha[i];
            model->sv_labels[si] = y[i];
            si++;
        }
    }

    model->bias = b;
    model->n_sv = n_sv;
    model->n_features = (int32_t)d;
    model->C = C;
    model->kernel = kernel;

    hala_free(K);
    hala_free(alpha);
    return model;
}

HALA_EXPORT hala_array_t* hala_svm_decision_function(const hala_svm_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* sv = arr_f64(model->support_vectors);

    int64_t shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    for (int64_t i = 0; i < n; i++) {
        double f = model->bias;
        for (int32_t s = 0; s < model->n_sv; s++) {
            double kv = kernel_eval(&Xd[i * d], &sv[s * d], d, &model->kernel);
            f += model->alpha[s] * (double)model->sv_labels[s] * kv;
        }
        od[i] = f;
    }
    return out;
}

HALA_EXPORT hala_array_t* hala_svm_predict(const hala_svm_t* model, const hala_array_t* X) {
    hala_array_t* dec = hala_svm_decision_function(model, X);
    if (!dec) return NULL;

    int64_t n = dec->shape[0];
    double* dd = arr_f64(dec);

    int64_t shape[1] = { n };
    hala_array_t* pred = hala_array_empty(1, shape, HALA_F64);
    if (!pred) { hala_array_decref(dec); return NULL; }
    double* pd = arr_f64(pred);

    for (int64_t i = 0; i < n; i++)
        pd[i] = dd[i] >= 0.0 ? 1.0 : -1.0;

    hala_array_decref(dec);
    return pred;
}

HALA_EXPORT void hala_svm_destroy(hala_svm_t* model) {
    if (!model) return;
    if (model->support_vectors) hala_array_decref(model->support_vectors);
    if (model->alpha) hala_free(model->alpha);
    if (model->sv_labels) hala_free(model->sv_labels);
    hala_free(model);
}

/* ── 5. Kernel PCA ───────────────────────────────────────────────── */

HALA_EXPORT hala_kernel_pca_t* hala_kernel_pca_fit(
    const hala_array_t* X, int32_t n_components,
    hala_kernel_params_t kernel)
{
    if (!X || X->ndim != 2 || n_components < 1) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);

    if (n_components > (int32_t)n) n_components = (int32_t)n;

    /* Compute kernel matrix */
    double* K = compute_kernel_matrix(Xd, n, d, &kernel);
    if (!K) return NULL;

    /* Center the kernel matrix: K_c = K - 1_n K - K 1_n + 1_n K 1_n
     * where 1_n = (1/n) * ones(n,n) */
    double* row_mean = (double*)hala_calloc((size_t)n, sizeof(double));
    double total_mean = 0.0;
    if (!row_mean) { hala_free(K); return NULL; }

    for (int64_t i = 0; i < n; i++) {
        double s = 0.0;
        for (int64_t j = 0; j < n; j++) s += K[i * n + j];
        row_mean[i] = s / (double)n;
        total_mean += s;
    }
    total_mean /= (double)(n * n);

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            K[i * n + j] = K[i * n + j] - row_mean[i] - row_mean[j] + total_mean;
        }
    }
    hala_free(row_mean);

    /* Power iteration to find top n_components eigenvectors of K */
    hala_kernel_pca_t* model = (hala_kernel_pca_t*)hala_calloc(1, sizeof(hala_kernel_pca_t));
    if (!model) { hala_free(K); return NULL; }

    int64_t alpha_shape[2] = { n_components, n };
    model->alphas = hala_array_zeros(2, alpha_shape, HALA_F64);
    model->lambdas = (double*)hala_calloc((size_t)n_components, sizeof(double));
    model->X_fit = hala_array_copy(X);

    if (!model->alphas || !model->lambdas || !model->X_fit) {
        hala_free(K);
        hala_kernel_pca_destroy(model);
        return NULL;
    }

    double* alphas_d = arr_f64(model->alphas);
    double* v = (double*)hala_alloc((size_t)n * sizeof(double));
    double* Kv = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!v || !Kv) {
        hala_free(K); hala_free(v); hala_free(Kv);
        hala_kernel_pca_destroy(model);
        return NULL;
    }

    /* Working copy of K for deflation */
    double* Kw = (double*)hala_alloc((size_t)(n * n) * sizeof(double));
    if (!Kw) {
        hala_free(K); hala_free(v); hala_free(Kv);
        hala_kernel_pca_destroy(model);
        return NULL;
    }
    memcpy(Kw, K, (size_t)(n * n) * sizeof(double));

    for (int32_t c = 0; c < n_components; c++) {
        /* Initialize v randomly */
        uint64_t rng = 12345 + (uint64_t)c * 67890;
        double norm = 0.0;
        for (int64_t i = 0; i < n; i++) {
            v[i] = ml_rng_uniform(&rng) - 0.5;
            norm += v[i] * v[i];
        }
        norm = sqrt(norm);
        for (int64_t i = 0; i < n; i++) v[i] /= norm;

        /* Power iteration */
        double eigenvalue = 0.0;
        for (int32_t iter = 0; iter < 1000; iter++) {
            /* Kv = Kw * v */
            for (int64_t i = 0; i < n; i++) {
                Kv[i] = 0.0;
                for (int64_t j = 0; j < n; j++)
                    Kv[i] += Kw[i * n + j] * v[j];
            }

            /* eigenvalue = v^T Kv */
            double ev = vec_dot(v, Kv, n);

            /* Normalize */
            norm = 0.0;
            for (int64_t i = 0; i < n; i++) norm += Kv[i] * Kv[i];
            norm = sqrt(norm);
            if (norm < 1e-15) break;

            double max_diff = 0.0;
            for (int64_t i = 0; i < n; i++) {
                double new_v = Kv[i] / norm;
                double diff = fabs(new_v - v[i]);
                if (diff > max_diff) max_diff = diff;
                v[i] = new_v;
            }

            eigenvalue = ev;
            if (max_diff < 1e-10) break;
        }

        model->lambdas[c] = eigenvalue;
        memcpy(&alphas_d[c * n], v, (size_t)n * sizeof(double));

        /* Deflation: Kw = Kw - eigenvalue * v * v^T */
        for (int64_t i = 0; i < n; i++) {
            for (int64_t j = 0; j < n; j++) {
                Kw[i * n + j] -= eigenvalue * v[i] * v[j];
            }
        }
    }

    model->n_components = n_components;
    model->kernel = kernel;

    hala_free(K);
    hala_free(Kw);
    hala_free(v);
    hala_free(Kv);
    return model;
}

HALA_EXPORT hala_array_t* hala_kernel_pca_transform(
    const hala_kernel_pca_t* model, const hala_array_t* X)
{
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n_new = X->shape[0];
    int64_t d = X->shape[1];
    int64_t n_train = model->X_fit->shape[0];
    const double* Xd = arr_f64(X);
    const double* X_train = arr_f64(model->X_fit);
    const double* alphas_d = arr_f64(model->alphas);

    int64_t shape[2] = { n_new, model->n_components };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    /* Compute kernel between new and training data, then project */
    for (int64_t i = 0; i < n_new; i++) {
        for (int32_t c = 0; c < model->n_components; c++) {
            double val = 0.0;
            for (int64_t j = 0; j < n_train; j++) {
                double kv = kernel_eval(&Xd[i * d], &X_train[j * d], d, &model->kernel);
                val += kv * alphas_d[c * n_train + j];
            }
            od[i * model->n_components + c] = val;
        }
    }
    return out;
}

HALA_EXPORT void hala_kernel_pca_destroy(hala_kernel_pca_t* model) {
    if (!model) return;
    if (model->X_fit) hala_array_decref(model->X_fit);
    if (model->alphas) hala_array_decref(model->alphas);
    if (model->lambdas) hala_free(model->lambdas);
    hala_free(model);
}

/* ================================================================== */
/*  Topic 07: Unsupervised Learning                                    */
/* ================================================================== */

/* ── 6. KMeans (KMeans++ init + Lloyd iteration) ─────────────────── */

HALA_EXPORT hala_kmeans_t* hala_kmeans_fit(
    const hala_array_t* X, int32_t k,
    int32_t max_iter, double tol, uint64_t seed)
{
    if (!X || X->ndim != 2 || k < 1) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);

    if (k > (int32_t)n) k = (int32_t)n;

    hala_kmeans_t* model = (hala_kmeans_t*)hala_calloc(1, sizeof(hala_kmeans_t));
    if (!model) return NULL;

    int64_t cshape[2] = { k, d };
    model->centroids = hala_array_empty(2, cshape, HALA_F64);
    if (!model->centroids) { hala_free(model); return NULL; }

    double* centroids = arr_f64(model->centroids);
    model->k = k;
    model->n_features = (int32_t)d;

    /* KMeans++ initialization */
    uint64_t rng = seed ? seed : 42;
    double* dist_sq = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!dist_sq) { hala_kmeans_destroy(model); return NULL; }

    /* Pick first centroid uniformly at random */
    int64_t first = (int64_t)(ml_rng_next(&rng) % (uint64_t)n);
    memcpy(&centroids[0], &Xd[first * d], (size_t)d * sizeof(double));

    for (int32_t c = 1; c < k; c++) {
        /* Compute distance from each point to nearest existing centroid */
        double total_dist = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double min_d = DBL_MAX;
            for (int32_t cc = 0; cc < c; cc++) {
                double dd = vec_dist_sq(&Xd[i * d], &centroids[cc * d], d);
                if (dd < min_d) min_d = dd;
            }
            dist_sq[i] = min_d;
            total_dist += min_d;
        }

        /* Sample proportional to dist_sq */
        double r = ml_rng_uniform(&rng) * total_dist;
        double cumsum = 0.0;
        int64_t chosen = n - 1;
        for (int64_t i = 0; i < n; i++) {
            cumsum += dist_sq[i];
            if (cumsum >= r) { chosen = i; break; }
        }
        memcpy(&centroids[c * d], &Xd[chosen * d], (size_t)d * sizeof(double));
    }

    /* Lloyd iteration */
    int32_t* assignments = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    double* new_centroids = (double*)hala_alloc((size_t)(k * d) * sizeof(double));
    int32_t* counts = (int32_t*)hala_alloc((size_t)k * sizeof(int32_t));

    if (!assignments || !new_centroids || !counts) {
        hala_free(dist_sq); hala_free(assignments);
        hala_free(new_centroids); hala_free(counts);
        hala_kmeans_destroy(model);
        return NULL;
    }

    int32_t iter;
    for (iter = 0; iter < max_iter; iter++) {
        /* Assignment step */
        for (int64_t i = 0; i < n; i++) {
            double min_d = DBL_MAX;
            int32_t best = 0;
            for (int32_t c = 0; c < k; c++) {
                double dd = vec_dist_sq(&Xd[i * d], &centroids[c * d], d);
                if (dd < min_d) { min_d = dd; best = c; }
            }
            assignments[i] = best;
        }

        /* Update step */
        memset(new_centroids, 0, (size_t)(k * d) * sizeof(double));
        memset(counts, 0, (size_t)k * sizeof(int32_t));

        for (int64_t i = 0; i < n; i++) {
            int32_t c = assignments[i];
            counts[c]++;
            for (int64_t j = 0; j < d; j++)
                new_centroids[c * d + j] += Xd[i * d + j];
        }

        double max_shift = 0.0;
        for (int32_t c = 0; c < k; c++) {
            if (counts[c] == 0) continue;
            double inv = 1.0 / (double)counts[c];
            for (int64_t j = 0; j < d; j++)
                new_centroids[c * d + j] *= inv;

            double shift = vec_dist_sq(&centroids[c * d], &new_centroids[c * d], d);
            if (shift > max_shift) max_shift = shift;
        }

        memcpy(centroids, new_centroids, (size_t)(k * d) * sizeof(double));

        if (max_shift < tol * tol) { iter++; break; }
    }

    /* Compute inertia */
    double inertia = 0.0;
    for (int64_t i = 0; i < n; i++) {
        inertia += vec_dist_sq(&Xd[i * d], &centroids[assignments[i] * d], d);
    }

    model->n_iter = iter;
    model->inertia = inertia;

    hala_free(dist_sq);
    hala_free(assignments);
    hala_free(new_centroids);
    hala_free(counts);
    return model;
}

HALA_EXPORT hala_array_t* hala_kmeans_predict(const hala_kmeans_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* centroids = arr_f64(model->centroids);

    int64_t shape[1] = { n };
    hala_array_t* out = hala_array_zeros(1, shape, HALA_I64);
    if (!out) return NULL;
    int64_t* od = (int64_t*)out->data;

    for (int64_t i = 0; i < n; i++) {
        double min_d = DBL_MAX;
        int64_t best = 0;
        for (int32_t c = 0; c < model->k; c++) {
            double dd = vec_dist_sq(&Xd[i * d], &centroids[c * d], d);
            if (dd < min_d) { min_d = dd; best = (int64_t)c; }
        }
        od[i] = best;
    }
    return out;
}

HALA_EXPORT hala_array_t* hala_kmeans_transform(const hala_kmeans_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* centroids = arr_f64(model->centroids);

    int64_t shape[2] = { n, model->k };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    for (int64_t i = 0; i < n; i++) {
        for (int32_t c = 0; c < model->k; c++) {
            od[i * model->k + c] = sqrt(vec_dist_sq(&Xd[i * d], &centroids[c * d], d));
        }
    }
    return out;
}

HALA_EXPORT void hala_kmeans_destroy(hala_kmeans_t* model) {
    if (!model) return;
    if (model->centroids) hala_array_decref(model->centroids);
    hala_free(model);
}

/* ── 7. DBSCAN ───────────────────────────────────────────────────── */

HALA_EXPORT hala_dbscan_result_t* hala_dbscan_fit(
    const hala_array_t* X, double eps, int32_t min_pts)
{
    if (!X || X->ndim != 2 || eps <= 0.0 || min_pts < 1) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);
    double eps_sq = eps * eps;

    hala_dbscan_result_t* result = (hala_dbscan_result_t*)hala_calloc(1, sizeof(hala_dbscan_result_t));
    if (!result) return NULL;

    result->labels = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    if (!result->labels) { hala_free(result); return NULL; }

    for (int64_t i = 0; i < n; i++) result->labels[i] = -2; /* unvisited */
    result->n_samples = (int32_t)n;

    /* Neighbor list scratch space */
    int64_t* neighbors = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    int64_t* queue = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    if (!neighbors || !queue) {
        hala_free(neighbors); hala_free(queue);
        hala_dbscan_destroy(result);
        return NULL;
    }

    int32_t cluster_id = 0;

    for (int64_t i = 0; i < n; i++) {
        if (result->labels[i] != -2) continue; /* already visited */

        /* Find neighbors of i */
        int64_t n_neighbors = 0;
        for (int64_t j = 0; j < n; j++) {
            if (vec_dist_sq(&Xd[i * d], &Xd[j * d], d) <= eps_sq)
                neighbors[n_neighbors++] = j;
        }

        if (n_neighbors < min_pts) {
            result->labels[i] = -1; /* noise */
            continue;
        }

        /* Start new cluster */
        result->labels[i] = cluster_id;

        /* BFS expansion using queue */
        int64_t q_head = 0, q_tail = 0;
        for (int64_t ni = 0; ni < n_neighbors; ni++) {
            int64_t nb = neighbors[ni];
            if (nb == i) continue;
            if (result->labels[nb] == -1) {
                result->labels[nb] = cluster_id; /* noise becomes border */
            }
            if (result->labels[nb] != -2) continue;
            result->labels[nb] = cluster_id;
            queue[q_tail++] = nb;
        }

        while (q_head < q_tail) {
            int64_t qi = queue[q_head++];

            /* Find neighbors of qi */
            int64_t qi_nn = 0;
            for (int64_t j = 0; j < n; j++) {
                if (vec_dist_sq(&Xd[qi * d], &Xd[j * d], d) <= eps_sq)
                    qi_nn++;
            }

            if (qi_nn < min_pts) continue; /* not a core point */

            /* Expand */
            for (int64_t j = 0; j < n; j++) {
                if (vec_dist_sq(&Xd[qi * d], &Xd[j * d], d) > eps_sq) continue;
                if (result->labels[j] == -1) {
                    result->labels[j] = cluster_id;
                }
                if (result->labels[j] != -2) continue;
                result->labels[j] = cluster_id;
                queue[q_tail++] = j;
            }
        }

        cluster_id++;
    }

    result->n_clusters = cluster_id;
    result->n_noise = 0;
    for (int64_t i = 0; i < n; i++) {
        if (result->labels[i] == -1) result->n_noise++;
    }

    hala_free(neighbors);
    hala_free(queue);
    return result;
}

HALA_EXPORT void hala_dbscan_destroy(hala_dbscan_result_t* result) {
    if (!result) return;
    if (result->labels) hala_free(result->labels);
    hala_free(result);
}

/* ── 8. Gaussian Mixture Model (EM Algorithm) ────────────────────── */

/* Internal: compute log N(x | mu, Sigma) for diagonal covariance.
 * log p = -0.5 * [ d*log(2pi) + sum(log(var_j)) + sum((x_j-mu_j)^2 / var_j) ] */
static double gmm_log_gauss_diag(const double* x, const double* mu,
                                  const double* var, int64_t d)
{
    double log_det = 0.0;
    double maha = 0.0;
    for (int64_t j = 0; j < d; j++) {
        double v = var[j];
        if (v < 1e-300) v = 1e-300;
        log_det += log(v);
        double diff = x[j] - mu[j];
        maha += diff * diff / v;
    }
    return -0.5 * ((double)d * ML_LOG2PI + log_det + maha);
}

/* Internal: compute log N(x | mu, Sigma) for full covariance.
 * We need to solve Sigma * z = (x - mu), then maha = (x-mu)^T z
 * and log_det = sum(log(diag(L))) * 2 where L = cholesky(Sigma).
 * Uses Cholesky decomposition. */

/* Cholesky decomposition: A = L * L^T, L is lower triangular.
 * A is [d, d], L is written in-place into out[d*d]. Returns false if not PD. */
static bool cholesky_decompose(const double* A, double* L, int64_t d) {
    memset(L, 0, (size_t)(d * d) * sizeof(double));
    for (int64_t i = 0; i < d; i++) {
        for (int64_t j = 0; j <= i; j++) {
            double s = 0.0;
            for (int64_t k = 0; k < j; k++)
                s += L[i * d + k] * L[j * d + k];
            if (i == j) {
                double diag = A[i * d + i] - s;
                if (diag <= 0.0) return false;
                L[i * d + j] = sqrt(diag);
            } else {
                L[i * d + j] = (A[i * d + j] - s) / L[j * d + j];
            }
        }
    }
    return true;
}

/* Solve L * z = b where L is lower triangular [d, d] */
static void cholesky_solve_lower(const double* L, const double* b, double* z, int64_t d) {
    for (int64_t i = 0; i < d; i++) {
        double s = b[i];
        for (int64_t j = 0; j < i; j++)
            s -= L[i * d + j] * z[j];
        z[i] = s / L[i * d + i];
    }
}

static double gmm_log_gauss_full(const double* x, const double* mu,
                                  const double* cov, double* L_buf,
                                  double* z_buf, double* diff_buf, int64_t d)
{
    /* diff = x - mu */
    for (int64_t j = 0; j < d; j++)
        diff_buf[j] = x[j] - mu[j];

    /* Cholesky: cov = L * L^T */
    if (!cholesky_decompose(cov, L_buf, d)) {
        /* Fallback: treat as diagonal */
        double log_det = 0.0, maha = 0.0;
        for (int64_t j = 0; j < d; j++) {
            double v = cov[j * d + j];
            if (v < 1e-300) v = 1e-300;
            log_det += log(v);
            maha += diff_buf[j] * diff_buf[j] / v;
        }
        return -0.5 * ((double)d * ML_LOG2PI + log_det + maha);
    }

    /* log_det = 2 * sum(log(diag(L))) */
    double log_det = 0.0;
    for (int64_t j = 0; j < d; j++)
        log_det += log(L_buf[j * d + j]);
    log_det *= 2.0;

    /* Solve L * z = diff */
    cholesky_solve_lower(L_buf, diff_buf, z_buf, d);

    /* maha = z^T z */
    double maha = vec_dot(z_buf, z_buf, d);

    return -0.5 * ((double)d * ML_LOG2PI + log_det + maha);
}

HALA_EXPORT hala_gmm_t* hala_gmm_fit(
    const hala_array_t* X, int32_t k,
    int32_t max_iter, double tol,
    bool diagonal, uint64_t seed)
{
    if (!X || X->ndim != 2 || k < 1) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);

    if (k > (int32_t)n) k = (int32_t)n;

    hala_gmm_t* model = (hala_gmm_t*)hala_calloc(1, sizeof(hala_gmm_t));
    if (!model) return NULL;

    model->k = k;
    model->n_features = (int32_t)d;
    model->diagonal = diagonal;

    /* Allocate means [k, d] */
    int64_t mshape[2] = { k, d };
    model->means = hala_array_empty(2, mshape, HALA_F64);
    if (!model->means) { hala_gmm_destroy(model); return NULL; }

    /* Allocate covariances */
    if (diagonal) {
        int64_t cshape[2] = { k, d };
        model->covariances = hala_array_empty(2, cshape, HALA_F64);
    } else {
        int64_t cshape[3] = { k, d, d };
        model->covariances = hala_array_empty(3, cshape, HALA_F64);
    }
    if (!model->covariances) { hala_gmm_destroy(model); return NULL; }

    /* Allocate weights [k] */
    model->weights = (double*)hala_alloc((size_t)k * sizeof(double));
    if (!model->weights) { hala_gmm_destroy(model); return NULL; }

    double* means = arr_f64(model->means);
    double* covs = arr_f64(model->covariances);

    /* Initialize: pick k random points as means, unit variance, equal weights */
    uint64_t rng = seed ? seed : 42;
    for (int32_t c = 0; c < k; c++) {
        int64_t idx = (int64_t)(ml_rng_next(&rng) % (uint64_t)n);
        memcpy(&means[c * d], &Xd[idx * d], (size_t)d * sizeof(double));
        model->weights[c] = 1.0 / (double)k;

        if (diagonal) {
            for (int64_t j = 0; j < d; j++)
                covs[c * d + j] = 1.0;
        } else {
            /* Identity matrix */
            memset(&covs[c * d * d], 0, (size_t)(d * d) * sizeof(double));
            for (int64_t j = 0; j < d; j++)
                covs[c * d * d + j * d + j] = 1.0;
        }
    }

    /* Responsibility matrix [n, k] */
    double* resp = (double*)hala_alloc((size_t)(n * k) * sizeof(double));
    /* Scratch buffers for full covariance */
    double* L_buf = NULL;
    double* z_buf = NULL;
    double* diff_buf = NULL;
    if (!diagonal) {
        L_buf = (double*)hala_alloc((size_t)(d * d) * sizeof(double));
        z_buf = (double*)hala_alloc((size_t)d * sizeof(double));
        diff_buf = (double*)hala_alloc((size_t)d * sizeof(double));
        if (!L_buf || !z_buf || !diff_buf) {
            hala_free(resp); hala_free(L_buf); hala_free(z_buf); hala_free(diff_buf);
            hala_gmm_destroy(model);
            return NULL;
        }
    }
    if (!resp) {
        hala_free(L_buf); hala_free(z_buf); hala_free(diff_buf);
        hala_gmm_destroy(model);
        return NULL;
    }

    double prev_ll = -DBL_MAX;
    int32_t iter;

    for (iter = 0; iter < max_iter; iter++) {
        /* ── E-step: compute responsibilities ── */
        double total_ll = 0.0;

        for (int64_t i = 0; i < n; i++) {
            double log_probs[256]; /* stack buffer, k should be small */
            double* lp = (k <= 256) ? log_probs : (double*)hala_alloc((size_t)k * sizeof(double));

            double max_lp = -DBL_MAX;
            for (int32_t c = 0; c < k; c++) {
                double log_w = log(model->weights[c] > 1e-300 ? model->weights[c] : 1e-300);
                double log_g;
                if (diagonal) {
                    log_g = gmm_log_gauss_diag(&Xd[i * d], &means[c * d],
                                                &covs[c * d], d);
                } else {
                    log_g = gmm_log_gauss_full(&Xd[i * d], &means[c * d],
                                                &covs[c * d * d], L_buf, z_buf, diff_buf, d);
                }
                lp[c] = log_w + log_g;
                if (lp[c] > max_lp) max_lp = lp[c];
            }

            /* Log-sum-exp for numerical stability */
            double sum_exp = 0.0;
            for (int32_t c = 0; c < k; c++) {
                resp[i * k + c] = exp(lp[c] - max_lp);
                sum_exp += resp[i * k + c];
            }

            double log_sum = max_lp + log(sum_exp > 0.0 ? sum_exp : 1e-300);
            total_ll += log_sum;

            /* Normalize responsibilities */
            double inv_sum = 1.0 / (sum_exp > 1e-300 ? sum_exp : 1e-300);
            for (int32_t c = 0; c < k; c++)
                resp[i * k + c] *= inv_sum;

            if (k > 256) hala_free(lp);
        }

        /* Check convergence */
        double avg_ll = total_ll / (double)n;
        if (iter > 0 && fabs(avg_ll - prev_ll) < tol) {
            model->log_likelihood = avg_ll;
            iter++;
            break;
        }
        prev_ll = avg_ll;
        model->log_likelihood = avg_ll;

        /* ── M-step: update parameters ── */
        for (int32_t c = 0; c < k; c++) {
            /* N_c = sum of responsibilities for cluster c */
            double Nc = 0.0;
            for (int64_t i = 0; i < n; i++)
                Nc += resp[i * k + c];

            if (Nc < 1e-10) {
                /* Dead component: reinitialize */
                int64_t idx = (int64_t)(ml_rng_next(&rng) % (uint64_t)n);
                memcpy(&means[c * d], &Xd[idx * d], (size_t)d * sizeof(double));
                model->weights[c] = 1.0 / (double)k;
                if (diagonal) {
                    for (int64_t j = 0; j < d; j++) covs[c * d + j] = 1.0;
                } else {
                    memset(&covs[c * d * d], 0, (size_t)(d * d) * sizeof(double));
                    for (int64_t j = 0; j < d; j++) covs[c * d * d + j * d + j] = 1.0;
                }
                continue;
            }

            double inv_Nc = 1.0 / Nc;

            /* Update mean */
            memset(&means[c * d], 0, (size_t)d * sizeof(double));
            for (int64_t i = 0; i < n; i++) {
                double r = resp[i * k + c];
                for (int64_t j = 0; j < d; j++)
                    means[c * d + j] += r * Xd[i * d + j];
            }
            for (int64_t j = 0; j < d; j++)
                means[c * d + j] *= inv_Nc;

            /* Update covariance */
            if (diagonal) {
                memset(&covs[c * d], 0, (size_t)d * sizeof(double));
                for (int64_t i = 0; i < n; i++) {
                    double r = resp[i * k + c];
                    for (int64_t j = 0; j < d; j++) {
                        double diff = Xd[i * d + j] - means[c * d + j];
                        covs[c * d + j] += r * diff * diff;
                    }
                }
                for (int64_t j = 0; j < d; j++) {
                    covs[c * d + j] *= inv_Nc;
                    /* Regularization floor */
                    if (covs[c * d + j] < 1e-6) covs[c * d + j] = 1e-6;
                }
            } else {
                memset(&covs[c * d * d], 0, (size_t)(d * d) * sizeof(double));
                for (int64_t i = 0; i < n; i++) {
                    double r = resp[i * k + c];
                    for (int64_t j1 = 0; j1 < d; j1++) {
                        double dj1 = Xd[i * d + j1] - means[c * d + j1];
                        for (int64_t j2 = j1; j2 < d; j2++) {
                            double dj2 = Xd[i * d + j2] - means[c * d + j2];
                            covs[c * d * d + j1 * d + j2] += r * dj1 * dj2;
                        }
                    }
                }
                for (int64_t j1 = 0; j1 < d; j1++) {
                    for (int64_t j2 = j1; j2 < d; j2++) {
                        covs[c * d * d + j1 * d + j2] *= inv_Nc;
                        covs[c * d * d + j2 * d + j1] = covs[c * d * d + j1 * d + j2];
                    }
                    /* Regularization on diagonal */
                    covs[c * d * d + j1 * d + j1] += 1e-6;
                }
            }

            /* Update weight */
            model->weights[c] = Nc / (double)n;
        }
    }

    model->n_iter = iter;

    hala_free(resp);
    hala_free(L_buf);
    hala_free(z_buf);
    hala_free(diff_buf);
    return model;
}

HALA_EXPORT hala_array_t* hala_gmm_predict_proba(const hala_gmm_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    int32_t k = model->k;
    const double* Xd = arr_f64(X);
    const double* means = arr_f64(model->means);
    const double* covs = arr_f64(model->covariances);

    int64_t shape[2] = { n, k };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    double* L_buf = NULL, *z_buf = NULL, *diff_buf = NULL;
    if (!model->diagonal) {
        L_buf = (double*)hala_alloc((size_t)(d * d) * sizeof(double));
        z_buf = (double*)hala_alloc((size_t)d * sizeof(double));
        diff_buf = (double*)hala_alloc((size_t)d * sizeof(double));
    }

    for (int64_t i = 0; i < n; i++) {
        double max_lp = -DBL_MAX;
        for (int32_t c = 0; c < k; c++) {
            double log_w = log(model->weights[c] > 1e-300 ? model->weights[c] : 1e-300);
            double log_g;
            if (model->diagonal) {
                log_g = gmm_log_gauss_diag(&Xd[i * d], &means[c * d], &covs[c * d], d);
            } else {
                log_g = gmm_log_gauss_full(&Xd[i * d], &means[c * d], &covs[c * d * d],
                                            L_buf, z_buf, diff_buf, d);
            }
            od[i * k + c] = log_w + log_g;
            if (od[i * k + c] > max_lp) max_lp = od[i * k + c];
        }

        double sum_exp = 0.0;
        for (int32_t c = 0; c < k; c++) {
            od[i * k + c] = exp(od[i * k + c] - max_lp);
            sum_exp += od[i * k + c];
        }
        double inv = 1.0 / (sum_exp > 1e-300 ? sum_exp : 1e-300);
        for (int32_t c = 0; c < k; c++)
            od[i * k + c] *= inv;
    }

    hala_free(L_buf); hala_free(z_buf); hala_free(diff_buf);
    return out;
}

HALA_EXPORT hala_array_t* hala_gmm_predict(const hala_gmm_t* model, const hala_array_t* X) {
    hala_array_t* proba = hala_gmm_predict_proba(model, X);
    if (!proba) return NULL;

    int64_t n = proba->shape[0];
    int32_t k = (int32_t)proba->shape[1];
    const double* pd = arr_f64(proba);

    int64_t shape[1] = { n };
    hala_array_t* out = hala_array_empty(1, shape, HALA_I64);
    if (!out) { hala_array_decref(proba); return NULL; }
    int64_t* od = (int64_t*)out->data;

    for (int64_t i = 0; i < n; i++) {
        double best = -1.0;
        int64_t best_c = 0;
        for (int32_t c = 0; c < k; c++) {
            if (pd[i * k + c] > best) {
                best = pd[i * k + c];
                best_c = (int64_t)c;
            }
        }
        od[i] = best_c;
    }

    hala_array_decref(proba);
    return out;
}

HALA_EXPORT double hala_gmm_score(const hala_gmm_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return -DBL_MAX;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    int32_t k = model->k;
    const double* Xd = arr_f64(X);
    const double* means = arr_f64(model->means);
    const double* covs = arr_f64(model->covariances);

    double* L_buf = NULL, *z_buf = NULL, *diff_buf = NULL;
    if (!model->diagonal) {
        L_buf = (double*)hala_alloc((size_t)(d * d) * sizeof(double));
        z_buf = (double*)hala_alloc((size_t)d * sizeof(double));
        diff_buf = (double*)hala_alloc((size_t)d * sizeof(double));
    }

    double total_ll = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double max_lp = -DBL_MAX;
        double lps[256];
        double* lp = (k <= 256) ? lps : (double*)hala_alloc((size_t)k * sizeof(double));

        for (int32_t c = 0; c < k; c++) {
            double log_w = log(model->weights[c] > 1e-300 ? model->weights[c] : 1e-300);
            double log_g;
            if (model->diagonal) {
                log_g = gmm_log_gauss_diag(&Xd[i * d], &means[c * d], &covs[c * d], d);
            } else {
                log_g = gmm_log_gauss_full(&Xd[i * d], &means[c * d], &covs[c * d * d],
                                            L_buf, z_buf, diff_buf, d);
            }
            lp[c] = log_w + log_g;
            if (lp[c] > max_lp) max_lp = lp[c];
        }

        double sum_exp = 0.0;
        for (int32_t c = 0; c < k; c++)
            sum_exp += exp(lp[c] - max_lp);
        total_ll += max_lp + log(sum_exp > 0.0 ? sum_exp : 1e-300);

        if (k > 256) hala_free(lp);
    }

    hala_free(L_buf); hala_free(z_buf); hala_free(diff_buf);
    return total_ll / (double)n;
}

HALA_EXPORT void hala_gmm_destroy(hala_gmm_t* model) {
    if (!model) return;
    if (model->means) hala_array_decref(model->means);
    if (model->covariances) hala_array_decref(model->covariances);
    if (model->weights) hala_free(model->weights);
    hala_free(model);
}

/* ── 9. PCA (Power Iteration + Deflation) ────────────────────────── */

HALA_EXPORT hala_pca_t* hala_pca_fit(const hala_array_t* X, int32_t n_components) {
    if (!X || X->ndim != 2 || n_components < 1) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);

    if (n_components > (int32_t)d) n_components = (int32_t)d;

    hala_pca_t* model = (hala_pca_t*)hala_calloc(1, sizeof(hala_pca_t));
    if (!model) return NULL;

    model->n_components = n_components;
    model->n_features = (int32_t)d;

    /* Compute mean */
    int64_t mshape[1] = { d };
    model->mean = hala_array_zeros(1, mshape, HALA_F64);
    if (!model->mean) { hala_pca_destroy(model); return NULL; }
    double* mean = arr_f64(model->mean);

    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j < d; j++)
            mean[j] += Xd[i * d + j];
    double inv_n = 1.0 / (double)n;
    for (int64_t j = 0; j < d; j++)
        mean[j] *= inv_n;

    /* Center data: X_c = X - mean */
    double* Xc = (double*)hala_alloc((size_t)(n * d) * sizeof(double));
    if (!Xc) { hala_pca_destroy(model); return NULL; }

    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j < d; j++)
            Xc[i * d + j] = Xd[i * d + j] - mean[j];

    /* Compute covariance matrix: C = (1/n) * Xc^T * Xc  [d, d] */
    double* cov = (double*)hala_calloc((size_t)(d * d), sizeof(double));
    if (!cov) { hala_free(Xc); hala_pca_destroy(model); return NULL; }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j1 = 0; j1 < d; j1++) {
            double xj1 = Xc[i * d + j1];
            /* Exploit symmetry: only compute upper triangle */
            for (int64_t j2 = j1; j2 < d; j2++) {
                cov[j1 * d + j2] += xj1 * Xc[i * d + j2];
            }
        }
    }
    for (int64_t j1 = 0; j1 < d; j1++) {
        for (int64_t j2 = j1; j2 < d; j2++) {
            cov[j1 * d + j2] *= inv_n;
            cov[j2 * d + j1] = cov[j1 * d + j2];
        }
    }

    /* Total variance = trace(cov) */
    double total_var = 0.0;
    for (int64_t j = 0; j < d; j++)
        total_var += cov[j * d + j];
    model->total_variance = total_var;

    /* Allocate components [n_components, d] */
    int64_t comp_shape[2] = { n_components, d };
    model->components = hala_array_empty(2, comp_shape, HALA_F64);
    model->explained_variance = (double*)hala_alloc((size_t)n_components * sizeof(double));
    model->explained_ratio = (double*)hala_alloc((size_t)n_components * sizeof(double));

    if (!model->components || !model->explained_variance || !model->explained_ratio) {
        hala_free(Xc); hala_free(cov);
        hala_pca_destroy(model);
        return NULL;
    }

    double* comp = arr_f64(model->components);

    /* Working copy of cov for deflation */
    double* cov_w = (double*)hala_alloc((size_t)(d * d) * sizeof(double));
    double* v = (double*)hala_alloc((size_t)d * sizeof(double));
    double* Cv = (double*)hala_alloc((size_t)d * sizeof(double));

    if (!cov_w || !v || !Cv) {
        hala_free(Xc); hala_free(cov); hala_free(cov_w);
        hala_free(v); hala_free(Cv);
        hala_pca_destroy(model);
        return NULL;
    }
    memcpy(cov_w, cov, (size_t)(d * d) * sizeof(double));

    /* Power iteration for each component */
    for (int32_t c = 0; c < n_components; c++) {
        /* Initialize v with random unit vector */
        uint64_t rng = 98765 + (uint64_t)c * 54321;
        double norm = 0.0;
        for (int64_t j = 0; j < d; j++) {
            v[j] = ml_rng_uniform(&rng) - 0.5;
            norm += v[j] * v[j];
        }
        norm = sqrt(norm);
        if (norm < 1e-15) { v[0] = 1.0; norm = 1.0; }
        for (int64_t j = 0; j < d; j++) v[j] /= norm;

        double eigenvalue = 0.0;
        for (int32_t iter = 0; iter < 2000; iter++) {
            /* Cv = cov_w * v */
            for (int64_t j = 0; j < d; j++) {
                Cv[j] = 0.0;
                for (int64_t k = 0; k < d; k++)
                    Cv[j] += cov_w[j * d + k] * v[k];
            }

            /* eigenvalue = v^T Cv */
            eigenvalue = vec_dot(v, Cv, d);

            /* Normalize Cv */
            norm = 0.0;
            for (int64_t j = 0; j < d; j++) norm += Cv[j] * Cv[j];
            norm = sqrt(norm);
            if (norm < 1e-15) break;

            double max_diff = 0.0;
            for (int64_t j = 0; j < d; j++) {
                double new_v = Cv[j] / norm;
                double diff = fabs(new_v - v[j]);
                if (diff > max_diff) max_diff = diff;
                v[j] = new_v;
            }

            if (max_diff < 1e-12) break;
        }

        /* Store component and eigenvalue */
        memcpy(&comp[c * d], v, (size_t)d * sizeof(double));
        model->explained_variance[c] = eigenvalue > 0.0 ? eigenvalue : 0.0;
        model->explained_ratio[c] = (total_var > 1e-15)
            ? model->explained_variance[c] / total_var : 0.0;

        /* Deflation: cov_w = cov_w - eigenvalue * v * v^T */
        for (int64_t j1 = 0; j1 < d; j1++) {
            for (int64_t j2 = 0; j2 < d; j2++) {
                cov_w[j1 * d + j2] -= eigenvalue * v[j1] * v[j2];
            }
        }
    }

    hala_free(Xc);
    hala_free(cov);
    hala_free(cov_w);
    hala_free(v);
    hala_free(Cv);
    return model;
}

HALA_EXPORT hala_array_t* hala_pca_transform(const hala_pca_t* model, const hala_array_t* X) {
    if (!model || !X || X->ndim != 2) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);
    const double* mean = arr_f64(model->mean);
    const double* comp = arr_f64(model->components);
    int32_t nc = model->n_components;

    int64_t shape[2] = { n, nc };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    for (int64_t i = 0; i < n; i++) {
        for (int32_t c = 0; c < nc; c++) {
            double val = 0.0;
            for (int64_t j = 0; j < d; j++)
                val += (Xd[i * d + j] - mean[j]) * comp[c * d + j];
            od[i * nc + c] = val;
        }
    }
    return out;
}

HALA_EXPORT hala_array_t* hala_pca_inverse_transform(const hala_pca_t* model, const hala_array_t* Z) {
    if (!model || !Z || Z->ndim != 2) return NULL;

    int64_t n = Z->shape[0];
    int32_t nc = model->n_components;
    int64_t d = model->n_features;
    const double* Zd = arr_f64(Z);
    const double* mean = arr_f64(model->mean);
    const double* comp = arr_f64(model->components);

    int64_t shape[2] = { n, d };
    hala_array_t* out = hala_array_empty(2, shape, HALA_F64);
    if (!out) return NULL;
    double* od = arr_f64(out);

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < d; j++) {
            double val = mean[j];
            for (int32_t c = 0; c < nc; c++)
                val += Zd[i * nc + c] * comp[c * d + j];
            od[i * d + j] = val;
        }
    }
    return out;
}

HALA_EXPORT void hala_pca_destroy(hala_pca_t* model) {
    if (!model) return;
    if (model->components) hala_array_decref(model->components);
    if (model->mean) hala_array_decref(model->mean);
    if (model->explained_variance) hala_free(model->explained_variance);
    if (model->explained_ratio) hala_free(model->explained_ratio);
    hala_free(model);
}

/* ── 10. Agglomerative Clustering ────────────────────────────────── */

/* Compute initial pairwise distance matrix (condensed, upper triangle) */
static double* agglo_pairwise_dist(const double* X, int64_t n, int64_t d) {
    /* Store as full n x n matrix for easier linkage updates */
    double* dist = (double*)hala_alloc((size_t)(n * n) * sizeof(double));
    if (!dist) return NULL;

    for (int64_t i = 0; i < n; i++) {
        dist[i * n + i] = 0.0;
        for (int64_t j = i + 1; j < n; j++) {
            double dd = vec_dist_sq(&X[i * d], &X[j * d], d);
            dd = sqrt(dd);
            dist[i * n + j] = dd;
            dist[j * n + i] = dd;
        }
    }
    return dist;
}

HALA_EXPORT hala_agglo_result_t* hala_agglo_fit(
    const hala_array_t* X, int32_t n_clusters,
    hala_linkage_t linkage)
{
    if (!X || X->ndim != 2 || n_clusters < 1) return NULL;

    int64_t n = X->shape[0];
    int64_t d = X->shape[1];
    const double* Xd = arr_f64(X);

    if (n_clusters > (int32_t)n) n_clusters = (int32_t)n;

    hala_agglo_result_t* result = (hala_agglo_result_t*)hala_calloc(1, sizeof(hala_agglo_result_t));
    if (!result) return NULL;

    result->n_samples = (int32_t)n;
    result->labels = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    result->merge_a = (int32_t*)hala_alloc((size_t)(n - 1) * sizeof(int32_t));
    result->merge_b = (int32_t*)hala_alloc((size_t)(n - 1) * sizeof(int32_t));
    result->merge_dist = (double*)hala_alloc((size_t)(n - 1) * sizeof(double));

    if (!result->labels || !result->merge_a || !result->merge_b || !result->merge_dist) {
        hala_agglo_destroy(result);
        return NULL;
    }

    /* Distance matrix (will be updated during merges) */
    double* dist = agglo_pairwise_dist(Xd, n, d);
    if (!dist) { hala_agglo_destroy(result); return NULL; }

    /* Cluster sizes (for Ward and average linkage) */
    int32_t* sizes = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    /* Active cluster flags */
    bool* active = (bool*)hala_alloc((size_t)n * sizeof(bool));
    /* Cluster centroids for Ward linkage [n, d] */
    double* centroids = NULL;
    if (linkage == HALA_LINKAGE_WARD) {
        centroids = (double*)hala_alloc((size_t)(n * d) * sizeof(double));
        if (!centroids) {
            hala_free(dist); hala_free(sizes); hala_free(active);
            hala_agglo_destroy(result);
            return NULL;
        }
        memcpy(centroids, Xd, (size_t)(n * d) * sizeof(double));
    }

    if (!sizes || !active) {
        hala_free(dist); hala_free(sizes); hala_free(active); hala_free(centroids);
        hala_agglo_destroy(result);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        sizes[i] = 1;
        active[i] = true;
    }

    /* Each sample starts as its own cluster, label = index */
    /* We'll track which cluster each original point belongs to via a union-find-like approach.
     * cluster_id[i] = current cluster representative for original point i.
     * When we merge clusters a and b, we keep a as the representative. */
    int32_t* cluster_id = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    if (!cluster_id) {
        hala_free(dist); hala_free(sizes); hala_free(active); hala_free(centroids);
        hala_agglo_destroy(result);
        return NULL;
    }
    for (int64_t i = 0; i < n; i++) cluster_id[i] = (int32_t)i;

    int32_t current_clusters = (int32_t)n;
    int32_t merge_idx = 0;

    while (current_clusters > n_clusters) {
        /* Find the pair of active clusters with minimum distance */
        double min_dist = DBL_MAX;
        int32_t mi = -1, mj = -1;

        for (int64_t i = 0; i < n; i++) {
            if (!active[i]) continue;
            for (int64_t j = i + 1; j < n; j++) {
                if (!active[j]) continue;
                double dd;
                if (linkage == HALA_LINKAGE_WARD) {
                    /* Ward distance: increase in total within-cluster variance
                     * d_ward(a,b) = sqrt(2*na*nb/(na+nb)) * ||ca - cb|| */
                    double cent_dist = vec_dist_sq(&centroids[i * d], &centroids[j * d], d);
                    double factor = 2.0 * (double)sizes[i] * (double)sizes[j]
                                    / (double)(sizes[i] + sizes[j]);
                    dd = sqrt(factor * cent_dist);
                } else {
                    dd = dist[i * n + j];
                }
                if (dd < min_dist) {
                    min_dist = dd;
                    mi = (int32_t)i;
                    mj = (int32_t)j;
                }
            }
        }

        if (mi < 0 || mj < 0) break;

        /* Record merge */
        result->merge_a[merge_idx] = mi;
        result->merge_b[merge_idx] = mj;
        result->merge_dist[merge_idx] = min_dist;
        merge_idx++;

        /* Update centroids for Ward */
        if (linkage == HALA_LINKAGE_WARD) {
            double total = (double)(sizes[mi] + sizes[mj]);
            for (int64_t j = 0; j < d; j++) {
                centroids[mi * d + j] = (centroids[mi * d + j] * (double)sizes[mi]
                                        + centroids[mj * d + j] * (double)sizes[mj]) / total;
            }
        }

        /* Update distance matrix: merge mj into mi */
        int32_t new_size = sizes[mi] + sizes[mj];

        for (int64_t k = 0; k < n; k++) {
            if (!active[k] || k == (int64_t)mi || k == (int64_t)mj) continue;

            double d_ik = dist[mi * n + k];
            double d_jk = dist[mj * n + k];
            double new_d;

            switch (linkage) {
            case HALA_LINKAGE_SINGLE:
                new_d = HALA_MIN(d_ik, d_jk);
                break;
            case HALA_LINKAGE_COMPLETE:
                new_d = HALA_MAX(d_ik, d_jk);
                break;
            case HALA_LINKAGE_AVERAGE:
                new_d = (d_ik * (double)sizes[mi] + d_jk * (double)sizes[mj])
                        / (double)new_size;
                break;
            case HALA_LINKAGE_WARD:
                /* Lance-Williams formula for Ward:
                 * d(merged, k) = sqrt(((n_i+n_k)*d_ik^2 + (n_j+n_k)*d_jk^2 - n_k*d_ij^2) / (n_i+n_j+n_k))
                 * But we already compute Ward distance from centroids above,
                 * so just store Euclidean distance for the merged centroid. */
                new_d = sqrt(vec_dist_sq(&centroids[mi * d], &centroids[k * d], d));
                break;
            default:
                new_d = HALA_MIN(d_ik, d_jk);
                break;
            }

            dist[mi * n + k] = new_d;
            dist[k * n + mi] = new_d;
        }

        sizes[mi] = new_size;
        active[mj] = false;

        /* Update cluster_id: all points in mj's cluster now belong to mi */
        for (int64_t i = 0; i < n; i++) {
            if (cluster_id[i] == mj) cluster_id[i] = mi;
        }

        current_clusters--;
    }

    /* Assign final labels: map active cluster representatives to 0..n_clusters-1 */
    int32_t label = 0;
    int32_t* label_map = (int32_t*)hala_calloc((size_t)n, sizeof(int32_t));
    bool* mapped = (bool*)hala_calloc((size_t)n, sizeof(bool));
    if (label_map && mapped) {
        for (int64_t i = 0; i < n; i++) label_map[i] = -1;

        for (int64_t i = 0; i < n; i++) {
            int32_t rep = cluster_id[i];
            if (label_map[rep] < 0) {
                label_map[rep] = label++;
            }
            result->labels[i] = (int64_t)label_map[rep];
        }
    }

    result->n_clusters = n_clusters;

    hala_free(label_map);
    hala_free(mapped);
    hala_free(dist);
    hala_free(sizes);
    hala_free(active);
    hala_free(centroids);
    hala_free(cluster_id);
    return result;
}

HALA_EXPORT void hala_agglo_destroy(hala_agglo_result_t* result) {
    if (!result) return;
    if (result->labels) hala_free(result->labels);
    if (result->merge_a) hala_free(result->merge_a);
    if (result->merge_b) hala_free(result->merge_b);
    if (result->merge_dist) hala_free(result->merge_dist);
    hala_free(result);
}
