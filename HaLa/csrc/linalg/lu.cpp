/**
 * lu.cpp - LU decomposition with partial pivoting (Doolittle algorithm)
 *
 * PA = LU where L is lower triangular (unit diagonal), U is upper triangular.
 * Supports arbitrary m x n matrices (not just square).
 *   L: m x min(m,n), U: min(m,n) x n, P: m x m permutation.
 *
 * Document: HaLa-PLAN-04, Topic 02
 * Frozen objects: decomposition result, step archive, workspace reuse table.
 */
#define HALA_BUILDING
#include "hala_linalg.h"
#include "hala_memory.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

static inline int64_t idx(int64_t r, int64_t c, int64_t cols) {
    return r * cols + c;
}

extern "C" {

HALA_EXPORT hala_lu_result_t hala_lu(const hala_array_t* A) {
    hala_lu_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2) return res;

    const int64_t m = A->shape[0];
    const int64_t n = A->shape[1];
    if (m < 1 || n < 1) return res;

    const int64_t k = HALA_MIN(m, n); /* number of pivots */

    /* Copy A into work buffer (m x n, row-major, always f64) */
    int64_t shape_work[2] = {m, n};
    hala_array_t* work = hala_array_zeros(2, shape_work, HALA_F64);
    if (!work) return res;

    /* Fast copy: direct memcpy if input is contiguous f64, else element-wise */
    if (A->dtype == HALA_F64 && hala_array_is_contiguous(A)) {
        std::memcpy(work->data, A->data, (size_t)(m * n) * sizeof(double));
    } else {
        for (int64_t i = 0; i < m * n; i++)
            hala_array_set_f64(work, i, hala_array_get_f64(A, i));
    }
    double* W = (double*)work->data;

    /* Compute ||A||_inf for relative singularity threshold */
    double a_norm = 0.0;
    for (int64_t i = 0; i < m; i++) {
        double row_sum = 0.0;
        for (int64_t j = 0; j < n; j++)
            row_sum += std::fabs(W[idx(i, j, n)]);
        if (row_sum > a_norm) a_norm = row_sum;
    }
    double sing_tol = a_norm * 2.2204460492503131e-16; /* eps * ||A||_inf */
    if (sing_tol < 1e-300) sing_tol = 1e-300;

    /* Pivot indices: piv[i] = row index after permutation */
    int64_t* piv = (int64_t*)hala_alloc(sizeof(int64_t) * (size_t)m);
    if (!piv) { hala_array_decref(work); return res; }
    for (int64_t i = 0; i < m; i++) piv[i] = i;

    int32_t n_swaps = 0;

    /* Doolittle with partial pivoting on m x n matrix */
    for (int64_t kk = 0; kk < k; kk++) {
        /* Find pivot in column kk, rows kk..m-1 */
        double max_val = std::fabs(W[idx(kk, kk, n)]);
        int64_t max_row = kk;
        for (int64_t i = kk + 1; i < m; i++) {
            double v = std::fabs(W[idx(i, kk, n)]);
            if (v > max_val) { max_val = v; max_row = i; }
        }

        /* Swap rows kk and max_row in W and piv */
        if (max_row != kk) {
            for (int64_t j = 0; j < n; j++) {
                double tmp = W[idx(kk, j, n)];
                W[idx(kk, j, n)] = W[idx(max_row, j, n)];
                W[idx(max_row, j, n)] = tmp;
            }
            int64_t tmp = piv[kk]; piv[kk] = piv[max_row]; piv[max_row] = tmp;
            n_swaps++;
        }

        double diag = W[idx(kk, kk, n)];
        if (std::fabs(diag) < sing_tol) {
            /* Near-singular pivot: continue but don't divide (leave multipliers as 0) */
            continue;
        }

        /* Compute multipliers and update trailing submatrix */
        for (int64_t i = kk + 1; i < m; i++) {
            W[idx(i, kk, n)] /= diag;
            double factor = W[idx(i, kk, n)];
            for (int64_t j = kk + 1; j < n; j++) {
                W[idx(i, j, n)] -= factor * W[idx(kk, j, n)];
            }
        }
    }

    /* Extract L (m x k) and U (k x n) */
    int64_t shape_L[2] = {m, k};
    int64_t shape_U[2] = {k, n};
    int64_t shape_P[2] = {m, m};

    hala_array_t* L = hala_array_zeros(2, shape_L, HALA_F64);
    hala_array_t* U = hala_array_zeros(2, shape_U, HALA_F64);
    hala_array_t* P = hala_array_zeros(2, shape_P, HALA_F64);

    if (!L || !U || !P) {
        if (L) hala_array_decref(L);
        if (U) hala_array_decref(U);
        if (P) hala_array_decref(P);
        hala_array_decref(work);
        hala_free(piv);
        return res;
    }

    double* Ld = (double*)L->data;
    double* Ud = (double*)U->data;
    double* Pd = (double*)P->data;

    /* L: unit lower triangular part of W (m x k) */
    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < k; j++) {
            if (i == j)
                Ld[idx(i, j, k)] = 1.0;
            else if (i > j)
                Ld[idx(i, j, k)] = W[idx(i, j, n)];
            /* else: already 0 from zeros init */
        }
    }

    /* U: upper triangular part of W (k x n) */
    for (int64_t i = 0; i < k; i++) {
        for (int64_t j = i; j < n; j++) {
            Ud[idx(i, j, n)] = W[idx(i, j, n)];
        }
    }

    /* P: permutation matrix from pivot indices */
    for (int64_t i = 0; i < m; i++) {
        Pd[idx(i, piv[i], m)] = 1.0;
    }

    hala_array_decref(work);

    res.L = L;
    res.U = U;
    res.P = P;
    res.piv = piv;
    res.n_swaps = n_swaps;
    return res;
}

HALA_EXPORT void hala_lu_free(hala_lu_result_t* r) {
    if (!r) return;
    if (r->L) { hala_array_decref(r->L); r->L = nullptr; }
    if (r->U) { hala_array_decref(r->U); r->U = nullptr; }
    if (r->P) { hala_array_decref(r->P); r->P = nullptr; }
    if (r->piv) { hala_free(r->piv); r->piv = nullptr; }
}

} /* extern "C" */
