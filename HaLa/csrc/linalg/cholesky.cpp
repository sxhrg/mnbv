/**
 * cholesky.cpp - Cholesky decomposition
 *
 * hala_cholesky:       A = L * L^T (lower triangular, legacy API)
 * hala_cholesky_ex:    A = L * L^T or A = U^T * U with uplo selection,
 *                      symmetry check, and failure position reporting.
 *
 * Document: HaLa-PLAN-04, Topic 02
 * Frozen objects: decomposition result, failure diagnostic card.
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

/* Check symmetry with relative tolerance */
static bool check_symmetric(const double* M, int64_t n, double tol) {
    for (int64_t i = 0; i < n; i++)
        for (int64_t j = i + 1; j < n; j++) {
            double aij = M[idx(i, j, n)];
            double aji = M[idx(j, i, n)];
            double scale = std::fabs(aij) + std::fabs(aji) + 1e-300;
            if (std::fabs(aij - aji) > tol * scale)
                return false;
        }
    return true;
}

extern "C" {

/**
 * Extended Cholesky decomposition with uplo selection and diagnostics.
 *
 * @param A       Input symmetric positive-definite matrix (n x n).
 * @param uplo    'L' for lower (A = L*L^T), 'U' for upper (A = U^T*U).
 * @param info    If non-NULL, set to 0 on success, or 1-based index of
 *                the first non-positive pivot on failure.
 * @param check_sym  If true, verify symmetry before factoring.
 * @return Factor matrix (L or U), or NULL on failure.
 */
HALA_EXPORT hala_array_t* hala_cholesky_ex(
    const hala_array_t* A, char uplo, int64_t* info, bool check_sym)
{
    if (info) *info = 0;

    if (!A || A->ndim != 2 || A->shape[0] != A->shape[1]) {
        if (info) *info = -1;
        return nullptr;
    }

    const int64_t n = A->shape[0];
    if (n == 0) {
        int64_t shape0[2] = {0, 0};
        return hala_array_zeros(2, shape0, HALA_F64);
    }

    /* Fast copy of input to work buffer */
    double* work = (double*)hala_alloc(sizeof(double) * (size_t)(n * n));
    if (!work) { if (info) *info = -2; return nullptr; }

    if (A->dtype == HALA_F64 && hala_array_is_contiguous(A)) {
        std::memcpy(work, A->data, (size_t)(n * n) * sizeof(double));
    } else {
        for (int64_t i = 0; i < n * n; i++)
            work[i] = hala_array_get_f64(A, i);
    }

    /* Optional symmetry check */
    if (check_sym && !check_symmetric(work, n, 1e-12)) {
        hala_free(work);
        if (info) *info = -3; /* not symmetric */
        return nullptr;
    }

    int64_t shape2[2] = {n, n};
    hala_array_t* result = hala_array_zeros(2, shape2, HALA_F64);
    if (!result) { hala_free(work); if (info) *info = -2; return nullptr; }
    double* Rd = (double*)result->data;

    bool use_lower = (uplo != 'U' && uplo != 'u');

    if (use_lower) {
        /* A = L * L^T: compute L (lower triangular) */
        for (int64_t i = 0; i < n; i++) {
            for (int64_t j = 0; j <= i; j++) {
                double sum = 0.0;
                for (int64_t k = 0; k < j; k++)
                    sum += Rd[idx(i, k, n)] * Rd[idx(j, k, n)];

                double a_ij = work[idx(i, j, n)];

                if (i == j) {
                    double val = a_ij - sum;
                    if (val <= 0.0) {
                        /* Not positive definite at position i+1 (1-based) */
                        if (info) *info = i + 1;
                        hala_array_decref(result);
                        hala_free(work);
                        return nullptr;
                    }
                    Rd[idx(i, j, n)] = std::sqrt(val);
                } else {
                    Rd[idx(i, j, n)] = (a_ij - sum) / Rd[idx(j, j, n)];
                }
            }
        }
    } else {
        /* A = U^T * U: compute U (upper triangular) */
        for (int64_t j = 0; j < n; j++) {
            for (int64_t i = 0; i <= j; i++) {
                double sum = 0.0;
                for (int64_t k = 0; k < i; k++)
                    sum += Rd[idx(k, i, n)] * Rd[idx(k, j, n)];

                double a_ij = work[idx(i, j, n)];

                if (i == j) {
                    double val = a_ij - sum;
                    if (val <= 0.0) {
                        if (info) *info = j + 1;
                        hala_array_decref(result);
                        hala_free(work);
                        return nullptr;
                    }
                    Rd[idx(i, j, n)] = std::sqrt(val);
                } else {
                    Rd[idx(i, j, n)] = (a_ij - sum) / Rd[idx(i, i, n)];
                }
            }
        }
    }

    hala_free(work);
    return result;
}

/* Legacy API: always lower triangular, no diagnostics */
HALA_EXPORT hala_array_t* hala_cholesky(const hala_array_t* A) {
    return hala_cholesky_ex(A, 'L', nullptr, false);
}

} /* extern "C" */
