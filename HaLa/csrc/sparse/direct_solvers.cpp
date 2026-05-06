/**
 * direct_solvers.cpp - Sparse direct solvers (LU, Cholesky)
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ── Symbolic Analysis ──────────────────────────────────────────── */
typedef struct {
    std::vector<int64_t>* parent;
    std::vector<int64_t>* post;
    std::vector<int64_t>* colcount;
} symbolic_analysis_t;

static symbolic_analysis_t* symbolic_analyze(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;
    symbolic_analysis_t* sa = new symbolic_analysis_t;
    sa->parent = new std::vector<int64_t>(n, -1);
    sa->post = new std::vector<int64_t>(n);
    sa->colcount = new std::vector<int64_t>(n, 0);

    // Simplified elimination tree construction
    for (int64_t j = 0; j < n; j++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, j);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, j + 1);

        for (int64_t p = start; p < end; p++) {
            int64_t i = (int64_t)hala_array_get_f64(A->indices, p);
            if (i > j) {
                if ((*sa->parent)[i] == -1) {
                    (*sa->parent)[i] = j;
                }
            }
        }
    }

    // Post-order traversal
    std::vector<bool> visited(n, false);
    int64_t k = 0;
    for (int64_t i = 0; i < n; i++) {
        if (!visited[i]) {
            std::vector<int64_t> stack;
            stack.push_back(i);
            while (!stack.empty()) {
                int64_t node = stack.back();
                if (visited[node]) {
                    stack.pop_back();
                    (*sa->post)[k++] = node;
                } else {
                    visited[node] = true;
                    int64_t child = (*sa->parent)[node];
                    if (child != -1 && !visited[child]) {
                        stack.push_back(child);
                    }
                }
            }
        }
    }

    return sa;
}

static void symbolic_free(symbolic_analysis_t* sa) {
    if (!sa) return;
    delete sa->parent;
    delete sa->post;
    delete sa->colcount;
    delete sa;
}

/* ── Sparse LU Factorization ────────────────────────────────────── */
hala_sparse_lu_t* hala_sparse_lu(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;
    symbolic_analysis_t* sa = symbolic_analyze(A);
    if (!sa) return NULL;

    // Simplified LU: convert to dense for factorization
    std::vector<double> dense(n * n, 0.0);
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            dense[i * n + j] = hala_array_get_f64(A->data, k);
        }
    }

    // LU decomposition with partial pivoting
    std::vector<int64_t> perm(n);
    for (int64_t i = 0; i < n; i++) perm[i] = i;

    for (int64_t k = 0; k < n - 1; k++) {
        // Find pivot
        int64_t pivot = k;
        double max_val = fabs(dense[perm[k] * n + k]);
        for (int64_t i = k + 1; i < n; i++) {
            double val = fabs(dense[perm[i] * n + k]);
            if (val > max_val) {
                max_val = val;
                pivot = i;
            }
        }

        if (max_val < 1e-14) {
            symbolic_free(sa);
            return NULL; // Singular matrix
        }

        // Swap rows
        if (pivot != k) {
            std::swap(perm[k], perm[pivot]);
        }

        // Eliminate
        for (int64_t i = k + 1; i < n; i++) {
            double factor = dense[perm[i] * n + k] / dense[perm[k] * n + k];
            dense[perm[i] * n + k] = factor;
            for (int64_t j = k + 1; j < n; j++) {
                dense[perm[i] * n + j] -= factor * dense[perm[k] * n + j];
            }
        }
    }

    // Extract L and U as sparse
    std::vector<double> L_data, U_data;
    std::vector<int64_t> L_indices, U_indices, L_indptr(n + 1), U_indptr(n + 1);

    L_indptr[0] = 0;
    U_indptr[0] = 0;

    for (int64_t i = 0; i < n; i++) {
        // L part
        for (int64_t j = 0; j < i; j++) {
            double val = dense[perm[i] * n + j];
            if (fabs(val) > 1e-14) {
                L_data.push_back(val);
                L_indices.push_back(j);
            }
        }
        L_data.push_back(1.0); // Diagonal
        L_indices.push_back(i);
        L_indptr[i + 1] = L_data.size();

        // U part
        for (int64_t j = i; j < n; j++) {
            double val = dense[perm[i] * n + j];
            if (fabs(val) > 1e-14) {
                U_data.push_back(val);
                U_indices.push_back(j);
            }
        }
        U_indptr[i + 1] = U_data.size();
    }

    hala_sparse_lu_t* lu = (hala_sparse_lu_t*)hala_calloc(1, sizeof(hala_sparse_lu_t));
    if (!lu) {
        symbolic_free(sa);
        return NULL;
    }

    int64_t shape_L[] = { (int64_t)L_data.size() };
    int64_t shape_U[] = { (int64_t)U_data.size() };
    int64_t shape_ptr[] = { n + 1 };
    int64_t shape_perm[] = { n };

    lu->L_data = hala_array_from_data(L_data.data(), 1, shape_L, HALA_F64);
    lu->L_indices = hala_array_from_data(L_indices.data(), 1, shape_L, HALA_F64);
    lu->L_indptr = hala_array_from_data(L_indptr.data(), 1, shape_ptr, HALA_F64);

    lu->U_data = hala_array_from_data(U_data.data(), 1, shape_U, HALA_F64);
    lu->U_indices = hala_array_from_data(U_indices.data(), 1, shape_U, HALA_F64);
    lu->U_indptr = hala_array_from_data(U_indptr.data(), 1, shape_ptr, HALA_F64);

    lu->perm = hala_array_from_data(perm.data(), 1, shape_perm, HALA_F64);
    lu->n = n;

    symbolic_free(sa);
    return lu;
}

void hala_sparse_lu_free(hala_sparse_lu_t* lu) {
    if (!lu) return;
    if (lu->L_data) hala_array_decref(lu->L_data);
    if (lu->L_indices) hala_array_decref(lu->L_indices);
    if (lu->L_indptr) hala_array_decref(lu->L_indptr);
    if (lu->U_data) hala_array_decref(lu->U_data);
    if (lu->U_indices) hala_array_decref(lu->U_indices);
    if (lu->U_indptr) hala_array_decref(lu->U_indptr);
    if (lu->perm) hala_array_decref(lu->perm);
    hala_free(lu);
}

/* ── Sparse Cholesky Factorization ─────────────────────────────── */
hala_sparse_cholesky_t* hala_sparse_cholesky(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;

    // Convert to dense for Cholesky
    std::vector<double> dense(n * n, 0.0);
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            dense[i * n + j] = hala_array_get_f64(A->data, k);
        }
    }

    // Cholesky decomposition: A = L * L^T
    for (int64_t j = 0; j < n; j++) {
        double sum = 0.0;
        for (int64_t k = 0; k < j; k++) {
            sum += dense[j * n + k] * dense[j * n + k];
        }
        double diag = dense[j * n + j] - sum;
        if (diag <= 0.0) return NULL; // Not positive definite

        dense[j * n + j] = sqrt(diag);

        for (int64_t i = j + 1; i < n; i++) {
            sum = 0.0;
            for (int64_t k = 0; k < j; k++) {
                sum += dense[i * n + k] * dense[j * n + k];
            }
            dense[i * n + j] = (dense[i * n + j] - sum) / dense[j * n + j];
        }
    }

    // Extract L as sparse
    std::vector<double> L_data;
    std::vector<int64_t> L_indices, L_indptr(n + 1);
    L_indptr[0] = 0;

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j <= i; j++) {
            double val = dense[i * n + j];
            if (fabs(val) > 1e-14) {
                L_data.push_back(val);
                L_indices.push_back(j);
            }
        }
        L_indptr[i + 1] = L_data.size();
    }

    hala_sparse_cholesky_t* chol = (hala_sparse_cholesky_t*)hala_calloc(1, sizeof(hala_sparse_cholesky_t));
    if (!chol) return NULL;

    int64_t shape_data[] = { (int64_t)L_data.size() };
    int64_t shape_ptr[] = { n + 1 };

    chol->L_data = hala_array_from_data(L_data.data(), 1, shape_data, HALA_F64);
    chol->L_indices = hala_array_from_data(L_indices.data(), 1, shape_data, HALA_F64);
    chol->L_indptr = hala_array_from_data(L_indptr.data(), 1, shape_ptr, HALA_F64);
    chol->n = n;

    return chol;
}

void hala_sparse_cholesky_free(hala_sparse_cholesky_t* chol) {
    if (!chol) return;
    if (chol->L_data) hala_array_decref(chol->L_data);
    if (chol->L_indices) hala_array_decref(chol->L_indices);
    if (chol->L_indptr) hala_array_decref(chol->L_indptr);
    hala_free(chol);
}

/* ── Solve with LU ──────────────────────────────────────────────── */
hala_array_t* hala_sparse_lu_solve(const hala_sparse_lu_t* lu, const hala_array_t* b) {
    if (!lu || !b || b->size != lu->n) return NULL;

    int64_t n = lu->n;
    std::vector<double> x(n), y(n);

    // Permute b
    for (int64_t i = 0; i < n; i++) {
        int64_t pi = (int64_t)hala_array_get_f64(lu->perm, i);
        y[i] = hala_array_get_f64(b, pi);
    }

    // Forward substitution: L * y = Pb
    for (int64_t i = 0; i < n; i++) {
        double sum = 0.0;
        int64_t start = (int64_t)hala_array_get_f64(lu->L_indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(lu->L_indptr, i + 1);
        for (int64_t k = start; k < end - 1; k++) {
            int64_t j = (int64_t)hala_array_get_f64(lu->L_indices, k);
            sum += hala_array_get_f64(lu->L_data, k) * y[j];
        }
        y[i] -= sum;
    }

    // Backward substitution: U * x = y
    for (int64_t i = n - 1; i >= 0; i--) {
        double sum = 0.0;
        int64_t start = (int64_t)hala_array_get_f64(lu->U_indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(lu->U_indptr, i + 1);

        double diag = 0.0;
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(lu->U_indices, k);
            if (j == i) {
                diag = hala_array_get_f64(lu->U_data, k);
            } else if (j > i) {
                sum += hala_array_get_f64(lu->U_data, k) * x[j];
            }
        }
        x[i] = (y[i] - sum) / diag;
    }

    int64_t shape[] = { n };
    return hala_array_from_data(x.data(), 1, shape, HALA_F64);
}

/* ── Solve with Cholesky ────────────────────────────────────────── */
hala_array_t* hala_sparse_cholesky_solve(const hala_sparse_cholesky_t* chol, const hala_array_t* b) {
    if (!chol || !b || b->size != chol->n) return NULL;

    int64_t n = chol->n;
    std::vector<double> x(n), y(n);

    // Forward substitution: L * y = b
    for (int64_t i = 0; i < n; i++) {
        double sum = 0.0;
        int64_t start = (int64_t)hala_array_get_f64(chol->L_indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(chol->L_indptr, i + 1);

        double diag = 0.0;
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(chol->L_indices, k);
            if (j == i) {
                diag = hala_array_get_f64(chol->L_data, k);
            } else {
                sum += hala_array_get_f64(chol->L_data, k) * y[j];
            }
        }
        y[i] = (hala_array_get_f64(b, i) - sum) / diag;
    }

    // Backward substitution: L^T * x = y
    for (int64_t i = n - 1; i >= 0; i--) {
        x[i] = y[i];
        int64_t start = (int64_t)hala_array_get_f64(chol->L_indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(chol->L_indptr, i + 1);

        double diag = 0.0;
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(chol->L_indices, k);
            if (j == i) {
                diag = hala_array_get_f64(chol->L_data, k);
            }
        }

        for (int64_t j = i + 1; j < n; j++) {
            int64_t start_j = (int64_t)hala_array_get_f64(chol->L_indptr, j);
            int64_t end_j = (int64_t)hala_array_get_f64(chol->L_indptr, j + 1);
            for (int64_t k = start_j; k < end_j; k++) {
                int64_t col = (int64_t)hala_array_get_f64(chol->L_indices, k);
                if (col == i) {
                    x[i] -= hala_array_get_f64(chol->L_data, k) * x[j];
                }
            }
        }
        x[i] /= diag;
    }

    int64_t shape[] = { n };
    return hala_array_from_data(x.data(), 1, shape, HALA_F64);
}

} /* extern "C" */
