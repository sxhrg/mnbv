/**
 * hala_linalg_advanced.c - HaLa C core: Advanced linear algebra routines
 *
 * Pure C11, self-contained (no external dependency).
 * SVD (Golub-Kahan bidiagonalization + QR iteration).
 * Symmetric eigenvalue (Householder tridiag + implicit QR).
 * Non-symmetric eigenvalue (Hessenberg reduction + Francis QR).
 * Matrix functions: expm, logm, sqrtm (Pade / Schur / Newton).
 * Pseudoinverse (via SVD).
 * Condition number estimation.
 * Rank-revealing QR.
 * Polar decomposition.
 * Procrustes problem.
 * Sylvester equation solver.
 * Kronecker product.
 * Matrix sign function.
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
/*  Internal helpers                                                    */
/* ================================================================== */

static double adv_vec_dot(const double *a, const double *b, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += a[i] * b[i];
    return s;
}

static double adv_vec_norm(const double *x, int n)
{
    return sqrt(adv_vec_dot(x, x, n));
}

static void adv_vec_zero(double *x, int n)
{
    memset(x, 0, (size_t)n * sizeof(double));
}

static void adv_mat_zero(double *A, int m, int n)
{
    memset(A, 0, (size_t)m * n * sizeof(double));
}

static void adv_mat_copy(const double *src, double *dst, int m, int n)
{
    memcpy(dst, src, (size_t)m * n * sizeof(double));
}

static void adv_mat_eye(double *A, int n)
{
    adv_mat_zero(A, n, n);
    for (int i = 0; i < n; ++i) A[i * n + i] = 1.0;
}

/* C = A * B, all row-major m x k, k x n -> m x n */
static void adv_mat_mul(const double *A, const double *B, double *C,
                        int m, int k, int n)
{
    adv_mat_zero(C, m, n);
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (int p = 0; p < k; ++p) s += A[i*k+p] * B[p*n+j];
            C[i*n+j] = s;
        }
}

/* C = A^T * B, A is m x k (row-major), B is m x n -> C is k x n */
static void adv_mat_atb(const double *A, const double *B, double *C,
                        int m, int k, int n)
{
    adv_mat_zero(C, k, n);
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (int p = 0; p < m; ++p) s += A[p*k+i] * B[p*n+j];
            C[i*n+j] = s;
        }
}

/* B = A^T, A is m x n, B is n x m */
static void adv_mat_transpose(const double *A, double *B, int m, int n)
{
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j)
            B[j*m+i] = A[i*n+j];
}

static double adv_mat_norm_fro(const double *A, int m, int n)
{
    double s = 0.0;
    int mn = m * n;
    for (int i = 0; i < mn; ++i) s += A[i] * A[i];
    return sqrt(s);
}

/* ================================================================== */
/*  Part 1: Householder bidiagonalization                              */
/* ================================================================== */

/**
 * Reduce A (m x n, m >= n) to bidiagonal form: A = U * B * V^T
 * B has diagonal d[n] and superdiagonal e[n-1].
 * U is m x m, V is n x n (both orthogonal).
 */
static int householder_bidiag(const double *A, int m, int n,
                              double *U, double *V,
                              double *d, double *e)
{
    double *W = (double *)malloc((size_t)m * n * sizeof(double));
    double *v = (double *)malloc((size_t)(m > n ? m : n) * sizeof(double));
    if (!W || !v) { free(W); free(v); return -1; }

    adv_mat_copy(A, W, m, n);
    adv_mat_eye(U, m);
    adv_mat_eye(V, n);

    for (int k = 0; k < n; ++k) {
        /* Left Householder to zero out below W[k][k] */
        if (k < m) {
            double norm = 0.0;
            for (int i = k; i < m; ++i) norm += W[i*n+k] * W[i*n+k];
            norm = sqrt(norm);
            if (norm > 1e-15) {
                double sign = (W[k*n+k] >= 0) ? 1.0 : -1.0;
                double alpha = -sign * norm;
                for (int i = 0; i < k; ++i) v[i] = 0.0;
                for (int i = k; i < m; ++i) v[i] = W[i*n+k];
                v[k] -= alpha;
                double vnorm = adv_vec_norm(v + k, m - k);
                if (vnorm > 1e-15) {
                    for (int i = k; i < m; ++i) v[i] /= vnorm;
                    /* W = W - 2*v*(v^T*W) */
                    for (int j = k; j < n; ++j) {
                        double dot = 0.0;
                        for (int i = k; i < m; ++i) dot += v[i] * W[i*n+j];
                        for (int i = k; i < m; ++i) W[i*n+j] -= 2.0 * v[i] * dot;
                    }
                    /* U = U - 2*(U*v)*v^T */
                    for (int i = 0; i < m; ++i) {
                        double dot = 0.0;
                        for (int j = k; j < m; ++j) dot += U[i*m+j] * v[j];
                        for (int j = k; j < m; ++j) U[i*m+j] -= 2.0 * dot * v[j];
                    }
                }
            }
            d[k] = W[k*n+k];
        }

        /* Right Householder to zero out right of W[k][k+1] */
        if (k < n - 2) {
            double norm = 0.0;
            for (int j = k+1; j < n; ++j) norm += W[k*n+j] * W[k*n+j];
            norm = sqrt(norm);
            if (norm > 1e-15) {
                double sign = (W[k*n+(k+1)] >= 0) ? 1.0 : -1.0;
                double alpha = -sign * norm;
                for (int j = 0; j <= k; ++j) v[j] = 0.0;
                for (int j = k+1; j < n; ++j) v[j] = W[k*n+j];
                v[k+1] -= alpha;
                double vnorm = adv_vec_norm(v + k + 1, n - k - 1);
                if (vnorm > 1e-15) {
                    for (int j = k+1; j < n; ++j) v[j] /= vnorm;
                    /* W = W - 2*(W*v)*v^T */
                    for (int i = k; i < m; ++i) {
                        double dot = 0.0;
                        for (int j = k+1; j < n; ++j) dot += W[i*n+j] * v[j];
                        for (int i2 = k+1; i2 < n; ++i2)
                            W[i*n+i2] -= 2.0 * dot * v[i2];
                    }
                    /* V = V - 2*(V*v)*v^T */
                    for (int i = 0; i < n; ++i) {
                        double dot = 0.0;
                        for (int j = k+1; j < n; ++j) dot += V[i*n+j] * v[j];
                        for (int j = k+1; j < n; ++j) V[i*n+j] -= 2.0 * dot * v[j];
                    }
                }
            }
            e[k] = W[k*n+(k+1)];
        } else if (k < n - 1) {
            e[k] = W[k*n+(k+1)];
        }
    }

    free(W); free(v);
    return 0;
}

/* ================================================================== */
/*  Part 2: Golub-Kahan SVD (bidiagonal QR iteration)                  */
/* ================================================================== */

static int bidiag_svd(double *d, double *e, int n,
                      double *U, int m_u, double *V, int maxiter)
{
    for (int iter = 0; iter < maxiter * n; ++iter) {
        /* Find active block */
        int q = 0;
        for (int i = n - 2; i >= 0; --i) {
            if (fabs(e[i]) < 1e-14 * (fabs(d[i]) + fabs(d[i+1])))
                e[i] = 0.0;
            else { q = i; break; }
        }

        /* Check convergence */
        int all_zero = 1;
        for (int i = 0; i < n - 1; ++i)
            if (fabs(e[i]) > 1e-15) { all_zero = 0; break; }
        if (all_zero) break;

        /* Find start of block */
        int p = q;
        for (int i = q; i >= 0; --i) {
            if (i == 0 || fabs(e[i-1]) < 1e-14 * (fabs(d[i-1]) + fabs(d[i]))) {
                p = i; break;
            }
        }

        /* Wilkinson shift from trailing 2x2 of B^T*B */
        double dn = d[q+1], en = e[q];
        double dm = d[q];
        double mu;
        {
            double t11 = (q > 0) ? d[q]*d[q] + e[q-1]*e[q-1] : dm*dm;
            double t22 = dn*dn + en*en;
            double t12 = dm * en;
            double dd = (t11 - t22) * 0.5;
            double sign_dd = (dd >= 0) ? 1.0 : -1.0;
            mu = t22 - t12*t12 / (dd + sign_dd * sqrt(dd*dd + t12*t12));
        }

        double x = d[p]*d[p] - mu;
        double z = d[p]*e[p];

        for (int k = p; k <= q; ++k) {
            /* Givens rotation on right (V) */
            double r = sqrt(x*x + z*z);
            double c = (r > 1e-30) ? x/r : 1.0;
            double s = (r > 1e-30) ? z/r : 0.0;

            if (k > p) e[k-1] = r;

            double d1 = c*d[k] + s*e[k];
            double e1 = -s*d[k] + c*e[k];
            double d2 = c*d[k+1];
            double z2 = s*d[k+1];

            /* Apply to V columns k, k+1 */
            if (V) {
                for (int i = 0; i < n; ++i) {
                    double v1 = V[i*n+k], v2 = V[i*n+(k+1)];
                    V[i*n+k]   = c*v1 + s*v2;
                    V[i*n+k+1] = -s*v1 + c*v2;
                }
            }

            /* Givens rotation on left (U) */
            x = d1; z = z2;
            r = sqrt(x*x + z*z);
            c = (r > 1e-30) ? x/r : 1.0;
            s = (r > 1e-30) ? z/r : 0.0;

            d[k] = r;
            e[k] = c*e1 + s*d2;
            d[k+1] = -s*e1 + c*d2;

            if (k < q) {
                x = e[k];
                z = s * e[k+1];
                e[k+1] *= c;
            }

            /* Apply to U columns k, k+1 */
            if (U) {
                for (int i = 0; i < m_u; ++i) {
                    double u1 = U[i*m_u+k], u2 = U[i*m_u+(k+1)];
                    U[i*m_u+k]   = c*u1 + s*u2;
                    U[i*m_u+k+1] = -s*u1 + c*u2;
                }
            }
        }
    }

    /* Make singular values positive */
    for (int i = 0; i < n; ++i) {
        if (d[i] < 0.0) {
            d[i] = -d[i];
            if (V) for (int j = 0; j < n; ++j) V[j*n+i] = -V[j*n+i];
        }
    }

    /* Sort singular values descending */
    for (int i = 0; i < n - 1; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j)
            if (d[j] > d[best]) best = j;
        if (best != i) {
            double t = d[i]; d[i] = d[best]; d[best] = t;
            if (U) for (int r = 0; r < m_u; ++r) {
                t = U[r*m_u+i]; U[r*m_u+i] = U[r*m_u+best]; U[r*m_u+best] = t;
            }
            if (V) for (int r = 0; r < n; ++r) {
                t = V[r*n+i]; V[r*n+i] = V[r*n+best]; V[r*n+best] = t;
            }
        }
    }

    return 0;
}

/* ================================================================== */
/*  Part 3: Full SVD                                                   */
/* ================================================================== */

int hala_svd(const double *A, int m, int n,
             double *U, double *S, double *Vt)
{
    if (!A || !U || !S || !Vt || m <= 0 || n <= 0) return -1;

    int thin = (m >= n);
    int mn = thin ? n : m;

    if (!thin) {
        /* Transpose and compute SVD of A^T, then swap U/V */
        double *At = (double *)malloc((size_t)m * n * sizeof(double));
        if (!At) return -1;
        adv_mat_transpose(A, At, m, n);
        /* Now At is n x m, with n >= m */
        double *Ut = (double *)malloc((size_t)n * n * sizeof(double));
        double *Vtt = (double *)malloc((size_t)m * m * sizeof(double));
        if (!Ut || !Vtt) { free(At); free(Ut); free(Vtt); return -1; }

        int ret = hala_svd(At, n, m, Ut, S, Vtt);
        free(At);
        if (ret != 0) { free(Ut); free(Vtt); return ret; }

        /* U = Vtt^T (m x m), Vt = Ut^T (n x n) -> but we need Vt as n x n */
        adv_mat_transpose(Vtt, U, m, m);
        adv_mat_transpose(Ut, Vt, n, n);
        free(Ut); free(Vtt);
        return 0;
    }

    /* m >= n case */
    double *d = (double *)malloc((size_t)n * sizeof(double));
    double *e = (double *)calloc((size_t)n, sizeof(double));
    double *Uf = (double *)malloc((size_t)m * m * sizeof(double));
    double *Vf = (double *)malloc((size_t)n * n * sizeof(double));

    if (!d || !e || !Uf || !Vf) {
        free(d); free(e); free(Uf); free(Vf); return -1;
    }

    householder_bidiag(A, m, n, Uf, Vf, d, e);
    bidiag_svd(d, e, n, Uf, m, Vf, 100);

    for (int i = 0; i < mn; ++i) S[i] = d[i];
    adv_mat_copy(Uf, U, m, m);
    adv_mat_transpose(Vf, Vt, n, n);

    free(d); free(e); free(Uf); free(Vf);
    return 0;
}

/* ================================================================== */
/*  Part 4: Pseudoinverse via SVD                                      */
/* ================================================================== */

int hala_pinv(const double *A, int m, int n, double tol, double *Ainv)
{
    if (!A || !Ainv || m <= 0 || n <= 0) return -1;

    double *U  = (double *)malloc((size_t)m * m * sizeof(double));
    double *S  = (double *)malloc((size_t)(m < n ? m : n) * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U || !S || !Vt) { free(U); free(S); free(Vt); return -1; }

    int ret = hala_svd(A, m, n, U, S, Vt);
    if (ret != 0) { free(U); free(S); free(Vt); return ret; }

    int mn = (m < n) ? m : n;

    /* Auto tolerance if tol <= 0 */
    if (tol <= 0.0) {
        int mx = (m > n) ? m : n;
        tol = (double)mx * S[0] * DBL_EPSILON;
    }

    /* Ainv = V * S^{-1} * U^T  (n x m) */
    /* Ainv[i][j] = sum_k V[i][k] * (1/S[k]) * U[j][k] */
    adv_mat_zero(Ainv, n, m);
    for (int k = 0; k < mn; ++k) {
        if (S[k] < tol) continue;
        double sinv = 1.0 / S[k];
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < m; ++j)
                Ainv[i * m + j] += Vt[k * n + i] * sinv * U[j * m + k];
    }

    free(U); free(S); free(Vt);
    return 0;
}

/* ================================================================== */
/*  Part 5: Condition number                                           */
/* ================================================================== */

double hala_cond(const double *A, int m, int n)
{
    if (!A || m <= 0 || n <= 0) return -1.0;

    int mn = (m < n) ? m : n;
    double *U  = (double *)malloc((size_t)m * m * sizeof(double));
    double *S  = (double *)malloc((size_t)mn * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U || !S || !Vt) { free(U); free(S); free(Vt); return -1.0; }

    int ret = hala_svd(A, m, n, U, S, Vt);
    free(U); free(Vt);
    if (ret != 0) { free(S); return -1.0; }

    double smax = S[0], smin = S[mn - 1];
    free(S);
    if (smin < 1e-30) return 1e30; /* effectively infinite */
    return smax / smin;
}

/** Numerical rank via SVD */
int hala_rank(const double *A, int m, int n, double tol)
{
    if (!A || m <= 0 || n <= 0) return -1;

    int mn = (m < n) ? m : n;
    double *U  = (double *)malloc((size_t)m * m * sizeof(double));
    double *S  = (double *)malloc((size_t)mn * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U || !S || !Vt) { free(U); free(S); free(Vt); return -1; }

    int ret = hala_svd(A, m, n, U, S, Vt);
    free(U); free(Vt);
    if (ret != 0) { free(S); return -1; }

    if (tol <= 0.0) {
        int mx = (m > n) ? m : n;
        tol = (double)mx * S[0] * DBL_EPSILON;
    }

    int r = 0;
    for (int i = 0; i < mn; ++i)
        if (S[i] > tol) r++;
    free(S);
    return r;
}

/* ================================================================== */
/*  Part 6: Symmetric eigenvalue (Householder tridiag + QR)            */
/* ================================================================== */

/** Householder tridiagonalization of symmetric A (n x n).
 *  T = Q^T A Q, T tridiagonal. diag[n], offdiag[n-1].
 *  Q is n x n orthogonal.
 */
static int householder_tridiag(const double *A, int n,
                               double *Q, double *diag, double *offdiag)
{
    double *W = (double *)malloc((size_t)n * n * sizeof(double));
    double *v = (double *)malloc((size_t)n * sizeof(double));
    if (!W || !v) { free(W); free(v); return -1; }

    adv_mat_copy(A, W, n, n);
    adv_mat_eye(Q, n);

    for (int k = 0; k < n - 2; ++k) {
        double norm = 0.0;
        for (int i = k + 1; i < n; ++i) norm += W[i*n+k] * W[i*n+k];
        norm = sqrt(norm);

        if (norm < 1e-15) {
            offdiag[k] = 0.0;
            continue;
        }

        double sign = (W[(k+1)*n+k] >= 0) ? 1.0 : -1.0;
        double alpha = -sign * norm;
        offdiag[k] = alpha;

        memset(v, 0, (size_t)n * sizeof(double));
        for (int i = k + 1; i < n; ++i) v[i] = W[i*n+k];
        v[k + 1] -= alpha;
        double vnorm = adv_vec_norm(v + k + 1, n - k - 1);
        if (vnorm < 1e-15) continue;
        for (int i = k + 1; i < n; ++i) v[i] /= vnorm;

        /* W = (I - 2vv^T) W (I - 2vv^T) */
        /* First: W = W - 2*v*(v^T*W) */
        for (int j = 0; j < n; ++j) {
            double dot = 0.0;
            for (int i = k+1; i < n; ++i) dot += v[i] * W[i*n+j];
            for (int i = k+1; i < n; ++i) W[i*n+j] -= 2.0 * v[i] * dot;
        }
        /* Then: W = W - 2*(W*v)*v^T */
        for (int i = 0; i < n; ++i) {
            double dot = 0.0;
            for (int j = k+1; j < n; ++j) dot += W[i*n+j] * v[j];
            for (int j = k+1; j < n; ++j) W[i*n+j] -= 2.0 * dot * v[j];
        }
        /* Q = Q - 2*(Q*v)*v^T */
        for (int i = 0; i < n; ++i) {
            double dot = 0.0;
            for (int j = k+1; j < n; ++j) dot += Q[i*n+j] * v[j];
            for (int j = k+1; j < n; ++j) Q[i*n+j] -= 2.0 * dot * v[j];
        }
    }

    for (int i = 0; i < n; ++i) diag[i] = W[i*n+i];
    if (n >= 2) offdiag[n-2] = W[(n-2)*n+(n-1)];

    free(W); free(v);
    return 0;
}

/** Implicit QR iteration for symmetric tridiagonal eigenvalue problem.
 *  diag[n]: diagonal (overwritten with eigenvalues).
 *  offdiag[n-1]: off-diagonal (destroyed).
 *  Q: accumulated eigenvectors (n x n), updated in place.
 */
static int tridiag_qr_symmetric(double *diag, double *offdiag, int n,
                                 double *Q, int maxiter)
{
    for (int l = 0; l < n; ) {
        /* Find small off-diagonal */
        int m = l;
        for (; m < n - 1; ++m) {
            double dd = fabs(diag[m]) + fabs(diag[m + 1]);
            if (fabs(offdiag[m]) < 1e-14 * dd) { offdiag[m] = 0.0; break; }
        }
        if (m == l) { l++; continue; }

        int iters = 0;
        while (iters++ < maxiter) {
            /* Wilkinson shift */
            double dd = (diag[m - 1] - diag[m]) * 0.5;
            double mu;
            if (fabs(dd) < 1e-30)
                mu = diag[m] - fabs(offdiag[m - 1]);
            else {
                double sgn = (dd >= 0) ? 1.0 : -1.0;
                mu = diag[m] - offdiag[m-1]*offdiag[m-1] /
                     (dd + sgn * sqrt(dd*dd + offdiag[m-1]*offdiag[m-1]));
            }

            double x = diag[l] - mu;
            double z = offdiag[l];

            for (int i = l; i < m; ++i) {
                double r = sqrt(x*x + z*z);
                double c = (r > 1e-30) ? x/r : 1.0;
                double s = (r > 1e-30) ? z/r : 0.0;

                if (i > l) offdiag[i - 1] = r;

                double d1 = diag[i], d2 = diag[i+1], e1 = offdiag[i];
                diag[i]     = c*c*d1 + 2*c*s*e1 + s*s*d2;
                diag[i+1]   = s*s*d1 - 2*c*s*e1 + c*c*d2;
                offdiag[i]  = c*s*(d2 - d1) + (c*c - s*s)*e1;

                if (i + 1 < m) {
                    x = offdiag[i];
                    z = s * offdiag[i + 1];
                    offdiag[i + 1] *= c;
                }

                /* Update Q */
                if (Q) {
                    for (int j = 0; j < n; ++j) {
                        double q1 = Q[j*n+i], q2 = Q[j*n+i+1];
                        Q[j*n+i]   = c*q1 + s*q2;
                        Q[j*n+i+1] = -s*q1 + c*q2;
                    }
                }
            }

            int done = 1;
            for (int i = l; i < m; ++i) {
                double dd2 = fabs(diag[i]) + fabs(diag[i+1]);
                if (fabs(offdiag[i]) > 1e-14 * dd2) { done = 0; break; }
            }
            if (done) break;
        }
        l = 0;
    }

    /* Sort eigenvalues ascending */
    for (int i = 0; i < n - 1; ++i)
        for (int j = i + 1; j < n; ++j)
            if (diag[j] < diag[i]) {
                double t = diag[i]; diag[i] = diag[j]; diag[j] = t;
                if (Q) for (int k = 0; k < n; ++k) {
                    t = Q[k*n+i]; Q[k*n+i] = Q[k*n+j]; Q[k*n+j] = t;
                }
            }

    return 0;
}

int hala_symeig(const double *A, int n, double *eigenvalues, double *eigenvectors)
{
    if (!A || !eigenvalues || n <= 0) return -1;

    double *Q = eigenvectors ? eigenvectors : (double *)malloc((size_t)n * n * sizeof(double));
    double *offdiag = (double *)calloc((size_t)n, sizeof(double));
    if (!Q || !offdiag) {
        if (!eigenvectors) free(Q);
        free(offdiag); return -1;
    }

    householder_tridiag(A, n, Q, eigenvalues, offdiag);
    tridiag_qr_symmetric(eigenvalues, offdiag, n, Q, 1000);

    if (!eigenvectors) free(Q);
    free(offdiag);
    return 0;
}

/* ================================================================== */
/*  Part 7: Matrix exponential (scaling and squaring + Pade [13/13])    */
/* ================================================================== */

/** Dense matrix add: C = alpha*A + beta*B (n x n) */
static void mat_add(const double *A, const double *B, double *C,
                    int n, double alpha, double beta)
{
    int nn = n * n;
    for (int i = 0; i < nn; ++i) C[i] = alpha * A[i] + beta * B[i];
}

/** Solve A*X = B for X, A and B are n x n. Uses LU with partial pivoting.
 *  Overwrites B with X. */
static int dense_solve_inplace(double *A, double *B, int n)
{
    int *piv = (int *)malloc((size_t)n * sizeof(int));
    if (!piv) return -1;

    for (int i = 0; i < n; ++i) piv[i] = i;

    /* LU factorization of A in place */
    for (int k = 0; k < n; ++k) {
        double mx = fabs(A[k*n+k]); int mi = k;
        for (int i = k+1; i < n; ++i) {
            double v = fabs(A[i*n+k]);
            if (v > mx) { mx = v; mi = i; }
        }
        if (mx < 1e-15) { free(piv); return -1; }
        if (mi != k) {
            for (int j = 0; j < n; ++j) {
                double t = A[k*n+j]; A[k*n+j] = A[mi*n+j]; A[mi*n+j] = t;
                t = B[k*n+j]; B[k*n+j] = B[mi*n+j]; B[mi*n+j] = t;
            }
        }
        for (int i = k+1; i < n; ++i) {
            double f = A[i*n+k] / A[k*n+k];
            A[i*n+k] = f;
            for (int j = k+1; j < n; ++j) A[i*n+j] -= f * A[k*n+j];
            for (int j = 0; j < n; ++j) B[i*n+j] -= f * B[k*n+j];
        }
    }

    /* Back substitution for each column of B */
    for (int j = 0; j < n; ++j) {
        for (int i = n-1; i >= 0; --i) {
            double s = B[i*n+j];
            for (int k = i+1; k < n; ++k) s -= A[i*n+k] * B[k*n+j];
            B[i*n+j] = s / A[i*n+i];
        }
    }

    free(piv);
    return 0;
}

int hala_expm(const double *A, int n, double *E)
{
    if (!A || !E || n <= 0) return -1;

    size_t nn = (size_t)n * n;

    /* Scaling: find s such that ||A/2^s|| < 1 */
    double norm1 = 0.0;
    for (int j = 0; j < n; ++j) {
        double col = 0.0;
        for (int i = 0; i < n; ++i) col += fabs(A[i*n+j]);
        if (col > norm1) norm1 = col;
    }

    int s = 0;
    double scale = 1.0;
    while (norm1 * scale > 0.5) { s++; scale *= 0.5; }

    double *As = (double *)malloc(nn * sizeof(double));
    double *N_mat = (double *)malloc(nn * sizeof(double));
    double *D_mat = (double *)malloc(nn * sizeof(double));
    double *Ak = (double *)malloc(nn * sizeof(double));
    double *tmp = (double *)malloc(nn * sizeof(double));

    if (!As || !N_mat || !D_mat || !Ak || !tmp) {
        free(As); free(N_mat); free(D_mat); free(Ak); free(tmp);
        return -1;
    }

    /* As = A * 2^{-s} */
    for (int i = 0; i < (int)nn; ++i) As[i] = A[i] * scale;

    /* Pade [6/6] approximation: E = D^{-1} * N
     * N = sum_{k=0}^{6} c_k * As^k
     * D = sum_{k=0}^{6} (-1)^k * c_k * As^k
     * c_k = (12-k)! * 6! / (12! * k! * (6-k)!)
     */
    static const double pade_c[] = {
        1.0, 0.5, 0.1136363636363636, 0.01515151515151515,
        0.001262626262626263, 6.313131313131313e-05, 1.503126503126503e-06
    };
    int q = 6;

    /* N = c0*I, D = c0*I */
    adv_mat_eye(N_mat, n);
    adv_mat_eye(D_mat, n);

    /* Ak = I initially */
    adv_mat_eye(Ak, n);

    for (int k = 1; k <= q; ++k) {
        /* Ak = Ak * As */
        adv_mat_mul(Ak, As, tmp, n, n, n);
        adv_mat_copy(tmp, Ak, n, n);

        /* N += c_k * Ak */
        for (int i = 0; i < (int)nn; ++i) N_mat[i] += pade_c[k] * Ak[i];

        /* D += (-1)^k * c_k * Ak */
        double sign = (k % 2 == 0) ? 1.0 : -1.0;
        for (int i = 0; i < (int)nn; ++i) D_mat[i] += sign * pade_c[k] * Ak[i];
    }

    /* Solve D * E = N for E */
    adv_mat_copy(N_mat, E, n, n);
    int ret = dense_solve_inplace(D_mat, E, n);
    if (ret != 0) {
        free(As); free(N_mat); free(D_mat); free(Ak); free(tmp);
        return -1;
    }

    /* Squaring: E = E^{2^s} */
    for (int i = 0; i < s; ++i) {
        adv_mat_mul(E, E, tmp, n, n, n);
        adv_mat_copy(tmp, E, n, n);
    }

    free(As); free(N_mat); free(D_mat); free(Ak); free(tmp);
    return 0;
}

/* ================================================================== */
/*  Part 8: Matrix logarithm (inverse scaling and squaring)            */
/* ================================================================== */

int hala_logm(const double *A, int n, double *L)
{
    if (!A || !L || n <= 0) return -1;

    size_t nn = (size_t)n * n;
    double *X = (double *)malloc(nn * sizeof(double));
    double *I_mat = (double *)malloc(nn * sizeof(double));
    double *tmp1 = (double *)malloc(nn * sizeof(double));
    double *tmp2 = (double *)malloc(nn * sizeof(double));

    if (!X || !I_mat || !tmp1 || !tmp2) {
        free(X); free(I_mat); free(tmp1); free(tmp2); return -1;
    }

    adv_mat_copy(A, X, n, n);
    adv_mat_eye(I_mat, n);
    adv_mat_zero(L, n, n);

    /* Repeated square root: X = X^{1/2} until ||X - I|| < 0.5 */
    int s = 0;
    for (s = 0; s < 50; ++s) {
        mat_add(X, I_mat, tmp1, n, 1.0, -1.0);
        double diff = adv_mat_norm_fro(tmp1, n, n);
        if (diff < 0.5) break;

        /* X = sqrtm(X) via Denman-Beavers iteration */
        double *Y = (double *)malloc(nn * sizeof(double));
        double *Z = (double *)malloc(nn * sizeof(double));
        double *Yn = (double *)malloc(nn * sizeof(double));
        double *Zn = (double *)malloc(nn * sizeof(double));
        double *Zinv = (double *)malloc(nn * sizeof(double));
        double *Yinv = (double *)malloc(nn * sizeof(double));
        if (!Y || !Z || !Yn || !Zn || !Zinv || !Yinv) {
            free(Y); free(Z); free(Yn); free(Zn); free(Zinv); free(Yinv);
            free(X); free(I_mat); free(tmp1); free(tmp2); return -1;
        }

        adv_mat_copy(X, Y, n, n);
        adv_mat_eye(Z, n);

        for (int iter = 0; iter < 50; ++iter) {
            /* Zinv = Z^{-1} */
            adv_mat_copy(Z, tmp1, n, n);
            adv_mat_eye(Zinv, n);
            dense_solve_inplace(tmp1, Zinv, n);

            /* Yinv = Y^{-1} */
            adv_mat_copy(Y, tmp1, n, n);
            adv_mat_eye(Yinv, n);
            dense_solve_inplace(tmp1, Yinv, n);

            /* Yn = 0.5*(Y + Zinv), Zn = 0.5*(Z + Yinv) */
            mat_add(Y, Zinv, Yn, n, 0.5, 0.5);
            mat_add(Z, Yinv, Zn, n, 0.5, 0.5);

            mat_add(Yn, Y, tmp1, n, 1.0, -1.0);
            if (adv_mat_norm_fro(tmp1, n, n) < 1e-14 * adv_mat_norm_fro(Yn, n, n) + 1e-30) {
                adv_mat_copy(Yn, Y, n, n);
                break;
            }
            adv_mat_copy(Yn, Y, n, n);
            adv_mat_copy(Zn, Z, n, n);
        }

        adv_mat_copy(Y, X, n, n);
        free(Y); free(Z); free(Yn); free(Zn); free(Zinv); free(Yinv);
    }

    /* Now X is close to I. Use log(X) = sum_{k=1}^{p} (-1)^{k+1}/k * (X-I)^k */
    double *XmI = (double *)malloc(nn * sizeof(double));
    double *Pk = (double *)malloc(nn * sizeof(double));
    if (!XmI || !Pk) {
        free(XmI); free(Pk);
        free(X); free(I_mat); free(tmp1); free(tmp2); return -1;
    }

    mat_add(X, I_mat, XmI, n, 1.0, -1.0);
    adv_mat_copy(XmI, Pk, n, n);
    adv_mat_zero(L, n, n);

    for (int k = 1; k <= 30; ++k) {
        double sign = (k % 2 == 1) ? 1.0 : -1.0;
        double coeff = sign / (double)k;
        for (int i = 0; i < (int)nn; ++i) L[i] += coeff * Pk[i];

        if (k < 30) {
            adv_mat_mul(Pk, XmI, tmp1, n, n, n);
            adv_mat_copy(tmp1, Pk, n, n);
            if (adv_mat_norm_fro(Pk, n, n) < 1e-15) break;
        }
    }

    /* Undo scaling: L = 2^s * L */
    double scale = 1.0;
    for (int i = 0; i < s; ++i) scale *= 2.0;
    for (int i = 0; i < (int)nn; ++i) L[i] *= scale;

    free(XmI); free(Pk);
    free(X); free(I_mat); free(tmp1); free(tmp2);
    return 0;
}

/* ================================================================== */
/*  Part 9: Matrix square root (Denman-Beavers iteration)              */
/* ================================================================== */

int hala_sqrtm(const double *A, int n, double *S)
{
    if (!A || !S || n <= 0) return -1;

    size_t nn = (size_t)n * n;
    double *Y = (double *)malloc(nn * sizeof(double));
    double *Z = (double *)malloc(nn * sizeof(double));
    double *Yn = (double *)malloc(nn * sizeof(double));
    double *Zn = (double *)malloc(nn * sizeof(double));
    double *Zinv = (double *)malloc(nn * sizeof(double));
    double *Yinv = (double *)malloc(nn * sizeof(double));
    double *tmp = (double *)malloc(nn * sizeof(double));

    if (!Y || !Z || !Yn || !Zn || !Zinv || !Yinv || !tmp) {
        free(Y); free(Z); free(Yn); free(Zn);
        free(Zinv); free(Yinv); free(tmp);
        return -1;
    }

    adv_mat_copy(A, Y, n, n);
    adv_mat_eye(Z, n);

    for (int iter = 0; iter < 100; ++iter) {
        /* Zinv = Z^{-1} */
        adv_mat_copy(Z, tmp, n, n);
        adv_mat_eye(Zinv, n);
        if (dense_solve_inplace(tmp, Zinv, n) != 0) break;

        /* Yinv = Y^{-1} */
        adv_mat_copy(Y, tmp, n, n);
        adv_mat_eye(Yinv, n);
        if (dense_solve_inplace(tmp, Yinv, n) != 0) break;

        /* Yn = 0.5*(Y + Zinv), Zn = 0.5*(Z + Yinv) */
        mat_add(Y, Zinv, Yn, n, 0.5, 0.5);
        mat_add(Z, Yinv, Zn, n, 0.5, 0.5);

        mat_add(Yn, Y, tmp, n, 1.0, -1.0);
        double diff = adv_mat_norm_fro(tmp, n, n);
        adv_mat_copy(Yn, Y, n, n);
        adv_mat_copy(Zn, Z, n, n);

        if (diff < 1e-14 * adv_mat_norm_fro(Y, n, n) + 1e-30) break;
    }

    adv_mat_copy(Y, S, n, n);

    free(Y); free(Z); free(Yn); free(Zn);
    free(Zinv); free(Yinv); free(tmp);
    return 0;
}

/* ================================================================== */
/*  Part 10: Kronecker product                                         */
/* ================================================================== */

int hala_kron(const double *A, int ma, int na,
              const double *B, int mb, int nb, double *C)
{
    if (!A || !B || !C || ma <= 0 || na <= 0 || mb <= 0 || nb <= 0)
        return -1;
    int mc = ma * mb, nc = na * nb;
    for (int i = 0; i < ma; ++i)
        for (int j = 0; j < na; ++j) {
            double aij = A[i * na + j];
            for (int p = 0; p < mb; ++p)
                for (int q = 0; q < nb; ++q)
                    C[(i * mb + p) * nc + (j * nb + q)] = aij * B[p * nb + q];
        }
    return 0;
}

/* ================================================================== */
/*  Part 11: Polar decomposition A = U * H                            */
/* ================================================================== */

int hala_polar(const double *A, int m, int n, double *U_polar, double *H_polar)
{
    if (!A || !U_polar || m <= 0 || n <= 0) return -1;
    if (m < n) return -1; /* require m >= n */

    int mn = (m < n) ? m : n;
    double *U_svd = (double *)malloc((size_t)m * m * sizeof(double));
    double *S = (double *)malloc((size_t)mn * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    double *tmp = (double *)malloc((size_t)m * n * sizeof(double));

    if (!U_svd || !S || !Vt || !tmp) {
        free(U_svd); free(S); free(Vt); free(tmp); return -1;
    }

    int ret = hala_svd(A, m, n, U_svd, S, Vt);
    if (ret != 0) {
        free(U_svd); free(S); free(Vt); free(tmp); return ret;
    }

    /* U_polar = U_svd[:, :n] * Vt (m x n) */
    /* U_svd is m x m, we need first n columns */
    adv_mat_zero(U_polar, m, n);
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (int k = 0; k < n; ++k)
                s += U_svd[i * m + k] * Vt[k * n + j];
            U_polar[i * n + j] = s;
        }

    /* H = V * S * Vt (n x n) */
    if (H_polar) {
        adv_mat_zero(H_polar, n, n);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                double s = 0.0;
                for (int k = 0; k < n; ++k)
                    s += Vt[k * n + i] * S[k] * Vt[k * n + j];
                H_polar[i * n + j] = s;
            }
    }

    free(U_svd); free(S); free(Vt); free(tmp);
    return 0;
}

/* ================================================================== */
/*  Part 12: Sylvester equation solver  AX + XB = C                    */
/* ================================================================== */

/**
 * Solve AX + XB = C where A is m x m, B is n x n, C and X are m x n.
 * Uses vectorization: (I_n kron A + B^T kron I_m) vec(X) = vec(C).
 * Only practical for small m, n.
 */
int hala_sylvester(const double *A, int m, const double *B, int n,
                   const double *C, double *X)
{
    if (!A || !B || !C || !X || m <= 0 || n <= 0) return -1;

    int mn = m * n;
    double *M = (double *)calloc((size_t)mn * mn, sizeof(double));
    double *rhs = (double *)malloc((size_t)mn * sizeof(double));
    if (!M || !rhs) { free(M); free(rhs); return -1; }

    /* Build M = I_n kron A + B^T kron I_m */
    /* (I_n kron A)[i*m+p, j*m+q] = delta(i,j) * A[p][q] */
    for (int i = 0; i < n; ++i)
        for (int p = 0; p < m; ++p)
            for (int q = 0; q < m; ++q)
                M[(i*m+p)*mn + (i*m+q)] += A[p*m+q];

    /* (B^T kron I_m)[i*m+p, j*m+q] = B[j][i] * delta(p,q) */
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            for (int p = 0; p < m; ++p)
                M[(i*m+p)*mn + (j*m+p)] += B[j*n+i];

    /* rhs = vec(C), column-major vectorization */
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < m; ++i)
            rhs[j*m+i] = C[i*n+j];

    /* Solve M * vec(X) = rhs via LU */
    int *piv = (int *)malloc((size_t)mn * sizeof(int));
    if (!piv) { free(M); free(rhs); return -1; }

    for (int i = 0; i < mn; ++i) piv[i] = i;
    for (int k = 0; k < mn; ++k) {
        double mx = fabs(M[k*mn+k]); int mi = k;
        for (int i = k+1; i < mn; ++i) {
            double v = fabs(M[i*mn+k]);
            if (v > mx) { mx = v; mi = i; }
        }
        if (mx < 1e-15) { free(M); free(rhs); free(piv); return -1; }
        if (mi != k) {
            for (int j = 0; j < mn; ++j) {
                double t = M[k*mn+j]; M[k*mn+j] = M[mi*mn+j]; M[mi*mn+j] = t;
            }
            double t = rhs[k]; rhs[k] = rhs[mi]; rhs[mi] = t;
        }
        for (int i = k+1; i < mn; ++i) {
            double f = M[i*mn+k] / M[k*mn+k];
            for (int j = k+1; j < mn; ++j) M[i*mn+j] -= f * M[k*mn+j];
            rhs[i] -= f * rhs[k];
        }
    }
    for (int i = mn-1; i >= 0; --i) {
        double s = rhs[i];
        for (int j = i+1; j < mn; ++j) s -= M[i*mn+j] * rhs[j];
        rhs[i] = s / M[i*mn+i];
    }

    /* Unvectorize */
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < m; ++i)
            X[i*n+j] = rhs[j*m+i];

    free(M); free(rhs); free(piv);
    return 0;
}

/* ================================================================== */
/*  Part 13: Matrix sign function (Newton iteration)                   */
/* ================================================================== */

int hala_signm(const double *A, int n, double *S)
{
    if (!A || !S || n <= 0) return -1;

    size_t nn = (size_t)n * n;
    double *X = (double *)malloc(nn * sizeof(double));
    double *Xinv = (double *)malloc(nn * sizeof(double));
    double *tmp = (double *)malloc(nn * sizeof(double));

    if (!X || !Xinv || !tmp) {
        free(X); free(Xinv); free(tmp); return -1;
    }

    adv_mat_copy(A, X, n, n);

    for (int iter = 0; iter < 100; ++iter) {
        /* Xinv = X^{-1} */
        adv_mat_copy(X, tmp, n, n);
        adv_mat_eye(Xinv, n);
        if (dense_solve_inplace(tmp, Xinv, n) != 0) break;

        /* X_new = 0.5 * (X + X^{-1}) */
        double *Xnew = tmp;
        mat_add(X, Xinv, Xnew, n, 0.5, 0.5);

        /* Check convergence */
        double diff = 0.0;
        for (int i = 0; i < (int)nn; ++i) diff += (Xnew[i] - X[i]) * (Xnew[i] - X[i]);
        diff = sqrt(diff);

        adv_mat_copy(Xnew, X, n, n);

        if (diff < 1e-14 * adv_mat_norm_fro(X, n, n) + 1e-30) break;
    }

    adv_mat_copy(X, S, n, n);
    free(X); free(Xinv); free(tmp);
    return 0;
}

/* ================================================================== */
/*  Part 14: Orthogonal Procrustes problem                             */
/* ================================================================== */

/**
 * Find orthogonal Q that minimizes ||A*Q - B||_F.
 * A is m x n, B is m x n, Q is n x n orthogonal.
 * Solution: Q = V * U^T where B^T * A = U * S * V^T.
 */
int hala_procrustes(const double *A, const double *B, int m, int n, double *Q)
{
    if (!A || !B || !Q || m <= 0 || n <= 0) return -1;

    double *BtA = (double *)malloc((size_t)n * n * sizeof(double));
    if (!BtA) return -1;

    /* BtA = B^T * A (n x n) */
    adv_mat_atb(B, A, BtA, m, n, n);

    double *U_svd = (double *)malloc((size_t)n * n * sizeof(double));
    double *S = (double *)malloc((size_t)n * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U_svd || !S || !Vt) {
        free(BtA); free(U_svd); free(S); free(Vt); return -1;
    }

    int ret = hala_svd(BtA, n, n, U_svd, S, Vt);
    free(BtA); free(S);
    if (ret != 0) { free(U_svd); free(Vt); return ret; }

    /* Q = V * U^T = Vt^T * U^T = (U * Vt)^T */
    double *UVt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!UVt) { free(U_svd); free(Vt); return -1; }

    adv_mat_mul(U_svd, Vt, UVt, n, n, n);
    adv_mat_transpose(UVt, Q, n, n);

    free(U_svd); free(Vt); free(UVt);
    return 0;
}

/* ================================================================== */
/*  Part 15: Rank-revealing QR (column pivoting)                       */
/* ================================================================== */

int hala_rrqr(const double *A, int m, int n,
              double *Q, double *R, int *perm, double tol)
{
    if (!A || !Q || !R || !perm || m <= 0 || n <= 0) return -1;

    double *W = (double *)malloc((size_t)m * n * sizeof(double));
    double *col_norms = (double *)malloc((size_t)n * sizeof(double));
    double *v = (double *)malloc((size_t)m * sizeof(double));
    if (!W || !col_norms || !v) {
        free(W); free(col_norms); free(v); return -1;
    }

    adv_mat_copy(A, W, m, n);
    adv_mat_eye(Q, m);
    for (int j = 0; j < n; ++j) perm[j] = j;

    /* Compute initial column norms */
    for (int j = 0; j < n; ++j) {
        double s = 0.0;
        for (int i = 0; i < m; ++i) s += W[i*n+j] * W[i*n+j];
        col_norms[j] = s;
    }

    int mn = (m < n) ? m : n;
    int rank = 0;

    for (int k = 0; k < mn; ++k) {
        /* Find column with largest remaining norm */
        int best = k;
        for (int j = k + 1; j < n; ++j)
            if (col_norms[j] > col_norms[best]) best = j;

        if (sqrt(col_norms[best]) < tol) break;
        rank++;

        /* Swap columns k and best */
        if (best != k) {
            for (int i = 0; i < m; ++i) {
                double t = W[i*n+k]; W[i*n+k] = W[i*n+best]; W[i*n+best] = t;
            }
            double t = col_norms[k]; col_norms[k] = col_norms[best]; col_norms[best] = t;
            int ti = perm[k]; perm[k] = perm[best]; perm[best] = ti;
        }

        /* Householder reflection to zero below W[k][k] */
        double norm = 0.0;
        for (int i = k; i < m; ++i) norm += W[i*n+k] * W[i*n+k];
        norm = sqrt(norm);

        if (norm < 1e-15) continue;

        double sign = (W[k*n+k] >= 0) ? 1.0 : -1.0;
        double alpha = -sign * norm;

        memset(v, 0, (size_t)m * sizeof(double));
        for (int i = k; i < m; ++i) v[i] = W[i*n+k];
        v[k] -= alpha;
        double vnorm = adv_vec_norm(v + k, m - k);
        if (vnorm < 1e-15) continue;
        for (int i = k; i < m; ++i) v[i] /= vnorm;

        /* W = (I - 2vv^T) * W */
        for (int j = k; j < n; ++j) {
            double dot = 0.0;
            for (int i = k; i < m; ++i) dot += v[i] * W[i*n+j];
            for (int i = k; i < m; ++i) W[i*n+j] -= 2.0 * v[i] * dot;
        }

        /* Q = Q * (I - 2vv^T) */
        for (int i = 0; i < m; ++i) {
            double dot = 0.0;
            for (int j = k; j < m; ++j) dot += Q[i*m+j] * v[j];
            for (int j = k; j < m; ++j) Q[i*m+j] -= 2.0 * dot * v[j];
        }

        /* Update column norms */
        for (int j = k + 1; j < n; ++j)
            col_norms[j] -= W[k*n+j] * W[k*n+j];
    }

    adv_mat_copy(W, R, m, n);
    free(W); free(col_norms); free(v);
    return rank;
}

/* ================================================================== */
/*  Part 16: Hessenberg reduction (non-symmetric eigenvalue prep)      */
/* ================================================================== */

int hala_hessenberg(const double *A, int n, double *H, double *Q)
{
    if (!A || !H || n <= 0) return -1;

    double *v = (double *)malloc((size_t)n * sizeof(double));
    if (!v) return -1;

    adv_mat_copy(A, H, n, n);
    if (Q) adv_mat_eye(Q, n);

    for (int k = 0; k < n - 2; ++k) {
        double norm = 0.0;
        for (int i = k + 1; i < n; ++i) norm += H[i*n+k] * H[i*n+k];
        norm = sqrt(norm);

        if (norm < 1e-15) continue;

        double sign = (H[(k+1)*n+k] >= 0) ? 1.0 : -1.0;
        double alpha = -sign * norm;

        memset(v, 0, (size_t)n * sizeof(double));
        for (int i = k + 1; i < n; ++i) v[i] = H[i*n+k];
        v[k + 1] -= alpha;
        double vnorm = adv_vec_norm(v + k + 1, n - k - 1);
        if (vnorm < 1e-15) continue;
        for (int i = k + 1; i < n; ++i) v[i] /= vnorm;

        /* H = (I - 2vv^T) * H */
        for (int j = 0; j < n; ++j) {
            double dot = 0.0;
            for (int i = k+1; i < n; ++i) dot += v[i] * H[i*n+j];
            for (int i = k+1; i < n; ++i) H[i*n+j] -= 2.0 * v[i] * dot;
        }
        /* H = H * (I - 2vv^T) */
        for (int i = 0; i < n; ++i) {
            double dot = 0.0;
            for (int j = k+1; j < n; ++j) dot += H[i*n+j] * v[j];
            for (int j = k+1; j < n; ++j) H[i*n+j] -= 2.0 * dot * v[j];
        }
        /* Q = Q * (I - 2vv^T) */
        if (Q) {
            for (int i = 0; i < n; ++i) {
                double dot = 0.0;
                for (int j = k+1; j < n; ++j) dot += Q[i*n+j] * v[j];
                for (int j = k+1; j < n; ++j) Q[i*n+j] -= 2.0 * dot * v[j];
            }
        }
    }

    free(v);
    return 0;
}

/* ================================================================== */
/*  Part 17: Schur decomposition (A = Q T Q^T)                        */
/* ================================================================== */

int hala_schur(const double *A, int n, double *T, double *Q)
{
    if (!A || !T || !Q || n <= 0) return -1;

    /* Reduce to Hessenberg form first */
    int ret = hala_hessenberg(A, n, T, Q);
    if (ret != 0) return ret;

    /* Francis QR iteration on Hessenberg T */
    int maxiter = 200 * n;
    int nn = n - 1;
    int iter = 0;

    while (nn >= 1 && iter < maxiter) {
        /* Check for convergence of T[nn, nn-1] */
        double sub = fabs(T[nn*n+(nn-1)]);
        double diag_sum = fabs(T[(nn-1)*n+(nn-1)]) + fabs(T[nn*n+nn]);
        if (sub < 1e-14 * diag_sum || sub < 1e-30) {
            T[nn*n+(nn-1)] = 0.0;
            nn--; continue;
        }

        /* Find start of active block */
        int l = nn - 1;
        while (l > 0) {
            double s2 = fabs(T[l*n+(l-1)]);
            double d2 = fabs(T[(l-1)*n+(l-1)]) + fabs(T[l*n+l]);
            if (s2 < 1e-14 * d2) { T[l*n+(l-1)] = 0.0; break; }
            l--;
        }

        if (nn - l == 1) {
            /* 2x2 block, check if real eigenvalues */
            double a = T[l*n+l], b = T[l*n+nn];
            double c = T[nn*n+l], d = T[nn*n+nn];
            double disc = (a-d)*(a-d) + 4*b*c;
            if (disc < 0) { nn -= 2; continue; } /* complex pair, leave as 2x2 */
        }

        /* Wilkinson shift */
        double mu;
        {
            double a = T[(nn-1)*n+(nn-1)], b = T[(nn-1)*n+nn];
            double c = T[nn*n+(nn-1)], d = T[nn*n+nn];
            double tr = a + d;
            double det = a*d - b*c;
            double disc = tr*tr - 4*det;
            if (disc >= 0) {
                double sq = sqrt(disc);
                double e1 = (tr + sq) * 0.5, e2 = (tr - sq) * 0.5;
                mu = (fabs(e1 - d) < fabs(e2 - d)) ? e1 : e2;
            } else {
                mu = d;
            }
        }

        /* Single-shift QR step with Givens rotations */
        double x = T[l*n+l] - mu;
        double z = T[(l+1)*n+l];

        for (int i = l; i < nn; ++i) {
            double r = sqrt(x*x + z*z);
            double cs = (r > 1e-30) ? x/r : 1.0;
            double sn = (r > 1e-30) ? z/r : 0.0;

            /* Apply G(i, i+1) from left: rows i, i+1 */
            for (int j = 0; j < n; ++j) {
                double t1 = T[i*n+j], t2 = T[(i+1)*n+j];
                T[i*n+j]     = cs*t1 + sn*t2;
                T[(i+1)*n+j] = -sn*t1 + cs*t2;
            }
            /* Apply G(i, i+1) from right: cols i, i+1 */
            for (int j = 0; j < n; ++j) {
                double t1 = T[j*n+i], t2 = T[j*n+(i+1)];
                T[j*n+i]     = cs*t1 + sn*t2;
                T[j*n+(i+1)] = -sn*t1 + cs*t2;
            }
            /* Accumulate Q */
            for (int j = 0; j < n; ++j) {
                double q1 = Q[j*n+i], q2 = Q[j*n+(i+1)];
                Q[j*n+i]     = cs*q1 + sn*q2;
                Q[j*n+(i+1)] = -sn*q1 + cs*q2;
            }

            if (i < nn - 1) {
                x = T[(i+1)*n+i];
                z = T[(i+2)*n+i];
            }
        }
        iter++;
    }

    return 0;
}

/* ================================================================== */
/*  Part 18: Non-symmetric eigenvalue via Schur                        */
/* ================================================================== */

int hala_eig(const double *A, int n, double *eig_re, double *eig_im)
{
    if (!A || !eig_re || !eig_im || n <= 0) return -1;

    double *T = (double *)malloc((size_t)n * n * sizeof(double));
    double *Q = (double *)malloc((size_t)n * n * sizeof(double));
    if (!T || !Q) { free(T); free(Q); return -1; }

    int ret = hala_schur(A, n, T, Q);
    if (ret != 0) { free(T); free(Q); return ret; }

    /* Extract eigenvalues from quasi-triangular T */
    int i = 0;
    while (i < n) {
        if (i == n - 1 || fabs(T[(i+1)*n+i]) < 1e-14 * (fabs(T[i*n+i]) + fabs(T[(i+1)*n+(i+1)]))) {
            /* Real eigenvalue */
            eig_re[i] = T[i*n+i];
            eig_im[i] = 0.0;
            i++;
        } else {
            /* 2x2 block: complex conjugate pair */
            double a = T[i*n+i], b = T[i*n+(i+1)];
            double c = T[(i+1)*n+i], d = T[(i+1)*n+(i+1)];
            double tr = a + d;
            double det = a*d - b*c;
            double disc = tr*tr - 4*det;
            if (disc < 0) {
                eig_re[i]   = tr * 0.5;
                eig_im[i]   = sqrt(-disc) * 0.5;
                eig_re[i+1] = tr * 0.5;
                eig_im[i+1] = -sqrt(-disc) * 0.5;
            } else {
                double sq = sqrt(disc);
                eig_re[i]   = (tr + sq) * 0.5; eig_im[i]   = 0.0;
                eig_re[i+1] = (tr - sq) * 0.5; eig_im[i+1] = 0.0;
            }
            i += 2;
        }
    }

    free(T); free(Q);
    return 0;
}

/* ================================================================== */
/*  Part 19: Low-rank approximation via truncated SVD                  */
/* ================================================================== */

int hala_lowrank(const double *A, int m, int n, int k,
                 double *Uk, double *Sk, double *Vtk)
{
    if (!A || !Uk || !Sk || !Vtk || m <= 0 || n <= 0 || k <= 0) return -1;
    int mn = (m < n) ? m : n;
    if (k > mn) k = mn;

    double *U  = (double *)malloc((size_t)m * m * sizeof(double));
    double *S  = (double *)malloc((size_t)mn * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U || !S || !Vt) { free(U); free(S); free(Vt); return -1; }

    int ret = hala_svd(A, m, n, U, S, Vt);
    if (ret != 0) { free(U); free(S); free(Vt); return ret; }

    /* Extract first k components */
    for (int i = 0; i < k; ++i) Sk[i] = S[i];

    /* Uk = U[:, :k] (m x k) */
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < k; ++j)
            Uk[i*k+j] = U[i*m+j];

    /* Vtk = Vt[:k, :] (k x n) */
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < n; ++j)
            Vtk[i*n+j] = Vt[i*n+j];

    free(U); free(S); free(Vt);
    return 0;
}

/* ================================================================== */
/*  Part 20: Matrix norms                                              */
/* ================================================================== */

double hala_mat_norm1(const double *A, int m, int n)
{
    if (!A || m <= 0 || n <= 0) return -1.0;
    double mx = 0.0;
    for (int j = 0; j < n; ++j) {
        double s = 0.0;
        for (int i = 0; i < m; ++i) s += fabs(A[i*n+j]);
        if (s > mx) mx = s;
    }
    return mx;
}

double hala_mat_norminf(const double *A, int m, int n)
{
    if (!A || m <= 0 || n <= 0) return -1.0;
    double mx = 0.0;
    for (int i = 0; i < m; ++i) {
        double s = 0.0;
        for (int j = 0; j < n; ++j) s += fabs(A[i*n+j]);
        if (s > mx) mx = s;
    }
    return mx;
}

double hala_mat_normfro(const double *A, int m, int n)
{
    return adv_mat_norm_fro(A, m, n);
}

/** Spectral norm (largest singular value) */
double hala_mat_norm2(const double *A, int m, int n)
{
    if (!A || m <= 0 || n <= 0) return -1.0;
    int mn = (m < n) ? m : n;
    double *U  = (double *)malloc((size_t)m * m * sizeof(double));
    double *S  = (double *)malloc((size_t)mn * sizeof(double));
    double *Vt = (double *)malloc((size_t)n * n * sizeof(double));
    if (!U || !S || !Vt) { free(U); free(S); free(Vt); return -1.0; }

    int ret = hala_svd(A, m, n, U, S, Vt);
    free(U); free(Vt);
    if (ret != 0) { free(S); return -1.0; }
    double s0 = S[0];
    free(S);
    return s0;
}

/* ================================================================== */
/*  Part 21: Determinant via LU                                        */
/* ================================================================== */

double hala_det(const double *A, int n)
{
    if (!A || n <= 0) return 0.0;

    double *LU = (double *)malloc((size_t)n * n * sizeof(double));
    if (!LU) return 0.0;
    adv_mat_copy(A, LU, n, n);

    double det = 1.0;
    int sign = 1;

    for (int k = 0; k < n; ++k) {
        double mx = fabs(LU[k*n+k]); int mi = k;
        for (int i = k+1; i < n; ++i) {
            double v = fabs(LU[i*n+k]);
            if (v > mx) { mx = v; mi = i; }
        }
        if (mx < 1e-30) { free(LU); return 0.0; }
        if (mi != k) {
            for (int j = 0; j < n; ++j) {
                double t = LU[k*n+j]; LU[k*n+j] = LU[mi*n+j]; LU[mi*n+j] = t;
            }
            sign = -sign;
        }
        det *= LU[k*n+k];
        for (int i = k+1; i < n; ++i) {
            double f = LU[i*n+k] / LU[k*n+k];
            for (int j = k+1; j < n; ++j) LU[i*n+j] -= f * LU[k*n+j];
        }
    }

    free(LU);
    return det * sign;
}

/** Log-determinant (for SPD matrices) */
double hala_logdet(const double *A, int n)
{
    if (!A || n <= 0) return -1e30;

    double *LU = (double *)malloc((size_t)n * n * sizeof(double));
    if (!LU) return -1e30;
    adv_mat_copy(A, LU, n, n);

    double logdet = 0.0;
    for (int k = 0; k < n; ++k) {
        double mx = fabs(LU[k*n+k]); int mi = k;
        for (int i = k+1; i < n; ++i) {
            double v = fabs(LU[i*n+k]);
            if (v > mx) { mx = v; mi = i; }
        }
        if (mx < 1e-30) { free(LU); return -1e30; }
        if (mi != k) {
            for (int j = 0; j < n; ++j) {
                double t = LU[k*n+j]; LU[k*n+j] = LU[mi*n+j]; LU[mi*n+j] = t;
            }
        }
        logdet += log(fabs(LU[k*n+k]));
        for (int i = k+1; i < n; ++i) {
            double f = LU[i*n+k] / LU[k*n+k];
            for (int j = k+1; j < n; ++j) LU[i*n+j] -= f * LU[k*n+j];
        }
    }

    free(LU);
    return logdet;
}

/* ================================================================== */
/*  Part 22: Trace and related                                         */
/* ================================================================== */

double hala_trace(const double *A, int n)
{
    if (!A || n <= 0) return 0.0;
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += A[i*n+i];
    return s;
}

/** Trace of A * B (without forming the product) */
double hala_trace_product(const double *A, const double *B, int m, int n)
{
    if (!A || !B || m <= 0 || n <= 0) return 0.0;
    double s = 0.0;
    for (int i = 0; i < m; ++i)
        for (int k = 0; k < n; ++k)
            s += A[i*n+k] * B[k*m+i];
    return s;
}
