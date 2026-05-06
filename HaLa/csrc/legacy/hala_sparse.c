/**
 * hala_sparse.c — HaLa C core: Sparse matrix algorithms
 *
 * Pure C11, self-contained (no external dependencies).
 * Implements sparse matrix formats, arithmetic, solvers,
 * preconditioners, eigenvalue methods, graph algorithms, and utilities.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_array.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  Internal helper macros                                             */
/* ================================================================== */

#define SP_TOL  1e-15
#define SP_INF  1e308

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Dynamic arrays for building sparse structures                      */
/* ================================================================== */

typedef struct { double *data; int len, cap; } dvec_t;

static void dvec_init(dvec_t *v, int cap) {
    v->cap = cap > 4 ? cap : 4;
    v->len = 0;
    v->data = (double *)malloc((size_t)v->cap * sizeof(double));
}
static void dvec_push(dvec_t *v, double val) {
    if (v->len >= v->cap) { v->cap *= 2; v->data = (double *)realloc(v->data, (size_t)v->cap * sizeof(double)); }
    v->data[v->len++] = val;
}
static void dvec_free(dvec_t *v) { free(v->data); v->data = NULL; v->len = v->cap = 0; }

typedef struct { int *data; int len, cap; } ivec_t;

static void ivec_init(ivec_t *v, int cap) {
    v->cap = cap > 4 ? cap : 4;
    v->len = 0;
    v->data = (int *)malloc((size_t)v->cap * sizeof(int));
}
static void ivec_push(ivec_t *v, int val) {
    if (v->len >= v->cap) { v->cap *= 2; v->data = (int *)realloc(v->data, (size_t)v->cap * sizeof(int)); }
    v->data[v->len++] = val;
}
static void ivec_free(ivec_t *v) { free(v->data); v->data = NULL; v->len = v->cap = 0; }

/* ================================================================== */
/*  CSR sparse matrix                                                  */
/* ================================================================== */

typedef struct {
    int nrows, ncols, nnz;
    int *indptr;    /* length nrows+1 */
    int *indices;   /* length nnz, column indices */
    double *data;   /* length nnz, values */
} csr_t;

static csr_t *csr_alloc(int nrows, int ncols, int nnz) {
    csr_t *A = (csr_t *)calloc(1, sizeof(csr_t));
    A->nrows = nrows; A->ncols = ncols; A->nnz = nnz;
    A->indptr  = (int *)calloc((size_t)(nrows + 1), sizeof(int));
    A->indices = (int *)malloc((size_t)nnz * sizeof(int));
    A->data    = (double *)malloc((size_t)nnz * sizeof(double));
    return A;
}

static void csr_free(csr_t *A) {
    if (!A) return;
    free(A->indptr); free(A->indices); free(A->data); free(A);
}

/* ================================================================== */
/*  COO sparse matrix                                                  */
/* ================================================================== */

typedef struct {
    int nrows, ncols, nnz;
    int *row, *col;
    double *data;
} coo_t;

static coo_t *coo_alloc(int nrows, int ncols, int nnz) {
    coo_t *A = (coo_t *)calloc(1, sizeof(coo_t));
    A->nrows = nrows; A->ncols = ncols; A->nnz = nnz;
    A->row  = (int *)malloc((size_t)nnz * sizeof(int));
    A->col  = (int *)malloc((size_t)nnz * sizeof(int));
    A->data = (double *)malloc((size_t)nnz * sizeof(double));
    return A;
}

static void coo_free(coo_t *A) {
    if (!A) return;
    free(A->row); free(A->col); free(A->data); free(A);
}

/* ================================================================== */
/*  CSC sparse matrix                                                  */
/* ================================================================== */

typedef struct {
    int nrows, ncols, nnz;
    int *indptr;    /* length ncols+1 */
    int *indices;   /* length nnz, row indices */
    double *data;
} csc_t;

static csc_t *csc_alloc(int nrows, int ncols, int nnz) {
    csc_t *A = (csc_t *)calloc(1, sizeof(csc_t));
    A->nrows = nrows; A->ncols = ncols; A->nnz = nnz;
    A->indptr  = (int *)calloc((size_t)(ncols + 1), sizeof(int));
    A->indices = (int *)malloc((size_t)nnz * sizeof(int));
    A->data    = (double *)malloc((size_t)nnz * sizeof(double));
    return A;
}

static void csc_free(csc_t *A) {
    if (!A) return;
    free(A->indptr); free(A->indices); free(A->data); free(A);
}

/* ================================================================== */
/*  Format conversions                                                 */
/* ================================================================== */

/* COO -> CSR */
static csr_t *coo_to_csr(const coo_t *C) {
    csr_t *A = csr_alloc(C->nrows, C->ncols, C->nnz);
    /* count entries per row */
    for (int k = 0; k < C->nnz; k++) A->indptr[C->row[k] + 1]++;
    /* prefix sum */
    for (int i = 0; i < C->nrows; i++) A->indptr[i + 1] += A->indptr[i];
    /* fill */
    int *cnt = (int *)calloc((size_t)C->nrows, sizeof(int));
    for (int k = 0; k < C->nnz; k++) {
        int r = C->row[k];
        int pos = A->indptr[r] + cnt[r];
        A->indices[pos] = C->col[k];
        A->data[pos] = C->data[k];
        cnt[r]++;
    }
    free(cnt);
    return A;
}

/* CSR -> COO */
static coo_t *csr_to_coo(const csr_t *A) {
    coo_t *C = coo_alloc(A->nrows, A->ncols, A->nnz);
    int k = 0;
    for (int i = 0; i < A->nrows; i++)
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++) {
            C->row[k] = i;
            C->col[k] = A->indices[p];
            C->data[k] = A->data[p];
            k++;
        }
    return C;
}

/* CSR -> CSC (transpose structure) */
static csc_t *csr_to_csc(const csr_t *A) {
    csc_t *B = csc_alloc(A->nrows, A->ncols, A->nnz);
    for (int k = 0; k < A->nnz; k++) B->indptr[A->indices[k] + 1]++;
    for (int j = 0; j < A->ncols; j++) B->indptr[j + 1] += B->indptr[j];
    int *cnt = (int *)calloc((size_t)A->ncols, sizeof(int));
    for (int i = 0; i < A->nrows; i++)
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++) {
            int j = A->indices[p];
            int pos = B->indptr[j] + cnt[j];
            B->indices[pos] = i;
            B->data[pos] = A->data[p];
            cnt[j]++;
        }
    free(cnt);
    return B;
}

/* CSC -> CSR */
static csr_t *csc_to_csr(const csc_t *B) {
    csr_t *A = csr_alloc(B->nrows, B->ncols, B->nnz);
    for (int k = 0; k < B->nnz; k++) A->indptr[B->indices[k] + 1]++;
    for (int i = 0; i < B->nrows; i++) A->indptr[i + 1] += A->indptr[i];
    int *cnt = (int *)calloc((size_t)B->nrows, sizeof(int));
    for (int j = 0; j < B->ncols; j++)
        for (int p = B->indptr[j]; p < B->indptr[j + 1]; p++) {
            int i = B->indices[p];
            int pos = A->indptr[i] + cnt[i];
            A->indices[pos] = j;
            A->data[pos] = B->data[p];
            cnt[i]++;
        }
    free(cnt);
    return A;
}

/* ================================================================== */
/*  Sparse matrix-vector multiply (SpMV)                               */
/* ================================================================== */

/* y = A * x  (CSR) */
static void csr_matvec(const csr_t *A, const double *x, double *y) {
    for (int i = 0; i < A->nrows; i++) {
        double s = 0.0;
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++)
            s += A->data[p] * x[A->indices[p]];
        y[i] = s;
    }
}

/* y = alpha * A * x + beta * y  (CSR) */
static void csr_matvec_ab(const csr_t *A, double alpha, const double *x,
                           double beta, double *y) {
    for (int i = 0; i < A->nrows; i++) {
        double s = 0.0;
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++)
            s += A->data[p] * x[A->indices[p]];
        y[i] = alpha * s + beta * y[i];
    }
}

/* y = A^T * x  (CSR, computed without explicit transpose) */
static void csr_matvec_t(const csr_t *A, const double *x, double *y) {
    memset(y, 0, (size_t)A->ncols * sizeof(double));
    for (int i = 0; i < A->nrows; i++)
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++)
            y[A->indices[p]] += A->data[p] * x[i];
}

/* ================================================================== */
/*  Sparse matrix arithmetic                                           */
/* ================================================================== */

/* C = A + B  (CSR, same dimensions) */
static csr_t *csr_add(const csr_t *A, const csr_t *B) {
    ivec_t ip, idx; dvec_t vals;
    ivec_init(&ip, A->nrows + 1);
    ivec_init(&idx, A->nnz + B->nnz);
    dvec_init(&vals, A->nnz + B->nnz);
    ivec_push(&ip, 0);

    double *w = (double *)calloc((size_t)A->ncols, sizeof(double));
    int *mark = (int *)calloc((size_t)A->ncols, sizeof(int));

    for (int i = 0; i < A->nrows; i++) {
        int nnz_row = 0;
        /* scatter A row i */
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++) {
            int j = A->indices[p];
            w[j] = A->data[p]; mark[j] = i + 1;
            ivec_push(&idx, j); nnz_row++;
        }
        /* scatter B row i, accumulate */
        for (int p = B->indptr[i]; p < B->indptr[i + 1]; p++) {
            int j = B->indices[p];
            if (mark[j] == i + 1) {
                w[j] += B->data[p];
            } else {
                w[j] = B->data[p]; mark[j] = i + 1;
                ivec_push(&idx, j); nnz_row++;
            }
        }
        /* gather */
        int start = ip.data[i];
        for (int k = start; k < start + nnz_row; k++)
            dvec_push(&vals, w[idx.data[k]]);
        ivec_push(&ip, start + nnz_row);
    }
    free(w); free(mark);

    int nnz = vals.len;
    csr_t *C = csr_alloc(A->nrows, A->ncols, nnz);
    memcpy(C->indptr, ip.data, (size_t)(A->nrows + 1) * sizeof(int));
    memcpy(C->indices, idx.data, (size_t)nnz * sizeof(int));
    memcpy(C->data, vals.data, (size_t)nnz * sizeof(double));
    ivec_free(&ip); ivec_free(&idx); dvec_free(&vals);
    return C;
}

/* B = alpha * A  (CSR, scale) */
static csr_t *csr_scale(const csr_t *A, double alpha) {
    csr_t *B = csr_alloc(A->nrows, A->ncols, A->nnz);
    memcpy(B->indptr, A->indptr, (size_t)(A->nrows + 1) * sizeof(int));
    memcpy(B->indices, A->indices, (size_t)A->nnz * sizeof(int));
    for (int k = 0; k < A->nnz; k++) B->data[k] = alpha * A->data[k];
    return B;
}

/* C = A * B  (CSR, sparse matrix multiply) */
static csr_t *csr_matmul(const csr_t *A, const csr_t *B) {
    ivec_t ip, idx; dvec_t vals;
    ivec_init(&ip, A->nrows + 1);
    ivec_init(&idx, A->nnz);
    dvec_init(&vals, A->nnz);
    ivec_push(&ip, 0);

    double *w = (double *)calloc((size_t)B->ncols, sizeof(double));
    int *mark = (int *)malloc((size_t)B->ncols * sizeof(int));
    memset(mark, -1, (size_t)B->ncols * sizeof(int));

    for (int i = 0; i < A->nrows; i++) {
        int nnz_row = 0;
        int row_start = idx.len;
        for (int pa = A->indptr[i]; pa < A->indptr[i + 1]; pa++) {
            int k = A->indices[pa];
            double a_ik = A->data[pa];
            for (int pb = B->indptr[k]; pb < B->indptr[k + 1]; pb++) {
                int j = B->indices[pb];
                if (mark[j] != i) {
                    mark[j] = i; w[j] = 0.0;
                    ivec_push(&idx, j); nnz_row++;
                }
                w[j] += a_ik * B->data[pb];
            }
        }
        for (int t = row_start; t < row_start + nnz_row; t++)
            dvec_push(&vals, w[idx.data[t]]);
        ivec_push(&ip, ip.data[i] + nnz_row);
    }
    free(w); free(mark);

    int nnz = vals.len;
    csr_t *C = csr_alloc(A->nrows, B->ncols, nnz);
    memcpy(C->indptr, ip.data, (size_t)(A->nrows + 1) * sizeof(int));
    memcpy(C->indices, idx.data, (size_t)nnz * sizeof(int));
    memcpy(C->data, vals.data, (size_t)nnz * sizeof(double));
    ivec_free(&ip); ivec_free(&idx); dvec_free(&vals);
    return C;
}

/* ================================================================== */
/*  Transpose, diagonal, identity                                      */
/* ================================================================== */

/* B = A^T  (CSR -> CSR) */
static csr_t *csr_transpose(const csr_t *A) {
    csr_t *B = csr_alloc(A->ncols, A->nrows, A->nnz);
    for (int k = 0; k < A->nnz; k++) B->indptr[A->indices[k] + 1]++;
    for (int i = 0; i < A->ncols; i++) B->indptr[i + 1] += B->indptr[i];
    int *cnt = (int *)calloc((size_t)A->ncols, sizeof(int));
    for (int i = 0; i < A->nrows; i++)
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++) {
            int j = A->indices[p];
            int pos = B->indptr[j] + cnt[j];
            B->indices[pos] = i;
            B->data[pos] = A->data[p];
            cnt[j]++;
        }
    free(cnt);
    return B;
}

/* Extract diagonal of CSR matrix into vector */
static void csr_diag(const csr_t *A, double *d) {
    int n = A->nrows < A->ncols ? A->nrows : A->ncols;
    memset(d, 0, (size_t)n * sizeof(double));
    for (int i = 0; i < n; i++)
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++)
            if (A->indices[p] == i) { d[i] = A->data[p]; break; }
}

/* Create sparse identity matrix */
static csr_t *csr_eye(int n) {
    csr_t *I = csr_alloc(n, n, n);
    for (int i = 0; i <= n; i++) I->indptr[i] = i;
    for (int i = 0; i < n; i++) { I->indices[i] = i; I->data[i] = 1.0; }
    return I;
}

/* Create sparse diagonal matrix from vector */
static csr_t *csr_diag_mat(const double *d, int n) {
    csr_t *D = csr_alloc(n, n, n);
    for (int i = 0; i <= n; i++) D->indptr[i] = i;
    for (int i = 0; i < n; i++) { D->indices[i] = i; D->data[i] = d[i]; }
    return D;
}

/* Frobenius norm of CSR matrix */
static double csr_norm_fro(const csr_t *A) {
    double s = 0.0;
    for (int k = 0; k < A->nnz; k++) s += A->data[k] * A->data[k];
    return sqrt(s);
}

/* Number of nonzeros */
static int csr_nnz(const csr_t *A) { return A->nnz; }

/* ================================================================== */
/*  Vector helpers for solvers                                         */
/* ================================================================== */

static double vec_dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static double vec_norm(const double *a, int n) { return sqrt(vec_dot(a, a, n)); }

static void vec_axpy(double alpha, const double *x, double *y, int n) {
    for (int i = 0; i < n; i++) y[i] += alpha * x[i];
}

static void vec_copy(const double *src, double *dst, int n) {
    memcpy(dst, src, (size_t)n * sizeof(double));
}

static void vec_zero(double *v, int n) { memset(v, 0, (size_t)n * sizeof(double)); }

static void vec_scale(double *v, double alpha, int n) {
    for (int i = 0; i < n; i++) v[i] *= alpha;
}

/* ================================================================== */
/*  Conjugate Gradient (CG) for SPD systems                            */
/* ================================================================== */

static int csr_solve_cg(const csr_t *A, const double *b, double *x,
                         int maxiter, double tol) {
    int n = A->nrows;
    double *r = (double *)malloc((size_t)n * sizeof(double));
    double *p = (double *)malloc((size_t)n * sizeof(double));
    double *Ap = (double *)malloc((size_t)n * sizeof(double));

    /* r = b - A*x */
    csr_matvec(A, x, r);
    for (int i = 0; i < n; i++) r[i] = b[i] - r[i];
    vec_copy(r, p, n);

    double rs_old = vec_dot(r, r, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < SP_TOL) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; iter++) {
        if (sqrt(rs_old) / bnorm < tol) break;
        csr_matvec(A, p, Ap);
        double pAp = vec_dot(p, Ap, n);
        if (fabs(pAp) < SP_TOL) break;
        double alpha = rs_old / pAp;
        vec_axpy(alpha, p, x, n);
        vec_axpy(-alpha, Ap, r, n);
        double rs_new = vec_dot(r, r, n);
        double beta = rs_new / rs_old;
        for (int i = 0; i < n; i++) p[i] = r[i] + beta * p[i];
        rs_old = rs_new;
    }

    free(r); free(p); free(Ap);
    return iter;
}

/* ================================================================== */
/*  BiCGSTAB for general square systems                                */
/* ================================================================== */

static int csr_solve_bicgstab(const csr_t *A, const double *b, double *x,
                               int maxiter, double tol) {
    int n = A->nrows;
    double *r  = (double *)malloc((size_t)n * sizeof(double));
    double *r0 = (double *)malloc((size_t)n * sizeof(double));
    double *p  = (double *)malloc((size_t)n * sizeof(double));
    double *v  = (double *)malloc((size_t)n * sizeof(double));
    double *s  = (double *)malloc((size_t)n * sizeof(double));
    double *t  = (double *)malloc((size_t)n * sizeof(double));

    csr_matvec(A, x, r);
    for (int i = 0; i < n; i++) { r[i] = b[i] - r[i]; r0[i] = r[i]; }
    vec_copy(r, p, n);

    double rho = vec_dot(r0, r, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < SP_TOL) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; iter++) {
        if (vec_norm(r, n) / bnorm < tol) break;
        csr_matvec(A, p, v);
        double denom = vec_dot(r0, v, n);
        if (fabs(denom) < SP_TOL) break;
        double alpha = rho / denom;
        for (int i = 0; i < n; i++) s[i] = r[i] - alpha * v[i];
        if (vec_norm(s, n) / bnorm < tol) {
            vec_axpy(alpha, p, x, n);
            break;
        }
        csr_matvec(A, s, t);
        double tt = vec_dot(t, t, n);
        double omega = (fabs(tt) > SP_TOL) ? vec_dot(t, s, n) / tt : 0.0;
        for (int i = 0; i < n; i++) x[i] += alpha * p[i] + omega * s[i];
        for (int i = 0; i < n; i++) r[i] = s[i] - omega * t[i];
        double rho_new = vec_dot(r0, r, n);
        if (fabs(rho) < SP_TOL || fabs(omega) < SP_TOL) break;
        double beta = (rho_new / rho) * (alpha / omega);
        for (int i = 0; i < n; i++) p[i] = r[i] + beta * (p[i] - omega * v[i]);
        rho = rho_new;
    }

    free(r); free(r0); free(p); free(v); free(s); free(t);
    return iter;
}

/* ================================================================== */
/*  GMRES(m) — restarted GMRES                                        */
/* ================================================================== */

static int csr_solve_gmres(const csr_t *A, const double *b, double *x,
                            int restart, int maxiter, double tol) {
    int n = A->nrows;
    int m = restart > 0 ? restart : 30;
    if (m > n) m = n;

    double *w   = (double *)malloc((size_t)n * sizeof(double));
    double *r   = (double *)malloc((size_t)n * sizeof(double));
    /* Hessenberg matrix (m+1) x m, stored column-major */
    double *H   = (double *)calloc((size_t)(m + 1) * (size_t)m, sizeof(double));
    /* Krylov basis V: (m+1) vectors of length n */
    double *V   = (double *)malloc((size_t)(m + 1) * (size_t)n * sizeof(double));
    double *cs  = (double *)malloc((size_t)m * sizeof(double));
    double *sn  = (double *)malloc((size_t)m * sizeof(double));
    double *g   = (double *)malloc((size_t)(m + 1) * sizeof(double));
    double *y   = (double *)malloc((size_t)m * sizeof(double));

    double bnorm = vec_norm(b, n);
    if (bnorm < SP_TOL) bnorm = 1.0;

    int total_iter = 0;

    for (int outer = 0; outer < maxiter; outer++) {
        /* r = b - A*x */
        csr_matvec(A, x, r);
        for (int i = 0; i < n; i++) r[i] = b[i] - r[i];
        double beta = vec_norm(r, n);
        if (beta / bnorm < tol) break;

        /* V[0] = r / beta */
        for (int i = 0; i < n; i++) V[i] = r[i] / beta;
        memset(g, 0, (size_t)(m + 1) * sizeof(double));
        g[0] = beta;
        memset(H, 0, (size_t)(m + 1) * (size_t)m * sizeof(double));

        int j;
        for (j = 0; j < m; j++) {
            total_iter++;
            /* w = A * V[j] */
            csr_matvec(A, V + (size_t)j * n, w);
            /* Arnoldi: orthogonalize */
            for (int i = 0; i <= j; i++) {
                double h = vec_dot(V + (size_t)i * n, w, n);
                H[i + (size_t)j * (m + 1)] = h;
                vec_axpy(-h, V + (size_t)i * n, w, n);
            }
            double wnorm = vec_norm(w, n);
            H[(j + 1) + (size_t)j * (m + 1)] = wnorm;
            if (wnorm < SP_TOL) { j++; break; }
            for (int i = 0; i < n; i++) V[(size_t)(j + 1) * n + i] = w[i] / wnorm;

            /* Apply previous Givens rotations */
            for (int i = 0; i < j; i++) {
                double tmp = cs[i] * H[i + (size_t)j * (m + 1)] + sn[i] * H[i + 1 + (size_t)j * (m + 1)];
                H[i + 1 + (size_t)j * (m + 1)] = -sn[i] * H[i + (size_t)j * (m + 1)] + cs[i] * H[i + 1 + (size_t)j * (m + 1)];
                H[i + (size_t)j * (m + 1)] = tmp;
            }
            /* Compute new Givens rotation */
            double a = H[j + (size_t)j * (m + 1)];
            double b2 = H[j + 1 + (size_t)j * (m + 1)];
            double r2 = sqrt(a * a + b2 * b2);
            cs[j] = a / r2;
            sn[j] = b2 / r2;
            H[j + (size_t)j * (m + 1)] = r2;
            H[j + 1 + (size_t)j * (m + 1)] = 0.0;
            double tmp = cs[j] * g[j];
            g[j + 1] = -sn[j] * g[j];
            g[j] = tmp;

            if (fabs(g[j + 1]) / bnorm < tol) { j++; break; }
        }

        /* Back-substitution */
        int k = j;
        for (int i = k - 1; i >= 0; i--) {
            y[i] = g[i];
            for (int l = i + 1; l < k; l++)
                y[i] -= H[i + (size_t)l * (m + 1)] * y[l];
            y[i] /= H[i + (size_t)i * (m + 1)];
        }
        /* x = x + V * y */
        for (int i = 0; i < k; i++)
            vec_axpy(y[i], V + (size_t)i * n, x, n);

        if (fabs(g[k]) / bnorm < tol) break;
    }

    free(w); free(r); free(H); free(V); free(cs); free(sn); free(g); free(y);
    return total_iter;
}

/* ================================================================== */
/*  Preconditioners                                                    */
/* ================================================================== */

/* Jacobi (diagonal) preconditioner: solve M*z = r where M = diag(A) */
static void precond_jacobi(const csr_t *A, const double *r, double *z) {
    for (int i = 0; i < A->nrows; i++) {
        double diag = 0.0;
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++)
            if (A->indices[p] == i) { diag = A->data[p]; break; }
        z[i] = (fabs(diag) > SP_TOL) ? r[i] / diag : r[i];
    }
}

/* Incomplete LU (ILU(0)) factorization — in-place on CSR copy */
typedef struct {
    csr_t *LU;  /* combined L and U in original sparsity pattern */
} ilu0_t;

static ilu0_t *ilu0_factor(const csr_t *A) {
    int n = A->nrows;
    ilu0_t *ilu = (ilu0_t *)malloc(sizeof(ilu0_t));
    ilu->LU = csr_alloc(n, n, A->nnz);
    memcpy(ilu->LU->indptr, A->indptr, (size_t)(n + 1) * sizeof(int));
    memcpy(ilu->LU->indices, A->indices, (size_t)A->nnz * sizeof(int));
    memcpy(ilu->LU->data, A->data, (size_t)A->nnz * sizeof(double));

    /* find diagonal positions */
    int *diag_pos = (int *)malloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) {
        diag_pos[i] = -1;
        for (int p = ilu->LU->indptr[i]; p < ilu->LU->indptr[i + 1]; p++)
            if (ilu->LU->indices[p] == i) { diag_pos[i] = p; break; }
    }

    /* IKJ variant of ILU(0) */
    for (int i = 1; i < n; i++) {
        for (int pk = ilu->LU->indptr[i]; pk < ilu->LU->indptr[i + 1]; pk++) {
            int k = ilu->LU->indices[pk];
            if (k >= i) break;
            if (diag_pos[k] < 0 || fabs(ilu->LU->data[diag_pos[k]]) < SP_TOL) continue;
            double factor = ilu->LU->data[pk] / ilu->LU->data[diag_pos[k]];
            ilu->LU->data[pk] = factor;
            /* update row i using row k */
            for (int pj = diag_pos[k] + 1; pj < ilu->LU->indptr[k + 1]; pj++) {
                int j = ilu->LU->indices[pj];
                /* find j in row i */
                for (int pi = pk + 1; pi < ilu->LU->indptr[i + 1]; pi++) {
                    if (ilu->LU->indices[pi] == j) {
                        ilu->LU->data[pi] -= factor * ilu->LU->data[pj];
                        break;
                    }
                }
            }
        }
    }
    free(diag_pos);
    return ilu;
}

/* ILU(0) solve: L*U*z = r */
static void ilu0_solve(const ilu0_t *ilu, const double *r, double *z) {
    int n = ilu->LU->nrows;
    double *tmp = (double *)malloc((size_t)n * sizeof(double));
    vec_copy(r, tmp, n);

    /* Forward solve: L * y = r  (L has unit diagonal, stored below diag) */
    for (int i = 0; i < n; i++) {
        for (int p = ilu->LU->indptr[i]; p < ilu->LU->indptr[i + 1]; p++) {
            int j = ilu->LU->indices[p];
            if (j >= i) break;
            tmp[i] -= ilu->LU->data[p] * tmp[j];
        }
    }

    /* Backward solve: U * z = y */
    for (int i = n - 1; i >= 0; i--) {
        for (int p = ilu->LU->indptr[i + 1] - 1; p >= ilu->LU->indptr[i]; p--) {
            int j = ilu->LU->indices[p];
            if (j <= i) {
                if (j == i && fabs(ilu->LU->data[p]) > SP_TOL)
                    tmp[i] /= ilu->LU->data[p];
                break;
            }
            tmp[i] -= ilu->LU->data[p] * tmp[j];
        }
        z[i] = tmp[i];
    }
    free(tmp);
}

static void ilu0_free(ilu0_t *ilu) {
    if (!ilu) return;
    csr_free(ilu->LU);
    free(ilu);
}

/* Preconditioned CG (with Jacobi) */
static int csr_solve_pcg(const csr_t *A, const double *b, double *x,
                          int maxiter, double tol) {
    int n = A->nrows;
    double *r  = (double *)malloc((size_t)n * sizeof(double));
    double *z  = (double *)malloc((size_t)n * sizeof(double));
    double *p  = (double *)malloc((size_t)n * sizeof(double));
    double *Ap = (double *)malloc((size_t)n * sizeof(double));

    csr_matvec(A, x, r);
    for (int i = 0; i < n; i++) r[i] = b[i] - r[i];
    precond_jacobi(A, r, z);
    vec_copy(z, p, n);
    double rz = vec_dot(r, z, n);
    double bnorm = vec_norm(b, n);
    if (bnorm < SP_TOL) bnorm = 1.0;

    int iter;
    for (iter = 0; iter < maxiter; iter++) {
        if (vec_norm(r, n) / bnorm < tol) break;
        csr_matvec(A, p, Ap);
        double pAp = vec_dot(p, Ap, n);
        if (fabs(pAp) < SP_TOL) break;
        double alpha = rz / pAp;
        vec_axpy(alpha, p, x, n);
        vec_axpy(-alpha, Ap, r, n);
        precond_jacobi(A, r, z);
        double rz_new = vec_dot(r, z, n);
        double beta = rz_new / rz;
        for (int i = 0; i < n; i++) p[i] = z[i] + beta * p[i];
        rz = rz_new;
    }

    free(r); free(z); free(p); free(Ap);
    return iter;
}

/* ================================================================== */
/*  Sparse triangular solves                                           */
/* ================================================================== */

/* Lower triangular solve: L * x = b (CSR, L has nonzeros on/below diag) */
static void csr_solve_lower(const csr_t *L, const double *b, double *x) {
    int n = L->nrows;
    vec_copy(b, x, n);
    for (int i = 0; i < n; i++) {
        double diag = 0.0;
        for (int p = L->indptr[i]; p < L->indptr[i + 1]; p++) {
            int j = L->indices[p];
            if (j < i) x[i] -= L->data[p] * x[j];
            else if (j == i) diag = L->data[p];
        }
        if (fabs(diag) > SP_TOL) x[i] /= diag;
    }
}

/* Upper triangular solve: U * x = b (CSR) */
static void csr_solve_upper(const csr_t *U, const double *b, double *x) {
    int n = U->nrows;
    vec_copy(b, x, n);
    for (int i = n - 1; i >= 0; i--) {
        double diag = 0.0;
        for (int p = U->indptr[i + 1] - 1; p >= U->indptr[i]; p--) {
            int j = U->indices[p];
            if (j > i) x[i] -= U->data[p] * x[j];
            else if (j == i) diag = U->data[p];
        }
        if (fabs(diag) > SP_TOL) x[i] /= diag;
    }
}

/* ================================================================== */
/*  Eigenvalue solvers                                                 */
/* ================================================================== */

/* Power iteration: find dominant eigenvalue/eigenvector */
static double csr_eigen_power(const csr_t *A, double *v, int maxiter, double tol) {
    int n = A->nrows;
    double *Av = (double *)malloc((size_t)n * sizeof(double));
    double lambda = 0.0;

    /* initialize v to unit vector if zero */
    double vnorm = vec_norm(v, n);
    if (vnorm < SP_TOL) {
        for (int i = 0; i < n; i++) v[i] = 1.0 / sqrt((double)n);
    } else {
        vec_scale(v, 1.0 / vnorm, n);
    }

    for (int iter = 0; iter < maxiter; iter++) {
        csr_matvec(A, v, Av);
        double lambda_new = vec_dot(v, Av, n);
        double anorm = vec_norm(Av, n);
        if (anorm < SP_TOL) break;
        vec_scale(Av, 1.0 / anorm, n);
        /* check convergence */
        double diff = 0.0;
        for (int i = 0; i < n; i++) diff += (Av[i] - v[i]) * (Av[i] - v[i]);
        vec_copy(Av, v, n);
        lambda = lambda_new;
        if (sqrt(diff) < tol) break;
    }

    free(Av);
    return lambda;
}

/* Inverse power iteration with shift: find eigenvalue closest to sigma */
static double csr_eigen_inverse(const csr_t *A, double sigma, double *v,
                                 int maxiter, double tol) {
    int n = A->nrows;
    /* Build (A - sigma*I) */
    csr_t *shifted = csr_alloc(A->nrows, A->ncols, A->nnz);
    memcpy(shifted->indptr, A->indptr, (size_t)(n + 1) * sizeof(int));
    memcpy(shifted->indices, A->indices, (size_t)A->nnz * sizeof(int));
    for (int k = 0; k < A->nnz; k++) shifted->data[k] = A->data[k];
    for (int i = 0; i < n; i++)
        for (int p = shifted->indptr[i]; p < shifted->indptr[i + 1]; p++)
            if (shifted->indices[p] == i) shifted->data[p] -= sigma;

    double *w = (double *)malloc((size_t)n * sizeof(double));
    double vnorm = vec_norm(v, n);
    if (vnorm < SP_TOL)
        for (int i = 0; i < n; i++) v[i] = 1.0 / sqrt((double)n);
    else
        vec_scale(v, 1.0 / vnorm, n);

    double lambda = sigma;
    for (int iter = 0; iter < maxiter; iter++) {
        /* Solve (A - sigma*I) * w = v using CG */
        vec_zero(w, n);
        csr_solve_cg(shifted, v, w, 200, 1e-10);
        double wnorm = vec_norm(w, n);
        if (wnorm < SP_TOL) break;
        vec_scale(w, 1.0 / wnorm, n);
        /* Rayleigh quotient */
        double *Av = (double *)malloc((size_t)n * sizeof(double));
        csr_matvec(A, w, Av);
        lambda = vec_dot(w, Av, n);
        free(Av);
        double diff = 0.0;
        for (int i = 0; i < n; i++) diff += (w[i] - v[i]) * (w[i] - v[i]);
        vec_copy(w, v, n);
        if (sqrt(diff) < tol) break;
    }

    free(w);
    csr_free(shifted);
    return lambda;
}

/* Lanczos algorithm: find k extreme eigenvalues of symmetric matrix */
static void csr_eigen_lanczos(const csr_t *A, int k, double *eigenvalues,
                               int maxiter, double tol) {
    int n = A->nrows;
    if (k > n) k = n;
    int m = maxiter > 0 ? maxiter : 2 * k;
    if (m > n) m = n;

    double *alpha = (double *)calloc((size_t)m, sizeof(double));
    double *beta_arr  = (double *)calloc((size_t)m, sizeof(double));
    double *V    = (double *)calloc((size_t)m * (size_t)n, sizeof(double));
    double *w    = (double *)malloc((size_t)n * sizeof(double));

    /* random start vector */
    for (int i = 0; i < n; i++) V[i] = 1.0 / sqrt((double)n);

    for (int j = 0; j < m; j++) {
        csr_matvec(A, V + (size_t)j * n, w);
        alpha[j] = vec_dot(V + (size_t)j * n, w, n);
        for (int i = 0; i < n; i++) w[i] -= alpha[j] * V[(size_t)j * n + i];
        if (j > 0)
            for (int i = 0; i < n; i++) w[i] -= beta_arr[j - 1] * V[(size_t)(j - 1) * n + i];
        /* reorthogonalize */
        for (int jj = 0; jj <= j; jj++) {
            double h = vec_dot(V + (size_t)jj * n, w, n);
            vec_axpy(-h, V + (size_t)jj * n, w, n);
        }
        double wnorm = vec_norm(w, n);
        if (j < m - 1) {
            beta_arr[j] = wnorm;
            if (wnorm < SP_TOL) { m = j + 1; break; }
            for (int i = 0; i < n; i++) V[(size_t)(j + 1) * n + i] = w[i] / wnorm;
        }
    }

    /* Solve tridiagonal eigenvalue problem using QR iteration */
    double *d = (double *)malloc((size_t)m * sizeof(double));
    double *e = (double *)malloc((size_t)m * sizeof(double));
    memcpy(d, alpha, (size_t)m * sizeof(double));
    for (int i = 0; i < m - 1; i++) e[i] = beta_arr[i];
    e[m - 1] = 0.0;

    /* Simple QR iteration for tridiagonal matrix */
    for (int iter = 0; iter < 100 * m; iter++) {
        int converged = 1;
        for (int i = 0; i < m - 1; i++)
            if (fabs(e[i]) > tol * (fabs(d[i]) + fabs(d[i + 1]))) { converged = 0; break; }
        if (converged) break;

        /* Wilkinson shift */
        double dd = (d[m - 2] - d[m - 1]) / 2.0;
        double mu = d[m - 1] - e[m - 2] * e[m - 2] / (dd + (dd >= 0 ? 1 : -1) * sqrt(dd * dd + e[m - 2] * e[m - 2]));

        double x = d[0] - mu;
        double z = e[0];
        for (int i = 0; i < m - 1; i++) {
            double r = sqrt(x * x + z * z);
            double c = x / r, s = z / r;
            if (i > 0) e[i - 1] = r;
            double d0 = c * c * d[i] + 2 * c * s * e[i] + s * s * d[i + 1];
            double d1 = s * s * d[i] - 2 * c * s * e[i] + c * c * d[i + 1];
            double e0 = c * s * (d[i + 1] - d[i]) + (c * c - s * s) * e[i];
            d[i] = d0; d[i + 1] = d1; e[i] = e0;
            if (i < m - 2) { x = e[i]; z = s * e[i + 1]; e[i + 1] *= c; }
        }
    }

    /* Sort eigenvalues and return top k */
    for (int i = 0; i < m - 1; i++)
        for (int j = i + 1; j < m; j++)
            if (fabs(d[j]) > fabs(d[i])) { double tmp = d[i]; d[i] = d[j]; d[j] = tmp; }
    for (int i = 0; i < k && i < m; i++) eigenvalues[i] = d[i];

    free(alpha); free(beta_arr); free(V); free(w); free(d); free(e);
}

/* ================================================================== */
/*  Graph algorithms on sparse adjacency matrices                      */
/* ================================================================== */

/* BFS from source vertex, returns distance array (-1 = unreachable) */
static int *csr_bfs(const csr_t *A, int src) {
    int n = A->nrows;
    int *dist = (int *)malloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) dist[i] = -1;
    dist[src] = 0;

    int *queue = (int *)malloc((size_t)n * sizeof(int));
    int head = 0, tail = 0;
    queue[tail++] = src;

    while (head < tail) {
        int u = queue[head++];
        for (int p = A->indptr[u]; p < A->indptr[u + 1]; p++) {
            int v = A->indices[p];
            if (dist[v] < 0) {
                dist[v] = dist[u] + 1;
                queue[tail++] = v;
            }
        }
    }
    free(queue);
    return dist;
}

/* Connected components (undirected graph): returns component labels */
static int csr_connected_components(const csr_t *A, int *labels) {
    int n = A->nrows;
    for (int i = 0; i < n; i++) labels[i] = -1;
    int ncomp = 0;
    int *stack = (int *)malloc((size_t)n * sizeof(int));

    for (int s = 0; s < n; s++) {
        if (labels[s] >= 0) continue;
        /* DFS */
        int top = 0;
        stack[top++] = s;
        labels[s] = ncomp;
        while (top > 0) {
            int u = stack[--top];
            for (int p = A->indptr[u]; p < A->indptr[u + 1]; p++) {
                int v = A->indices[p];
                if (labels[v] < 0) {
                    labels[v] = ncomp;
                    stack[top++] = v;
                }
            }
        }
        ncomp++;
    }
    free(stack);
    return ncomp;
}

/* PageRank on sparse adjacency matrix */
static void csr_pagerank(const csr_t *A, double damping, int maxiter,
                          double tol, double *rank) {
    int n = A->nrows;
    double init = 1.0 / (double)n;
    double *tmp = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) rank[i] = init;

    /* compute out-degree */
    int *outdeg = (int *)calloc((size_t)n, sizeof(int));
    for (int i = 0; i < n; i++)
        outdeg[i] = A->indptr[i + 1] - A->indptr[i];

    /* transpose for incoming links */
    csr_t *AT = csr_transpose(A);

    for (int iter = 0; iter < maxiter; iter++) {
        double dangling = 0.0;
        for (int i = 0; i < n; i++)
            if (outdeg[i] == 0) dangling += rank[i];

        for (int i = 0; i < n; i++) {
            double s = 0.0;
            for (int p = AT->indptr[i]; p < AT->indptr[i + 1]; p++) {
                int j = AT->indices[p];
                if (outdeg[j] > 0) s += rank[j] / (double)outdeg[j];
            }
            tmp[i] = (1.0 - damping) / (double)n + damping * (s + dangling / (double)n);
        }

        double diff = 0.0;
        for (int i = 0; i < n; i++) {
            diff += fabs(tmp[i] - rank[i]);
            rank[i] = tmp[i];
        }
        if (diff < tol) break;
    }

    free(tmp); free(outdeg);
    csr_free(AT);
}

/* ================================================================== */
/*  Sparse matrix construction utilities                               */
/* ================================================================== */

/* Build a sparse tridiagonal matrix (1D Laplacian) */
static csr_t *csr_tridiag(int n, double sub, double diag, double sup) {
    int nnz = 3 * n - 2;
    csr_t *A = csr_alloc(n, n, nnz);
    int k = 0;
    for (int i = 0; i < n; i++) {
        A->indptr[i] = k;
        if (i > 0) { A->indices[k] = i - 1; A->data[k] = sub; k++; }
        A->indices[k] = i; A->data[k] = diag; k++;
        if (i < n - 1) { A->indices[k] = i + 1; A->data[k] = sup; k++; }
    }
    A->indptr[n] = k;
    return A;
}

/* Build sparse 2D Laplacian on nx*ny grid (5-point stencil) */
static csr_t *csr_laplacian_2d(int nx, int ny) {
    int n = nx * ny;
    ivec_t ip, idx; dvec_t vals;
    ivec_init(&ip, n + 1);
    ivec_init(&idx, 5 * n);
    dvec_init(&vals, 5 * n);
    ivec_push(&ip, 0);

    for (int iy = 0; iy < ny; iy++) {
        for (int ix = 0; ix < nx; ix++) {
            int row = iy * nx + ix;
            int count = 0;
            if (iy > 0)      { ivec_push(&idx, row - nx); dvec_push(&vals, -1.0); count++; }
            if (ix > 0)      { ivec_push(&idx, row - 1);  dvec_push(&vals, -1.0); count++; }
            ivec_push(&idx, row); dvec_push(&vals, 4.0); count++;
            if (ix < nx - 1) { ivec_push(&idx, row + 1);  dvec_push(&vals, -1.0); count++; }
            if (iy < ny - 1) { ivec_push(&idx, row + nx); dvec_push(&vals, -1.0); count++; }
            ivec_push(&ip, ip.data[row] + count);
        }
    }

    int nnz = vals.len;
    csr_t *A = csr_alloc(n, n, nnz);
    memcpy(A->indptr, ip.data, (size_t)(n + 1) * sizeof(int));
    memcpy(A->indices, idx.data, (size_t)nnz * sizeof(int));
    memcpy(A->data, vals.data, (size_t)nnz * sizeof(double));
    ivec_free(&ip); ivec_free(&idx); dvec_free(&vals);
    return A;
}

/* Build sparse random matrix with given density */
static csr_t *csr_random(int nrows, int ncols, double density, unsigned int seed) {
    ivec_t ip, idx; dvec_t vals;
    ivec_init(&ip, nrows + 1);
    ivec_init(&idx, (int)(nrows * ncols * density) + nrows);
    dvec_init(&vals, (int)(nrows * ncols * density) + nrows);
    ivec_push(&ip, 0);

    unsigned int state = seed;
    for (int i = 0; i < nrows; i++) {
        int count = 0;
        for (int j = 0; j < ncols; j++) {
            state = state * 1103515245u + 12345u;
            double r = (double)(state & 0x7fffffff) / (double)0x7fffffff;
            if (r < density) {
                state = state * 1103515245u + 12345u;
                double v = 2.0 * ((double)(state & 0x7fffffff) / (double)0x7fffffff) - 1.0;
                ivec_push(&idx, j);
                dvec_push(&vals, v);
                count++;
            }
        }
        ivec_push(&ip, ip.data[i] + count);
    }

    int nnz = vals.len;
    csr_t *A = csr_alloc(nrows, ncols, nnz);
    memcpy(A->indptr, ip.data, (size_t)(nrows + 1) * sizeof(int));
    memcpy(A->indices, idx.data, (size_t)nnz * sizeof(int));
    memcpy(A->data, vals.data, (size_t)nnz * sizeof(double));
    ivec_free(&ip); ivec_free(&idx); dvec_free(&vals);
    return A;
}

/* ================================================================== */
/*  Kronecker product of two CSR matrices                              */
/* ================================================================== */

static csr_t *csr_kron(const csr_t *A, const csr_t *B) {
    int m = A->nrows * B->nrows;
    int n = A->ncols * B->ncols;
    int nnz = A->nnz * B->nnz;
    csr_t *C = csr_alloc(m, n, nnz);

    int k = 0;
    for (int ia = 0; ia < A->nrows; ia++) {
        for (int ib = 0; ib < B->nrows; ib++) {
            int row = ia * B->nrows + ib;
            C->indptr[row] = k;
            for (int pa = A->indptr[ia]; pa < A->indptr[ia + 1]; pa++) {
                int ja = A->indices[pa];
                double va = A->data[pa];
                for (int pb = B->indptr[ib]; pb < B->indptr[ib + 1]; pb++) {
                    C->indices[k] = ja * B->ncols + B->indices[pb];
                    C->data[k] = va * B->data[pb];
                    k++;
                }
            }
        }
    }
    C->indptr[m] = k;
    return C;
}

/* ================================================================== */
/*  Sparse matrix slicing and element access                           */
/* ================================================================== */

/* Get element A[i][j] from CSR */
static double csr_get(const csr_t *A, int i, int j) {
    for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++)
        if (A->indices[p] == j) return A->data[p];
    return 0.0;
}

/* Extract submatrix A[r0:r1, c0:c1] */
static csr_t *csr_submatrix(const csr_t *A, int r0, int r1, int c0, int c1) {
    int nrows = r1 - r0;
    int ncols = c1 - c0;
    ivec_t ip, idx; dvec_t vals;
    ivec_init(&ip, nrows + 1);
    ivec_init(&idx, A->nnz);
    dvec_init(&vals, A->nnz);
    ivec_push(&ip, 0);

    for (int i = r0; i < r1; i++) {
        int count = 0;
        for (int p = A->indptr[i]; p < A->indptr[i + 1]; p++) {
            int j = A->indices[p];
            if (j >= c0 && j < c1) {
                ivec_push(&idx, j - c0);
                dvec_push(&vals, A->data[p]);
                count++;
            }
        }
        ivec_push(&ip, ip.data[i - r0] + count);
    }

    int nnz = vals.len;
    csr_t *S = csr_alloc(nrows, ncols, nnz);
    memcpy(S->indptr, ip.data, (size_t)(nrows + 1) * sizeof(int));
    memcpy(S->indices, idx.data, (size_t)nnz * sizeof(int));
    memcpy(S->data, vals.data, (size_t)nnz * sizeof(double));
    ivec_free(&ip); ivec_free(&idx); dvec_free(&vals);
    return S;
}

/* ================================================================== */
/*  Suppress unused-function warnings (all static)                     */
/* ================================================================== */

void hala_sparse_dummy_ref(void) {
    (void)dvec_init; (void)dvec_push; (void)dvec_free;
    (void)ivec_init; (void)ivec_push; (void)ivec_free;
    (void)csr_alloc; (void)csr_free;
    (void)coo_alloc; (void)coo_free;
    (void)csc_alloc; (void)csc_free;
    (void)coo_to_csr; (void)csr_to_coo;
    (void)csr_to_csc; (void)csc_to_csr;
    (void)csr_matvec; (void)csr_matvec_ab; (void)csr_matvec_t;
    (void)csr_add; (void)csr_scale; (void)csr_matmul;
    (void)csr_transpose; (void)csr_diag; (void)csr_eye; (void)csr_diag_mat;
    (void)csr_norm_fro; (void)csr_nnz;
    (void)vec_dot; (void)vec_norm; (void)vec_axpy; (void)vec_copy;
    (void)vec_zero; (void)vec_scale;
    (void)csr_solve_cg; (void)csr_solve_bicgstab; (void)csr_solve_gmres;
    (void)precond_jacobi; (void)ilu0_factor; (void)ilu0_solve; (void)ilu0_free;
    (void)csr_solve_pcg;
    (void)csr_solve_lower; (void)csr_solve_upper;
    (void)csr_eigen_power; (void)csr_eigen_inverse; (void)csr_eigen_lanczos;
    (void)csr_bfs; (void)csr_connected_components; (void)csr_pagerank;
    (void)csr_tridiag; (void)csr_laplacian_2d; (void)csr_random;
    (void)csr_kron; (void)csr_get; (void)csr_submatrix;
}
