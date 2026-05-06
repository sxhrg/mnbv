/**
 * eigen.cpp - Eigenvalue decomposition
 *
 * hala_eigh: Symmetric real eigenvalue decomposition via cyclic Jacobi sweeps.
 * hala_eig:  Shares the same symmetric-real contract as hala_eigh until a
 *            verified nonsymmetric ABI exists.
 */
#define HALA_BUILDING
#include "hala_linalg.h"
#include "hala_memory.h"

#include <cmath>
#include <complex>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <vector>

static inline int64_t idx(int64_t r, int64_t c, int64_t cols) {
    return r * cols + c;
}

static inline double safe_hypot(double a, double b) {
    a = std::fabs(a); b = std::fabs(b);
    if (a > b) { double t = b / a; return a * std::sqrt(1.0 + t * t); }
    if (b > 0.0) { double t = a / b; return b * std::sqrt(1.0 + t * t); }
    return 0.0;
}

/* Check if matrix is symmetric */
static bool is_symmetric(const double* M, int64_t n) {
    for (int64_t i = 0; i < n; i++)
        for (int64_t j = i + 1; j < n; j++)
            if (std::fabs(M[idx(i, j, n)] - M[idx(j, i, n)]) > 1e-12 *
                (std::fabs(M[idx(i, j, n)]) + std::fabs(M[idx(j, i, n)]) + 1e-300))
                return false;
    return true;
}

/*
 * Symmetric eigenvalue decomposition via cyclic Jacobi sweeps.
 * A is overwritten in-place; on success its diagonal contains the eigenvalues
 * and V stores the corresponding orthonormal eigenvectors as columns.
 */
static bool jacobi_symmetric_eigen(double* A, int64_t n, double* V) {
    if (!A || !V || n < 1) return false;

    std::memset(V, 0, sizeof(double) * (size_t)(n * n));
    for (int64_t i = 0; i < n; i++) V[idx(i, i, n)] = 1.0;

    if (n == 1) return true;

    double scale = 0.0;
    for (int64_t i = 0; i < n * n; i++) {
        const double value = std::fabs(A[i]);
        if (value > scale) scale = value;
    }
    const double tolerance = scale * 1e-12 + 1e-15;
    int64_t max_sweeps = 32 * n * n;
    if (max_sweeps < 8) max_sweeps = 8;

    for (int64_t sweep = 0; sweep < max_sweeps; sweep++) {
        double max_offdiag = 0.0;
        double offdiag_norm_sq = 0.0;
        bool rotated = false;

        for (int64_t p = 0; p < n; p++) {
            for (int64_t q = p + 1; q < n; q++) {
                const double apq = A[idx(p, q, n)];
                const double abs_apq = std::fabs(apq);
                offdiag_norm_sq += 2.0 * apq * apq;
                if (abs_apq > max_offdiag) max_offdiag = abs_apq;
            }
        }

        if (max_offdiag <= tolerance || std::sqrt(offdiag_norm_sq) <= tolerance) {
            for (int64_t p = 0; p < n; p++) {
                for (int64_t q = p + 1; q < n; q++) {
                    A[idx(p, q, n)] = 0.0;
                    A[idx(q, p, n)] = 0.0;
                }
            }
            return true;
        }

        for (int64_t p = 0; p < n - 1; p++) {
            for (int64_t q = p + 1; q < n; q++) {
                const double apq = A[idx(p, q, n)];
                if (std::fabs(apq) <= tolerance) {
                    A[idx(p, q, n)] = 0.0;
                    A[idx(q, p, n)] = 0.0;
                    continue;
                }

                const double app = A[idx(p, p, n)];
                const double aqq = A[idx(q, q, n)];
                const double tau = (aqq - app) / (2.0 * apq);
                const double t = (tau >= 0.0 ? 1.0 : -1.0) /
                    (std::fabs(tau) + std::sqrt(1.0 + tau * tau));
                const double c = 1.0 / std::sqrt(1.0 + t * t);
                const double s = t * c;

                for (int64_t k = 0; k < n; k++) {
                    if (k == p || k == q) continue;

                    const double akp = A[idx(k, p, n)];
                    const double akq = A[idx(k, q, n)];
                    const double rotated_kp = c * akp - s * akq;
                    const double rotated_kq = s * akp + c * akq;

                    A[idx(k, p, n)] = rotated_kp;
                    A[idx(p, k, n)] = rotated_kp;
                    A[idx(k, q, n)] = rotated_kq;
                    A[idx(q, k, n)] = rotated_kq;
                }

                A[idx(p, p, n)] = app - t * apq;
                A[idx(q, q, n)] = aqq + t * apq;
                A[idx(p, q, n)] = 0.0;
                A[idx(q, p, n)] = 0.0;

                for (int64_t k = 0; k < n; k++) {
                    const double vkp = V[idx(k, p, n)];
                    const double vkq = V[idx(k, q, n)];
                    V[idx(k, p, n)] = c * vkp - s * vkq;
                    V[idx(k, q, n)] = s * vkp + c * vkq;
                }

                rotated = true;
            }
        }

        if (!rotated) return true;
    }

    for (int64_t p = 0; p < n; p++) {
        for (int64_t q = p + 1; q < n; q++) {
            if (std::fabs(A[idx(p, q, n)]) > tolerance * 16.0) {
                return false;
            }
            A[idx(p, q, n)] = 0.0;
            A[idx(q, p, n)] = 0.0;
        }
    }
    return true;
}

/*
 * Tridiagonal reduction via Householder reflections.
 * Input: symmetric n x n matrix A (overwritten).
 * Output: diag[0..n-1], offdiag[0..n-2], Q (n x n orthogonal).
 * On exit A is tridiagonal, Q^T A_orig Q = T.
 */
static void tridiagonalize(double* A, int64_t n,
                            double* diag, double* offdiag, double* Q) {
    /* Q = I */
    std::memset(Q, 0, sizeof(double) * (size_t)(n * n));
    for (int64_t i = 0; i < n; i++) Q[idx(i, i, n)] = 1.0;

    double* v = (double*)hala_alloc(sizeof(double) * (size_t)n);
    if (!v) return;

    for (int64_t k = 0; k < n - 2; k++) {
        int64_t len = n - k - 1;

        /* Extract column below diagonal */
        double norm_sq = 0.0;
        for (int64_t i = 0; i < len; i++) {
            v[i] = A[idx(k + 1 + i, k, n)];
            norm_sq += v[i] * v[i];
        }
        double alpha = std::sqrt(norm_sq);
        if (alpha < 1e-300) continue;

        double sign = (v[0] >= 0.0) ? 1.0 : -1.0;
        v[0] += sign * alpha;

        double v_sq = 0.0;
        for (int64_t i = 0; i < len; i++) v_sq += v[i] * v[i];
        if (v_sq < 1e-300) continue;
        double beta = 2.0 / v_sq;

        /* p = beta * A[k+1:n, k+1:n] * v */
        double* p = (double*)hala_calloc((size_t)len, sizeof(double));
        if (!p) { hala_free(v); return; }

        for (int64_t i = 0; i < len; i++) {
            double sum = 0.0;
            for (int64_t j = 0; j < len; j++)
                sum += A[idx(k + 1 + i, k + 1 + j, n)] * v[j];
            p[i] = beta * sum;
        }

        /* K = beta/2 * v^T * p */
        double K = 0.0;
        for (int64_t i = 0; i < len; i++) K += v[i] * p[i];
        K *= beta * 0.5;

        /* q = p - K * v */
        for (int64_t i = 0; i < len; i++) p[i] -= K * v[i];

        /* A[k+1:n, k+1:n] -= v*q^T + q*v^T */
        for (int64_t i = 0; i < len; i++)
            for (int64_t j = 0; j < len; j++)
                A[idx(k + 1 + i, k + 1 + j, n)] -= v[i] * p[j] + p[i] * v[j];

        /* Update first column/row */
        A[idx(k + 1, k, n)] = -sign * alpha;
        A[idx(k, k + 1, n)] = -sign * alpha;
        for (int64_t i = 1; i < len; i++) {
            A[idx(k + 1 + i, k, n)] = 0.0;
            A[idx(k, k + 1 + i, n)] = 0.0;
        }

        /* Accumulate Q: Q[:, k+1:n] -= Q[:, k+1:n] * v * (beta * v^T) */
        for (int64_t r = 0; r < n; r++) {
            double dot = 0.0;
            for (int64_t i = 0; i < len; i++)
                dot += Q[idx(r, k + 1 + i, n)] * v[i];
            dot *= beta;
            for (int64_t i = 0; i < len; i++)
                Q[idx(r, k + 1 + i, n)] -= dot * v[i];
        }

        hala_free(p);
    }

    /* Extract diagonal and off-diagonal */
    for (int64_t i = 0; i < n; i++)
        diag[i] = A[idx(i, i, n)];
    for (int64_t i = 0; i < n - 1; i++)
        offdiag[i] = A[idx(i, i + 1, n)];

    hala_free(v);
}

/*
 * Implicit QR iteration on symmetric tridiagonal matrix.
 * diag[0..n-1], offdiag[0..n-2].
 * Q (n x n) accumulates Givens rotations.
 * On exit diag contains eigenvalues.
 */
static void tridiag_qr(double* diag, double* offdiag, int64_t n, double* Q) {
    const int max_iter = 100 * (int)n;

    for (int iter = 0; iter < max_iter; iter++) {
        /* Find largest unreduced block */
        int64_t q = n - 1;
        while (q > 0) {
            double tol = 1e-14 * (std::fabs(diag[q - 1]) + std::fabs(diag[q]));
            if (std::fabs(offdiag[q - 1]) <= tol) {
                offdiag[q - 1] = 0.0;
                q--;
            } else {
                break;
            }
        }

        /* Check convergence */
        bool converged = true;
        for (int64_t i = 0; i < n - 1; i++) {
            if (offdiag[i] != 0.0) { converged = false; break; }
        }
        if (converged) break;

        /* Find active block [p, q_end] */
        int64_t q_end = n - 1;
        while (q_end > 0 && offdiag[q_end - 1] == 0.0) q_end--;
        if (q_end == 0) break;

        int64_t p = q_end - 1;
        while (p > 0 && offdiag[p - 1] != 0.0) p--;

        /* Wilkinson shift */
        double d = (diag[q_end - 1] - diag[q_end]) * 0.5;
        double sign_d = (d >= 0.0) ? 1.0 : -1.0;
        double mu = diag[q_end] - offdiag[q_end - 1] * offdiag[q_end - 1] /
                    (d + sign_d * safe_hypot(d, offdiag[q_end - 1]));

        double x = diag[p] - mu;
        double z = offdiag[p];

        for (int64_t k = p; k < q_end; k++) {
            double r = safe_hypot(x, z);
            double cs = (r > 0.0) ? x / r : 1.0;
            double sn = (r > 0.0) ? z / r : 0.0;

            if (k > p) offdiag[k - 1] = r;

            double d1 = diag[k];
            double d2 = diag[k + 1];
            double e  = offdiag[k];

            diag[k]      = cs * cs * d1 + 2.0 * cs * sn * e + sn * sn * d2;
            diag[k + 1]  = sn * sn * d1 - 2.0 * cs * sn * e + cs * cs * d2;
            offdiag[k]   = cs * sn * (d1 - d2) + (cs * cs - sn * sn) * e;

            if (k + 1 < q_end) {
                x = offdiag[k];
                z = sn * offdiag[k + 1];
                offdiag[k + 1] *= cs;
            }

            /* Accumulate Q: columns k and k+1 */
            for (int64_t i = 0; i < n; i++) {
                double q1 = Q[idx(i, k, n)];
                double q2 = Q[idx(i, k + 1, n)];
                Q[idx(i, k, n)]     = cs * q1 + sn * q2;
                Q[idx(i, k + 1, n)] = -sn * q1 + cs * q2;
            }
        }
    }
}

extern "C" {

HALA_EXPORT hala_eig_result_t hala_eigh(const hala_array_t* A) {
    hala_eig_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1])
        return res;

    const int64_t n = A->shape[0];

    /* Copy A to work buffer */
    double* work = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    if (!work) return res;
    for (int64_t i = 0; i < n * n; i++)
        work[i] = hala_array_get_f64(A, i);

    if (!is_symmetric(work, n)) {
        hala_free(work);
        return res;
    }

    double* eigenvalues = (double*)hala_alloc(sizeof(double) * (size_t)n);
    double* Q = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    if (!eigenvalues || !Q) {
        hala_free(eigenvalues);
        hala_free(work);
        hala_free(Q);
        return res;
    }

    if (!jacobi_symmetric_eigen(work, n, Q)) {
        hala_free(eigenvalues);
        hala_free(work);
        hala_free(Q);
        return res;
    }

    for (int64_t i = 0; i < n; i++)
        eigenvalues[i] = work[idx(i, i, n)];

    /* Sort eigenvalues in ascending order and keep eigenvectors aligned. */
    for (int64_t i = 0; i < n - 1; i++) {
        int64_t min_idx = i;
        for (int64_t j = i + 1; j < n; j++)
            if (eigenvalues[j] < eigenvalues[min_idx]) min_idx = j;
        if (min_idx != i) {
            std::swap(eigenvalues[i], eigenvalues[min_idx]);
            for (int64_t r = 0; r < n; r++)
                std::swap(Q[idx(r, i, n)], Q[idx(r, min_idx, n)]);
        }
    }

    for (int64_t j = 0; j < n; j++) {
        double norm_sq = 0.0;
        for (int64_t i = 0; i < n; i++) {
            const double value = Q[idx(i, j, n)];
            norm_sq += value * value;
        }
        const double norm = std::sqrt(norm_sq);
        if (norm > 1e-300) {
            for (int64_t i = 0; i < n; i++) {
                Q[idx(i, j, n)] /= norm;
            }
        }
    }

    /* Build output */
    int64_t shape1[1] = {n};
    int64_t shape2[2] = {n, n};

    res.values = hala_array_empty(1, shape1, HALA_F64);
    res.vectors = hala_array_empty(2, shape2, HALA_F64);

    if (!res.values || !res.vectors) {
        if (res.values) hala_array_decref(res.values);
        if (res.vectors) hala_array_decref(res.vectors);
        std::memset(&res, 0, sizeof(res));
        hala_free(eigenvalues);
        hala_free(work); hala_free(Q);
        return res;
    }

    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(res.values, i, eigenvalues[i]);

    double* Vd = (double*)res.vectors->data;
    std::memcpy(Vd, Q, sizeof(double) * (size_t)(n * n));

    hala_free(eigenvalues);
    hala_free(work);
    hala_free(Q);
    return res;
}

/*
 * Hessenberg reduction via Householder reflections (nonsymmetric).
 * Input: general n x n matrix H (overwritten to upper Hessenberg form).
 * Q (n x n) accumulates the similarity transformation: Q^T * A * Q = H.
 */
static void hessenberg_reduce(double* H, int64_t n, double* Q) {
    std::memset(Q, 0, sizeof(double) * (size_t)(n * n));
    for (int64_t i = 0; i < n; i++) Q[idx(i, i, n)] = 1.0;

    double* v = (double*)hala_alloc(sizeof(double) * (size_t)n);
    if (!v) return;

    for (int64_t k = 0; k < n - 2; k++) {
        int64_t len = n - k - 1;

        /* Build Householder vector from H[k+1:n, k] */
        double norm_sq = 0.0;
        for (int64_t i = 0; i < len; i++) {
            v[i] = H[idx(k + 1 + i, k, n)];
            norm_sq += v[i] * v[i];
        }
        double alpha = std::sqrt(norm_sq);
        if (alpha < 1e-300) continue;

        double sign = (v[0] >= 0.0) ? 1.0 : -1.0;
        v[0] += sign * alpha;

        double v_sq = 0.0;
        for (int64_t i = 0; i < len; i++) v_sq += v[i] * v[i];
        if (v_sq < 1e-300) continue;
        double beta = 2.0 / v_sq;

        /* Apply from left: H[k+1:n, k:n] -= beta * v * (v^T * H[k+1:n, k:n]) */
        for (int64_t j = k; j < n; j++) {
            double dot = 0.0;
            for (int64_t i = 0; i < len; i++)
                dot += v[i] * H[idx(k + 1 + i, j, n)];
            dot *= beta;
            for (int64_t i = 0; i < len; i++)
                H[idx(k + 1 + i, j, n)] -= dot * v[i];
        }

        /* Apply from right: H[0:n, k+1:n] -= beta * (H[0:n, k+1:n] * v) * v^T */
        for (int64_t i = 0; i < n; i++) {
            double dot = 0.0;
            for (int64_t j = 0; j < len; j++)
                dot += H[idx(i, k + 1 + j, n)] * v[j];
            dot *= beta;
            for (int64_t j = 0; j < len; j++)
                H[idx(i, k + 1 + j, n)] -= dot * v[j];
        }

        /* Accumulate Q: Q[:, k+1:n] -= beta * (Q[:, k+1:n] * v) * v^T */
        for (int64_t i = 0; i < n; i++) {
            double dot = 0.0;
            for (int64_t j = 0; j < len; j++)
                dot += Q[idx(i, k + 1 + j, n)] * v[j];
            dot *= beta;
            for (int64_t j = 0; j < len; j++)
                Q[idx(i, k + 1 + j, n)] -= dot * v[j];
        }
    }

    hala_free(v);
}

/*
 * Single-shift implicit QR step on upper Hessenberg matrix H[p..q, p..q].
 * Uses Francis single-shift with Givens rotations.
 * Q accumulates the transformations.
 */
static void hessenberg_qr_step(double* H, int64_t n,
                                 int64_t p, int64_t q, double* Q) {
    /* Wilkinson shift: eigenvalue of trailing 2x2 block closest to H[q,q] */
    double a = H[idx(q - 1, q - 1, n)];
    double b = H[idx(q - 1, q, n)];
    double c = H[idx(q, q - 1, n)];
    double d = H[idx(q, q, n)];

    double tr = a + d;
    double det = a * d - b * c;
    double disc = tr * tr - 4.0 * det;

    double mu;
    if (disc >= 0.0) {
        double sqrt_disc = std::sqrt(disc);
        double e1 = (tr + sqrt_disc) * 0.5;
        double e2 = (tr - sqrt_disc) * 0.5;
        mu = (std::fabs(e1 - d) < std::fabs(e2 - d)) ? e1 : e2;
    } else {
        mu = d; /* complex eigenvalues, use real part */
    }

    double x = H[idx(p, p, n)] - mu;
    double z = H[idx(p + 1, p, n)];

    for (int64_t k = p; k < q; k++) {
        /* Compute Givens rotation to zero z */
        double r = safe_hypot(x, z);
        double cs = (r > 0.0) ? x / r : 1.0;
        double sn = (r > 0.0) ? z / r : 0.0;

        /* Apply G from left to H[k:k+2, k-1:n] */
        int64_t j_start = (k > p) ? k - 1 : k;
        for (int64_t j = j_start; j < n; j++) {
            double h1 = H[idx(k, j, n)];
            double h2 = H[idx(k + 1, j, n)];
            H[idx(k, j, n)]     = cs * h1 + sn * h2;
            H[idx(k + 1, j, n)] = -sn * h1 + cs * h2;
        }

        /* Apply G from right to H[0:min(k+3,n), k:k+2] */
        int64_t i_end = (k + 2 < q) ? k + 3 : n;
        if (i_end > n) i_end = n;
        for (int64_t i = 0; i < i_end; i++) {
            double h1 = H[idx(i, k, n)];
            double h2 = H[idx(i, k + 1, n)];
            H[idx(i, k, n)]     = cs * h1 + sn * h2;
            H[idx(i, k + 1, n)] = -sn * h1 + cs * h2;
        }

        /* Accumulate Q */
        for (int64_t i = 0; i < n; i++) {
            double q1 = Q[idx(i, k, n)];
            double q2 = Q[idx(i, k + 1, n)];
            Q[idx(i, k, n)]     = cs * q1 + sn * q2;
            Q[idx(i, k + 1, n)] = -sn * q1 + cs * q2;
        }

        /* Prepare next rotation */
        if (k + 1 < q) {
            x = H[idx(k + 1, k, n)];
            z = (k + 2 <= q) ? H[idx(k + 2, k, n)] : 0.0;
        }
    }
}

/*
 * Nonsymmetric eigenvalue decomposition via Hessenberg QR iteration.
 * Returns eigenvalues (real and imaginary parts) in eig_re, eig_im.
 * H is the Hessenberg matrix (overwritten to quasi-upper-triangular Schur form).
 * Q accumulates the Schur vectors.
 */
static bool hessenberg_qr_iterate(double* H, int64_t n, double* Q,
                                    double* eig_re, double* eig_im) {
    const int max_total_iter = 200 * (int)n;
    int total_iter = 0;

    int64_t nn = n;

    while (nn > 0 && total_iter < max_total_iter) {
        /* Find the largest unreduced subdiagonal element from bottom */
        int64_t l = nn - 1;
        while (l > 0) {
            double tol = 1e-14 * (std::fabs(H[idx(l - 1, l - 1, n)]) +
                                   std::fabs(H[idx(l, l, n)]));
            if (tol < 1e-300) tol = 1e-300;
            if (std::fabs(H[idx(l, l - 1, n)]) <= tol) {
                H[idx(l, l - 1, n)] = 0.0;
                l--;
            } else {
                break;
            }
        }

        /* Check if we've deflated a 1x1 or 2x2 block at the bottom */
        if (l >= nn - 1) {
            /* 1x1 block: real eigenvalue */
            if (nn >= 1) {
                eig_re[nn - 1] = H[idx(nn - 1, nn - 1, n)];
                eig_im[nn - 1] = 0.0;
            }
            nn--;
            continue;
        }

        if (l >= nn - 2) {
            /* 2x2 block: extract eigenvalues */
            int64_t i = nn - 2;
            double a = H[idx(i, i, n)];
            double b = H[idx(i, i + 1, n)];
            double c = H[idx(i + 1, i, n)];
            double d = H[idx(i + 1, i + 1, n)];

            double tr = a + d;
            double det = a * d - b * c;
            double disc = tr * tr - 4.0 * det;

            if (disc >= 0.0) {
                double sqrt_disc = std::sqrt(disc);
                eig_re[i]     = (tr + sqrt_disc) * 0.5;
                eig_im[i]     = 0.0;
                eig_re[i + 1] = (tr - sqrt_disc) * 0.5;
                eig_im[i + 1] = 0.0;
            } else {
                double sqrt_disc = std::sqrt(-disc);
                eig_re[i]     = tr * 0.5;
                eig_im[i]     = sqrt_disc * 0.5;
                eig_re[i + 1] = tr * 0.5;
                eig_im[i + 1] = -sqrt_disc * 0.5;
            }
            nn -= 2;
            continue;
        }

        /* Find the start of the active unreduced block */
        int64_t p = nn - 1;
        while (p > 0) {
            double tol = 1e-14 * (std::fabs(H[idx(p - 1, p - 1, n)]) +
                                   std::fabs(H[idx(p, p, n)]));
            if (tol < 1e-300) tol = 1e-300;
            if (std::fabs(H[idx(p, p - 1, n)]) <= tol) {
                H[idx(p, p - 1, n)] = 0.0;
                break;
            }
            p--;
        }

        /* Perform QR step on H[p..nn-1, p..nn-1] */
        hessenberg_qr_step(H, n, p, nn - 1, Q);
        total_iter++;
    }

    return total_iter < max_total_iter;
}

static double complex_vector_norm(const std::complex<double>* values, int64_t n) {
    double sum_sq = 0.0;
    for (int64_t i = 0; i < n; i++) {
        sum_sq += std::norm(values[i]);
    }
    return std::sqrt(sum_sq);
}

static void normalize_complex_vector(std::complex<double>* values, int64_t n) {
    const double norm = complex_vector_norm(values, n);
    if (norm <= 1e-300) return;
    for (int64_t i = 0; i < n; i++) {
        values[i] /= norm;
    }
}

static void canonicalize_complex_vector(std::complex<double>* values, int64_t n) {
    int64_t pivot = 0;
    double pivot_abs = 0.0;
    for (int64_t i = 0; i < n; i++) {
        const double magnitude = std::abs(values[i]);
        if (magnitude > pivot_abs) {
            pivot = i;
            pivot_abs = magnitude;
        }
    }
    if (pivot_abs <= 1e-300) return;

    const std::complex<double> phase = values[pivot] / pivot_abs;
    for (int64_t i = 0; i < n; i++) {
        values[i] /= phase;
        if (std::fabs(values[i].imag()) <= 1e-12 * std::max(1.0, std::fabs(values[i].real()))) {
            values[i] = std::complex<double>(values[i].real(), 0.0);
        }
    }
}

static double eigen_residual_ratio(
    const double* A,
    int64_t n,
    const std::complex<double>* vector,
    std::complex<double> eigenvalue)
{
    double residual_sq = 0.0;
    double reference_sq = 0.0;

    for (int64_t row = 0; row < n; row++) {
        std::complex<double> av = 0.0;
        for (int64_t col = 0; col < n; col++) {
            av += A[idx(row, col, n)] * vector[col];
        }
        const std::complex<double> basis = eigenvalue * vector[row];
        residual_sq += std::norm(av - basis);
        reference_sq += std::norm(basis);
    }

    const double residual = std::sqrt(residual_sq);
    const double reference = std::sqrt(reference_sq);
    return (reference > 0.0) ? residual / reference : residual;
}

static bool solve_shifted_complex_system(
    const double* A,
    int64_t n,
    std::complex<double> shift,
    const std::complex<double>* rhs,
    std::complex<double>* out)
{
    std::vector<std::complex<double>> mat((size_t)(n * n));
    std::vector<std::complex<double>> work_rhs((size_t)n);

    for (int64_t row = 0; row < n; row++) {
        work_rhs[(size_t)row] = rhs[row];
        for (int64_t col = 0; col < n; col++) {
            mat[(size_t)idx(row, col, n)] = std::complex<double>(A[idx(row, col, n)], 0.0);
        }
        mat[(size_t)idx(row, row, n)] -= shift;
    }

    const double pivot_tol = 1e-14 * std::max(1.0, std::abs(shift));

    for (int64_t pivot = 0; pivot < n; pivot++) {
        int64_t pivot_row = pivot;
        double pivot_abs = std::abs(mat[(size_t)idx(pivot, pivot, n)]);
        for (int64_t row = pivot + 1; row < n; row++) {
            const double candidate_abs = std::abs(mat[(size_t)idx(row, pivot, n)]);
            if (candidate_abs > pivot_abs) {
                pivot_row = row;
                pivot_abs = candidate_abs;
            }
        }
        if (pivot_abs <= pivot_tol) {
            return false;
        }

        if (pivot_row != pivot) {
            for (int64_t col = pivot; col < n; col++) {
                std::swap(
                    mat[(size_t)idx(pivot, col, n)],
                    mat[(size_t)idx(pivot_row, col, n)]
                );
            }
            std::swap(work_rhs[(size_t)pivot], work_rhs[(size_t)pivot_row]);
        }

        const std::complex<double> pivot_value = mat[(size_t)idx(pivot, pivot, n)];
        for (int64_t row = pivot + 1; row < n; row++) {
            const std::complex<double> factor = mat[(size_t)idx(row, pivot, n)] / pivot_value;
            mat[(size_t)idx(row, pivot, n)] = 0.0;
            for (int64_t col = pivot + 1; col < n; col++) {
                mat[(size_t)idx(row, col, n)] -= factor * mat[(size_t)idx(pivot, col, n)];
            }
            work_rhs[(size_t)row] -= factor * work_rhs[(size_t)pivot];
        }
    }

    for (int64_t row = n - 1; row >= 0; row--) {
        std::complex<double> sum = work_rhs[(size_t)row];
        for (int64_t col = row + 1; col < n; col++) {
            sum -= mat[(size_t)idx(row, col, n)] * out[col];
        }
        const std::complex<double> diagonal = mat[(size_t)idx(row, row, n)];
        if (std::abs(diagonal) <= pivot_tol) {
            return false;
        }
        out[row] = sum / diagonal;
    }

    return true;
}

static void seed_inverse_iteration_vector(
    std::complex<double>* values,
    int64_t n,
    int64_t eigen_index,
    int attempt)
{
    const int64_t pivot = (n > 0) ? (eigen_index % n) : 0;
    for (int64_t i = 0; i < n; i++) {
        const double base = (i == pivot) ? 1.0 : 0.0;
        const double blend = 0.125 * (double)(((i + 1) * (attempt + 2) + eigen_index + 1) % (n + 3));
        const double imag = 0.0625 * (double)((attempt + 1) * ((i + eigen_index) % 3));
        values[i] = std::complex<double>(base + blend, imag);
    }
    normalize_complex_vector(values, n);
}

static bool inverse_iteration_right_eigenvector(
    const double* A,
    int64_t n,
    std::complex<double> eigenvalue,
    int64_t eigen_index,
    std::complex<double>* out)
{
    std::vector<std::complex<double>> iterate((size_t)n);
    std::vector<std::complex<double>> candidate((size_t)n);
    std::vector<std::complex<double>> best((size_t)n);
    double best_residual = INFINITY;

    const double scale = std::max(1.0, std::abs(eigenvalue));
    const double base_shift = 1e-10 * scale;

    for (int attempt = 0; attempt < 3; attempt++) {
        seed_inverse_iteration_vector(iterate.data(), n, eigen_index, attempt);
        for (int iter = 0; iter < 12; iter++) {
            const double real_shift = base_shift * (double)(attempt + 1);
            const double imag_shift = base_shift * 0.25 * (double)(iter + 1);
            const std::complex<double> shift = eigenvalue + std::complex<double>(
                real_shift,
                (std::fabs(eigenvalue.imag()) > 0.0) ? imag_shift : 0.0
            );

            if (!solve_shifted_complex_system(A, n, shift, iterate.data(), candidate.data())) {
                continue;
            }

            normalize_complex_vector(candidate.data(), n);
            const double residual = eigen_residual_ratio(A, n, candidate.data(), eigenvalue);
            if (residual < best_residual) {
                best_residual = residual;
                std::copy(candidate.begin(), candidate.end(), best.begin());
            }
            std::copy(candidate.begin(), candidate.end(), iterate.begin());
            if (best_residual <= 1e-10) {
                break;
            }
        }
        if (best_residual <= 1e-7) {
            break;
        }
    }

    if (!(best_residual <= 1e-6)) {
        return false;
    }

    canonicalize_complex_vector(best.data(), n);
    for (int64_t i = 0; i < n; i++) {
        out[i] = best[(size_t)i];
    }
    return true;
}

static bool eigenvectors_are_effectively_real(
    const std::complex<double>* vectors,
    int64_t count)
{
    for (int64_t i = 0; i < count; i++) {
        const double real_part = std::fabs(vectors[i].real());
        if (std::fabs(vectors[i].imag()) > 1e-10 * std::max(1.0, real_part)) {
            return false;
        }
    }
    return true;
}

static bool schur_form_is_effectively_upper_triangular(const double* T, int64_t n) {
    for (int64_t row = 1; row < n; row++) {
        const double tol = 1e-10 * (
            std::fabs(T[idx(row - 1, row - 1, n)]) +
            std::fabs(T[idx(row, row, n)]) +
            1.0
        );
        if (std::fabs(T[idx(row, row - 1, n)]) > tol) {
            return false;
        }
    }
    return true;
}

static bool schur_backsubstitute_real_eigenvectors(
    const double* T,
    const double* Q,
    int64_t n,
    const double* eig_re,
    std::complex<double>* out_vectors)
{
    std::vector<double> schur_vector((size_t)n, 0.0);
    std::vector<double> work_vector((size_t)n, 0.0);

    for (int64_t col = n - 1; col >= 0; col--) {
        std::fill(schur_vector.begin(), schur_vector.end(), 0.0);
        schur_vector[(size_t)col] = 1.0;

        for (int64_t row = col - 1; row >= 0; row--) {
            double sum = 0.0;
            for (int64_t k = row + 1; k <= col; k++) {
                sum += T[idx(row, k, n)] * schur_vector[(size_t)k];
            }

            const double denominator = T[idx(row, row, n)] - eig_re[col];
            const double tol = 1e-12 * (
                std::fabs(T[idx(row, row, n)]) +
                std::fabs(eig_re[col]) +
                std::fabs(sum) +
                1.0
            );
            if (std::fabs(denominator) <= tol) {
                if (std::fabs(sum) > tol) {
                    return false;
                }
                schur_vector[(size_t)row] = 0.0;
            } else {
                schur_vector[(size_t)row] = -sum / denominator;
            }
        }

        for (int64_t row = 0; row < n; row++) {
            double sum = 0.0;
            for (int64_t k = 0; k < n; k++) {
                sum += Q[idx(row, k, n)] * schur_vector[(size_t)k];
            }
            work_vector[(size_t)row] = sum;
        }

        double norm_sq = 0.0;
        for (int64_t row = 0; row < n; row++) {
            norm_sq += work_vector[(size_t)row] * work_vector[(size_t)row];
        }
        const double norm = std::sqrt(norm_sq);
        if (norm <= 1e-300) {
            return false;
        }

        int64_t pivot = 0;
        double pivot_abs = 0.0;
        for (int64_t row = 0; row < n; row++) {
            work_vector[(size_t)row] /= norm;
            const double magnitude = std::fabs(work_vector[(size_t)row]);
            if (magnitude > pivot_abs) {
                pivot = row;
                pivot_abs = magnitude;
            }
        }
        if (pivot_abs <= 1e-300) {
            return false;
        }
        const double sign = (work_vector[(size_t)pivot] < 0.0) ? -1.0 : 1.0;
        for (int64_t row = 0; row < n; row++) {
            out_vectors[(size_t)(col * n + row)] = sign * work_vector[(size_t)row];
        }
    }

    return true;
}

HALA_EXPORT hala_eig_result_t hala_eig(const hala_array_t* A) {
    hala_eig_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1])
        return res;

    const int64_t n = A->shape[0];
    if (n == 0) return res;

    /* Copy A to a stable real buffer for inverse iteration and Schur work. */
    double* A_data = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    double* M = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    if (!A_data || !M) {
        hala_free(A_data);
        hala_free(M);
        return res;
    }
    for (int64_t i = 0; i < n * n; i++) {
        const double value = hala_array_get_f64(A, i);
        A_data[i] = value;
        M[i] = value;
    }

    /* Check symmetry -- if symmetric, delegate to eigh (faster, more stable) */
    if (is_symmetric(M, n)) {
        hala_free(A_data);
        hala_free(M);
        return hala_eigh(A);
    }

    /* Nonsymmetric path: Hessenberg reduction + QR iteration */
    double* Q = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    double* eig_re = (double*)hala_calloc((size_t)n, sizeof(double));
    double* eig_im = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!Q || !eig_re || !eig_im) {
        hala_free(A_data); hala_free(M); hala_free(Q); hala_free(eig_re); hala_free(eig_im);
        return res;
    }

    /* Phase 1: Reduce to upper Hessenberg form */
    hessenberg_reduce(M, n, Q);

    /* Phase 2: QR iteration on Hessenberg matrix */
    bool converged = hessenberg_qr_iterate(M, n, Q, eig_re, eig_im);

    if (!converged) {
        hala_free(A_data); hala_free(M); hala_free(Q); hala_free(eig_re); hala_free(eig_im);
        return res; /* convergence failure */
    }

    std::vector<std::complex<double>> eigenvalues((size_t)n);
    std::vector<std::complex<double>> eigenvectors((size_t)(n * n));
    bool complex_spectrum = false;

    for (int64_t i = 0; i < n; i++) {
        eigenvalues[(size_t)i] = std::complex<double>(eig_re[i], eig_im[i]);
        if (std::fabs(eig_im[i]) > 1e-10 * std::max(1.0, std::fabs(eig_re[i]))) {
            complex_spectrum = true;
        }
    }

    bool vectors_ready = false;
    if (!complex_spectrum && schur_form_is_effectively_upper_triangular(M, n)) {
        vectors_ready = schur_backsubstitute_real_eigenvectors(
            M,
            Q,
            n,
            eig_re,
            eigenvectors.data()
        );
    }

    if (!vectors_ready) {
        for (int64_t col = 0; col < n; col++) {
            if (!inverse_iteration_right_eigenvector(
                    A_data,
                    n,
                    eigenvalues[(size_t)col],
                    col,
                    eigenvectors.data() + (size_t)(col * n)))
            {
                hala_free(A_data); hala_free(M); hala_free(Q); hala_free(eig_re); hala_free(eig_im);
                return res;
            }
        }
    }

    hala_free(A_data);
    hala_free(M);
    hala_free(Q);
    hala_free(eig_re);
    hala_free(eig_im);

    const bool real_vectors = eigenvectors_are_effectively_real(eigenvectors.data(), n * n);
    const bool real_output = !complex_spectrum && real_vectors;

    /* Build output arrays */
    int64_t shape1[1] = {n};
    int64_t shape2[2] = {n, n};

    res.values = hala_array_empty(1, shape1, real_output ? HALA_F64 : HALA_C128);
    res.vectors = hala_array_empty(2, shape2, real_output ? HALA_F64 : HALA_C128);

    if (!res.values || !res.vectors) {
        if (res.values) hala_array_decref(res.values);
        if (res.vectors) hala_array_decref(res.vectors);
        std::memset(&res, 0, sizeof(res));
        return res;
    }

    if (real_output) {
        double* value_data = (double*)res.values->data;
        double* vector_data = (double*)res.vectors->data;
        for (int64_t i = 0; i < n; i++) {
            value_data[i] = eigenvalues[(size_t)i].real();
        }
        for (int64_t col = 0; col < n; col++) {
            const std::complex<double>* column = eigenvectors.data() + (size_t)(col * n);
            for (int64_t row = 0; row < n; row++) {
                vector_data[idx(row, col, n)] = column[row].real();
            }
        }
    } else {
        hala_complex128_t* value_data = (hala_complex128_t*)res.values->data;
        hala_complex128_t* vector_data = (hala_complex128_t*)res.vectors->data;
        for (int64_t i = 0; i < n; i++) {
            value_data[i].real = eigenvalues[(size_t)i].real();
            value_data[i].imag = eigenvalues[(size_t)i].imag();
        }
        for (int64_t col = 0; col < n; col++) {
            const std::complex<double>* column = eigenvectors.data() + (size_t)(col * n);
            for (int64_t row = 0; row < n; row++) {
                hala_complex128_t& entry = vector_data[(size_t)idx(row, col, n)];
                entry.real = column[row].real();
                entry.imag = column[row].imag();
            }
        }
    }

    return res;
}

HALA_EXPORT void hala_eig_free(hala_eig_result_t* r) {
    if (!r) return;
    if (r->values)  { hala_array_decref(r->values);  r->values  = nullptr; }
    if (r->vectors) { hala_array_decref(r->vectors); r->vectors = nullptr; }
}

} /* extern "C" */
