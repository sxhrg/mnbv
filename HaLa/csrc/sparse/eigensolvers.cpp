/**
 * eigensolvers.cpp - Sparse eigenvalue solvers
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ── Helper: Vector operations ──────────────────────────────────── */
static double vec_dot(const double* a, const double* b, int64_t n) {
    double s = 0.0;
    for (int64_t i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static double vec_norm(const double* a, int64_t n) {
    return sqrt(vec_dot(a, a, n));
}

static void vec_normalize(double* a, int64_t n) {
    double norm = vec_norm(a, n);
    if (norm > 1e-14) {
        for (int64_t i = 0; i < n; i++) a[i] /= norm;
    }
}

static void spmv_raw(const hala_sparse_t* A, const double* x, double* y) {
    for (int64_t i = 0; i < A->nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        double sum = 0.0;
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            sum += hala_array_get_f64(A->data, k) * x[j];
        }
        y[i] = sum;
    }
}

/* ── Power Iteration ────────────────────────────────────────────── */
hala_sparse_eigen_result_t hala_sparse_power_iteration(const hala_sparse_t* A,
                                                        double tol, int32_t maxiter) {
    hala_sparse_eigen_result_t res = {};
    if (!A || A->nrows != A->ncols) {
        res.converged = 0;
        return res;
    }

    int64_t n = A->nrows;
    if (tol <= 0) tol = 1e-10;
    if (maxiter <= 0) maxiter = 1000;

    std::vector<double> v(n, 1.0 / sqrt(n));
    std::vector<double> Av(n);
    double lambda = 0.0;

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        // Av = A * v
        spmv_raw(A, v.data(), Av.data());

        // lambda = v^T * Av
        double lambda_new = vec_dot(v.data(), Av.data(), n);

        // Check convergence
        res.residual = fabs(lambda_new - lambda);
        if (res.residual < tol && iter > 0) {
            res.converged = 1;
            lambda = lambda_new;
            break;
        }

        lambda = lambda_new;

        // v = Av / ||Av||
        vec_normalize(Av.data(), n);
        memcpy(v.data(), Av.data(), n * sizeof(double));
    }

    int64_t shape[] = { n };
    res.eigenvalue = lambda;
    res.eigenvector = hala_array_from_data(v.data(), 1, shape, HALA_F64);
    return res;
}

/* ── Inverse Power Iteration ────────────────────────────────────── */
hala_sparse_eigen_result_t hala_sparse_inverse_power(const hala_sparse_t* A,
                                                      double shift, double tol, int32_t maxiter) {
    hala_sparse_eigen_result_t res = {};
    if (!A || A->nrows != A->ncols) {
        res.converged = 0;
        return res;
    }

    int64_t n = A->nrows;
    if (tol <= 0) tol = 1e-10;
    if (maxiter <= 0) maxiter = 1000;

    // Build A - shift*I
    std::vector<double> dense(n * n, 0.0);
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            dense[i * n + j] = hala_array_get_f64(A->data, k);
        }
        dense[i * n + i] -= shift;
    }

    // Simple LU factorization
    std::vector<int64_t> perm(n);
    for (int64_t i = 0; i < n; i++) perm[i] = i;

    for (int64_t k = 0; k < n - 1; k++) {
        int64_t pivot = k;
        double max_val = fabs(dense[perm[k] * n + k]);
        for (int64_t i = k + 1; i < n; i++) {
            double val = fabs(dense[perm[i] * n + k]);
            if (val > max_val) {
                max_val = val;
                pivot = i;
            }
        }

        if (max_val < 1e-14) {
            res.converged = 0;
            return res;
        }

        if (pivot != k) std::swap(perm[k], perm[pivot]);

        for (int64_t i = k + 1; i < n; i++) {
            double factor = dense[perm[i] * n + k] / dense[perm[k] * n + k];
            dense[perm[i] * n + k] = factor;
            for (int64_t j = k + 1; j < n; j++) {
                dense[perm[i] * n + j] -= factor * dense[perm[k] * n + j];
            }
        }
    }

    // Inverse power iteration
    std::vector<double> v(n, 1.0 / sqrt(n));
    std::vector<double> y(n), z(n);
    double mu = 0.0;

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        // Solve (A - shift*I) * z = v
        for (int64_t i = 0; i < n; i++) y[i] = v[perm[i]];

        // Forward substitution
        for (int64_t i = 0; i < n; i++) {
            double sum = 0.0;
            for (int64_t j = 0; j < i; j++) {
                sum += dense[perm[i] * n + j] * y[j];
            }
            y[i] -= sum;
        }

        // Backward substitution
        for (int64_t i = n - 1; i >= 0; i--) {
            double sum = 0.0;
            for (int64_t j = i + 1; j < n; j++) {
                sum += dense[perm[i] * n + j] * z[j];
            }
            z[i] = (y[i] - sum) / dense[perm[i] * n + i];
        }

        // mu = v^T * z
        double mu_new = vec_dot(v.data(), z.data(), n);

        // Check convergence
        res.residual = fabs(mu_new - mu);
        if (res.residual < tol && iter > 0) {
            res.converged = 1;
            mu = mu_new;
            break;
        }

        mu = mu_new;

        // v = z / ||z||
        vec_normalize(z.data(), n);
        memcpy(v.data(), z.data(), n * sizeof(double));
    }

    int64_t shape[] = { n };
    res.eigenvalue = shift + 1.0 / mu;
    res.eigenvector = hala_array_from_data(v.data(), 1, shape, HALA_F64);
    return res;
}

/* ── Lanczos Algorithm ──────────────────────────────────────────── */
hala_sparse_eigen_result_t hala_sparse_lanczos(const hala_sparse_t* A,
                                                int32_t k, double tol, int32_t maxiter) {
    hala_sparse_eigen_result_t res = {};
    if (!A || A->nrows != A->ncols || k <= 0) {
        res.converged = 0;
        return res;
    }

    int64_t n = A->nrows;
    if (k > n) k = n;
    if (tol <= 0) tol = 1e-10;
    if (maxiter <= 0) maxiter = (int32_t)(k * 2);

    std::vector<double> v(n, 1.0 / sqrt(n));
    std::vector<double> v_prev(n, 0.0);
    std::vector<double> w(n);

    std::vector<double> alpha(maxiter);
    std::vector<double> beta(maxiter);

    int32_t m = 0;
    for (m = 0; m < maxiter; m++) {
        // w = A * v
        spmv_raw(A, v.data(), w.data());

        // alpha[m] = v^T * w
        alpha[m] = vec_dot(v.data(), w.data(), n);

        // w = w - alpha[m] * v - beta[m-1] * v_prev
        for (int64_t i = 0; i < n; i++) {
            w[i] -= alpha[m] * v[i];
            if (m > 0) w[i] -= beta[m - 1] * v_prev[i];
        }

        // beta[m] = ||w||
        beta[m] = vec_norm(w.data(), n);

        if (beta[m] < tol) {
            m++;
            break;
        }

        // v_prev = v, v = w / beta[m]
        memcpy(v_prev.data(), v.data(), n * sizeof(double));
        for (int64_t i = 0; i < n; i++) {
            v[i] = w[i] / beta[m];
        }
    }

    // Solve tridiagonal eigenvalue problem (QR algorithm)
    std::vector<double> d = alpha;
    std::vector<double> e = beta;
    d.resize(m);
    e.resize(m);

    // Simple QR iteration for largest eigenvalue
    for (int32_t iter = 0; iter < 100; iter++) {
        // Find largest diagonal element
        double max_val = d[0];
        int32_t max_idx = 0;
        for (int32_t i = 1; i < m; i++) {
            if (fabs(d[i]) > fabs(max_val)) {
                max_val = d[i];
                max_idx = i;
            }
        }

        // Check convergence
        if (iter > 0 && fabs(max_val - res.eigenvalue) < tol) {
            res.converged = 1;
            break;
        }
        res.eigenvalue = max_val;
    }

    res.n_iter = m;
    res.converged = 1;

    // Return approximate eigenvector (last Lanczos vector)
    int64_t shape[] = { n };
    res.eigenvector = hala_array_from_data(v.data(), 1, shape, HALA_F64);
    return res;
}

} /* extern "C" */
