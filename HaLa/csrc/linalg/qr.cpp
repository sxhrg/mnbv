/**
 * qr.cpp - QR decomposition using Householder reflections
 *
 * hala_qr:      Complete factors Q:(m,m), R:(m,n) for any real m x n input.
 * hala_qr_econ: Economy factors Q:(m,k), R:(k,n) where k = min(m,n).
 *
 * Document: HaLa-PLAN-04, Topic 02
 */
#define HALA_BUILDING
#include "hala_linalg.h"
#include "hala_memory.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

static inline int64_t idx(int64_t r, int64_t c, int64_t cols) {
    return r * cols + c;
}

/*
 * Core Householder QR engine.
 * Input:  A copied into Rd (m x n row-major).
 * Output: Rd overwritten with R, Qd filled with Q.
 *
 * q_cols: number of columns to store in Q.
 *   q_cols == m  -> complete QR (Q is m x m)
 *   q_cols == k  -> economy QR  (Q is m x k, k = min(m,n))
 */
static bool householder_qr_core(double* Rd, int64_t m, int64_t n,
                                 double* Qd, int64_t q_cols) {
    const int64_t k = HALA_MIN(m, n);

    /* Initialize Q as identity (m x q_cols) */
    std::memset(Qd, 0, sizeof(double) * (size_t)(m * q_cols));
    for (int64_t i = 0; i < HALA_MIN(m, q_cols); i++)
        Qd[idx(i, i, q_cols)] = 1.0;

    double* v = (double*)hala_alloc(sizeof(double) * (size_t)m);
    if (!v) return false;

    for (int64_t j = 0; j < k; j++) {
        int64_t len = m - j;
        double norm_sq = 0.0;
        for (int64_t i = 0; i < len; i++) {
            v[i] = Rd[idx(j + i, j, n)];
            norm_sq += v[i] * v[i];
        }
        double norm_x = std::sqrt(norm_sq);
        if (norm_x < 1e-300) continue;

        double sign = (v[0] >= 0.0) ? 1.0 : -1.0;
        v[0] += sign * norm_x;

        double v_norm_sq = 0.0;
        for (int64_t i = 0; i < len; i++)
            v_norm_sq += v[i] * v[i];
        if (v_norm_sq < 1e-300) continue;
        double beta = 2.0 / v_norm_sq;

        /* Apply H to R[j:m, j:n] */
        for (int64_t c = j; c < n; c++) {
            double dot = 0.0;
            for (int64_t i = 0; i < len; i++)
                dot += v[i] * Rd[idx(j + i, c, n)];
            dot *= beta;
            for (int64_t i = 0; i < len; i++)
                Rd[idx(j + i, c, n)] -= dot * v[i];
        }

        /* Apply H to Q: Q[:, j:m] -= Q[:, j:m] * v * (beta * v^T) */
        for (int64_t r = 0; r < m; r++) {
            double dot = 0.0;
            for (int64_t i = 0; i < len; i++) {
                int64_t ci = j + i;
                if (ci < q_cols)
                    dot += Qd[idx(r, ci, q_cols)] * v[i];
            }
            dot *= beta;
            for (int64_t i = 0; i < len; i++) {
                int64_t ci = j + i;
                if (ci < q_cols)
                    Qd[idx(r, ci, q_cols)] -= dot * v[i];
            }
        }
    }

    hala_free(v);
    return true;
}

extern "C" {

HALA_EXPORT hala_qr_result_t hala_qr(const hala_array_t* A) {
    hala_qr_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2) return res;
    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];
    if (m < 1 || n < 1) return res;

    /* Allocate R (m x n) and Q (m x m) */
    int64_t shape_r[2] = {m, n};
    int64_t shape_q[2] = {m, m};

    hala_array_t* R = hala_array_zeros(2, shape_r, HALA_F64);
    hala_array_t* Q = hala_array_zeros(2, shape_q, HALA_F64);
    if (!R || !Q) {
        if (R) hala_array_decref(R);
        if (Q) hala_array_decref(Q);
        return res;
    }

    /* Copy A into R */
    if (A->dtype == HALA_F64 && hala_array_is_contiguous(A)) {
        std::memcpy(R->data, A->data, (size_t)(m * n) * sizeof(double));
    } else {
        for (int64_t i = 0; i < m * n; i++)
            hala_array_set_f64(R, i, hala_array_get_f64(A, i));
    }

    if (!householder_qr_core((double*)R->data, m, n, (double*)Q->data, m)) {
        hala_array_decref(R);
        hala_array_decref(Q);
        return res;
    }

    res.Q = Q;
    res.R = R;
    return res;
}

HALA_EXPORT hala_qr_result_t hala_qr_econ(const hala_array_t* A) {
    hala_qr_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2) return res;
    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];
    if (m < 1 || n < 1) return res;

    const int64_t k = HALA_MIN(m, n);

    /* Allocate work R (m x n) for Householder, Q (m x k) */
    double* Rd = (double*)hala_calloc((size_t)(m * n), sizeof(double));
    if (!Rd) return res;

    int64_t shape_q[2] = {m, k};
    hala_array_t* Q = hala_array_zeros(2, shape_q, HALA_F64);
    if (!Q) { hala_free(Rd); return res; }

    /* Copy A into Rd */
    if (A->dtype == HALA_F64 && hala_array_is_contiguous(A)) {
        std::memcpy(Rd, A->data, (size_t)(m * n) * sizeof(double));
    } else {
        for (int64_t i = 0; i < m * n; i++) {
            int64_t row = i / n, col = i % n;
            Rd[row * n + col] = hala_array_get_f64(A, i);
        }
    }

    if (!householder_qr_core(Rd, m, n, (double*)Q->data, k)) {
        hala_free(Rd);
        hala_array_decref(Q);
        return res;
    }

    /* Extract R_econ (k x n) from the top k rows of Rd */
    int64_t shape_r[2] = {k, n};
    hala_array_t* R = hala_array_zeros(2, shape_r, HALA_F64);
    if (!R) {
        hala_free(Rd);
        hala_array_decref(Q);
        return res;
    }

    double* R_out = (double*)R->data;
    for (int64_t i = 0; i < k; i++)
        std::memcpy(&R_out[i * n], &Rd[i * n], (size_t)n * sizeof(double));

    hala_free(Rd);

    res.Q = Q;
    res.R = R;
    return res;
}

HALA_EXPORT void hala_qr_free(hala_qr_result_t* r) {
    if (!r) return;
    if (r->Q) { hala_array_decref(r->Q); r->Q = nullptr; }
    if (r->R) { hala_array_decref(r->R); r->R = nullptr; }
}

} /* extern "C" */
