/**
 * formats.cpp - Sparse matrix formats (CSR, CSC, COO)
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

static hala_sparse_t* hala_sparse_build(const hala_array_t* data, const hala_array_t* indices,
                                        const hala_array_t* indptr, int64_t nrows, int64_t ncols,
                                        int64_t pointer_length) {
    if (!data || !indices || !indptr) return NULL;
    if (nrows < 0 || ncols < 0) return NULL;
    if (data->size != indices->size) return NULL;
    if (indptr->size != pointer_length) return NULL;

    hala_sparse_t* s = (hala_sparse_t*)hala_calloc(1, sizeof(hala_sparse_t));
    if (!s) return NULL;

    s->data = hala_array_copy(data);
    s->indices = hala_array_copy(indices);
    s->indptr = hala_array_copy(indptr);
    if (!s->data || !s->indices || !s->indptr) {
        if (s->data) hala_array_decref(s->data);
        if (s->indices) hala_array_decref(s->indices);
        if (s->indptr) hala_array_decref(s->indptr);
        hala_free(s);
        return NULL;
    }

    s->nrows = nrows;
    s->ncols = ncols;
    s->nnz = data->size;
    s->dtype = data->dtype;
    s->refcount = 1;
    return s;
}

extern "C" {

hala_sparse_t* hala_sparse_csr(const hala_array_t* data, const hala_array_t* indices,
                                const hala_array_t* indptr, int64_t nrows, int64_t ncols) {
    return hala_sparse_build(data, indices, indptr, nrows, ncols, nrows + 1);
}

hala_sparse_t* hala_sparse_csc(const hala_array_t* data, const hala_array_t* indices,
                                const hala_array_t* indptr, int64_t nrows, int64_t ncols) {
    return hala_sparse_build(data, indices, indptr, nrows, ncols, ncols + 1);
}

hala_coo_t* hala_sparse_coo(const hala_array_t* data, const hala_array_t* row,
                             const hala_array_t* col, int64_t nrows, int64_t ncols) {
    if (!data || !row || !col) return NULL;
    if (nrows < 0 || ncols < 0) return NULL;
    if (data->size != row->size || data->size != col->size) return NULL;

    hala_coo_t* s = (hala_coo_t*)hala_calloc(1, sizeof(hala_coo_t));
    if (!s) return NULL;

    s->data = hala_array_copy(data);
    s->row = hala_array_copy(row);
    s->col = hala_array_copy(col);
    s->nrows = nrows;
    s->ncols = ncols;
    s->nnz = data->size;
    s->dtype = data->dtype;
    return s;
}

hala_sparse_t* hala_sparse_ref(hala_sparse_t* s) {
    if (!s) return NULL;
    HALA_ATOMIC_INC(&s->refcount);
    return s;
}

void hala_sparse_unref(hala_sparse_t* s) {
    if (!s) return;
    if (HALA_ATOMIC_DEC(&s->refcount) > 0) return;
    if (s->data) hala_array_decref(s->data);
    if (s->indices) hala_array_decref(s->indices);
    if (s->indptr) hala_array_decref(s->indptr);
    hala_free(s);
}

void hala_sparse_free(hala_sparse_t* s) {
    hala_sparse_unref(s);
}

void hala_coo_free(hala_coo_t* s) {
    if (!s) return;
    if (s->data) hala_array_decref(s->data);
    if (s->row) hala_array_decref(s->row);
    if (s->col) hala_array_decref(s->col);
    hala_free(s);
}

hala_handle_t hala_sparse_borrow(hala_sparse_t* s) {
    if (!s) return HALA_HANDLE_NULL;
    return hala_handle_borrow(HALA_HANDLE_SPARSE_MAT, s);
}

hala_handle_t hala_sparse_share(hala_sparse_t* s) {
    if (!s) return HALA_HANDLE_NULL;
    return hala_handle_share(HALA_HANDLE_SPARSE_MAT, s, &s->refcount);
}

hala_handle_t hala_sparse_borrow_handle(const hala_handle_t* handle) {
    hala_sparse_t* s = (hala_sparse_t*)hala_handle_deref(handle, HALA_HANDLE_SPARSE_MAT);
    if (!s) return HALA_HANDLE_NULL;
    return hala_sparse_borrow(s);
}

hala_handle_t hala_sparse_share_handle(const hala_handle_t* handle) {
    hala_sparse_t* s = (hala_sparse_t*)hala_handle_deref(handle, HALA_HANDLE_SPARSE_MAT);
    if (!s) return HALA_HANDLE_NULL;
    return hala_sparse_share(s);
}

hala_sparse_t* hala_coo_to_csr(const hala_coo_t* coo) {
    if (!coo) return NULL;

    int64_t nnz = coo->nnz;
    int64_t nrows = coo->nrows;
    if (nrows < 0 || coo->ncols < 0) return NULL;

    /* Count entries per row */
    std::vector<int64_t> row_count(nrows + 1, 0);
    for (int64_t i = 0; i < nnz; i++) {
        int64_t r = (int64_t)hala_array_get_f64(coo->row, i);
        if (r < 0 || r >= nrows) return NULL;
        row_count[r + 1]++;
    }
    /* Prefix sum -> indptr */
    for (int64_t i = 1; i <= nrows; i++) row_count[i] += row_count[i-1];

    std::vector<double> data(nnz);
    std::vector<int64_t> indices(nnz);
    std::vector<int64_t> pos(nrows, 0);

    for (int64_t i = 0; i < nnz; i++) {
        int64_t r = (int64_t)hala_array_get_f64(coo->row, i);
        int64_t c = (int64_t)hala_array_get_f64(coo->col, i);
        if (c < 0 || c >= coo->ncols) return NULL;
        double v = hala_array_get_f64(coo->data, i);
        int64_t dest = row_count[r] + pos[r];
        data[dest] = v;
        indices[dest] = c;
        pos[r]++;
    }

    int64_t d_shape[] = { nnz };
    int64_t i_shape[] = { nnz };
    int64_t p_shape[] = { nrows + 1 };

    hala_array_t* d_arr = hala_array_from_data(data.data(), 1, d_shape, HALA_F64);
    hala_array_t* i_arr = hala_array_from_data(indices.data(), 1, i_shape, HALA_I64);
    hala_array_t* p_arr = hala_array_from_data(row_count.data(), 1, p_shape, HALA_I64);

    hala_sparse_t* csr = hala_sparse_csr(d_arr, i_arr, p_arr, nrows, coo->ncols);
    hala_array_decref(d_arr);
    hala_array_decref(i_arr);
    hala_array_decref(p_arr);
    return csr;
}

hala_array_t* hala_sparse_to_dense(const hala_sparse_t* s) {
    if (!s) return NULL;
    int64_t shape[] = { s->nrows, s->ncols };
    hala_array_t* A = hala_array_zeros(2, shape, s->dtype);
    if (!A) return NULL;

    /* Iterate CSR */
    for (int64_t i = 0; i < s->nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(s->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(s->indptr, i + 1);
        if (start < 0 || end < start || end > s->nnz) {
            hala_array_decref(A);
            return NULL;
        }
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(s->indices, k);
            if (j < 0 || j >= s->ncols) {
                hala_array_decref(A);
                return NULL;
            }
            double v = hala_array_get_f64(s->data, k);
            hala_array_set_f64(A, i * s->ncols + j, v);
        }
    }
    return A;
}

hala_sparse_t* hala_dense_to_csr(const hala_array_t* A, double tol) {
    if (!A || A->ndim != 2) return NULL;
    int64_t nrows = A->shape[0], ncols = A->shape[1];

    std::vector<double> data;
    std::vector<int64_t> indices;
    std::vector<int64_t> indptr(nrows + 1, 0);

    for (int64_t i = 0; i < nrows; i++) {
        indptr[i] = (int64_t)data.size();
        for (int64_t j = 0; j < ncols; j++) {
            double v = hala_array_get_f64(A, i * ncols + j);
            if (std::fabs(v) > tol) {
                data.push_back(v);
                indices.push_back(j);
            }
        }
    }
    indptr[nrows] = (int64_t)data.size();

    int64_t nnz = (int64_t)data.size();
    int64_t d_shape[] = { nnz };
    int64_t i_shape[] = { nnz };
    int64_t p_shape[] = { nrows + 1 };

    hala_array_t* d_arr = nnz > 0 ? hala_array_from_data(data.data(), 1, d_shape, HALA_F64) : hala_array_zeros(1, d_shape, HALA_F64);
    hala_array_t* i_arr = nnz > 0 ? hala_array_from_data(indices.data(), 1, i_shape, HALA_I64) : hala_array_zeros(1, i_shape, HALA_I64);
    hala_array_t* p_arr = hala_array_from_data(indptr.data(), 1, p_shape, HALA_I64);

    hala_sparse_t* csr = hala_sparse_csr(d_arr, i_arr, p_arr, nrows, ncols);
    hala_array_decref(d_arr);
    hala_array_decref(i_arr);
    hala_array_decref(p_arr);
    return csr;
}

} /* extern "C" */
