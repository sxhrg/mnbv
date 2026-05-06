/**
 * svd.cpp - Singular Value Decomposition
 *
 * A = U * diag(S) * V^T
 *
 * Two-phase approach:
 *   1. Householder bidiagonalization: A = U1 * B * V1^T
 *   2. Golub-Kahan QR iteration on bidiagonal B to get singular values
 *   3. Accumulate transformations for full U and V
 */
#define HALA_BUILDING
#include "hala_linalg.h"
#include "hala_memory.h"

#include <cmath>
#include <cstring>
#include <cstdlib>
#include <algorithm>

static inline int64_t idx(int64_t r, int64_t c, int64_t cols) {
    return r * cols + c;
}

/* Compute hypot without overflow */
static inline double safe_hypot(double a, double b) {
    a = std::fabs(a); b = std::fabs(b);
    if (a > b) { double t = b / a; return a * std::sqrt(1.0 + t * t); }
    if (b > 0.0) { double t = a / b; return b * std::sqrt(1.0 + t * t); }
    return 0.0;
}

/*
 * Bidiagonalize an m x n matrix (m >= n) in-place.
 * On output:
 *   - diag[0..n-1] = main diagonal of bidiagonal B
 *   - superdiag[0..n-2] = superdiagonal of B
 *   - U is m x m orthogonal
 *   - V is n x n orthogonal
 * such that A = U * B * V^T
 */
static void bidiagonalize(double* A, int64_t m, int64_t n,
                          double* diag, double* superdiag,
                          double* U, double* V) {
    /* Initialize U = I_m, V = I_n */
    std::memset(U, 0, sizeof(double) * (size_t)(m * m));
    std::memset(V, 0, sizeof(double) * (size_t)(n * n));
    for (int64_t i = 0; i < m; i++) U[idx(i, i, m)] = 1.0;
    for (int64_t i = 0; i < n; i++) V[idx(i, i, n)] = 1.0;

    double* work = (double*)hala_alloc(sizeof(double) * (size_t)HALA_MAX(m, n));
    if (!work) return;

    for (int64_t k = 0; k < n; k++) {
        /* Left Householder: zero out A[k+1:m, k] */
        {
            int64_t len = m - k;
            double norm_sq = 0.0;
            for (int64_t i = 0; i < len; i++) {
                work[i] = A[idx(k + i, k, n)];
                norm_sq += work[i] * work[i];
            }
            double alpha = std::sqrt(norm_sq);
            if (alpha < 1e-300) { diag[k] = 0.0; goto right_householder; }

            double sign = (work[0] >= 0.0) ? 1.0 : -1.0;
            work[0] += sign * alpha;

            double v_sq = 0.0;
            for (int64_t i = 0; i < len; i++) v_sq += work[i] * work[i];
            if (v_sq < 1e-300) { diag[k] = -sign * alpha; goto right_householder; }
            double beta = 2.0 / v_sq;

            /* Apply to A[k:m, k:n] */
            for (int64_t j = k; j < n; j++) {
                double dot = 0.0;
                for (int64_t i = 0; i < len; i++)
                    dot += work[i] * A[idx(k + i, j, n)];
                dot *= beta;
                for (int64_t i = 0; i < len; i++)
                    A[idx(k + i, j, n)] -= dot * work[i];
            }

            /* Accumulate into U: U[:, k:m] -= U[:, k:m] * v * (beta * v^T) */
            for (int64_t r = 0; r < m; r++) {
                double dot = 0.0;
                for (int64_t i = 0; i < len; i++)
                    dot += U[idx(r, k + i, m)] * work[i];
                dot *= beta;
                for (int64_t i = 0; i < len; i++)
                    U[idx(r, k + i, m)] -= dot * work[i];
            }

            diag[k] = A[idx(k, k, n)];
        }

        right_householder:
        /* Right Householder: zero out A[k, k+2:n] */
        if (k < n - 2) {
            int64_t len = n - k - 1;
            double norm_sq = 0.0;
            for (int64_t j = 0; j < len; j++) {
                work[j] = A[idx(k, k + 1 + j, n)];
                norm_sq += work[j] * work[j];
            }
            double alpha = std::sqrt(norm_sq);
            if (alpha < 1e-300) { superdiag[k] = 0.0; continue; }

            double sign = (work[0] >= 0.0) ? 1.0 : -1.0;
            work[0] += sign * alpha;

            double v_sq = 0.0;
            for (int64_t j = 0; j < len; j++) v_sq += work[j] * work[j];
            if (v_sq < 1e-300) { superdiag[k] = A[idx(k, k + 1, n)]; continue; }
            double beta = 2.0 / v_sq;

            /* Apply to A[k:m, k+1:n] */
            for (int64_t i = k; i < m; i++) {
                double dot = 0.0;
                for (int64_t j = 0; j < len; j++)
                    dot += A[idx(i, k + 1 + j, n)] * work[j];
                dot *= beta;
                for (int64_t j = 0; j < len; j++)
                    A[idx(i, k + 1 + j, n)] -= dot * work[j];
            }

            /* Accumulate into V: V[:, k+1:n] -= V[:, k+1:n] * v * (beta * v^T) */
            for (int64_t r = 0; r < n; r++) {
                double dot = 0.0;
                for (int64_t j = 0; j < len; j++)
                    dot += V[idx(r, k + 1 + j, n)] * work[j];
                dot *= beta;
                for (int64_t j = 0; j < len; j++)
                    V[idx(r, k + 1 + j, n)] -= dot * work[j];
            }

            superdiag[k] = A[idx(k, k + 1, n)];
        } else if (k < n - 1) {
            superdiag[k] = A[idx(k, k + 1, n)];
        }
    }

    hala_free(work);
}

/*
 * Golub-Kahan SVD step: implicit QR shift on bidiagonal matrix.
 * diag[p..q], superdiag[p..q-1] define the active bidiagonal block.
 * U (m x m) and V (n x n) accumulate the rotations.
 */
static void svd_qr_step(double* diag, double* superdiag,
                         int64_t p, int64_t q,
                         double* U, int64_t m,
                         double* V, int64_t n) {
    /* Wilkinson shift: eigenvalue of trailing 2x2 of B^T * B closest to b_qq^2 */
    double d_qm1 = diag[q - 1];
    double d_q   = diag[q];
    double e_qm1 = superdiag[q - 1];

    double t11 = d_qm1 * d_qm1 + (q - 1 > p ? superdiag[q - 2] * superdiag[q - 2] : 0.0);
    double t12 = d_qm1 * e_qm1;
    double t22 = d_q * d_q + e_qm1 * e_qm1;

    double mu;
    {
        double d = (t11 - t22) * 0.5;
        double det_sign = (d >= 0.0) ? 1.0 : -1.0;
        mu = t22 - t12 * t12 / (d + det_sign * safe_hypot(d, t12));
    }

    double x = diag[p] * diag[p] - mu;
    double z = diag[p] * superdiag[p];

    for (int64_t k = p; k < q; k++) {
        /* Givens rotation to zero z in column direction (right multiply) */
        double r = safe_hypot(x, z);
        double cs = (r > 0.0) ? x / r : 1.0;
        double sn = (r > 0.0) ? z / r : 0.0;

        if (k > p) superdiag[k - 1] = r;

        double tmp1 = cs * diag[k] + sn * superdiag[k];
        double tmp2 = -sn * diag[k] + cs * superdiag[k];
        double tmp3 = sn * diag[k + 1];
        double tmp4 = cs * diag[k + 1];

        diag[k]       = tmp1;
        superdiag[k]  = tmp2;
        diag[k + 1]   = tmp4;

        x = diag[k];
        z = tmp3;

        /* Accumulate V: V = V * G */
        for (int64_t i = 0; i < n; i++) {
            double v1 = V[idx(i, k, n)];
            double v2 = V[idx(i, k + 1, n)];
            V[idx(i, k, n)]     = cs * v1 + sn * v2;
            V[idx(i, k + 1, n)] = -sn * v1 + cs * v2;
        }

        /* Givens rotation to zero z in row direction (left multiply) */
        r = safe_hypot(x, z);
        cs = (r > 0.0) ? x / r : 1.0;
        sn = (r > 0.0) ? z / r : 0.0;

        diag[k] = r;
        tmp1 = cs * superdiag[k] + sn * diag[k + 1];
        diag[k + 1] = -sn * superdiag[k] + cs * diag[k + 1];
        superdiag[k] = tmp1;

        if (k + 1 < q) {
            x = superdiag[k];
            z = sn * superdiag[k + 1];
            superdiag[k + 1] *= cs;
        }

        /* Accumulate U: U = U * G (on columns k, k+1) */
        for (int64_t i = 0; i < m; i++) {
            double u1 = U[idx(i, k, m)];
            double u2 = U[idx(i, k + 1, m)];
            U[idx(i, k, m)]     = cs * u1 + sn * u2;
            U[idx(i, k + 1, m)] = -sn * u1 + cs * u2;
        }
    }
}

extern "C" {

HALA_EXPORT hala_svd_result_t hala_svd(const hala_array_t* A) {
    hala_svd_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2) return res;

    int64_t m = A->shape[0];
    int64_t n = A->shape[1];
    if (m < 1 || n < 1) return res;

    /* If m < n, compute SVD of A^T then swap */
    bool transposed = false;
    if (m < n) {
        transposed = true;
        std::swap(m, n);
    }

    /* Copy input into work array (m x n, row-major) */
    double* work = (double*)hala_calloc((size_t)(m * n), sizeof(double));
    if (!work) return res;

    if (!transposed) {
        for (int64_t i = 0; i < m * n; i++)
            work[i] = hala_array_get_f64(A, i);
    } else {
        /* Transpose: A^T[i,j] = A[j,i] */
        for (int64_t i = 0; i < m; i++)
            for (int64_t j = 0; j < n; j++)
                work[idx(i, j, n)] = hala_array_get_f64(A, idx(j, i, m));
    }

    /* Allocate bidiagonal storage */
    double* diag = (double*)hala_calloc((size_t)n, sizeof(double));
    double* superdiag = (double*)hala_calloc((size_t)(n > 1 ? n - 1 : 1), sizeof(double));
    double* U_data = (double*)hala_calloc((size_t)(m * m), sizeof(double));
    double* V_data = (double*)hala_calloc((size_t)(n * n), sizeof(double));

    if (!diag || !superdiag || !U_data || !V_data) {
        hala_free(work); hala_free(diag); hala_free(superdiag);
        hala_free(U_data); hala_free(V_data);
        return res;
    }

    /* Phase 1: Bidiagonalize */
    bidiagonalize(work, m, n, diag, superdiag, U_data, V_data);
    hala_free(work);

    /* Phase 2: QR iteration on bidiagonal matrix */
    const int max_iter = 100 * (int)n;
    int iter = 0;

    while (iter < max_iter) {
        /* Find active block: largest q such that superdiag[q-1] is nonzero */
        int64_t q = n - 1;
        while (q > 0) {
            double tol = 1e-14 * (std::fabs(diag[q - 1]) + std::fabs(diag[q]));
            if (std::fabs(superdiag[q - 1]) <= tol) {
                superdiag[q - 1] = 0.0;
                q--;
            } else {
                break;
            }
        }

        /* Check if all superdiagonal elements are zero */
        bool all_zero = true;
        for (int64_t i = 0; i < n - 1; i++) {
            if (superdiag[i] != 0.0) { all_zero = false; break; }
        }
        if (all_zero) break;

        /* Find the largest unreduced bidiagonal block ending at q */
        /* q is the last index of the block */
        /* Find p: start of the block */
        int64_t q_end = n - 1;
        /* Find rightmost nonzero superdiag */
        while (q_end > 0 && superdiag[q_end - 1] == 0.0) q_end--;
        if (q_end == 0) break;

        int64_t p = q_end - 1;
        while (p > 0 && superdiag[p - 1] != 0.0) p--;

        /* Check for zero diagonal entries in the block */
        bool found_zero = false;
        for (int64_t i = p; i <= q_end; i++) {
            if (std::fabs(diag[i]) < 1e-300) {
                /* Zero out the superdiagonal adjacent to this zero diagonal */
                if (i < q_end && superdiag[i] != 0.0) {
                    /* Givens rotation to chase superdiag[i] */
                    double z = superdiag[i];
                    superdiag[i] = 0.0;
                    for (int64_t j = i + 1; j <= q_end; j++) {
                        double r = safe_hypot(diag[j], z);
                        double cs = diag[j] / r;
                        double sn = z / r;
                        diag[j] = r;
                        if (j < q_end) {
                            z = sn * superdiag[j];
                            superdiag[j] *= cs;
                        }
                        /* Update U columns i and j */
                        for (int64_t row = 0; row < m; row++) {
                            double u1 = U_data[idx(row, i, m)];
                            double u2 = U_data[idx(row, j, m)];
                            U_data[idx(row, i, m)] = cs * u1 + sn * u2;
                            U_data[idx(row, j, m)] = -sn * u1 + cs * u2;
                        }
                    }
                    found_zero = true;
                    break;
                }
            }
        }
        if (found_zero) { iter++; continue; }

        svd_qr_step(diag, superdiag, p, q_end, U_data, m, V_data, n);
        iter++;
    }

    /* Make singular values non-negative */
    for (int64_t i = 0; i < n; i++) {
        if (diag[i] < 0.0) {
            diag[i] = -diag[i];
            /* Flip column i of V */
            for (int64_t j = 0; j < n; j++)
                V_data[idx(j, i, n)] = -V_data[idx(j, i, n)];
        }
    }

    /* Sort singular values in descending order (selection sort) */
    for (int64_t i = 0; i < n - 1; i++) {
        int64_t max_idx = i;
        for (int64_t j = i + 1; j < n; j++)
            if (diag[j] > diag[max_idx]) max_idx = j;
        if (max_idx != i) {
            std::swap(diag[i], diag[max_idx]);
            /* Swap columns i and max_idx in U and V */
            for (int64_t r = 0; r < m; r++)
                std::swap(U_data[idx(r, i, m)], U_data[idx(r, max_idx, m)]);
            for (int64_t r = 0; r < n; r++)
                std::swap(V_data[idx(r, i, n)], V_data[idx(r, max_idx, n)]);
        }
    }

    /* Build output arrays */
    int64_t shape_u[2], shape_s[1], shape_vt[2];

    if (!transposed) {
        shape_u[0] = m; shape_u[1] = m;
        shape_s[0] = n;
        shape_vt[0] = n; shape_vt[1] = n;
    } else {
        /* Original was n_orig x m_orig, we computed SVD of transpose */
        /* A^T = U * S * V^T  =>  A = V * S * U^T */
        shape_u[0] = n; shape_u[1] = n;   /* V becomes U of original */
        shape_s[0] = n;                     /* n is min(orig_m, orig_n) */
        shape_vt[0] = m; shape_vt[1] = m;  /* U^T becomes Vt of original */
    }

    hala_array_t* U_out = hala_array_empty(2, shape_u, HALA_F64);
    hala_array_t* S_out = hala_array_empty(1, shape_s, HALA_F64);
    hala_array_t* Vt_out = hala_array_empty(2, shape_vt, HALA_F64);

    if (!U_out || !S_out || !Vt_out) {
        if (U_out) hala_array_decref(U_out);
        if (S_out) hala_array_decref(S_out);
        if (Vt_out) hala_array_decref(Vt_out);
        hala_free(diag); hala_free(superdiag);
        hala_free(U_data); hala_free(V_data);
        return res;
    }

    /* Copy singular values */
    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(S_out, i, diag[i]);

    if (!transposed) {
        /* U_out = U_data (m x m) */
        double* Uo = (double*)U_out->data;
        std::memcpy(Uo, U_data, sizeof(double) * (size_t)(m * m));

        /* Vt_out = V^T (n x n) */
        double* Vo = (double*)Vt_out->data;
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++)
                Vo[idx(i, j, n)] = V_data[idx(j, i, n)];
    } else {
        /* A = V * S * U^T, so U_of_A = V, Vt_of_A = U^T */
        double* Uo = (double*)U_out->data;
        std::memcpy(Uo, V_data, sizeof(double) * (size_t)(n * n));

        double* Vo = (double*)Vt_out->data;
        for (int64_t i = 0; i < m; i++)
            for (int64_t j = 0; j < m; j++)
                Vo[idx(i, j, m)] = U_data[idx(j, i, m)];
    }

    hala_free(diag);
    hala_free(superdiag);
    hala_free(U_data);
    hala_free(V_data);

    res.U = U_out;
    res.S = S_out;
    res.Vt = Vt_out;
    return res;
}

HALA_EXPORT void hala_svd_free(hala_svd_result_t* r) {
    if (!r) return;
    if (r->U)  { hala_array_decref(r->U);  r->U  = nullptr; }
    if (r->S)  { hala_array_decref(r->S);  r->S  = nullptr; }
    if (r->Vt) { hala_array_decref(r->Vt); r->Vt = nullptr; }
}

HALA_EXPORT hala_svd_result_t hala_svd_econ(const hala_array_t* A) {
    hala_svd_result_t res;
    std::memset(&res, 0, sizeof(res));

    /* Compute full SVD first, then truncate to economy size.
     * Future optimization: avoid computing full U/V when m >> n. */
    hala_svd_result_t full = hala_svd(A);
    if (!full.U || !full.S || !full.Vt) {
        hala_svd_free(&full);
        return res;
    }

    if (!A || A->ndim != 2) { hala_svd_free(&full); return res; }

    const int64_t m_orig = A->shape[0];
    const int64_t n_orig = A->shape[1];
    const int64_t k = HALA_MIN(m_orig, n_orig);

    /* S is already (k,) — keep as-is */
    res.S = full.S;
    full.S = nullptr;

    /* U_econ: first k columns of U -> (m_orig x k) */
    int64_t shape_ue[2] = {m_orig, k};
    res.U = hala_array_zeros(2, shape_ue, HALA_F64);
    if (!res.U) {
        hala_svd_free(&full);
        hala_svd_free(&res);
        return res;
    }

    double* U_full = (double*)full.U->data;
    double* U_econ = (double*)res.U->data;
    int64_t u_full_cols = full.U->shape[1]; /* m_orig for non-transposed */

    for (int64_t i = 0; i < m_orig; i++)
        for (int64_t j = 0; j < k; j++)
            U_econ[i * k + j] = U_full[i * u_full_cols + j];

    /* Vt_econ: first k rows of Vt -> (k x n_orig) */
    int64_t shape_vte[2] = {k, n_orig};
    res.Vt = hala_array_zeros(2, shape_vte, HALA_F64);
    if (!res.Vt) {
        hala_svd_free(&full);
        hala_svd_free(&res);
        return res;
    }

    double* Vt_full = (double*)full.Vt->data;
    double* Vt_econ = (double*)res.Vt->data;
    int64_t vt_full_cols = full.Vt->shape[1]; /* n_orig for non-transposed */

    for (int64_t i = 0; i < k; i++)
        for (int64_t j = 0; j < n_orig; j++)
            Vt_econ[i * n_orig + j] = Vt_full[i * vt_full_cols + j];

    hala_svd_free(&full);
    return res;
}

HALA_EXPORT hala_svd_result_t hala_svd_values(const hala_array_t* A) {
    hala_svd_result_t res;
    std::memset(&res, 0, sizeof(res));

    /* Compute full SVD and discard U/V.
     * Future optimization: skip U/V accumulation entirely. */
    hala_svd_result_t full = hala_svd(A);
    if (!full.S) {
        hala_svd_free(&full);
        return res;
    }

    /* Keep only S */
    res.S = full.S;
    full.S = nullptr;
    res.U = nullptr;
    res.Vt = nullptr;

    hala_svd_free(&full);
    return res;
}

} /* extern "C" */
