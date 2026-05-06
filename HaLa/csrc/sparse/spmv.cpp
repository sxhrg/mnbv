/**
 * spmv.cpp - Sparse matrix-vector and matrix-matrix multiplication
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>

extern "C" {

hala_array_t* hala_spmv(const hala_sparse_t* A, const hala_array_t* x) {
    if (!A || !x || x->ndim != 1 || x->size != A->ncols) return NULL;

    int64_t shape[] = { A->nrows };
    hala_array_t* y = hala_array_zeros(1, shape, A->dtype);
    if (!y) return NULL;

    for (int64_t i = 0; i < A->nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end   = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        if (start < 0 || end < start || end > A->nnz) {
            hala_array_decref(y);
            return NULL;
        }
        double sum = 0.0;
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            if (j < 0 || j >= A->ncols) {
                hala_array_decref(y);
                return NULL;
            }
            double v = hala_array_get_f64(A->data, k);
            sum += v * hala_array_get_f64(x, j);
        }
        hala_array_set_f64(y, i, sum);
    }
    return y;
}

hala_array_t* hala_spmm(const hala_sparse_t* A, const hala_array_t* B) {
    if (!A || !B || B->ndim != 2 || B->shape[0] != A->ncols) return NULL;

    int64_t M = A->nrows, N = B->shape[1];
    int64_t shape[] = { M, N };
    hala_array_t* C = hala_array_zeros(2, shape, A->dtype);
    if (!C) return NULL;

    for (int64_t i = 0; i < M; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end   = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        if (start < 0 || end < start || end > A->nnz) {
            hala_array_decref(C);
            return NULL;
        }
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            if (j < 0 || j >= A->ncols) {
                hala_array_decref(C);
                return NULL;
            }
            double aij = hala_array_get_f64(A->data, k);
            for (int64_t l = 0; l < N; l++) {
                double cur = hala_array_get_f64(C, i * N + l);
                double bjl = hala_array_get_f64(B, j * N + l);
                hala_array_set_f64(C, i * N + l, cur + aij * bjl);
            }
        }
    }
    return C;
}

} /* extern "C" */
