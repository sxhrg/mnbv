/**
 * hala_linalg_sparse.c - HaLa C core: Sparse linear algebra routines
 *
 * Pure C11, self-contained (no external dependency).
 * Sparse formats: CSR, CSC, COO conversions.
 * Sparse direct solvers: LU, Cholesky, triangular solve.
 * Iterative solvers: CG, GMRES, BiCGSTAB, CGS, MINRES.
 * Preconditioners: Jacobi, SSOR, ILU(0), IC(0).
 * Sparse eigenvalue: power iteration, inverse iteration, Lanczos, Arnoldi.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_array.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  Internal vector helpers                                            */
/* ================================================================== */

static double vec_dot(const double *a, const double *b, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += a[i] * b[i];
    return s;
}

static double vec_norm(const double *x, int n)
{
    return sqrt(vec_dot(x, x, n));
}

static void vec_copy(const double *src, double *dst, int n)
{
    memcpy(dst, src, (size_t)n * sizeof(double));
}

static void vec_zero(double *x, int n)
{
    memset(x, 0, (size_t)n * sizeof(double));
}

static void vec_scale(double *x, double alpha, int n)
{
    for (int i = 0; i < n; ++i) x[i] *= alpha;
}

static void vec_axpy(double alpha, const double *x, double *y, int n)
{
    for (int i = 0; i < n; ++i) y[i] += alpha * x[i];
}

static void vec_sub(const double *a, const double *b, double *c, int n)
{
    for (int i = 0; i < n; ++i) c[i] = a[i] - b[i];
}

/* ================================================================== */
/*  Part 1: CSR/CSC sparse matrix-vector multiply                      */
/* ================================================================== */

int hala_csr_matvec(const int *row_ptr, const int *col_idx,
                    const double *vals, int nrows, int ncols,
                    const double *x, double *y)
{
    if (!row_ptr || !col_idx || !vals || !x || !y) return -1;
    if (nrows <= 0 || ncols <= 0) return -1;
    for (int i = 0; i < nrows; ++i) {
        double sum = 0.0;
        for (int j = row_ptr[i]; j < row_ptr[i + 1]; ++j)
            sum += vals[j] * x[col_idx[j]];
        y[i] = sum;
    }
    return 0;
}

int hala_csr_rmatvec(const int *row_ptr, const int *col_idx,
                     const double *vals, int nrows, int ncols,
                     const double *x, double *y)
{
    if (!row_ptr || !col_idx || !vals || !x || !y) return -1;
    if (nrows <= 0 || ncols <= 0) return -1;
    vec_zero(y, ncols);
    for (int i = 0; i < nrows; ++i)
        for (int j = row_ptr[i]; j < row_ptr[i + 1]; ++j)
            y[col_idx[j]] += vals[j] * x[i];
    return 0;
}

int hala_csc_matvec(const int *col_ptr, const int *row_idx,
                    const double *vals, int nrows, int ncols,
                    const double *x, double *y)
{
    if (!col_ptr || !row_idx || !vals || !x || !y) return -1;
    if (nrows <= 0 || ncols <= 0) return -1;
    vec_zero(y, nrows);
    for (int j = 0; j < ncols; ++j) {
        double xj = x[j];
        for (int k = col_ptr[j]; k < col_ptr[j + 1]; ++k)
            y[row_idx[k]] += vals[k] * xj;
    }
    return 0;
}

/* ================================================================== */
/*  Part 2: Sparse format conversions                                  */
/* ================================================================== */

int hala_coo_to_csr_convert(const int *coo_row, const int *coo_col,
                            const double *coo_val, int nnz,
                            int nrows, int ncols,
                            int *row_ptr, int *col_idx, double *vals)
{
    if (!coo_row || !coo_col || !coo_val || !row_ptr || !col_idx || !vals)
        return -1;
    if (nnz < 0 || nrows <= 0 || ncols <= 0) return -1;

    memset(row_ptr, 0, (size_t)(nrows + 1) * sizeof(int));
    for (int k = 0; k < nnz; ++k) row_ptr[coo_row[k] + 1]++;
    for (int i = 0; i < nrows; ++i) row_ptr[i + 1] += row_ptr[i];

    int *cnt = (int *)calloc((size_t)nrows, sizeof(int));
    if (!cnt) return -1;
    for (int k = 0; k < nnz; ++k) {
        int r = coo_row[k], d = row_ptr[r] + cnt[r];
        col_idx[d] = coo_col[k]; vals[d] = coo_val[k]; cnt[r]++;
    }
    free(cnt);

    for (int i = 0; i < nrows; ++i) {
        int s = row_ptr[i], e = row_ptr[i + 1];
        for (int j = s + 1; j < e; ++j) {
            int kc = col_idx[j]; double kv = vals[j]; int l = j - 1;
            while (l >= s && col_idx[l] > kc) {
                col_idx[l+1] = col_idx[l]; vals[l+1] = vals[l]; l--;
            }
            col_idx[l+1] = kc; vals[l+1] = kv;
        }
    }
    return 0;
}

int hala_csr_to_csc(const int *row_ptr, const int *col_idx,
                    const double *vals, int nrows, int ncols, int nnz,
                    int *col_ptr, int *row_idx, double *csc_vals)
{
    if (!row_ptr || !col_idx || !vals || !col_ptr || !row_idx || !csc_vals)
        return -1;
    memset(col_ptr, 0, (size_t)(ncols + 1) * sizeof(int));
    for (int k = 0; k < nnz; ++k) col_ptr[col_idx[k] + 1]++;
    for (int j = 0; j < ncols; ++j) col_ptr[j + 1] += col_ptr[j];

    int *cnt = (int *)calloc((size_t)ncols, sizeof(int));
    if (!cnt) return -1;
    for (int i = 0; i < nrows; ++i)
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int c = col_idx[k], d = col_ptr[c] + cnt[c];
            row_idx[d] = i; csc_vals[d] = vals[k]; cnt[c]++;
        }
    free(cnt);
    return 0;
}

int hala_dense_to_csr_convert(const double *A, int nrows, int ncols,
                              double tol, int *row_ptr, int *col_idx,
                              double *vals)
{
    if (!A || !row_ptr || !col_idx || !vals) return -1;
    int nnz = 0; row_ptr[0] = 0;
    for (int i = 0; i < nrows; ++i) {
        for (int j = 0; j < ncols; ++j) {
            double v = A[i * ncols + j];
            if (fabs(v) > tol) { col_idx[nnz] = j; vals[nnz] = v; nnz++; }
        }
        row_ptr[i + 1] = nnz;
    }
    return nnz;
}

int hala_csr_to_dense(const int *row_ptr, const int *col_idx,
                      const double *vals, int nrows, int ncols, double *A)
{
    if (!row_ptr || !col_idx || !vals || !A) return -1;
    memset(A, 0, (size_t)nrows * ncols * sizeof(double));
    for (int i = 0; i < nrows; ++i)
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            A[i * ncols + col_idx[k]] = vals[k];
    return 0;
}

/* ================================================================== */
/*  Part 3: Sparse triangular solve                                    */
/* ================================================================== */

int hala_csr_lower_solve(const int *row_ptr, const int *col_idx,
                         const double *vals, int n,
                         const double *b, double *x)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;
    for (int i = 0; i < n; ++i) {
        double sum = b[i], diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            if (j < i) sum -= vals[k] * x[j];
            else if (j == i) diag = vals[k];
        }
        if (fabs(diag) < 1e-15) return -1;
        x[i] = sum / diag;
    }
    return 0;
}

int hala_csr_upper_solve(const int *row_ptr, const int *col_idx,
                         const double *vals, int n,
                         const double *b, double *x)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;
    for (int i = n - 1; i >= 0; --i) {
        double sum = b[i], diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            if (j > i) sum -= vals[k] * x[j];
            else if (j == i) diag = vals[k];
        }
        if (fabs(diag) < 1e-15) return -1;
        x[i] = sum / diag;
    }
    return 0;
}

/* ================================================================== */
/*  Part 4: Sparse LU factorization (dense pivot, for moderate n)      */
/* ================================================================== */

int hala_sparse_lu(const int *row_ptr, const int *col_idx,
                   const double *vals, int n,
                   double *L, double *U, int *piv)
{
    if (!row_ptr || !col_idx || !vals || !L || !U || !piv || n <= 0)
        return -1;
    size_t nn = (size_t)n * n;

    memset(U, 0, nn * sizeof(double));
    for (int i = 0; i < n; ++i)
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            U[i * n + col_idx[k]] = vals[k];

    memset(L, 0, nn * sizeof(double));
    for (int i = 0; i < n; ++i) { L[i * n + i] = 1.0; piv[i] = i; }

    for (int k = 0; k < n; ++k) {
        double mx = fabs(U[k * n + k]); int mi = k;
        for (int i = k + 1; i < n; ++i) {
            double v = fabs(U[i * n + k]);
            if (v > mx) { mx = v; mi = i; }
        }
        if (mx < 1e-15) return -1;
        if (mi != k) {
            for (int j = 0; j < n; ++j) {
                double t = U[k*n+j]; U[k*n+j] = U[mi*n+j]; U[mi*n+j] = t;
            }
            for (int j = 0; j < k; ++j) {
                double t = L[k*n+j]; L[k*n+j] = L[mi*n+j]; L[mi*n+j] = t;
            }
            int t = piv[k]; piv[k] = piv[mi]; piv[mi] = t;
        }
        for (int i = k + 1; i < n; ++i) {
            double f = U[i*n+k] / U[k*n+k];
            L[i*n+k] = f;
            for (int j = k; j < n; ++j) U[i*n+j] -= f * U[k*n+j];
        }
    }
    return 0;
}

/* ================================================================== */
/*  Part 5: Sparse Cholesky (A = L L^T)                                */
/* ================================================================== */

int hala_sparse_cholesky(const int *row_ptr, const int *col_idx,
                         const double *vals, int n, double *L)
{
    if (!row_ptr || !col_idx || !vals || !L || n <= 0) return -1;

    double *A = (double *)malloc((size_t)n * n * sizeof(double));
    if (!A) return -1;
    memset(A, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; ++i)
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            A[i * n + col_idx[k]] = vals[k];

    memset(L, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j <= i; ++j) {
            double s = 0.0;
            for (int k = 0; k < j; ++k) s += L[i*n+k] * L[j*n+k];
            if (i == j) {
                double d = A[i*n+i] - s;
                if (d <= 0.0) { free(A); return -1; }
                L[i*n+j] = sqrt(d);
            } else {
                L[i*n+j] = (A[i*n+j] - s) / L[j*n+j];
            }
        }
    }
    free(A);
    return 0;
}

/* ================================================================== */
/*  Part 6: ILU(0) preconditioner                                      */
/* ================================================================== */

static int find_diag_indices(const int *row_ptr, const int *col_idx,
                             int n, int *diag_idx)
{
    for (int i = 0; i < n; ++i) {
        diag_idx[i] = -1;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            if (col_idx[k] == i) { diag_idx[i] = k; break; }
        if (diag_idx[i] < 0) return -1;
    }
    return 0;
}

int hala_ilu0(const int *row_ptr, const int *col_idx,
              const double *vals, int n, double *ilu_vals)
{
    if (!row_ptr || !col_idx || !vals || !ilu_vals || n <= 0) return -1;
    memcpy(ilu_vals, vals, (size_t)row_ptr[n] * sizeof(double));

    int *diag_idx = (int *)malloc((size_t)n * sizeof(int));
    if (!diag_idx) return -1;
    if (find_diag_indices(row_ptr, col_idx, n, diag_idx) < 0) {
        free(diag_idx); return -1;
    }

    for (int i = 1; i < n; ++i) {
        for (int kp = row_ptr[i]; kp < row_ptr[i + 1]; ++kp) {
            int k = col_idx[kp];
            if (k >= i) break;
            double dk = ilu_vals[diag_idx[k]];
            if (fabs(dk) < 1e-15) { free(diag_idx); return -1; }
            double f = ilu_vals[kp] / dk;
            ilu_vals[kp] = f;
            for (int jp = diag_idx[k] + 1; jp < row_ptr[k + 1]; ++jp) {
                int j = col_idx[jp];
                for (int ip = row_ptr[i]; ip < row_ptr[i + 1]; ++ip)
                    if (col_idx[ip] == j) { ilu_vals[ip] -= f * ilu_vals[jp]; break; }
            }
        }
    }
    free(diag_idx);
    return 0;
}

int hala_ilu0_solve(const int *row_ptr, const int *col_idx,
                    const double *ilu_vals, int n,
                    const double *r, double *z)
{
    if (!row_ptr || !col_idx || !ilu_vals || !r || !z || n <= 0) return -1;
    double *y = (double *)malloc((size_t)n * sizeof(double));
    if (!y) return -1;

    for (int i = 0; i < n; ++i) {
        double s = r[i];
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            if (col_idx[k] < i) s -= ilu_vals[k] * y[col_idx[k]];
        y[i] = s;
    }
    for (int i = n - 1; i >= 0; --i) {
        double s = y[i], diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            if (j == i) diag = ilu_vals[k];
            else if (j > i) s -= ilu_vals[k] * z[j];
        }
        if (fabs(diag) < 1e-15) { free(y); return -1; }
        z[i] = s / diag;
    }
    free(y);
    return 0;
}

/* ================================================================== */
/*  Part 7: IC(0) preconditioner                                       */
/* ================================================================== */

int hala_ic0(const int *row_ptr, const int *col_idx,
             const double *vals, int n, double *ic_vals)
{
    if (!row_ptr || !col_idx || !vals || !ic_vals || n <= 0) return -1;
    memcpy(ic_vals, vals, (size_t)row_ptr[n] * sizeof(double));

    int *diag_idx = (int *)malloc((size_t)n * sizeof(int));
    if (!diag_idx) return -1;
    if (find_diag_indices(row_ptr, col_idx, n, diag_idx) < 0) {
        free(diag_idx); return -1;
    }

    for (int i = 0; i < n; ++i) {
        for (int kp = row_ptr[i]; kp < diag_idx[i]; ++kp) {
            int k = col_idx[kp];
            double dk = ic_vals[diag_idx[k]];
            if (dk <= 0.0) { free(diag_idx); return -1; }
            ic_vals[kp] /= dk;
            double lik = ic_vals[kp];
            for (int jp = kp + 1; jp < row_ptr[i + 1]; ++jp) {
                int j = col_idx[jp];
                for (int mp = row_ptr[k]; mp < row_ptr[k + 1]; ++mp)
                    if (col_idx[mp] == j) { ic_vals[jp] -= lik * ic_vals[mp]; break; }
            }
        }
        double dv = ic_vals[diag_idx[i]];
        if (dv <= 0.0) { free(diag_idx); return -1; }
        ic_vals[diag_idx[i]] = sqrt(dv);
    }
    free(diag_idx);
    return 0;
}

int hala_ic0_solve(const int *row_ptr, const int *col_idx,
                   const double *ic_vals, int n,
                   const double *r, double *z)
{
    if (!row_ptr || !col_idx || !ic_vals || !r || !z || n <= 0) return -1;
    double *y = (double *)malloc((size_t)n * sizeof(double));
    if (!y) return -1;

    for (int i = 0; i < n; ++i) {
        double s = r[i], diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            if (j < i) s -= ic_vals[k] * y[j];
            else if (j == i) diag = ic_vals[k];
        }
        if (fabs(diag) < 1e-15) { free(y); return -1; }
        y[i] = s / diag;
    }
    for (int i = n - 1; i >= 0; --i) {
        double s = y[i], diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            if (col_idx[k] == i) diag = ic_vals[k];
        for (int ii = i + 1; ii < n; ++ii)
            for (int k = row_ptr[ii]; k < row_ptr[ii + 1]; ++k) {
                if (col_idx[k] == i) { s -= ic_vals[k] * z[ii]; break; }
                if (col_idx[k] > i) break;
            }
        if (fabs(diag) < 1e-15) { free(y); return -1; }
        z[i] = s / diag;
    }
    free(y);
    return 0;
}

/* ================================================================== */
/*  Part 8: Jacobi and SSOR preconditioners                            */
/* ================================================================== */

int hala_jacobi_precond(const int *row_ptr, const int *col_idx,
                        const double *vals, int n,
                        const double *r, double *z)
{
    if (!row_ptr || !col_idx || !vals || !r || !z || n <= 0) return -1;
    for (int i = 0; i < n; ++i) {
        double diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            if (col_idx[k] == i) { diag = vals[k]; break; }
        if (fabs(diag) < 1e-15) return -1;
        z[i] = r[i] / diag;
    }
    return 0;
}

int hala_ssor_precond(const int *row_ptr, const int *col_idx,
                      const double *vals, int n, double omega,
                      const double *r, double *z)
{
    if (!row_ptr || !col_idx || !vals || !r || !z || n <= 0) return -1;
    if (omega <= 0.0 || omega >= 2.0) return -1;

    double *y = (double *)malloc((size_t)n * sizeof(double));
    if (!y) return -1;

    for (int i = 0; i < n; ++i) {
        double s = omega * r[i], diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            if (j < i) s -= omega * vals[k] * y[j];
            else if (j == i) diag = vals[k];
        }
        if (fabs(diag) < 1e-15) { free(y); return -1; }
        y[i] = s / diag;
    }
    for (int i = n - 1; i >= 0; --i) {
        double diag = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            if (col_idx[k] == i) { diag = vals[k]; break; }
        double s = diag * y[i];
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            if (j > i) s -= omega * vals[k] * z[j];
        }
        if (fabs(diag) < 1e-15) { free(y); return -1; }
        z[i] = s / diag;
    }
    free(y);
    return 0;
}

/* ================================================================== */
/*  Part 9: Conjugate Gradient (CG) solver                             */
/* ================================================================== */

int hala_cg_solve(const int *row_ptr, const int *col_idx,
                  const double *vals, int n,
                  const double *b, double *x,
                  double tol, int maxiter, int *iters_out)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;

    double *r  = (double *)malloc(4 * (size_t)n * sizeof(double));
    if (!r) return -1;
    double *p = r + n, *Ap = p + n, *tmp = Ap + n;

    hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, tmp);
    vec_sub(b, tmp, r, n);
    vec_copy(r, p, n);

    double rr = vec_dot(r, r, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < 1e-15) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; ++iter) {
        if (sqrt(rr) / bnorm < tol) break;
        hala_csr_matvec(row_ptr, col_idx, vals, n, n, p, Ap);
        double pAp = vec_dot(p, Ap, n);
        if (fabs(pAp) < 1e-30) break;
        double alpha = rr / pAp;
        vec_axpy(alpha, p, x, n);
        vec_axpy(-alpha, Ap, r, n);
        double rr_new = vec_dot(r, r, n);
        double beta = rr_new / rr;
        for (int i = 0; i < n; ++i) p[i] = r[i] + beta * p[i];
        rr = rr_new;
    }

    if (iters_out) *iters_out = iter;
    free(r);
    return (sqrt(rr) / bnorm < tol) ? 0 : 1;
}

/* ================================================================== */
/*  Part 10: Preconditioned CG (PCG)                                   */
/* ================================================================== */

int hala_pcg_solve(const int *row_ptr, const int *col_idx,
                   const double *vals, int n,
                   const double *b, double *x,
                   int (*precond)(const int*, const int*, const double*, int,
                                  const double*, double*),
                   const double *precond_data,
                   double tol, int maxiter, int *iters_out)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;

    double *r  = (double *)malloc(5 * (size_t)n * sizeof(double));
    if (!r) return -1;
    double *z = r + n, *p = z + n, *Ap = p + n, *tmp = Ap + n;

    hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, tmp);
    vec_sub(b, tmp, r, n);

    const double *pd = precond_data ? precond_data : vals;
    if (precond) precond(row_ptr, col_idx, pd, n, r, z);
    else vec_copy(r, z, n);

    vec_copy(z, p, n);
    double rz = vec_dot(r, z, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < 1e-15) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; ++iter) {
        if (vec_norm(r, n) / bnorm < tol) break;
        hala_csr_matvec(row_ptr, col_idx, vals, n, n, p, Ap);
        double pAp = vec_dot(p, Ap, n);
        if (fabs(pAp) < 1e-30) break;
        double alpha = rz / pAp;
        vec_axpy(alpha, p, x, n);
        vec_axpy(-alpha, Ap, r, n);
        if (precond) precond(row_ptr, col_idx, pd, n, r, z);
        else vec_copy(r, z, n);
        double rz_new = vec_dot(r, z, n);
        double beta = rz_new / rz;
        for (int i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
        rz = rz_new;
    }

    if (iters_out) *iters_out = iter;
    free(r);
    return (vec_norm(r, n) / bnorm < tol) ? 0 : 1;
}

/* ================================================================== */
/*  Part 11: BiCGSTAB solver                                           */
/* ================================================================== */

int hala_bicgstab_solve(const int *row_ptr, const int *col_idx,
                        const double *vals, int n,
                        const double *b, double *x,
                        double tol, int maxiter, int *iters_out)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;

    double *r  = (double *)malloc(7 * (size_t)n * sizeof(double));
    if (!r) return -1;
    double *r0 = r + n, *p = r0 + n, *v = p + n;
    double *s = v + n, *t = s + n, *tmp = t + n;

    hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, tmp);
    vec_sub(b, tmp, r, n);
    vec_copy(r, r0, n);
    vec_copy(r, p, n);

    double rho = vec_dot(r0, r, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < 1e-15) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; ++iter) {
        if (vec_norm(r, n) / bnorm < tol) break;

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, p, v);
        double r0v = vec_dot(r0, v, n);
        if (fabs(r0v) < 1e-30) break;
        double alpha = rho / r0v;

        for (int i = 0; i < n; ++i) s[i] = r[i] - alpha * v[i];
        if (vec_norm(s, n) / bnorm < tol) {
            vec_axpy(alpha, p, x, n);
            vec_copy(s, r, n);
            iter++; break;
        }

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, s, t);
        double tt = vec_dot(t, t, n);
        double omega = (fabs(tt) > 1e-30) ? vec_dot(t, s, n) / tt : 0.0;

        vec_axpy(alpha, p, x, n);
        vec_axpy(omega, s, x, n);
        for (int i = 0; i < n; ++i) r[i] = s[i] - omega * t[i];

        double rho_new = vec_dot(r0, r, n);
        if (fabs(rho) < 1e-30 || fabs(omega) < 1e-30) break;
        double beta = (rho_new / rho) * (alpha / omega);
        for (int i = 0; i < n; ++i)
            p[i] = r[i] + beta * (p[i] - omega * v[i]);
        rho = rho_new;
    }

    if (iters_out) *iters_out = iter;
    free(r);
    return (vec_norm(r, n) / bnorm < tol) ? 0 : 1;
}

/* ================================================================== */
/*  Part 12: CGS solver                                                */
/* ================================================================== */

int hala_cgs_solve(const int *row_ptr, const int *col_idx,
                   const double *vals, int n,
                   const double *b, double *x,
                   double tol, int maxiter, int *iters_out)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;

    double *r  = (double *)malloc(7 * (size_t)n * sizeof(double));
    if (!r) return -1;
    double *r0 = r + n, *p = r0 + n, *u = p + n;
    double *q = u + n, *v = q + n, *tmp = v + n;

    hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, tmp);
    vec_sub(b, tmp, r, n);
    vec_copy(r, r0, n);
    vec_copy(r, p, n);
    vec_copy(r, u, n);

    double rho = vec_dot(r0, r, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < 1e-15) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; ++iter) {
        if (vec_norm(r, n) / bnorm < tol) break;

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, p, v);
        double sigma = vec_dot(r0, v, n);
        if (fabs(sigma) < 1e-30) break;
        double alpha = rho / sigma;

        for (int i = 0; i < n; ++i) q[i] = u[i] - alpha * v[i];
        for (int i = 0; i < n; ++i) tmp[i] = u[i] + q[i];
        vec_axpy(alpha, tmp, x, n);

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, tmp, v);
        vec_axpy(-alpha, v, r, n);

        double rho_new = vec_dot(r0, r, n);
        if (fabs(rho) < 1e-30) break;
        double beta = rho_new / rho;

        for (int i = 0; i < n; ++i) u[i] = r[i] + beta * q[i];
        for (int i = 0; i < n; ++i) p[i] = u[i] + beta * (q[i] + beta * p[i]);
        rho = rho_new;
    }

    if (iters_out) *iters_out = iter;
    free(r);
    return (vec_norm(r, n) / bnorm < tol) ? 0 : 1;
}

/* ================================================================== */
/*  Part 13: GMRES(m) solver                                           */
/* ================================================================== */

int hala_gmres_solve(const int *row_ptr, const int *col_idx,
                     const double *vals, int n,
                     const double *b, double *x,
                     int restart, double tol, int maxiter,
                     int *iters_out)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;
    if (restart <= 0) restart = 30;
    int m = restart;

    double bnorm = vec_norm(b, n);
    if (bnorm < 1e-15) bnorm = 1.0;

    double **V = (double **)malloc((size_t)(m + 1) * sizeof(double *));
    if (!V) return -1;
    for (int i = 0; i <= m; ++i) {
        V[i] = (double *)malloc((size_t)n * sizeof(double));
        if (!V[i]) {
            for (int j = 0; j < i; ++j) free(V[j]);
            free(V); return -1;
        }
    }

    double *H = (double *)calloc((size_t)(m + 1) * m, sizeof(double));
    double *cs = (double *)malloc((size_t)m * sizeof(double));
    double *sn = (double *)malloc((size_t)m * sizeof(double));
    double *g  = (double *)malloc((size_t)(m + 1) * sizeof(double));
    double *yv = (double *)malloc((size_t)m * sizeof(double));
    double *tmp = (double *)malloc((size_t)n * sizeof(double));

    if (!H || !cs || !sn || !g || !yv || !tmp) {
        for (int i = 0; i <= m; ++i) free(V[i]);
        free(V); free(H); free(cs); free(sn); free(g); free(yv); free(tmp);
        return -1;
    }

    int total_iter = 0, converged = 0;

    for (int cycle = 0; cycle < maxiter; ++cycle) {
        hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, tmp);
        vec_sub(b, tmp, V[0], n);
        double beta = vec_norm(V[0], n);
        if (beta / bnorm < tol) { converged = 1; break; }
        vec_scale(V[0], 1.0 / beta, n);

        memset(g, 0, (size_t)(m + 1) * sizeof(double));
        g[0] = beta;
        memset(H, 0, (size_t)(m + 1) * m * sizeof(double));

        int j;
        for (j = 0; j < m && total_iter < maxiter; ++j, ++total_iter) {
            hala_csr_matvec(row_ptr, col_idx, vals, n, n, V[j], V[j + 1]);
            for (int i = 0; i <= j; ++i) {
                H[i * m + j] = vec_dot(V[i], V[j + 1], n);
                vec_axpy(-H[i * m + j], V[i], V[j + 1], n);
            }
            H[(j + 1) * m + j] = vec_norm(V[j + 1], n);
            if (fabs(H[(j + 1) * m + j]) > 1e-15)
                vec_scale(V[j + 1], 1.0 / H[(j + 1) * m + j], n);

            for (int i = 0; i < j; ++i) {
                double h1 = H[i*m+j], h2 = H[(i+1)*m+j];
                H[i*m+j]     = cs[i]*h1 + sn[i]*h2;
                H[(i+1)*m+j] = -sn[i]*h1 + cs[i]*h2;
            }

            double h1 = H[j*m+j], h2 = H[(j+1)*m+j];
            double rr = sqrt(h1*h1 + h2*h2);
            if (rr < 1e-30) break;
            cs[j] = h1/rr; sn[j] = h2/rr;
            H[j*m+j] = rr; H[(j+1)*m+j] = 0.0;
            double g1 = g[j];
            g[j] = cs[j]*g1; g[j+1] = -sn[j]*g1;

            if (fabs(g[j+1]) / bnorm < tol) { j++; total_iter++; converged = 1; break; }
        }

        for (int i = j - 1; i >= 0; --i) {
            yv[i] = g[i];
            for (int k = i + 1; k < j; ++k) yv[i] -= H[i*m+k] * yv[k];
            if (fabs(H[i*m+i]) < 1e-30) break;
            yv[i] /= H[i*m+i];
        }
        for (int i = 0; i < j; ++i) vec_axpy(yv[i], V[i], x, n);
        if (converged) break;
    }

    if (iters_out) *iters_out = total_iter;
    for (int i = 0; i <= m; ++i) free(V[i]);
    free(V); free(H); free(cs); free(sn); free(g); free(yv); free(tmp);
    return converged ? 0 : 1;
}

/* ================================================================== */
/*  Part 14: MINRES solver (symmetric indefinite)                      */
/* ================================================================== */

int hala_minres_solve(const int *row_ptr, const int *col_idx,
                      const double *vals, int n,
                      const double *b, double *x,
                      double tol, int maxiter, int *iters_out)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1;

    double *work = (double *)malloc(6 * (size_t)n * sizeof(double));
    if (!work) return -1;
    double *v_prev = work, *v_cur = v_prev + n, *v_next = v_cur + n;
    double *w_prev = v_next + n, *w_cur = w_prev + n, *Av = w_cur + n;

    hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, Av);
    vec_sub(b, Av, v_cur, n);
    double beta1 = vec_norm(v_cur, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < 1e-15) bnorm = 1.0;

    if (beta1 / bnorm < tol) {
        if (iters_out) *iters_out = 0;
        free(work); return 0;
    }

    vec_scale(v_cur, 1.0 / beta1, n);
    vec_zero(v_prev, n);
    vec_zero(w_prev, n);
    vec_zero(w_cur, n);

    double beta = beta1, c_old = 1.0, c_cur = 1.0;
    double s_old = 0.0, s_cur = 0.0, eta = beta1;

    int iter;
    for (iter = 0; iter < maxiter; ++iter) {
        if (fabs(eta) / bnorm < tol) break;

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, v_cur, Av);
        double alpha = vec_dot(v_cur, Av, n);

        for (int i = 0; i < n; ++i)
            v_next[i] = Av[i] - alpha * v_cur[i] - beta * v_prev[i];
        double beta_next = vec_norm(v_next, n);
        if (beta_next > 1e-15) vec_scale(v_next, 1.0 / beta_next, n);

        double delta = c_cur * alpha - c_old * s_cur * beta;
        double gamma_prev = s_cur * alpha + c_old * c_cur * beta;

        double rr = sqrt(delta * delta + beta_next * beta_next);
        if (rr < 1e-30) break;
        double c_new = delta / rr;
        double s_new = beta_next / rr;

        double *w_new = v_prev;
        for (int i = 0; i < n; ++i)
            w_new[i] = (v_cur[i] - gamma_prev * w_cur[i] - s_old * beta * w_prev[i]) / rr;

        vec_axpy(c_new * eta, w_new, x, n);
        eta = -s_new * eta;

        double *tp = v_prev; v_prev = v_cur; v_cur = v_next; v_next = tp;
        tp = w_prev; w_prev = w_cur; w_cur = w_new;
        c_old = c_cur; c_cur = c_new;
        s_old = s_cur; s_cur = s_new;
        beta = beta_next;
    }

    if (iters_out) *iters_out = iter;
    free(work);
    return (fabs(eta) / bnorm < tol) ? 0 : 1;
}

/* ================================================================== */
/*  Part 15: Power iteration (dominant eigenvalue)                     */
/* ================================================================== */

int hala_sparse_power_iter(const int *row_ptr, const int *col_idx,
                           const double *vals, int n,
                           double *eigvec, double *eigval,
                           double tol, int maxiter)
{
    if (!row_ptr || !col_idx || !vals || !eigvec || !eigval || n <= 0)
        return -1;

    double *Ax = (double *)malloc((size_t)n * sizeof(double));
    if (!Ax) return -1;

    /* Initialize eigvec to [1,1,...,1]/sqrt(n) if zero */
    double nrm = vec_norm(eigvec, n);
    if (nrm < 1e-15) {
        for (int i = 0; i < n; ++i) eigvec[i] = 1.0;
        nrm = sqrt((double)n);
    }
    vec_scale(eigvec, 1.0 / nrm, n);

    double lambda = 0.0;
    for (int iter = 0; iter < maxiter; ++iter) {
        hala_csr_matvec(row_ptr, col_idx, vals, n, n, eigvec, Ax);
        double lambda_new = vec_dot(eigvec, Ax, n);
        nrm = vec_norm(Ax, n);
        if (nrm < 1e-15) { free(Ax); return -1; }
        vec_scale(Ax, 1.0 / nrm, n);
        vec_copy(Ax, eigvec, n);

        if (fabs(lambda_new - lambda) < tol * fabs(lambda_new) + 1e-15) {
            *eigval = lambda_new;
            free(Ax); return 0;
        }
        lambda = lambda_new;
    }

    *eigval = lambda;
    free(Ax);
    return 1;
}

/* ================================================================== */
/*  Part 16: Inverse iteration (eigenvalue near shift sigma)           */
/* ================================================================== */

int hala_sparse_inverse_iter(const int *row_ptr, const int *col_idx,
                             const double *vals, int n,
                             double sigma, double *eigvec, double *eigval,
                             double tol, int maxiter)
{
    if (!row_ptr || !col_idx || !vals || !eigvec || !eigval || n <= 0)
        return -1;

    /* Build (A - sigma*I) in dense form and LU factorize */
    double *A_shift = (double *)malloc((size_t)n * n * sizeof(double));
    double *L = (double *)malloc((size_t)n * n * sizeof(double));
    double *U = (double *)malloc((size_t)n * n * sizeof(double));
    int *piv = (int *)malloc((size_t)n * sizeof(int));
    double *y = (double *)malloc((size_t)n * sizeof(double));
    double *pb = (double *)malloc((size_t)n * sizeof(double));

    if (!A_shift || !L || !U || !piv || !y || !pb) {
        free(A_shift); free(L); free(U); free(piv); free(y); free(pb);
        return -1;
    }

    memset(A_shift, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; ++i) {
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            A_shift[i * n + col_idx[k]] = vals[k];
        A_shift[i * n + i] -= sigma;
    }

    /* Dense LU */
    memcpy(U, A_shift, (size_t)n * n * sizeof(double));
    memset(L, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; ++i) { L[i*n+i] = 1.0; piv[i] = i; }

    for (int k = 0; k < n; ++k) {
        double mx = fabs(U[k*n+k]); int mi = k;
        for (int i = k+1; i < n; ++i) {
            double v = fabs(U[i*n+k]);
            if (v > mx) { mx = v; mi = i; }
        }
        if (mx < 1e-15) { /* singular */
            free(A_shift); free(L); free(U); free(piv); free(y); free(pb);
            return -1;
        }
        if (mi != k) {
            for (int j = 0; j < n; ++j) {
                double t = U[k*n+j]; U[k*n+j] = U[mi*n+j]; U[mi*n+j] = t;
            }
            for (int j = 0; j < k; ++j) {
                double t = L[k*n+j]; L[k*n+j] = L[mi*n+j]; L[mi*n+j] = t;
            }
            int t = piv[k]; piv[k] = piv[mi]; piv[mi] = t;
        }
        for (int i = k+1; i < n; ++i) {
            double f = U[i*n+k] / U[k*n+k];
            L[i*n+k] = f;
            for (int j = k; j < n; ++j) U[i*n+j] -= f * U[k*n+j];
        }
    }

    /* Initialize eigvec */
    double nrm = vec_norm(eigvec, n);
    if (nrm < 1e-15) {
        for (int i = 0; i < n; ++i) eigvec[i] = 1.0;
        nrm = sqrt((double)n);
    }
    vec_scale(eigvec, 1.0 / nrm, n);

    double lambda = sigma;
    for (int iter = 0; iter < maxiter; ++iter) {
        /* Solve (A - sigma*I) y = eigvec via LU */
        for (int i = 0; i < n; ++i) pb[i] = eigvec[piv[i]];
        /* Forward: L z = Pb */
        for (int i = 0; i < n; ++i) {
            double s = pb[i];
            for (int j = 0; j < i; ++j) s -= L[i*n+j] * pb[j];
            pb[i] = s;
        }
        /* Backward: U y = z */
        for (int i = n-1; i >= 0; --i) {
            double s = pb[i];
            for (int j = i+1; j < n; ++j) s -= U[i*n+j] * y[j];
            y[i] = s / U[i*n+i];
        }

        nrm = vec_norm(y, n);
        if (nrm < 1e-15) break;
        vec_scale(y, 1.0 / nrm, n);

        /* Rayleigh quotient */
        double *Ax = pb; /* reuse buffer */
        hala_csr_matvec(row_ptr, col_idx, vals, n, n, y, Ax);
        double lambda_new = vec_dot(y, Ax, n);

        vec_copy(y, eigvec, n);

        if (fabs(lambda_new - lambda) < tol * fabs(lambda_new) + 1e-15) {
            *eigval = lambda_new;
            free(A_shift); free(L); free(U); free(piv); free(y); free(pb);
            return 0;
        }
        lambda = lambda_new;
    }

    *eigval = lambda;
    free(A_shift); free(L); free(U); free(piv); free(y); free(pb);
    return 1;
}

/* ================================================================== */
/*  Part 17: Lanczos algorithm (symmetric, k extreme eigenvalues)      */
/* ================================================================== */

/**
 * Lanczos tridiagonalization for symmetric CSR matrix.
 * Computes k Lanczos steps producing tridiagonal T (alpha, beta arrays).
 * alpha[0..k-1]: diagonal, beta[0..k-2]: sub/super-diagonal.
 * V: n x k matrix (column-major) of Lanczos vectors.
 * Returns 0 on success.
 */
int hala_lanczos(const int *row_ptr, const int *col_idx,
                 const double *vals, int n, int k,
                 double *alpha_arr, double *beta_arr,
                 double *V)
{
    if (!row_ptr || !col_idx || !vals || !alpha_arr || !beta_arr || !V)
        return -1;
    if (n <= 0 || k <= 0 || k > n) return -1;

    double *w = (double *)malloc((size_t)n * sizeof(double));
    if (!w) return -1;

    /* Initialize v0 = 0, v1 = random unit vector */
    double *v_cur = V; /* first column */
    double nrm = vec_norm(v_cur, n);
    if (nrm < 1e-15) {
        for (int i = 0; i < n; ++i) v_cur[i] = 1.0;
        nrm = sqrt((double)n);
    }
    vec_scale(v_cur, 1.0 / nrm, n);

    double beta_prev = 0.0;

    for (int j = 0; j < k; ++j) {
        double *vj = V + (size_t)j * n;

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, vj, w);
        alpha_arr[j] = vec_dot(vj, w, n);

        /* w = w - alpha*vj - beta*v_{j-1} */
        vec_axpy(-alpha_arr[j], vj, w, n);
        if (j > 0)
            vec_axpy(-beta_prev, V + (size_t)(j - 1) * n, w, n);

        double beta_j = vec_norm(w, n);

        if (j < k - 1) {
            beta_arr[j] = beta_j;
            if (beta_j < 1e-15) {
                /* Invariant subspace found, fill remaining with zeros */
                for (int jj = j + 1; jj < k; ++jj) {
                    alpha_arr[jj] = 0.0;
                    if (jj < k - 1) beta_arr[jj] = 0.0;
                    vec_zero(V + (size_t)jj * n, n);
                }
                free(w); return 0;
            }
            double *vn = V + (size_t)(j + 1) * n;
            for (int i = 0; i < n; ++i) vn[i] = w[i] / beta_j;

            /* Re-orthogonalize (full) */
            for (int jj = 0; jj <= j; ++jj) {
                double *vk = V + (size_t)jj * n;
                double dot = vec_dot(vk, vn, n);
                vec_axpy(-dot, vk, vn, n);
            }
            nrm = vec_norm(vn, n);
            if (nrm > 1e-15) vec_scale(vn, 1.0 / nrm, n);
        }
        beta_prev = beta_j;
    }

    free(w);
    return 0;
}

/**
 * Compute eigenvalues of symmetric tridiagonal matrix T using QR iteration.
 * alpha[k]: diagonal, beta[k-1]: off-diagonal.
 * eigenvalues[k]: output eigenvalues (sorted ascending).
 */
static int tridiag_qr_eigen(double *alpha_arr, double *beta_arr,
                             int k, double *eigenvalues, int maxiter)
{
    /* Copy to working arrays */
    double *d = (double *)malloc((size_t)k * sizeof(double));
    double *e = (double *)malloc((size_t)k * sizeof(double));
    if (!d || !e) { free(d); free(e); return -1; }

    for (int i = 0; i < k; ++i) d[i] = alpha_arr[i];
    for (int i = 0; i < k - 1; ++i) e[i] = beta_arr[i];
    e[k - 1] = 0.0;

    /* Implicit QR with Wilkinson shift */
    for (int l = 0; l < k; ) {
        /* Find small off-diagonal */
        int m = l;
        for (; m < k - 1; ++m) {
            double dd = fabs(d[m]) + fabs(d[m + 1]);
            if (fabs(e[m]) < 1e-14 * dd) { e[m] = 0.0; break; }
        }
        if (m == l) { l++; continue; }

        int iters = 0;
        while (iters++ < maxiter) {
            /* Wilkinson shift */
            double dd = (d[m - 1] - d[m]) * 0.5;
            double mu;
            if (fabs(dd) < 1e-30)
                mu = d[m] - fabs(e[m - 1]);
            else {
                double sign_dd = (dd >= 0) ? 1.0 : -1.0;
                mu = d[m] - e[m - 1] * e[m - 1] / (dd + sign_dd * sqrt(dd * dd + e[m - 1] * e[m - 1]));
            }

            double x = d[l] - mu;
            double z = e[l];

            for (int i = l; i < m; ++i) {
                double r = sqrt(x * x + z * z);
                double c = (r > 1e-30) ? x / r : 1.0;
                double s = (r > 1e-30) ? z / r : 0.0;

                double w_val = c * x + s * z;
                (void)w_val;

                if (i > l) e[i - 1] = r;

                double d1 = d[i], d2 = d[i + 1], e1 = e[i];
                d[i]     = c*c*d1 + 2*c*s*e1 + s*s*d2;
                d[i + 1] = s*s*d1 - 2*c*s*e1 + c*c*d2;
                e[i]     = c*s*(d2 - d1) + (c*c - s*s)*e1;

                if (i + 1 < m) {
                    x = e[i];
                    z = s * e[i + 1];
                    e[i + 1] *= c;
                } else {
                    x = e[i]; z = 0.0;
                }
            }

            /* Check convergence */
            int done = 1;
            for (int i = l; i < m; ++i) {
                double dd2 = fabs(d[i]) + fabs(d[i + 1]);
                if (fabs(e[i]) > 1e-14 * dd2) { done = 0; break; }
            }
            if (done) break;
        }
        l = 0; /* restart scan */
    }

    /* Sort eigenvalues */
    for (int i = 0; i < k; ++i) eigenvalues[i] = d[i];
    for (int i = 0; i < k - 1; ++i)
        for (int j = i + 1; j < k; ++j)
            if (eigenvalues[j] < eigenvalues[i]) {
                double t = eigenvalues[i];
                eigenvalues[i] = eigenvalues[j];
                eigenvalues[j] = t;
            }

    free(d); free(e);
    return 0;
}

/**
 * Compute k extreme eigenvalues of symmetric sparse matrix via Lanczos.
 */
int hala_lanczos_eigen(const int *row_ptr, const int *col_idx,
                       const double *vals, int n, int k,
                       double *eigenvalues, double *V)
{
    if (!row_ptr || !col_idx || !vals || !eigenvalues || n <= 0 || k <= 0)
        return -1;
    if (k > n) k = n;

    int m = k < n ? 2 * k : k; /* use more Lanczos steps for accuracy */
    if (m > n) m = n;

    double *alpha_arr = (double *)malloc((size_t)m * sizeof(double));
    double *beta_arr = (double *)calloc((size_t)m, sizeof(double));
    double *Vl = V ? V : (double *)malloc((size_t)m * n * sizeof(double));

    if (!alpha_arr || !beta_arr || !Vl) {
        free(alpha_arr); free(beta_arr);
        if (!V) free(Vl);
        return -1;
    }

    /* Initialize first Lanczos vector */
    for (int i = 0; i < n; ++i) Vl[i] = 1.0;

    int ret = hala_lanczos(row_ptr, col_idx, vals, n, m,
                           alpha_arr, beta_arr, Vl);
    if (ret != 0) {
        free(alpha_arr); free(beta_arr);
        if (!V) free(Vl);
        return ret;
    }

    /* Get eigenvalues of tridiagonal matrix */
    double *all_eig = (double *)malloc((size_t)m * sizeof(double));
    if (!all_eig) {
        free(alpha_arr); free(beta_arr);
        if (!V) free(Vl);
        return -1;
    }

    tridiag_qr_eigen(alpha_arr, beta_arr, m, all_eig, 1000);

    /* Return k eigenvalues (smallest k) */
    for (int i = 0; i < k; ++i) eigenvalues[i] = all_eig[i];

    free(all_eig); free(alpha_arr); free(beta_arr);
    if (!V) free(Vl);
    return 0;
}

/* ================================================================== */
/*  Part 18: Arnoldi iteration (non-symmetric, k eigenvalues)          */
/* ================================================================== */

/**
 * Arnoldi factorization: builds upper Hessenberg H (m+1 x m) and
 * orthonormal basis V (n x (m+1)), column-major.
 */
int hala_arnoldi(const int *row_ptr, const int *col_idx,
                 const double *vals, int n, int m,
                 double *H, double *V)
{
    if (!row_ptr || !col_idx || !vals || !H || !V) return -1;
    if (n <= 0 || m <= 0 || m > n) return -1;

    double *v0 = V;
    double nrm = vec_norm(v0, n);
    if (nrm < 1e-15) {
        for (int i = 0; i < n; ++i) v0[i] = 1.0;
        nrm = sqrt((double)n);
    }
    vec_scale(v0, 1.0 / nrm, n);

    memset(H, 0, (size_t)(m + 1) * m * sizeof(double));

    for (int j = 0; j < m; ++j) {
        double *vj = V + (size_t)j * n;
        double *vn = V + (size_t)(j + 1) * n;

        hala_csr_matvec(row_ptr, col_idx, vals, n, n, vj, vn);

        /* Modified Gram-Schmidt */
        for (int i = 0; i <= j; ++i) {
            double *vi = V + (size_t)i * n;
            double h = vec_dot(vi, vn, n);
            H[i * m + j] = h;
            vec_axpy(-h, vi, vn, n);
        }

        double h_next = vec_norm(vn, n);
        H[(j + 1) * m + j] = h_next;

        if (h_next < 1e-15) {
            /* Lucky breakdown */
            break;
        }
        vec_scale(vn, 1.0 / h_next, n);

        /* Re-orthogonalize */
        for (int i = 0; i <= j; ++i) {
            double *vi = V + (size_t)i * n;
            double corr = vec_dot(vi, vn, n);
            vec_axpy(-corr, vi, vn, n);
            H[i * m + j] += corr;
        }
        nrm = vec_norm(vn, n);
        if (nrm > 1e-15) vec_scale(vn, 1.0 / nrm, n);
    }

    return 0;
}

/**
 * Compute eigenvalues of upper Hessenberg matrix H (m x m) via QR iteration.
 * eigenvalues_re[m], eigenvalues_im[m]: real and imaginary parts.
 */
static int hessenberg_qr_eigen(const double *H_in, int m,
                                double *eig_re, double *eig_im, int maxiter)
{
    if (!H_in || !eig_re || !eig_im || m <= 0) return -1;

    double *H = (double *)malloc((size_t)m * m * sizeof(double));
    if (!H) return -1;
    memcpy(H, H_in, (size_t)m * m * sizeof(double));

    int nn = m - 1;
    int iter = 0;

    while (nn >= 0 && iter < maxiter) {
        /* Check for convergence of H[nn, nn-1] */
        if (nn == 0) {
            eig_re[0] = H[0]; eig_im[0] = 0.0;
            nn--; continue;
        }

        double sub = fabs(H[nn * m + (nn - 1)]);
        double diag_sum = fabs(H[(nn-1)*m+(nn-1)]) + fabs(H[nn*m+nn]);
        if (sub < 1e-14 * diag_sum || sub < 1e-30) {
            eig_re[nn] = H[nn * m + nn]; eig_im[nn] = 0.0;
            nn--; continue;
        }

        /* Check for 2x2 block */
        if (nn == 1 || fabs(H[(nn-1)*m+(nn-2)]) < 1e-14 * (fabs(H[(nn-2)*m+(nn-2)]) + fabs(H[(nn-1)*m+(nn-1)]))) {
            double a = H[(nn-1)*m+(nn-1)], b = H[(nn-1)*m+nn];
            double c = H[nn*m+(nn-1)], d = H[nn*m+nn];
            double tr = a + d, det = a * d - b * c;
            double disc = tr * tr - 4.0 * det;
            if (disc >= 0) {
                double sq = sqrt(disc);
                eig_re[nn]   = (tr + sq) * 0.5; eig_im[nn]   = 0.0;
                eig_re[nn-1] = (tr - sq) * 0.5; eig_im[nn-1] = 0.0;
            } else {
                double sq = sqrt(-disc);
                eig_re[nn]   = tr * 0.5; eig_im[nn]   =  sq * 0.5;
                eig_re[nn-1] = tr * 0.5; eig_im[nn-1] = -sq * 0.5;
            }
            nn -= 2; continue;
        }

        /* Francis double shift QR step */
        double s = H[(nn-1)*m+(nn-1)] + H[nn*m+nn];
        double t = H[(nn-1)*m+(nn-1)] * H[nn*m+nn] - H[(nn-1)*m+nn] * H[nn*m+(nn-1)];

        /* Single shift for simplicity */
        double mu = H[nn * m + nn]; /* Wilkinson shift approximation */

        /* Shifted QR step with Givens rotations */
        double x = H[0] - mu;
        double z = H[1 * m + 0];
        (void)s; (void)t;

        for (int i = 0; i <= nn - 1; ++i) {
            double r = sqrt(x * x + z * z);
            double cs_val = (r > 1e-30) ? x / r : 1.0;
            double sn_val = (r > 1e-30) ? z / r : 0.0;

            /* Apply rotation to rows i, i+1 of H */
            for (int j = 0; j < m; ++j) {
                double h1 = H[i*m+j], h2 = H[(i+1)*m+j];
                H[i*m+j]     = cs_val * h1 + sn_val * h2;
                H[(i+1)*m+j] = -sn_val * h1 + cs_val * h2;
            }
            /* Apply rotation to columns i, i+1 of H */
            int jmax = (i + 3 < m) ? i + 3 : m;
            for (int j = 0; j < jmax; ++j) {
                double h1 = H[j*m+i], h2 = H[j*m+(i+1)];
                H[j*m+i]     = cs_val * h1 + sn_val * h2;
                H[j*m+(i+1)] = -sn_val * h1 + cs_val * h2;
            }

            if (i < nn - 1) {
                x = H[(i+1)*m+i];
                z = H[(i+2)*m+i];
            }
        }
        iter++;
    }

    free(H);
    return 0;
}

/**
 * Compute k eigenvalues of non-symmetric sparse matrix via Arnoldi.
 * eigenvalues_re[k], eigenvalues_im[k]: real and imaginary parts.
 */
int hala_arnoldi_eigen(const int *row_ptr, const int *col_idx,
                       const double *vals, int n, int k,
                       double *eigenvalues_re, double *eigenvalues_im)
{
    if (!row_ptr || !col_idx || !vals || !eigenvalues_re || !eigenvalues_im)
        return -1;
    if (n <= 0 || k <= 0) return -1;
    if (k > n) k = n;

    int m = k < n ? 2 * k : k;
    if (m > n) m = n;

    double *V = (double *)malloc((size_t)(m + 1) * n * sizeof(double));
    double *H = (double *)calloc((size_t)(m + 1) * m, sizeof(double));
    if (!V || !H) { free(V); free(H); return -1; }

    /* Initialize first vector */
    for (int i = 0; i < n; ++i) V[i] = 1.0;

    int ret = hala_arnoldi(row_ptr, col_idx, vals, n, m, H, V);
    if (ret != 0) { free(V); free(H); return ret; }

    /* Extract m x m upper Hessenberg from H (stored as (m+1) x m) */
    double *Hm = (double *)malloc((size_t)m * m * sizeof(double));
    if (!Hm) { free(V); free(H); return -1; }
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < m; ++j)
            Hm[i * m + j] = H[i * m + j];

    double *all_re = (double *)malloc((size_t)m * sizeof(double));
    double *all_im = (double *)malloc((size_t)m * sizeof(double));
    if (!all_re || !all_im) {
        free(V); free(H); free(Hm); free(all_re); free(all_im);
        return -1;
    }

    hessenberg_qr_eigen(Hm, m, all_re, all_im, 2000);

    /* Sort by magnitude (descending) and return k largest */
    int *idx = (int *)malloc((size_t)m * sizeof(int));
    double *mag = (double *)malloc((size_t)m * sizeof(double));
    if (!idx || !mag) {
        free(V); free(H); free(Hm); free(all_re); free(all_im);
        free(idx); free(mag); return -1;
    }

    for (int i = 0; i < m; ++i) {
        idx[i] = i;
        mag[i] = all_re[i] * all_re[i] + all_im[i] * all_im[i];
    }
    /* Selection sort by magnitude descending */
    for (int i = 0; i < k && i < m; ++i) {
        int best = i;
        for (int j = i + 1; j < m; ++j)
            if (mag[j] > mag[best]) best = j;
        if (best != i) {
            double t; int ti;
            t = mag[i]; mag[i] = mag[best]; mag[best] = t;
            ti = idx[i]; idx[i] = idx[best]; idx[best] = ti;
        }
        eigenvalues_re[i] = all_re[idx[i]];
        eigenvalues_im[i] = all_im[idx[i]];
    }

    free(V); free(H); free(Hm); free(all_re); free(all_im);
    free(idx); free(mag);
    return 0;
}

/* ================================================================== */
/*  Part 19: Sparse matrix utilities                                   */
/* ================================================================== */

/** Count non-zeros in CSR matrix */
int hala_csr_nnz(const int *row_ptr, int nrows)
{
    if (!row_ptr || nrows <= 0) return -1;
    return row_ptr[nrows];
}

/** Extract diagonal of CSR matrix */
int hala_csr_diag(const int *row_ptr, const int *col_idx,
                  const double *vals, int n, double *diag)
{
    if (!row_ptr || !col_idx || !vals || !diag || n <= 0) return -1;
    for (int i = 0; i < n; ++i) {
        diag[i] = 0.0;
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k)
            if (col_idx[k] == i) { diag[i] = vals[k]; break; }
    }
    return 0;
}

/** Scale CSR matrix: vals *= alpha */
int hala_csr_scale(double *vals, int nnz, double alpha)
{
    if (!vals || nnz < 0) return -1;
    for (int k = 0; k < nnz; ++k) vals[k] *= alpha;
    return 0;
}

/** Sparse matrix Frobenius norm */
double hala_csr_frobenius(const double *vals, int nnz)
{
    if (!vals || nnz <= 0) return 0.0;
    double s = 0.0;
    for (int k = 0; k < nnz; ++k) s += vals[k] * vals[k];
    return sqrt(s);
}

/** Compute residual norm ||b - Ax|| for CSR matrix */
double hala_csr_residual_norm(const int *row_ptr, const int *col_idx,
                              const double *vals, int n,
                              const double *b, const double *x)
{
    if (!row_ptr || !col_idx || !vals || !b || !x || n <= 0) return -1.0;
    double *r = (double *)malloc((size_t)n * sizeof(double));
    if (!r) return -1.0;
    hala_csr_matvec(row_ptr, col_idx, vals, n, n, x, r);
    vec_sub(b, r, r, n);
    double nrm = vec_norm(r, n);
    free(r);
    return nrm;
}

/** Symmetry check: returns max |A[i][j] - A[j][i]| for CSR matrix */
double hala_csr_symmetry_check(const int *row_ptr, const int *col_idx,
                               const double *vals, int n)
{
    if (!row_ptr || !col_idx || !vals || n <= 0) return -1.0;
    double max_diff = 0.0;
    for (int i = 0; i < n; ++i) {
        for (int k = row_ptr[i]; k < row_ptr[i + 1]; ++k) {
            int j = col_idx[k];
            double aij = vals[k];
            /* Find A[j][i] */
            double aji = 0.0;
            for (int kk = row_ptr[j]; kk < row_ptr[j + 1]; ++kk)
                if (col_idx[kk] == i) { aji = vals[kk]; break; }
            double diff = fabs(aij - aji);
            if (diff > max_diff) max_diff = diff;
        }
    }
    return max_diff;
}
