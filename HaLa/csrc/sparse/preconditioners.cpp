/**
 * preconditioners.cpp - Preconditioners for iterative solvers
 */
#define HALA_BUILDING
#include "hala_sparse.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ── Jacobi Preconditioner ──────────────────────────────────────── */
hala_sparse_precond_t* hala_sparse_precond_jacobi(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;
    std::vector<double> diag(n, 1.0);

    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            if (i == j) {
                double val = hala_array_get_f64(A->data, k);
                diag[i] = (fabs(val) > 1e-14) ? (1.0 / val) : 1.0;
                break;
            }
        }
    }

    hala_sparse_precond_t* pc = (hala_sparse_precond_t*)hala_calloc(1, sizeof(hala_sparse_precond_t));
    if (!pc) return NULL;

    int64_t shape[] = { n };
    pc->type = HALA_PRECOND_JACOBI;
    pc->diag = hala_array_from_data(diag.data(), 1, shape, HALA_F64);
    pc->n = n;

    return pc;
}

/* ── SSOR Preconditioner ────────────────────────────────────────── */
hala_sparse_precond_t* hala_sparse_precond_ssor(const hala_sparse_t* A, double omega) {
    if (!A || A->nrows != A->ncols || omega <= 0.0 || omega >= 2.0) return NULL;

    int64_t n = A->nrows;

    // Extract D, L, U
    std::vector<double> D(n), L_data, U_data;
    std::vector<int64_t> L_indices, L_indptr(n + 1), U_indices, U_indptr(n + 1);

    L_indptr[0] = 0;
    U_indptr[0] = 0;

    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);

        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            double val = hala_array_get_f64(A->data, k);

            if (i == j) {
                D[i] = val;
            } else if (j < i) {
                L_data.push_back(val);
                L_indices.push_back(j);
            } else {
                U_data.push_back(val);
                U_indices.push_back(j);
            }
        }
        L_indptr[i + 1] = L_data.size();
        U_indptr[i + 1] = U_data.size();
    }

    hala_sparse_precond_t* pc = (hala_sparse_precond_t*)hala_calloc(1, sizeof(hala_sparse_precond_t));
    if (!pc) return NULL;

    int64_t shape_diag[] = { n };
    int64_t shape_L[] = { (int64_t)L_data.size() };
    int64_t shape_U[] = { (int64_t)U_data.size() };
    int64_t shape_ptr[] = { n + 1 };

    pc->type = HALA_PRECOND_SSOR;
    pc->diag = hala_array_from_data(D.data(), 1, shape_diag, HALA_F64);
    pc->L_data = hala_array_from_data(L_data.data(), 1, shape_L, HALA_F64);
    pc->L_indices = hala_array_from_data(L_indices.data(), 1, shape_L, HALA_F64);
    pc->L_indptr = hala_array_from_data(L_indptr.data(), 1, shape_ptr, HALA_F64);
    pc->U_data = hala_array_from_data(U_data.data(), 1, shape_U, HALA_F64);
    pc->U_indices = hala_array_from_data(U_indices.data(), 1, shape_U, HALA_F64);
    pc->U_indptr = hala_array_from_data(U_indptr.data(), 1, shape_ptr, HALA_F64);
    pc->omega = omega;
    pc->n = n;

    return pc;
}

/* ── ILU(0) Preconditioner ──────────────────────────────────────── */
hala_sparse_precond_t* hala_sparse_precond_ilu0(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;

    // Copy A to working matrix
    std::vector<std::vector<std::pair<int64_t, double>>> rows(n);
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            double val = hala_array_get_f64(A->data, k);
            rows[i].push_back({j, val});
        }
        std::sort(rows[i].begin(), rows[i].end());
    }

    // ILU(0) factorization
    for (int64_t i = 0; i < n; i++) {
        // Find diagonal
        double diag = 0.0;
        int diag_pos = -1;
        for (size_t p = 0; p < rows[i].size(); p++) {
            if (rows[i][p].first == i) {
                diag = rows[i][p].second;
                diag_pos = p;
                break;
            }
        }

        if (fabs(diag) < 1e-14) continue;

        // Update rows below
        for (size_t p = 0; p < rows[i].size(); p++) {
            int64_t j = rows[i][p].first;
            if (j <= i) continue;

            // Find a[j][i]
            double aji = 0.0;
            int aji_pos = -1;
            for (size_t q = 0; q < rows[j].size(); q++) {
                if (rows[j][q].first == i) {
                    aji = rows[j][q].second;
                    aji_pos = q;
                    break;
                }
            }

            if (aji_pos == -1) continue;

            double factor = aji / diag;
            rows[j][aji_pos].second = factor;

            // Update row j
            for (size_t q = 0; q < rows[i].size(); q++) {
                int64_t k = rows[i][q].first;
                if (k <= i) continue;

                double aik = rows[i][q].second;

                // Find a[j][k]
                for (size_t r = 0; r < rows[j].size(); r++) {
                    if (rows[j][r].first == k) {
                        rows[j][r].second -= factor * aik;
                        break;
                    }
                }
            }
        }
    }

    // Extract L and U
    std::vector<double> L_data, U_data;
    std::vector<int64_t> L_indices, L_indptr(n + 1), U_indices, U_indptr(n + 1);

    L_indptr[0] = 0;
    U_indptr[0] = 0;

    for (int64_t i = 0; i < n; i++) {
        for (const auto& [j, val] : rows[i]) {
            if (j < i) {
                L_data.push_back(val);
                L_indices.push_back(j);
            } else if (j == i) {
                L_data.push_back(1.0);
                L_indices.push_back(j);
                U_data.push_back(val);
                U_indices.push_back(j);
            } else {
                U_data.push_back(val);
                U_indices.push_back(j);
            }
        }
        L_indptr[i + 1] = L_data.size();
        U_indptr[i + 1] = U_data.size();
    }

    hala_sparse_precond_t* pc = (hala_sparse_precond_t*)hala_calloc(1, sizeof(hala_sparse_precond_t));
    if (!pc) return NULL;

    int64_t shape_L[] = { (int64_t)L_data.size() };
    int64_t shape_U[] = { (int64_t)U_data.size() };
    int64_t shape_ptr[] = { n + 1 };

    pc->type = HALA_PRECOND_ILU;
    pc->L_data = hala_array_from_data(L_data.data(), 1, shape_L, HALA_F64);
    pc->L_indices = hala_array_from_data(L_indices.data(), 1, shape_L, HALA_F64);
    pc->L_indptr = hala_array_from_data(L_indptr.data(), 1, shape_ptr, HALA_F64);
    pc->U_data = hala_array_from_data(U_data.data(), 1, shape_U, HALA_F64);
    pc->U_indices = hala_array_from_data(U_indices.data(), 1, shape_U, HALA_F64);
    pc->U_indptr = hala_array_from_data(U_indptr.data(), 1, shape_ptr, HALA_F64);
    pc->n = n;

    return pc;
}

/* ── ICC(0) Preconditioner (Incomplete Cholesky) ────────────────── */
hala_sparse_precond_t* hala_sparse_precond_icc0(const hala_sparse_t* A) {
    if (!A || A->nrows != A->ncols) return NULL;

    int64_t n = A->nrows;

    // Copy lower triangle to working matrix
    std::vector<std::vector<std::pair<int64_t, double>>> rows(n);
    for (int64_t i = 0; i < n; i++) {
        int64_t start = (int64_t)hala_array_get_f64(A->indptr, i);
        int64_t end = (int64_t)hala_array_get_f64(A->indptr, i + 1);
        for (int64_t k = start; k < end; k++) {
            int64_t j = (int64_t)hala_array_get_f64(A->indices, k);
            if (j <= i) {
                double val = hala_array_get_f64(A->data, k);
                rows[i].push_back({j, val});
            }
        }
        std::sort(rows[i].begin(), rows[i].end());
    }

    // ICC(0) factorization
    for (int64_t j = 0; j < n; j++) {
        // Find diagonal
        double djj = 0.0;
        int diag_pos = -1;
        for (size_t p = 0; p < rows[j].size(); p++) {
            if (rows[j][p].first == j) {
                djj = rows[j][p].second;
                diag_pos = p;
                break;
            }
        }

        if (djj <= 0.0) return NULL; // Not positive definite

        djj = sqrt(djj);
        rows[j][diag_pos].second = djj;

        // Update column j below diagonal
        for (size_t p = 0; p < rows[j].size(); p++) {
            if (rows[j][p].first < j) {
                rows[j][p].second /= djj;
            }
        }

        // Update rows below
        for (int64_t i = j + 1; i < n; i++) {
            // Find a[i][j]
            double aij = 0.0;
            bool found = false;
            for (size_t p = 0; p < rows[i].size(); p++) {
                if (rows[i][p].first == j) {
                    aij = rows[i][p].second;
                    rows[i][p].second /= djj;
                    found = true;
                    break;
                }
            }

            if (!found) continue;

            // Update a[i][i] and elements in row i
            for (size_t p = 0; p < rows[i].size(); p++) {
                int64_t k = rows[i][p].first;
                if (k < j) {
                    // Find a[j][k]
                    for (size_t q = 0; q < rows[j].size(); q++) {
                        if (rows[j][q].first == k) {
                            rows[i][p].second -= aij * rows[j][q].second / djj;
                            break;
                        }
                    }
                } else if (k == i) {
                    rows[i][p].second -= aij * aij / djj;
                }
            }
        }
    }

    // Extract L
    std::vector<double> L_data;
    std::vector<int64_t> L_indices, L_indptr(n + 1);
    L_indptr[0] = 0;

    for (int64_t i = 0; i < n; i++) {
        for (const auto& [j, val] : rows[i]) {
            L_data.push_back(val);
            L_indices.push_back(j);
        }
        L_indptr[i + 1] = L_data.size();
    }

    hala_sparse_precond_t* pc = (hala_sparse_precond_t*)hala_calloc(1, sizeof(hala_sparse_precond_t));
    if (!pc) return NULL;

    int64_t shape_L[] = { (int64_t)L_data.size() };
    int64_t shape_ptr[] = { n + 1 };

    pc->type = HALA_PRECOND_ICC;
    pc->L_data = hala_array_from_data(L_data.data(), 1, shape_L, HALA_F64);
    pc->L_indices = hala_array_from_data(L_indices.data(), 1, shape_L, HALA_F64);
    pc->L_indptr = hala_array_from_data(L_indptr.data(), 1, shape_ptr, HALA_F64);
    pc->n = n;

    return pc;
}

/* ── Apply Preconditioner ───────────────────────────────────────── */
hala_array_t* hala_sparse_precond_apply(const hala_sparse_precond_t* pc, const hala_array_t* r) {
    if (!pc || !r || r->size != pc->n) return NULL;

    int64_t n = pc->n;
    std::vector<double> z(n);

    if (pc->type == HALA_PRECOND_JACOBI) {
        for (int64_t i = 0; i < n; i++) {
            z[i] = hala_array_get_f64(pc->diag, i) * hala_array_get_f64(r, i);
        }
    } else if (pc->type == HALA_PRECOND_ILU || pc->type == HALA_PRECOND_ICC) {
        std::vector<double> y(n);

        // Forward solve: L * y = r
        for (int64_t i = 0; i < n; i++) {
            double sum = 0.0;
            int64_t start = (int64_t)hala_array_get_f64(pc->L_indptr, i);
            int64_t end = (int64_t)hala_array_get_f64(pc->L_indptr, i + 1);

            double diag = 1.0;
            for (int64_t k = start; k < end; k++) {
                int64_t j = (int64_t)hala_array_get_f64(pc->L_indices, k);
                if (j == i) {
                    diag = hala_array_get_f64(pc->L_data, k);
                } else {
                    sum += hala_array_get_f64(pc->L_data, k) * y[j];
                }
            }
            y[i] = (hala_array_get_f64(r, i) - sum) / diag;
        }

        if (pc->type == HALA_PRECOND_ILU) {
            // Backward solve: U * z = y
            for (int64_t i = n - 1; i >= 0; i--) {
                double sum = 0.0;
                int64_t start = (int64_t)hala_array_get_f64(pc->U_indptr, i);
                int64_t end = (int64_t)hala_array_get_f64(pc->U_indptr, i + 1);

                double diag = 1.0;
                for (int64_t k = start; k < end; k++) {
                    int64_t j = (int64_t)hala_array_get_f64(pc->U_indices, k);
                    if (j == i) {
                        diag = hala_array_get_f64(pc->U_data, k);
                    } else if (j > i) {
                        sum += hala_array_get_f64(pc->U_data, k) * z[j];
                    }
                }
                z[i] = (y[i] - sum) / diag;
            }
        } else {
            // Backward solve: L^T * z = y
            for (int64_t i = n - 1; i >= 0; i--) {
                z[i] = y[i];
                int64_t start = (int64_t)hala_array_get_f64(pc->L_indptr, i);
                int64_t end = (int64_t)hala_array_get_f64(pc->L_indptr, i + 1);

                double diag = 1.0;
                for (int64_t k = start; k < end; k++) {
                    int64_t j = (int64_t)hala_array_get_f64(pc->L_indices, k);
                    if (j == i) diag = hala_array_get_f64(pc->L_data, k);
                }

                for (int64_t j = i + 1; j < n; j++) {
                    int64_t start_j = (int64_t)hala_array_get_f64(pc->L_indptr, j);
                    int64_t end_j = (int64_t)hala_array_get_f64(pc->L_indptr, j + 1);
                    for (int64_t k = start_j; k < end_j; k++) {
                        int64_t col = (int64_t)hala_array_get_f64(pc->L_indices, k);
                        if (col == i) {
                            z[i] -= hala_array_get_f64(pc->L_data, k) * z[j];
                        }
                    }
                }
                z[i] /= diag;
            }
        }
    }

    int64_t shape[] = { n };
    return hala_array_from_data(z.data(), 1, shape, HALA_F64);
}

void hala_sparse_precond_free(hala_sparse_precond_t* pc) {
    if (!pc) return;
    if (pc->diag) hala_array_decref(pc->diag);
    if (pc->L_data) hala_array_decref(pc->L_data);
    if (pc->L_indices) hala_array_decref(pc->L_indices);
    if (pc->L_indptr) hala_array_decref(pc->L_indptr);
    if (pc->U_data) hala_array_decref(pc->U_data);
    if (pc->U_indices) hala_array_decref(pc->U_indices);
    if (pc->U_indptr) hala_array_decref(pc->U_indptr);
    hala_free(pc);
}

} /* extern "C" */
