/**
 * formats_extended.cpp - Extended sparse matrix formats (BSR, ELL, HYB)
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ── BSR (Block Sparse Row) Format ──────────────────────────────── */
hala_sparse_bsr_t* hala_sparse_bsr(const hala_array_t* data, const hala_array_t* indices,
                                    const hala_array_t* indptr, int64_t nrows, int64_t ncols,
                                    int32_t block_size) {
    if (!data || !indices || !indptr || block_size <= 0) return NULL;
    if (nrows < 0 || ncols < 0) return NULL;
    if (nrows % block_size != 0 || ncols % block_size != 0) return NULL;

    hala_sparse_bsr_t* bsr = (hala_sparse_bsr_t*)hala_calloc(1, sizeof(hala_sparse_bsr_t));
    if (!bsr) return NULL;

    bsr->data = hala_array_copy(data);
    bsr->indices = hala_array_copy(indices);
    bsr->indptr = hala_array_copy(indptr);
    if (!bsr->data || !bsr->indices || !bsr->indptr) {
        if (bsr->data) hala_array_decref(bsr->data);
        if (bsr->indices) hala_array_decref(bsr->indices);
        if (bsr->indptr) hala_array_decref(bsr->indptr);
        hala_free(bsr);
        return NULL;
    }

    bsr->nrows = nrows;
    bsr->ncols = ncols;
    bsr->block_size = block_size;
    bsr->nblockrows = nrows / block_size;
    bsr->nblockcols = ncols / block_size;
    bsr->nnz = data->size;
    bsr->dtype = data->dtype;
    bsr->refcount = 1;
    return bsr;
}

void hala_sparse_bsr_free(hala_sparse_bsr_t* bsr) {
    if (!bsr) return;
    if (HALA_ATOMIC_DEC(&bsr->refcount) > 0) return;
    if (bsr->data) hala_array_decref(bsr->data);
    if (bsr->indices) hala_array_decref(bsr->indices);
    if (bsr->indptr) hala_array_decref(bsr->indptr);
    hala_free(bsr);
}

/* ── ELL (ELLPACK) Format ───────────────────────────────────────── */
hala_sparse_ell_t* hala_sparse_ell(const hala_array_t* data, const hala_array_t* indices,
                                    int64_t nrows, int64_t ncols, int32_t max_nnz_per_row) {
    if (!data || !indices || max_nnz_per_row <= 0) return NULL;
    if (nrows < 0 || ncols < 0) return NULL;
    if (data->size != nrows * max_nnz_per_row) return NULL;
    if (indices->size != nrows * max_nnz_per_row) return NULL;

    hala_sparse_ell_t* ell = (hala_sparse_ell_t*)hala_calloc(1, sizeof(hala_sparse_ell_t));
    if (!ell) return NULL;

    ell->data = hala_array_copy(data);
    ell->indices = hala_array_copy(indices);
    if (!ell->data || !ell->indices) {
        if (ell->data) hala_array_decref(ell->data);
        if (ell->indices) hala_array_decref(ell->indices);
        hala_free(ell);
        return NULL;
    }

    ell->nrows = nrows;
    ell->ncols = ncols;
    ell->max_nnz_per_row = max_nnz_per_row;
    ell->dtype = data->dtype;
    ell->refcount = 1;
    return ell;
}

void hala_sparse_ell_free(hala_sparse_ell_t* ell) {
    if (!ell) return;
    if (HALA_ATOMIC_DEC(&ell->refcount) > 0) return;
    if (ell->data) hala_array_decref(ell->data);
    if (ell->indices) hala_array_decref(ell->indices);
    hala_free(ell);
}

/* ── HYB (Hybrid ELL+COO) Format ────────────────────────────────── */
hala_sparse_hyb_t* hala_sparse_hyb(const hala_sparse_ell_t* ell, const hala_coo_t* coo) {
    if (!ell && !coo) return NULL;

    hala_sparse_hyb_t* hyb = (hala_sparse_hyb_t*)hala_calloc(1, sizeof(hala_sparse_hyb_t));
    if (!hyb) return NULL;

    if (ell) {
        hyb->ell_data = hala_array_copy(ell->data);
        hyb->ell_indices = hala_array_copy(ell->indices);
        hyb->max_nnz_per_row = ell->max_nnz_per_row;
    }

    if (coo) {
        hyb->coo_data = hala_array_copy(coo->data);
        hyb->coo_row = hala_array_copy(coo->row);
        hyb->coo_col = hala_array_copy(coo->col);
        hyb->coo_nnz = coo->nnz;
    }

    hyb->nrows = ell ? ell->nrows : coo->nrows;
    hyb->ncols = ell ? ell->ncols : coo->ncols;
    hyb->dtype = ell ? ell->dtype : coo->dtype;
    hyb->refcount = 1;
    return hyb;
}

void hala_sparse_hyb_free(hala_sparse_hyb_t* hyb) {
    if (!hyb) return;
    if (HALA_ATOMIC_DEC(&hyb->refcount) > 0) return;
    if (hyb->ell_data) hala_array_decref(hyb->ell_data);
    if (hyb->ell_indices) hala_array_decref(hyb->ell_indices);
    if (hyb->coo_data) hala_array_decref(hyb->coo_data);
    if (hyb->coo_row) hala_array_decref(hyb->coo_row);
    if (hyb->coo_col) hala_array_decref(hyb->coo_col);
    hala_free(hyb);
}

} /* extern "C" */
