/**
 * conversions.cpp - Sparse matrix format conversions
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ── CSR to CSC ─────────────────────────────────────────────────── */
hala_sparse_t* hala_csr_to_csc(const hala_sparse_t* csr) {
    if (!csr) return NULL;

    int64_t nrows = csr->nrows, ncols = csr->ncols, nnz = csr->nnz;

    std::vector<int64_t> col_counts(ncols, 0);
    for (int64_t i = 0; i < nnz; i++) {
        int64_t col = (int64_t)hala_array_get_f64(csr->indices, i);
        if (col >= 0 && col < ncols) col_counts[col]++;
    }

    std::vector<int64_t> csc_indptr(ncols + 1);
    csc_indptr[0] = 0;
    for (int64_t j = 0; j < ncols; j++) {
        csc_indptr[j + 1] = csc_indptr[j] + col_counts[j];
    }

    std::vector<double> csc_data(nnz);
    std::vector<int64_t> csc_indices(nnz);
    std::vector<int64_t> col_pos = csc_indptr;

    for (int64_t i = 0; i < nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(csr->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(csr->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(csr->indices, k);
            double val = hala_array_get_f64(csr->data, k);
            int64_t pos = col_pos[j]++;
            csc_data[pos] = val;
            csc_indices[pos] = i;
        }
    }

    int64_t shape_data[] = { nnz };
    int64_t shape_indptr[] = { ncols + 1 };
    hala_array_t* data = hala_array_from_data(csc_data.data(), 1, shape_data, HALA_F64);
    hala_array_t* indices = hala_array_from_data(csc_indices.data(), 1, shape_data, HALA_F64);
    hala_array_t* indptr = hala_array_from_data(csc_indptr.data(), 1, shape_indptr, HALA_F64);

    hala_sparse_t* csc = hala_sparse_csc(data, indices, indptr, nrows, ncols);
    hala_array_decref(data);
    hala_array_decref(indices);
    hala_array_decref(indptr);
    return csc;
}

/* ── CSC to CSR ─────────────────────────────────────────────────── */
hala_sparse_t* hala_csc_to_csr(const hala_sparse_t* csc) {
    if (!csc) return NULL;

    int64_t nrows = csc->nrows, ncols = csc->ncols, nnz = csc->nnz;

    std::vector<int64_t> row_counts(nrows, 0);
    for (int64_t i = 0; i < nnz; i++) {
        int64_t row = (int64_t)hala_array_get_f64(csc->indices, i);
        if (row >= 0 && row < nrows) row_counts[row]++;
    }

    std::vector<int64_t> csr_indptr(nrows + 1);
    csr_indptr[0] = 0;
    for (int64_t i = 0; i < nrows; i++) {
        csr_indptr[i + 1] = csr_indptr[i] + row_counts[i];
    }

    std::vector<double> csr_data(nnz);
    std::vector<int64_t> csr_indices(nnz);
    std::vector<int64_t> row_pos = csr_indptr;

    for (int64_t j = 0; j < ncols; j++) {
        int64_t start = (int64_t)hala_array_get_f64(csc->indptr, j);
        int64_t end = (int64_t)hala_array_get_f64(csc->indptr, j + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t i = (int64_t)hala_array_get_f64(csc->indices, k);
            double val = hala_array_get_f64(csc->data, k);
            int64_t pos = row_pos[i]++;
            csr_data[pos] = val;
            csr_indices[pos] = j;
        }
    }

    int64_t shape_data[] = { nnz };
    int64_t shape_indptr[] = { nrows + 1 };
    hala_array_t* data = hala_array_from_data(csr_data.data(), 1, shape_data, HALA_F64);
    hala_array_t* indices = hala_array_from_data(csr_indices.data(), 1, shape_data, HALA_F64);
    hala_array_t* indptr = hala_array_from_data(csr_indptr.data(), 1, shape_indptr, HALA_F64);

    hala_sparse_t* csr = hala_sparse_csr(data, indices, indptr, nrows, ncols);
    hala_array_decref(data);
    hala_array_decref(indices);
    hala_array_decref(indptr);
    return csr;
}

/* ── CSR to BSR ─────────────────────────────────────────────────── */
hala_sparse_bsr_t* hala_csr_to_bsr(const hala_sparse_t* csr, int32_t block_size) {
    if (!csr || block_size <= 0) return NULL;
    if (csr->nrows % block_size != 0 || csr->ncols % block_size != 0) return NULL;

    int64_t nblockrows = csr->nrows / block_size;
    int64_t nblockcols = csr->ncols / block_size;
    int32_t bs2 = block_size * block_size;

    std::vector<std::vector<double>> block_data(nblockrows);
    std::vector<std::vector<int64_t>> block_indices(nblockrows);

    for (int64_t bi = 0; bi < nblockrows; bi++) {
        std::vector<double> row_blocks[block_size];
        std::vector<int64_t> block_cols;

        for (int32_t r = 0; r < block_size; r++) {
            int64_t i = bi * block_size + r;
            int64_t start = (int64_t)hala_array_get_f64(csr->indptr, i);
            int64_t end = (int64_t)hala_array_get_f64(csr->indptr, i + 1);

            for (int64_t k = start; k < end; k++) {
                int64_t j = (int64_t)hala_array_get_f64(csr->indices, k);
                int64_t bj = j / block_size;
                int32_t c = j % block_size;
                double val = hala_array_get_f64(csr->data, k);

                auto it = std::find(block_cols.begin(), block_cols.end(), bj);
                if (it == block_cols.end()) {
                    block_cols.push_back(bj);
                }
            }
        }

        std::sort(block_cols.begin(), block_cols.end());

        for (int64_t bj : block_cols) {
            std::vector<double> block(bs2, 0.0);
            for (int32_t r = 0; r < block_size; r++) {
                int64_t i = bi * block_size + r;
                int64_t start = (int64_t)hala_array_get_f64(csr->indptr, i);
                int64_t end = (int64_t)hala_array_get_f64(csr->indptr, i + 1);

                for (int64_t k = start; k < end; k++) {
                    int64_t j = (int64_t)hala_array_get_f64(csr->indices, k);
                    if (j / block_size == bj) {
                        int32_t c = j % block_size;
                        double val = hala_array_get_f64(csr->data, k);
                        block[r * block_size + c] = val;
                    }
                }
            }
            for (double v : block) block_data[bi].push_back(v);
            block_indices[bi].push_back(bj);
        }
    }

    std::vector<int64_t> bsr_indptr(nblockrows + 1);
    bsr_indptr[0] = 0;
    for (int64_t bi = 0; bi < nblockrows; bi++) {
        bsr_indptr[bi + 1] = bsr_indptr[bi] + block_indices[bi].size();
    }

    int64_t total_blocks = bsr_indptr[nblockrows];
    std::vector<double> bsr_data_flat;
    std::vector<int64_t> bsr_indices_flat;

    for (int64_t bi = 0; bi < nblockrows; bi++) {
        bsr_data_flat.insert(bsr_data_flat.end(), block_data[bi].begin(), block_data[bi].end());
        bsr_indices_flat.insert(bsr_indices_flat.end(), block_indices[bi].begin(), block_indices[bi].end());
    }

    int64_t shape_data[] = { (int64_t)bsr_data_flat.size() };
    int64_t shape_indices[] = { (int64_t)bsr_indices_flat.size() };
    int64_t shape_indptr[] = { nblockrows + 1 };

    hala_array_t* data = hala_array_from_data(bsr_data_flat.data(), 1, shape_data, HALA_F64);
    hala_array_t* indices = hala_array_from_data(bsr_indices_flat.data(), 1, shape_indices, HALA_F64);
    hala_array_t* indptr = hala_array_from_data(bsr_indptr.data(), 1, shape_indptr, HALA_F64);

    hala_sparse_bsr_t* bsr = hala_sparse_bsr(data, indices, indptr, csr->nrows, csr->ncols, block_size);
    hala_array_decref(data);
    hala_array_decref(indices);
    hala_array_decref(indptr);
    return bsr;
}

/* ── CSR to ELL ─────────────────────────────────────────────────── */
hala_sparse_ell_t* hala_csr_to_ell(const hala_sparse_t* csr) {
    if (!csr) return NULL;

    int64_t nrows = csr->nrows, ncols = csr->ncols;
    int32_t max_nnz = 0;

    for (int64_t i = 0; i < nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(csr->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(csr->indptr, i + 1);
        int32_t row_nnz = (int32_t)(end - start);
        if (row_nnz > max_nnz) max_nnz = row_nnz;
    }

    std::vector<double> ell_data(nrows * max_nnz, 0.0);
    std::vector<int64_t> ell_indices(nrows * max_nnz, -1);

    for (int64_t i = 0; i < nrows; i++) {
        int64_t start = (int64_t)hala_array_get_f64(csr->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(csr->indptr, i + 1);
        int32_t col = 0;
        for (int64_t k = start; k < end; k++, col++) {
            ell_data[i + col * nrows] = hala_array_get_f64(csr->data, k);
            ell_indices[i + col * nrows] = (int64_t)hala_array_get_f64(csr->indices, k);
        }
    }

    int64_t shape[] = { nrows * max_nnz };
    hala_array_t* data = hala_array_from_data(ell_data.data(), 1, shape, HALA_F64);
    hala_array_t* indices = hala_array_from_data(ell_indices.data(), 1, shape, HALA_F64);

    hala_sparse_ell_t* ell = hala_sparse_ell(data, indices, nrows, ncols, max_nnz);
    hala_array_decref(data);
    hala_array_decref(indices);
    return ell;
}

} /* extern "C" */
