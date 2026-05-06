/**
 * hala_linalg.c — HaLa C core: Linear algebra routines
 *
 * Pure C11, self-contained (no LAPACK/BLAS dependency).
 * All matrix arguments are row-major, contiguous double arrays.
 * Return convention: 0 = success, -1 = failure.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_array.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

/* ------------------------------------------------------------------ */
/*  Internal helpers                                                   */
/* ------------------------------------------------------------------ */

/** Swap two rows of length `len` starting at offsets r1, r2 in `M`. */
static void swap_rows(double *M, int r1, int r2, int len)
{
    if (r1 == r2) return;
    for (int j = 0; j < len; ++j) {
        double tmp      = M[r1 * len + j];
        M[r1 * len + j] = M[r2 * len + j];
        M[r2 * len + j] = tmp;
    }
}

/* ------------------------------------------------------------------ */
/*  1. LU decomposition with partial pivoting                         */
/*     PA = LU  where P is encoded in piv[]                           */
/* ------------------------------------------------------------------ */

int hala_lu_decompose(const double *A, double *L, double *U,
                      int *piv, int n)
{
    if (!A || !L || !U || !piv || n <= 0) return -1;

    /* Copy A into U; we will transform U in-place. */
    memcpy(U, A, (size_t)n * n * sizeof(double));
    /* L starts as identity. */
    memset(L, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; ++i) {
        L[i * n + i] = 1.0;
        piv[i] = i;
    }

    for (int k = 0; k < n; ++k) {
        /* Find pivot */
        double max_val = fabs(U[k * n + k]);
        int    max_idx = k;
        for (int i = k + 1; i < n; ++i) {
            double v = fabs(U[i * n + k]);
            if (v > max_val) { max_val = v; max_idx = i; }
        }
        if (max_val < 1e-15) return -1; /* singular */

        /* Swap rows in U */
        swap_rows(U, k, max_idx, n);

        /* Swap rows in L (only columns 0..k-1) */
        for (int j = 0; j < k; ++j) {
            double tmp         = L[k * n + j];
            L[k * n + j]      = L[max_idx * n + j];
            L[max_idx * n + j] = tmp;
        }

        /* Swap pivot record */
        { int tmp = piv[k]; piv[k] = piv[max_idx]; piv[max_idx] = tmp; }

        /* Eliminate below */
        for (int i = k + 1; i < n; ++i) {
            double factor = U[i * n + k] / U[k * n + k];
            L[i * n + k] = factor;
            for (int j = k; j < n; ++j)
                U[i * n + j] -= factor * U[k * n + j];
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  2. Solve Ax = b given LU decomposition (PA = LU)                  */
/* ------------------------------------------------------------------ */

int hala_lu_solve(const double *L, const double *U, const int *piv,
                  const double *b, double *x, int n)
{
    if (!L || !U || !piv || !b || !x || n <= 0) return -1;

    double *y = (double *)malloc((size_t)n * sizeof(double));
    if (!y) return -1;

    /* Permute b according to piv: Pb */
    double *pb = (double *)malloc((size_t)n * sizeof(double));
    if (!pb) { free(y); return -1; }
    for (int i = 0; i < n; ++i)
        pb[i] = b[piv[i]];

    /* Forward substitution: Ly = Pb */
    for (int i = 0; i < n; ++i) {
        double s = pb[i];
        for (int j = 0; j < i; ++j)
            s -= L[i * n + j] * y[j];
        y[i] = s; /* L diagonal is 1 */
    }

    /* Back substitution: Ux = y */
    for (int i = n - 1; i >= 0; --i) {
        double s = y[i];
        for (int j = i + 1; j < n; ++j)
            s -= U[i * n + j] * x[j];
        if (fabs(U[i * n + i]) < 1e-15) { free(y); free(pb); return -1; }
        x[i] = s / U[i * n + i];
    }

    free(y);
    free(pb);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  3. Convenience: solve Ax = b                                      */
/* ------------------------------------------------------------------ */

int hala_solve(const double *A, const double *b, double *x, int n)
{
    if (!A || !b || !x || n <= 0) return -1;

    size_t nn = (size_t)n * n;
    double *L = (double *)malloc(nn * sizeof(double));
    double *U = (double *)malloc(nn * sizeof(double));
    int    *piv = (int *)malloc((size_t)n * sizeof(int));
    if (!L || !U || !piv) { free(L); free(U); free(piv); return -1; }

    int rc = hala_lu_decompose(A, L, U, piv, n);
    if (rc == 0)
        rc = hala_lu_solve(L, U, piv, b, x, n);

    free(L); free(U); free(piv);
    return rc;
}

/* ------------------------------------------------------------------ */
/*  4. Determinant via LU                                             */
/* ------------------------------------------------------------------ */

double hala_det(const double *A, int n)
{
    if (!A || n <= 0) return 0.0;

    size_t nn = (size_t)n * n;
    double *L = (double *)malloc(nn * sizeof(double));
    double *U = (double *)malloc(nn * sizeof(double));
    int    *piv = (int *)malloc((size_t)n * sizeof(int));
    if (!L || !U || !piv) { free(L); free(U); free(piv); return 0.0; }

    if (hala_lu_decompose(A, L, U, piv, n) != 0) {
        free(L); free(U); free(piv);
        return 0.0;
    }

    /* det = sign(perm) * product of U diagonal */
    int sign = 1;
    for (int i = 0; i < n; ++i)
        if (piv[i] != i) sign = -sign;

    double det = (double)sign;
    for (int i = 0; i < n; ++i)
        det *= U[i * n + i];

    free(L); free(U); free(piv);
    return det;
}

/* ------------------------------------------------------------------ */
/*  5. Matrix inverse via LU                                          */
/* ------------------------------------------------------------------ */

int hala_inverse(const double *A, double *Ainv, int n)
{
    if (!A || !Ainv || n <= 0) return -1;

    size_t nn = (size_t)n * n;
    double *L = (double *)malloc(nn * sizeof(double));
    double *U = (double *)malloc(nn * sizeof(double));
    int    *piv = (int *)malloc((size_t)n * sizeof(int));
    double *e = (double *)calloc((size_t)n, sizeof(double));
    double *col = (double *)malloc((size_t)n * sizeof(double));
    if (!L || !U || !piv || !e || !col) {
        free(L); free(U); free(piv); free(e); free(col);
        return -1;
    }

    if (hala_lu_decompose(A, L, U, piv, n) != 0) {
        free(L); free(U); free(piv); free(e); free(col);
        return -1;
    }

    /* Solve for each column of the identity */
    for (int j = 0; j < n; ++j) {
        memset(e, 0, (size_t)n * sizeof(double));
        e[j] = 1.0;
        if (hala_lu_solve(L, U, piv, e, col, n) != 0) {
            free(L); free(U); free(piv); free(e); free(col);
            return -1;
        }
        for (int i = 0; i < n; ++i)
            Ainv[i * n + j] = col[i];
    }

    free(L); free(U); free(piv); free(e); free(col);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  6. Cholesky decomposition (A = L L^T, A must be SPD)              */
/* ------------------------------------------------------------------ */

int hala_cholesky(const double *A, double *L, int n)
{
    if (!A || !L || n <= 0) return -1;

    memset(L, 0, (size_t)n * n * sizeof(double));

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j <= i; ++j) {
            double s = 0.0;
            for (int k = 0; k < j; ++k)
                s += L[i * n + k] * L[j * n + k];

            if (i == j) {
                double diag = A[i * n + i] - s;
                if (diag <= 0.0) return -1; /* not positive-definite */
                L[i * n + j] = sqrt(diag);
            } else {
                L[i * n + j] = (A[i * n + j] - s) / L[j * n + j];
            }
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  7. Solve via Cholesky (L L^T x = b)                               */
/* ------------------------------------------------------------------ */

int hala_cholesky_solve(const double *L, const double *b, double *x, int n)
{
    if (!L || !b || !x || n <= 0) return -1;

    double *y = (double *)malloc((size_t)n * sizeof(double));
    if (!y) return -1;

    /* Forward: Ly = b */
    for (int i = 0; i < n; ++i) {
        double s = b[i];
        for (int j = 0; j < i; ++j)
            s -= L[i * n + j] * y[j];
        if (fabs(L[i * n + i]) < 1e-15) { free(y); return -1; }
        y[i] = s / L[i * n + i];
    }

    /* Backward: L^T x = y */
    for (int i = n - 1; i >= 0; --i) {
        double s = y[i];
        for (int j = i + 1; j < n; ++j)
            s -= L[j * n + i] * x[j];
        if (fabs(L[i * n + i]) < 1e-15) { free(y); return -1; }
        x[i] = s / L[i * n + i];
    }

    free(y);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  8. QR decomposition via Householder reflections                   */
/*     A is m x n (m >= n).  Q is m x m, R is m x n.                 */
/* ------------------------------------------------------------------ */

int hala_qr(const double *A, double *Q, double *R, int m, int n)
{
    if (!A || !Q || !R || m <= 0 || n <= 0 || m < n) return -1;

    /* R = copy of A */
    memcpy(R, A, (size_t)m * n * sizeof(double));

    /* Q = I_m */
    memset(Q, 0, (size_t)m * m * sizeof(double));
    for (int i = 0; i < m; ++i) Q[i * m + i] = 1.0;

    double *v = (double *)malloc((size_t)m * sizeof(double));
    if (!v) return -1;

    for (int k = 0; k < n; ++k) {
        /* Build Householder vector for column k, rows k..m-1 */
        double norm_x = 0.0;
        for (int i = k; i < m; ++i) {
            v[i] = R[i * n + k];
            norm_x += v[i] * v[i];
        }
        norm_x = sqrt(norm_x);
        if (norm_x < 1e-15) continue;

        double sign = (v[k] >= 0.0) ? 1.0 : -1.0;
        v[k] += sign * norm_x;

        /* Normalize v */
        double norm_v = 0.0;
        for (int i = k; i < m; ++i) norm_v += v[i] * v[i];
        if (norm_v < 1e-30) continue;
        double inv_nv = 1.0 / norm_v;

        /* Apply H = I - 2vv^T/||v||^2 to R (columns k..n-1) */
        for (int j = k; j < n; ++j) {
            double dot = 0.0;
            for (int i = k; i < m; ++i) dot += v[i] * R[i * n + j];
            dot *= 2.0 * inv_nv;
            for (int i = k; i < m; ++i) R[i * n + j] -= dot * v[i];
        }

        /* Apply H to Q (all m columns) — Q := Q H */
        for (int j = 0; j < m; ++j) {
            double dot = 0.0;
            for (int i = k; i < m; ++i) dot += v[i] * Q[j * m + i];
            dot *= 2.0 * inv_nv;
            for (int i = k; i < m; ++i) Q[j * m + i] -= dot * v[i];
        }
    }

    free(v);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  9. SVD via one-sided Jacobi rotations                             */
/*     A is m x n (m >= n).                                           */
/*     U is m x n, S is length n, Vt is n x n.                       */
/* ------------------------------------------------------------------ */

int hala_svd(const double *A, double *U, double *S, double *Vt,
             int m, int n)
{
    if (!A || !U || !S || !Vt || m <= 0 || n <= 0 || m < n) return -1;

    /* U = copy of A (m x n) */
    memcpy(U, A, (size_t)m * n * sizeof(double));

    /* V = I_n (we build V, then transpose into Vt) */
    double *V = (double *)calloc((size_t)n * n, sizeof(double));
    if (!V) return -1;
    for (int i = 0; i < n; ++i) V[i * n + i] = 1.0;

    const int max_iter = 100;
    const double tol = 1e-12;

    for (int iter = 0; iter < max_iter; ++iter) {
        double off = 0.0;

        for (int p = 0; p < n - 1; ++p) {
            for (int q = p + 1; q < n; ++q) {
                /* Compute 2x2 Gram sub-matrix of columns p, q */
                double app = 0.0, aqq = 0.0, apq = 0.0;
                for (int i = 0; i < m; ++i) {
                    app += U[i * n + p] * U[i * n + p];
                    aqq += U[i * n + q] * U[i * n + q];
                    apq += U[i * n + p] * U[i * n + q];
                }
                off += apq * apq;

                if (fabs(apq) < tol * sqrt(app * aqq + 1e-300)) continue;

                /* Jacobi rotation angle */
                double tau = (aqq - app) / (2.0 * apq);
                double t = (tau >= 0.0 ? 1.0 : -1.0)
                           / (fabs(tau) + sqrt(1.0 + tau * tau));
                double c = 1.0 / sqrt(1.0 + t * t);
                double s = t * c;

                /* Rotate columns p, q in U */
                for (int i = 0; i < m; ++i) {
                    double up = U[i * n + p];
                    double uq = U[i * n + q];
                    U[i * n + p] = c * up - s * uq;
                    U[i * n + q] = s * up + c * uq;
                }

                /* Rotate columns p, q in V */
                for (int i = 0; i < n; ++i) {
                    double vp = V[i * n + p];
                    double vq = V[i * n + q];
                    V[i * n + p] = c * vp - s * vq;
                    V[i * n + q] = s * vp + c * vq;
                }
            }
        }

        if (off < tol * tol) break;
    }

    /* Extract singular values and normalize U columns */
    for (int j = 0; j < n; ++j) {
        double nrm = 0.0;
        for (int i = 0; i < m; ++i)
            nrm += U[i * n + j] * U[i * n + j];
        S[j] = sqrt(nrm);
        if (S[j] > 1e-15) {
            double inv = 1.0 / S[j];
            for (int i = 0; i < m; ++i)
                U[i * n + j] *= inv;
        }
    }

    /* Sort singular values in descending order */
    for (int i = 0; i < n - 1; ++i) {
        int max_idx = i;
        for (int j = i + 1; j < n; ++j)
            if (S[j] > S[max_idx]) max_idx = j;
        if (max_idx != i) {
            /* Swap S */
            { double tmp = S[i]; S[i] = S[max_idx]; S[max_idx] = tmp; }
            /* Swap columns in U */
            for (int r = 0; r < m; ++r) {
                double tmp = U[r * n + i];
                U[r * n + i] = U[r * n + max_idx];
                U[r * n + max_idx] = tmp;
            }
            /* Swap columns in V */
            for (int r = 0; r < n; ++r) {
                double tmp = V[r * n + i];
                V[r * n + i] = V[r * n + max_idx];
                V[r * n + max_idx] = tmp;
            }
        }
    }

    /* Vt = V^T */
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            Vt[i * n + j] = V[j * n + i];

    free(V);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  10. Symmetric eigendecomposition via Jacobi iteration             */
/* ------------------------------------------------------------------ */

int hala_eig_symmetric(const double *A, double *eigenvalues,
                       double *eigenvectors, int n)
{
    if (!A || !eigenvalues || !eigenvectors || n <= 0) return -1;

    size_t nn = (size_t)n * n;
    double *M = (double *)malloc(nn * sizeof(double));
    if (!M) return -1;
    memcpy(M, A, nn * sizeof(double));

    /* eigenvectors = I */
    memset(eigenvectors, 0, nn * sizeof(double));
    for (int i = 0; i < n; ++i) eigenvectors[i * n + i] = 1.0;

    const int max_iter = 200;
    const double tol = 1e-12;

    for (int iter = 0; iter < max_iter; ++iter) {
        /* Find largest off-diagonal element */
        double max_off = 0.0;
        int p = 0, q = 1;
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                double v = fabs(M[i * n + j]);
                if (v > max_off) { max_off = v; p = i; q = j; }
            }
        }
        if (max_off < tol) break;

        /* Compute rotation */
        double app = M[p * n + p], aqq = M[q * n + q], apq = M[p * n + q];
        double theta, c, s;
        if (fabs(app - aqq) < 1e-30) {
            theta = M_PI / 4.0;
        } else {
            theta = 0.5 * atan2(2.0 * apq, app - aqq);
        }
        c = cos(theta);
        s = sin(theta);

        /* Apply Givens rotation: M' = G^T M G */
        /* Update rows/cols p and q */
        for (int i = 0; i < n; ++i) {
            if (i == p || i == q) continue;
            double mip = M[i * n + p], miq = M[i * n + q];
            M[i * n + p] = M[p * n + i] = c * mip + s * miq;
            M[i * n + q] = M[q * n + i] = -s * mip + c * miq;
        }
        double new_pp = c*c*app + 2*s*c*apq + s*s*aqq;
        double new_qq = s*s*app - 2*s*c*apq + c*c*aqq;
        M[p * n + p] = new_pp;
        M[q * n + q] = new_qq;
        M[p * n + q] = M[q * n + p] = 0.0;

        /* Update eigenvectors */
        for (int i = 0; i < n; ++i) {
            double vp = eigenvectors[i * n + p];
            double vq = eigenvectors[i * n + q];
            eigenvectors[i * n + p] = c * vp + s * vq;
            eigenvectors[i * n + q] = -s * vp + c * vq;
        }
    }

    /* Extract eigenvalues (diagonal of M) */
    for (int i = 0; i < n; ++i)
        eigenvalues[i] = M[i * n + i];

    /* Sort eigenvalues ascending, reorder eigenvectors */
    for (int i = 0; i < n - 1; ++i) {
        int min_idx = i;
        for (int j = i + 1; j < n; ++j)
            if (eigenvalues[j] < eigenvalues[min_idx]) min_idx = j;
        if (min_idx != i) {
            { double tmp = eigenvalues[i]; eigenvalues[i] = eigenvalues[min_idx]; eigenvalues[min_idx] = tmp; }
            for (int r = 0; r < n; ++r) {
                double tmp = eigenvectors[r * n + i];
                eigenvectors[r * n + i] = eigenvectors[r * n + min_idx];
                eigenvectors[r * n + min_idx] = tmp;
            }
        }
    }

    free(M);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  11. Frobenius norm                                                */
/* ------------------------------------------------------------------ */

double hala_norm_frobenius(const double *A, int m, int n)
{
    if (!A || m <= 0 || n <= 0) return 0.0;
    double s = 0.0;
    int total = m * n;
    for (int i = 0; i < total; ++i)
        s += A[i] * A[i];
    return sqrt(s);
}

/* ------------------------------------------------------------------ */
/*  12. Vector L2 norm                                                */
/* ------------------------------------------------------------------ */

double hala_norm_2(const double *x, int n)
{
    if (!x || n <= 0) return 0.0;
    double s = 0.0;
    for (int i = 0; i < n; ++i)
        s += x[i] * x[i];
    return sqrt(s);
}

/* ------------------------------------------------------------------ */
/*  13. Blocked matrix multiply  C = A * B                            */
/*      A: m x k,  B: k x n,  C: m x n                               */
/*      Block size 64 for cache friendliness.                         */
/* ------------------------------------------------------------------ */

#define HALA_BLOCK 64

void hala_matmul(const double *A, const double *B, double *C,
                 int m, int k, int n)
{
    if (!A || !B || !C || m <= 0 || k <= 0 || n <= 0) return;

    memset(C, 0, (size_t)m * n * sizeof(double));

    for (int ii = 0; ii < m; ii += HALA_BLOCK) {
        int i_end = (ii + HALA_BLOCK < m) ? ii + HALA_BLOCK : m;
        for (int jj = 0; jj < n; jj += HALA_BLOCK) {
            int j_end = (jj + HALA_BLOCK < n) ? jj + HALA_BLOCK : n;
            for (int kk = 0; kk < k; kk += HALA_BLOCK) {
                int k_end = (kk + HALA_BLOCK < k) ? kk + HALA_BLOCK : k;
                /* Micro-kernel: multiply sub-blocks */
                for (int i = ii; i < i_end; ++i) {
                    for (int kb = kk; kb < k_end; ++kb) {
                        double a_ik = A[i * k + kb];
                        for (int j = jj; j < j_end; ++j) {
                            C[i * n + j] += a_ik * B[kb * n + j];
                        }
                    }
                }
            }
        }
    }
}

#undef HALA_BLOCK

/* ------------------------------------------------------------------ */
/*  14. Trace                                                         */
/* ------------------------------------------------------------------ */

double hala_trace(const double *A, int n)
{
    if (!A || n <= 0) return 0.0;
    double s = 0.0;
    for (int i = 0; i < n; ++i)
        s += A[i * n + i];
    return s;
}

/* ------------------------------------------------------------------ */
/*  15. Numerical rank via SVD                                        */
/* ------------------------------------------------------------------ */

int hala_rank(const double *A, int m, int n, double tol)
{
    if (!A || m <= 0 || n <= 0) return 0;
    if (m < n) return -1; /* require m >= n for our SVD */

    double *U_buf  = (double *)malloc((size_t)m * n * sizeof(double));
    double *S_buf  = (double *)malloc((size_t)n * sizeof(double));
    double *Vt_buf = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U_buf || !S_buf || !Vt_buf) {
        free(U_buf); free(S_buf); free(Vt_buf);
        return -1;
    }

    if (hala_svd(A, U_buf, S_buf, Vt_buf, m, n) != 0) {
        free(U_buf); free(S_buf); free(Vt_buf);
        return -1;
    }

    /* Default tolerance: max(m,n) * eps * S[0] */
    if (tol <= 0.0) {
        int mn = (m > n) ? m : n;
        tol = (double)mn * 2.2204460492503131e-16 * S_buf[0];
    }

    int rank = 0;
    for (int i = 0; i < n; ++i)
        if (S_buf[i] > tol) ++rank;

    free(U_buf); free(S_buf); free(Vt_buf);
    return rank;
}
