/**
 * ldl.cpp - LDL decomposition for symmetric matrices
 *
 * A = L * D * L^T where L is unit lower triangular, D is diagonal.
 * Works for symmetric indefinite matrices (unlike Cholesky which requires SPD).
 * Uses the standard LDL^T algorithm without pivoting.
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

extern "C" {

HALA_EXPORT hala_ldl_result_t hala_ldl(const hala_array_t* A) {
    hala_ldl_result_t res;
    std::memset(&res, 0, sizeof(res));

    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1])
        return res;

    const int64_t n = A->shape[0];
    res.n = (int32_t)n;

    if (n == 0) {
        res.success = true;
        return res;
    }

    /* Copy A to work buffer (only lower triangle needed) */
    double* work = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    if (!work) return res;

    for (int64_t i = 0; i < n; i++)
        for (int64_t j = 0; j <= i; j++)
            work[idx(i, j, n)] = hala_array_get_f64(A, idx(i, j, n));

    /* Allocate D */
    double* D_data = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!D_data) { hala_free(work); return res; }

    /* LDL^T factorization (no pivoting):
     * For j = 0, 1, ..., n-1:
     *   D[j] = A[j,j] - sum_{k=0}^{j-1} L[j,k]^2 * D[k]
     *   For i = j+1, ..., n-1:
     *     L[i,j] = (A[i,j] - sum_{k=0}^{j-1} L[i,k] * L[j,k] * D[k]) / D[j]
     */
    for (int64_t j = 0; j < n; j++) {
        /* Compute D[j] */
        double dj = work[idx(j, j, n)];
        for (int64_t k = 0; k < j; k++)
            dj -= work[idx(j, k, n)] * work[idx(j, k, n)] * D_data[k];
        D_data[j] = dj;

        if (std::fabs(dj) < 1e-300) {
            /* Zero pivot: matrix is singular or nearly so.
             * Store what we have and mark as failed. */
            hala_free(work);
            hala_free(D_data);
            return res;
        }

        /* Compute L[i,j] for i > j (stored in work[i,j]) */
        for (int64_t i = j + 1; i < n; i++) {
            double lij = work[idx(i, j, n)];
            for (int64_t k = 0; k < j; k++)
                lij -= work[idx(i, k, n)] * work[idx(j, k, n)] * D_data[k];
            work[idx(i, j, n)] = lij / dj;
        }
    }

    /* Build output arrays */
    int64_t shape2[2] = {n, n};
    int64_t shape1[1] = {n};

    res.L = hala_array_zeros(2, shape2, HALA_F64);
    res.D = hala_array_empty(1, shape1, HALA_F64);

    if (!res.L || !res.D) {
        if (res.L) hala_array_decref(res.L);
        if (res.D) hala_array_decref(res.D);
        std::memset(&res, 0, sizeof(res));
        hala_free(work);
        hala_free(D_data);
        return res;
    }

    /* Fill L: unit lower triangular */
    double* Ld = (double*)res.L->data;
    for (int64_t i = 0; i < n; i++) {
        Ld[idx(i, i, n)] = 1.0; /* unit diagonal */
        for (int64_t j = 0; j < i; j++)
            Ld[idx(i, j, n)] = work[idx(i, j, n)];
    }

    /* Fill D */
    for (int64_t i = 0; i < n; i++)
        hala_array_set_f64(res.D, i, D_data[i]);

    res.piv = nullptr; /* no pivoting in this implementation */
    res.success = true;

    hala_free(work);
    hala_free(D_data);
    return res;
}

HALA_EXPORT void hala_ldl_free(hala_ldl_result_t* r) {
    if (!r) return;
    if (r->L) { hala_array_decref(r->L); r->L = nullptr; }
    if (r->D) { hala_array_decref(r->D); r->D = nullptr; }
    if (r->piv) { hala_free(r->piv); r->piv = nullptr; }
}

} /* extern "C" */
