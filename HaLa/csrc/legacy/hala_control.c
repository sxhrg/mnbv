/******************************************************************************
 * hala_control.c - HaLa Control Systems Library
 *
 * Comprehensive control systems: analysis, design, frequency response,
 * system interconnection, discrete-time, nonlinear, adaptive, MPC, robust.
 *
 * Pure C11, no external dependencies. Row-major matrices throughout.
 * Return convention: 0 = success, -1 = failure.
 *
 * Copyright (c) HaLa Project
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define CTRL_MAX_N    32
#define CTRL_MAX_POLY 64
#define CTRL_MAX_PTS  4096
#define CTRL_EPS      1e-15
#define CTRL_TOL      1e-12

/* ================================================================
 *  SECTION 1: INTERNAL LINEAR ALGEBRA HELPERS
 * ================================================================ */

static void mat_zero(double *A, int r, int c)
{ memset(A, 0, (size_t)r * c * sizeof(double)); }

static void mat_eye(double *A, int n)
{ mat_zero(A, n, n); for (int i = 0; i < n; i++) A[i*n+i] = 1.0; }

static void mat_copy(double *dst, const double *src, int r, int c)
{ memcpy(dst, src, (size_t)r * c * sizeof(double)); }

static void mat_add(const double *A, const double *B, double *C, int r, int c)
{ for (int i = 0; i < r*c; i++) C[i] = A[i] + B[i]; }

static void mat_sub(const double *A, const double *B, double *C, int r, int c)
{ for (int i = 0; i < r*c; i++) C[i] = A[i] - B[i]; }

static void mat_mul(const double *A, const double *B, double *C, int r, int k, int c)
{
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++) {
            double s = 0.0;
            for (int l = 0; l < k; l++) s += A[i*k+l] * B[l*c+j];
            C[i*c+j] = s;
        }
}

static void mat_transpose(const double *A, double *AT, int r, int c)
{
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++)
            AT[j*r+i] = A[i*c+j];
}

static void mat_scale(double *A, int r, int c, double s)
{ for (int i = 0; i < r*c; i++) A[i] *= s; }

static double mat_norm_inf(const double *A, int n)
{
    double mx = 0.0;
    for (int i = 0; i < n; i++) {
        double rs = 0.0;
        for (int j = 0; j < n; j++) rs += fabs(A[i*n+j]);
        if (rs > mx) mx = rs;
    }
    return mx;
}

/* Solve Ax=b via Gauss elimination with partial pivoting */
static int mat_solve(double *A, double *b, double *x, int n)
{
    for (int col = 0; col < n; col++) {
        int best = col; double bv = fabs(A[col*n+col]);
        for (int row = col+1; row < n; row++) {
            double v = fabs(A[row*n+col]);
            if (v > bv) { bv = v; best = row; }
        }
        if (bv < CTRL_EPS) return -1;
        if (best != col) {
            for (int j = 0; j < n; j++) {
                double t = A[col*n+j]; A[col*n+j] = A[best*n+j]; A[best*n+j] = t;
            }
            double t = b[col]; b[col] = b[best]; b[best] = t;
        }
        for (int row = col+1; row < n; row++) {
            double f = A[row*n+col] / A[col*n+col];
            for (int j = col; j < n; j++) A[row*n+j] -= f * A[col*n+j];
            b[row] -= f * b[col];
        }
    }
    for (int i = n-1; i >= 0; i--) {
        x[i] = b[i];
        for (int j = i+1; j < n; j++) x[i] -= A[i*n+j] * x[j];
        x[i] /= A[i*n+i];
    }
    return 0;
}

/* Matrix inverse via Gauss-Jordan */
static int mat_inv(const double *A, double *Ainv, int n)
{
    double *W = (double *)malloc(n * 2 * n * sizeof(double));
    if (!W) return -1;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            W[i*2*n+j] = A[i*n+j];
            W[i*2*n+n+j] = (i==j) ? 1.0 : 0.0;
        }
    for (int col = 0; col < n; col++) {
        int best = col; double bv = fabs(W[col*2*n+col]);
        for (int row = col+1; row < n; row++) {
            double v = fabs(W[row*2*n+col]);
            if (v > bv) { bv = v; best = row; }
        }
        if (bv < CTRL_EPS) { free(W); return -1; }
        if (best != col)
            for (int j = 0; j < 2*n; j++) {
                double t = W[col*2*n+j]; W[col*2*n+j] = W[best*2*n+j]; W[best*2*n+j] = t;
            }
        double piv = W[col*2*n+col];
        for (int j = 0; j < 2*n; j++) W[col*2*n+j] /= piv;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double f = W[row*2*n+col];
            for (int j = 0; j < 2*n; j++) W[row*2*n+j] -= f * W[col*2*n+j];
        }
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            Ainv[i*n+j] = W[i*2*n+n+j];
    free(W);
    return 0;
}


/* Matrix exponential: scaling-and-squaring with [6/6] Pade approximation */
static void mat_expm(const double *A, double *E, int n, double t)
{
    if (n == 0) return;
    double *At = (double *)malloc(n*n*sizeof(double));
    double *As = (double *)malloc(n*n*sizeof(double));
    double *As2 = (double *)malloc(n*n*sizeof(double));
    double *As4 = (double *)malloc(n*n*sizeof(double));
    double *As6 = (double *)malloc(n*n*sizeof(double));
    double *U = (double *)malloc(n*n*sizeof(double));
    double *V = (double *)malloc(n*n*sizeof(double));
    double *N_m = (double *)malloc(n*n*sizeof(double));
    double *D_m = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    double *I_n = (double *)malloc(n*n*sizeof(double));
    if (!At||!As||!As2||!As4||!As6||!U||!V||!N_m||!D_m||!tmp||!I_n) {
        free(At);free(As);free(As2);free(As4);free(As6);
        free(U);free(V);free(N_m);free(D_m);free(tmp);free(I_n);
        mat_eye(E, n); return;
    }
    mat_eye(I_n, n);
    for (int i = 0; i < n*n; i++) At[i] = A[i] * t;
    double norm = mat_norm_inf(At, n);
    if (norm < CTRL_EPS) { mat_eye(E, n); goto cleanup_expm; }
    int j = (int)ceil(log2(norm + 1.0));
    if (j < 0) j = 0;
    double scale = 1.0 / (double)(1 << j);
    for (int i = 0; i < n*n; i++) As[i] = At[i] * scale;
    mat_mul(As, As, As2, n, n, n);
    mat_mul(As2, As2, As4, n, n, n);
    mat_mul(As4, As2, As6, n, n, n);
    /* Pade [6/6] coefficients: c[k] = (12-k)! * 6! / (12! * k! * (6-k)!) */
    {
        double f12 = 479001600.0;
        double f6 = 720.0;
        double facts[13]; facts[0] = 1.0;
        for (int i = 1; i <= 12; i++) facts[i] = facts[i-1] * i;
        double c[7];
        for (int k = 0; k <= 6; k++)
            c[k] = facts[12-k] * f6 / (f12 * facts[k] * facts[6-k]);
        mat_mul(As2, As, tmp, n, n, n);
        for (int i = 0; i < n*n; i++)
            U[i] = c[1]*As[i] + c[3]*tmp[i];
        mat_mul(As4, As, tmp, n, n, n);
        for (int i = 0; i < n*n; i++)
            U[i] += c[5]*tmp[i];
        for (int i = 0; i < n*n; i++)
            V[i] = c[0]*I_n[i] + c[2]*As2[i] + c[4]*As4[i] + c[6]*As6[i];
    }
    mat_add(V, U, N_m, n, n);
    mat_sub(V, U, D_m, n, n);
    {
        double *D_copy = (double *)malloc(n*n*sizeof(double));
        double *b_col = (double *)malloc(n*sizeof(double));
        double *x_col = (double *)malloc(n*sizeof(double));
        if (D_copy && b_col && x_col) {
            for (int col = 0; col < n; col++) {
                mat_copy(D_copy, D_m, n, n);
                for (int row = 0; row < n; row++) b_col[row] = N_m[row*n+col];
                if (mat_solve(D_copy, b_col, x_col, n) == 0)
                    for (int row = 0; row < n; row++) E[row*n+col] = x_col[row];
                else { mat_eye(E, n); break; }
            }
        } else mat_eye(E, n);
        free(D_copy); free(b_col); free(x_col);
    }
    for (int s = 0; s < j; s++) {
        mat_mul(E, E, tmp, n, n, n);
        mat_copy(E, tmp, n, n);
    }
cleanup_expm:
    free(At);free(As);free(As2);free(As4);free(As6);
    free(U);free(V);free(N_m);free(D_m);free(tmp);free(I_n);
}

/* Eigenvalues of a real matrix via QR iteration (Schur form) */
static int mat_eig(const double *A, double *re, double *im, int n)
{
    if (n <= 0) return 0;
    if (n == 1) { re[0] = A[0]; im[0] = 0.0; return 0; }
    double *H = (double *)malloc(n*n*sizeof(double));
    double *Q = (double *)malloc(n*n*sizeof(double));
    double *R = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    if (!H||!Q||!R||!tmp) { free(H);free(Q);free(R);free(tmp); return -1; }
    mat_copy(H, A, n, n);
    /* Reduce to upper Hessenberg via Householder */
    for (int col = 0; col < n-2; col++) {
        double *v = (double *)calloc(n, sizeof(double));
        if (!v) continue;
        double norm_v = 0.0;
        for (int i = col+1; i < n; i++) { v[i] = H[i*n+col]; norm_v += v[i]*v[i]; }
        norm_v = sqrt(norm_v);
        if (norm_v < CTRL_EPS) { free(v); continue; }
        double sign = (H[(col+1)*n+col] >= 0) ? 1.0 : -1.0;
        v[col+1] += sign * norm_v;
        double nv2 = 0.0;
        for (int i = col+1; i < n; i++) nv2 += v[i]*v[i];
        if (nv2 < CTRL_EPS) { free(v); continue; }
        double beta = 2.0 / nv2;
        for (int j = 0; j < n; j++) {
            double dot = 0.0;
            for (int i = col+1; i < n; i++) dot += v[i] * H[i*n+j];
            for (int i = col+1; i < n; i++) H[i*n+j] -= beta * v[i] * dot;
        }
        for (int i = 0; i < n; i++) {
            double dot = 0.0;
            for (int j = col+1; j < n; j++) dot += H[i*n+j] * v[j];
            for (int j = col+1; j < n; j++) H[i*n+j] -= beta * dot * v[j];
        }
        free(v);
    }
    /* QR iteration with Wilkinson shift */
    int max_iter = 200 * n;
    int p = n;
    for (int iter = 0; iter < max_iter && p > 1; iter++) {
        for (int i = p-1; i >= 1; i--) {
            if (fabs(H[i*n+i-1]) < CTRL_TOL * (fabs(H[(i-1)*n+i-1]) + fabs(H[i*n+i]))) {
                H[i*n+i-1] = 0.0;
                if (i == p-1) { p--; break; }
            }
        }
        if (p <= 1) break;
        double a11 = H[(p-2)*n+p-2], a12 = H[(p-2)*n+p-1];
        double a21 = H[(p-1)*n+p-2], a22 = H[(p-1)*n+p-1];
        double tr = a11 + a22, det = a11*a22 - a12*a21;
        double disc = tr*tr - 4.0*det;
        double shift;
        if (disc >= 0) {
            double sq = sqrt(disc);
            double e1 = (tr+sq)*0.5, e2 = (tr-sq)*0.5;
            shift = (fabs(e1-a22) < fabs(e2-a22)) ? e1 : e2;
        } else { shift = a22; }
        for (int i = 0; i < p; i++) H[i*n+i] -= shift;
        mat_eye(Q, n); mat_copy(R, H, n, n);
        for (int i = 0; i < p-1; i++) {
            double a = R[i*n+i], b = R[(i+1)*n+i];
            double r = sqrt(a*a + b*b);
            if (r < CTRL_EPS) continue;
            double cs = a/r, sn = b/r;
            for (int j = 0; j < p; j++) {
                double t1 = R[i*n+j], t2 = R[(i+1)*n+j];
                R[i*n+j] = cs*t1 + sn*t2; R[(i+1)*n+j] = -sn*t1 + cs*t2;
            }
            for (int j = 0; j < p; j++) {
                double t1 = Q[j*n+i], t2 = Q[j*n+i+1];
                Q[j*n+i] = cs*t1 + sn*t2; Q[j*n+i+1] = -sn*t1 + cs*t2;
            }
        }
        mat_mul(R, Q, H, n, n, n);
        for (int i = 0; i < p; i++) H[i*n+i] += shift;
    }
    /* Extract eigenvalues from quasi-upper-triangular H */
    int i = 0;
    while (i < n) {
        if (i == n-1 || fabs(H[(i+1)*n+i]) < CTRL_TOL) {
            re[i] = H[i*n+i]; im[i] = 0.0; i++;
        } else {
            double a11 = H[i*n+i], a12 = H[i*n+i+1];
            double a21 = H[(i+1)*n+i], a22 = H[(i+1)*n+i+1];
            double tr = a11+a22, det = a11*a22 - a12*a21;
            double disc = tr*tr - 4.0*det;
            re[i] = tr*0.5; re[i+1] = tr*0.5;
            if (disc < 0) { im[i] = sqrt(-disc)*0.5; im[i+1] = -sqrt(-disc)*0.5; }
            else { im[i] = 0; im[i+1] = 0; re[i] = (tr+sqrt(disc))*0.5; re[i+1] = (tr-sqrt(disc))*0.5; }
            i += 2;
        }
    }
    free(H); free(Q); free(R); free(tmp);
    return 0;
}

/* Polynomial root finding via companion matrix eigenvalues */
static int poly_roots(const double *coeffs, int degree, double *re, double *im)
{
    if (degree <= 0 || fabs(coeffs[0]) < CTRL_EPS) return -1;
    if (degree == 1) { re[0] = -coeffs[1]/coeffs[0]; im[0] = 0.0; return 0; }
    double *C = (double *)calloc(degree*degree, sizeof(double));
    if (!C) return -1;
    for (int i = 0; i < degree; i++)
        C[i] = -coeffs[i+1] / coeffs[0];
    for (int i = 0; i < degree-1; i++)
        C[(i+1)*degree+i] = 1.0;
    int ret = mat_eig(C, re, im, degree);
    free(C);
    return ret;
}

/* Evaluate polynomial at complex point s = sr + j*si */
static void poly_eval_complex(const double *c, int deg, double sr, double si,
                              double *re_out, double *im_out)
{
    /* Horner method for complex evaluation */
    double pr = c[0], pi = 0.0;
    for (int k = 1; k <= deg; k++) {
        double nr = pr*sr - pi*si + c[k];
        double ni = pr*si + pi*sr;
        pr = nr; pi = ni;
    }
    *re_out = pr; *im_out = pi;
}

/* Polynomial multiplication: c = a * b */
static void poly_mul(const double *a, int na, const double *b, int nb,
                     double *c, int *nc)
{
    *nc = na + nb;
    memset(c, 0, (*nc + 1) * sizeof(double));
    for (int i = 0; i <= na; i++)
        for (int j = 0; j <= nb; j++)
            c[i+j] += a[i] * b[j];
}

/* Polynomial addition: c = a + b (both degree-indexed, leading coeff first) */
static void poly_add(const double *a, int na, const double *b, int nb,
                     double *c, int *nc)
{
    *nc = (na > nb) ? na : nb;
    memset(c, 0, (*nc + 1) * sizeof(double));
    int off_a = *nc - na, off_b = *nc - nb;
    for (int i = 0; i <= na; i++) c[off_a + i] += a[i];
    for (int i = 0; i <= nb; i++) c[off_b + i] += b[i];
}

/* ================================================================
 *  SECTION 2: LYAPUNOV AND SYLVESTER EQUATION SOLVERS
 * ================================================================ */

/* Solve continuous Lyapunov equation: A*X + X*A^T + Q = 0
   Uses Bartels-Stewart approach (simplified: direct iteration for small n) */
int hala_lyapunov(const double *A, const double *Q, double *X, int n)
{
    if (n <= 0 || n > CTRL_MAX_N) return -1;
    int nn = n * n;
    /* Build Kronecker system: (I kron A + A kron I) * vec(X) = -vec(Q) */
    double *K = (double *)calloc(nn * nn, sizeof(double));
    double *rhs = (double *)malloc(nn * sizeof(double));
    double *sol = (double *)malloc(nn * sizeof(double));
    if (!K || !rhs || !sol) { free(K); free(rhs); free(sol); return -1; }
    /* K = I kron A + A^T kron I  (for A*X + X*A^T) */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            for (int k = 0; k < n; k++) {
                /* (I kron A): K[i*n+k, i*n+j] += A[k][j] -- but we use row-major vec */
                K[(i*n+k)*nn + i*n+j] += A[k*n+j];
                /* (A^T kron I): K[k*n+i, j*n+i] += A[j][k] */
                K[(k*n+i)*nn + j*n+i] += A[j*n+k];
            }
    for (int i = 0; i < nn; i++) rhs[i] = -Q[i];
    int ret = mat_solve(K, rhs, sol, nn);
    if (ret == 0)
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                X[i*n+j] = sol[i*n+j];
    free(K); free(rhs); free(sol);
    return ret;
}

/* Solve discrete Lyapunov equation: A*X*A^T - X + Q = 0 */
int hala_dlyapunov(const double *A, const double *Q, double *X, int n)
{
    if (n <= 0 || n > CTRL_MAX_N) return -1;
    int nn = n * n;
    /* (A kron A - I) * vec(X) = -vec(Q) */
    double *K = (double *)calloc(nn * nn, sizeof(double));
    double *rhs = (double *)malloc(nn * sizeof(double));
    double *sol = (double *)malloc(nn * sizeof(double));
    if (!K || !rhs || !sol) { free(K); free(rhs); free(sol); return -1; }
    /* A kron A */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            for (int k = 0; k < n; k++)
                for (int l = 0; l < n; l++)
                    K[(i*n+k)*nn + j*n+l] = A[i*n+j] * A[k*n+l];
    /* subtract I */
    for (int i = 0; i < nn; i++) K[i*nn+i] -= 1.0;
    for (int i = 0; i < nn; i++) rhs[i] = -Q[i];
    int ret = mat_solve(K, rhs, sol, nn);
    if (ret == 0)
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                X[i*n+j] = sol[i*n+j];
    free(K); free(rhs); free(sol);
    return ret;
}

/* Solve Sylvester equation: A*X + X*B + C = 0 */
int hala_sylvester(const double *A, const double *B, const double *C,
                   double *X, int n, int m)
{
    if (n <= 0 || m <= 0 || n > CTRL_MAX_N || m > CTRL_MAX_N) return -1;
    int nm = n * m;
    /* (I_m kron A + B^T kron I_n) * vec(X) = -vec(C) */
    double *K = (double *)calloc(nm * nm, sizeof(double));
    double *rhs = (double *)malloc(nm * sizeof(double));
    double *sol = (double *)malloc(nm * sizeof(double));
    if (!K || !rhs || !sol) { free(K); free(rhs); free(sol); return -1; }
    /* I_m kron A */
    for (int j = 0; j < m; j++)
        for (int r = 0; r < n; r++)
            for (int c = 0; c < n; c++)
                K[(j*n+r)*nm + j*n+c] += A[r*n+c];
    /* B^T kron I_n */
    for (int r = 0; r < m; r++)
        for (int c = 0; c < m; c++)
            for (int i = 0; i < n; i++)
                K[(r*n+i)*nm + c*n+i] += B[c*m+r]; /* B^T[r][c] = B[c][r] */
    for (int i = 0; i < nm; i++) rhs[i] = -C[i];
    int ret = mat_solve(K, rhs, sol, nm);
    if (ret == 0) memcpy(X, sol, nm * sizeof(double));
    free(K); free(rhs); free(sol);
    return ret;
}

/* ================================================================
 *  SECTION 3: RICCATI EQUATION SOLVERS
 * ================================================================ */

/* Solve continuous algebraic Riccati equation (CARE):
   A^T*X + X*A - X*B*R^{-1}*B^T*X + Q = 0
   via Newton iteration. */
int hala_care(const double *A, const double *B, const double *Q,
              const double *R, double *X, int n, int m)
{
    if (n <= 0 || m <= 0 || n > CTRL_MAX_N || m > CTRL_MAX_N) return -1;
    double *Rinv = (double *)malloc(m*m*sizeof(double));
    double *BRinv = (double *)malloc(n*m*sizeof(double));
    double *BRinvBt = (double *)malloc(n*n*sizeof(double));
    double *Bt = (double *)malloc(m*n*sizeof(double));
    double *At = (double *)malloc(n*n*sizeof(double));
    double *Xnew = (double *)malloc(n*n*sizeof(double));
    double *AcT = (double *)malloc(n*n*sizeof(double));
    double *XB = (double *)malloc(n*m*sizeof(double));
    double *RHS = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    if (!Rinv||!BRinv||!BRinvBt||!Bt||!At||!Xnew||!AcT||!XB||!RHS||!tmp) {
        free(Rinv);free(BRinv);free(BRinvBt);free(Bt);free(At);
        free(Xnew);free(AcT);free(XB);free(RHS);free(tmp);
        return -1;
    }
    if (mat_inv(R, Rinv, m) != 0) {
        free(Rinv);free(BRinv);free(BRinvBt);free(Bt);free(At);
        free(Xnew);free(AcT);free(XB);free(RHS);free(tmp);
        return -1;
    }
    mat_transpose(B, Bt, n, m);
    mat_transpose(A, At, n, n);
    mat_mul(B, Rinv, BRinv, n, m, m);
    mat_mul(BRinv, Bt, BRinvBt, n, n, n);
    /* Initialize X = Q */
    mat_copy(X, Q, n, n);
    for (int iter = 0; iter < 200; iter++) {
        /* Ac = A - BRinvBt * X */
        mat_mul(BRinvBt, X, tmp, n, n, n);
        /* AcT = (A - BRinvBt*X)^T = At - X^T * BRinvBt^T */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                AcT[i*n+j] = At[i*n+j] - tmp[j*n+i];
        /* RHS = -(Q + X*BRinvBt*X) -- but we solve Lyapunov: AcT*Xnew + Xnew*Ac + Q + X*BRinvBt*X = 0 */
        mat_mul(X, BRinvBt, tmp, n, n, n);
        mat_mul(tmp, X, RHS, n, n, n);
        mat_add(Q, RHS, RHS, n, n);
        /* Solve AcT * Xnew + Xnew * Ac + RHS = 0 using Lyapunov */
        /* Ac = AcT^T */
        double *Ac = (double *)malloc(n*n*sizeof(double));
        if (!Ac) break;
        mat_transpose(AcT, Ac, n, n);
        if (hala_lyapunov(Ac, RHS, Xnew, n) != 0) { free(Ac); break; }
        free(Ac);
        /* Check convergence */
        double diff = 0.0, nrm = 0.0;
        for (int i = 0; i < n*n; i++) {
            diff += fabs(Xnew[i] - X[i]);
            nrm += fabs(Xnew[i]);
        }
        mat_copy(X, Xnew, n, n);
        if (diff < CTRL_TOL * (nrm + 1.0)) break;
    }
    free(Rinv);free(BRinv);free(BRinvBt);free(Bt);free(At);
    free(Xnew);free(AcT);free(XB);free(RHS);free(tmp);
    return 0;
}

/* Solve discrete algebraic Riccati equation (DARE):
   X = A^T*X*A - A^T*X*B*(R + B^T*X*B)^{-1}*B^T*X*A + Q
   via iteration. */
int hala_dare(const double *A, const double *B, const double *Q,
              const double *R, double *X, int n, int m)
{
    if (n <= 0 || m <= 0 || n > CTRL_MAX_N || m > CTRL_MAX_N) return -1;
    double *At = (double *)malloc(n*n*sizeof(double));
    double *Bt = (double *)malloc(m*n*sizeof(double));
    double *XA = (double *)malloc(n*n*sizeof(double));
    double *XB = (double *)malloc(n*m*sizeof(double));
    double *BtXB = (double *)malloc(m*m*sizeof(double));
    double *S = (double *)malloc(m*m*sizeof(double));
    double *Sinv = (double *)malloc(m*m*sizeof(double));
    double *BtXA = (double *)malloc(m*n*sizeof(double));
    double *K = (double *)malloc(m*n*sizeof(double));
    double *AtXA = (double *)malloc(n*n*sizeof(double));
    double *AtXB = (double *)malloc(n*m*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    double *Xnew = (double *)malloc(n*n*sizeof(double));
    if (!At||!Bt||!XA||!XB||!BtXB||!S||!Sinv||!BtXA||!K||!AtXA||!AtXB||!tmp||!Xnew) {
        free(At);free(Bt);free(XA);free(XB);free(BtXB);free(S);free(Sinv);
        free(BtXA);free(K);free(AtXA);free(AtXB);free(tmp);free(Xnew);
        return -1;
    }
    mat_transpose(A, At, n, n);
    mat_transpose(B, Bt, n, m);
    mat_copy(X, Q, n, n);
    for (int iter = 0; iter < 500; iter++) {
        mat_mul(X, A, XA, n, n, n);
        mat_mul(X, B, XB, n, n, m);
        mat_mul(Bt, XB, BtXB, m, n, m);
        mat_add(R, BtXB, S, m, m);
        if (mat_inv(S, Sinv, m) != 0) break;
        mat_mul(Bt, XA, BtXA, m, n, n);
        mat_mul(Sinv, BtXA, K, m, m, n);
        mat_mul(At, XA, AtXA, n, n, n);
        mat_mul(At, XB, AtXB, n, n, m);
        mat_mul(AtXB, K, tmp, n, m, n);
        mat_sub(AtXA, tmp, Xnew, n, n);
        mat_add(Xnew, Q, Xnew, n, n);
        double diff = 0.0, nrm = 0.0;
        for (int i = 0; i < n*n; i++) {
            diff += fabs(Xnew[i] - X[i]);
            nrm += fabs(Xnew[i]);
        }
        mat_copy(X, Xnew, n, n);
        if (diff < CTRL_TOL * (nrm + 1.0)) break;
    }
    free(At);free(Bt);free(XA);free(XB);free(BtXB);free(S);free(Sinv);
    free(BtXA);free(K);free(AtXA);free(AtXB);free(tmp);free(Xnew);
    return 0;
}

/* ================================================================
 *  SECTION 4: STATE-SPACE ANALYSIS
 * ================================================================ */

/* Compute eigenvalues of state matrix A (system poles) */
int hala_ss_poles(const double *A, double *re, double *im, int n)
{
    return mat_eig(A, re, im, n);
}

/* Check stability: all eigenvalues of A have negative real part (continuous) */
int hala_ss_is_stable(const double *A, int n, int *stable)
{
    double *re = (double *)malloc(n * sizeof(double));
    double *im = (double *)malloc(n * sizeof(double));
    if (!re || !im) { free(re); free(im); return -1; }
    if (mat_eig(A, re, im, n) != 0) { free(re); free(im); return -1; }
    *stable = 1;
    for (int i = 0; i < n; i++)
        if (re[i] >= -CTRL_TOL) { *stable = 0; break; }
    free(re); free(im);
    return 0;
}

/* Check discrete stability: all eigenvalues of A inside unit circle */
int hala_ss_is_stable_discrete(const double *A, int n, int *stable)
{
    double *re = (double *)malloc(n * sizeof(double));
    double *im = (double *)malloc(n * sizeof(double));
    if (!re || !im) { free(re); free(im); return -1; }
    if (mat_eig(A, re, im, n) != 0) { free(re); free(im); return -1; }
    *stable = 1;
    for (int i = 0; i < n; i++)
        if (sqrt(re[i]*re[i] + im[i]*im[i]) >= 1.0 - CTRL_TOL) { *stable = 0; break; }
    free(re); free(im);
    return 0;
}

/* Controllability matrix: [B, AB, A^2B, ..., A^{n-1}B] */
int hala_controllability(const double *A, const double *B, double *Ctrb,
                         int n, int m)
{
    if (n <= 0 || m <= 0) return -1;
    /* Ctrb is n x (n*m) */
    double *Ak = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*m*sizeof(double));
    double *AkB = (double *)malloc(n*m*sizeof(double));
    if (!Ak || !tmp || !AkB) { free(Ak); free(tmp); free(AkB); return -1; }
    mat_eye(Ak, n);
    for (int k = 0; k < n; k++) {
        mat_mul(Ak, B, AkB, n, n, m);
        for (int i = 0; i < n; i++)
            for (int j = 0; j < m; j++)
                Ctrb[i*(n*m) + k*m + j] = AkB[i*m+j];
        mat_mul(A, Ak, tmp, n, n, n);
        mat_copy(Ak, tmp, n, n);
    }
    free(Ak); free(tmp); free(AkB);
    return 0;
}

/* Observability matrix: [C; CA; CA^2; ...; CA^{n-1}] */
int hala_observability(const double *A, const double *C, double *Obsv,
                       int n, int p)
{
    if (n <= 0 || p <= 0) return -1;
    /* Obsv is (n*p) x n */
    double *Ak = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    double *CAk = (double *)malloc(p*n*sizeof(double));
    if (!Ak || !tmp || !CAk) { free(Ak); free(tmp); free(CAk); return -1; }
    mat_eye(Ak, n);
    for (int k = 0; k < n; k++) {
        mat_mul(C, Ak, CAk, p, n, n);
        for (int i = 0; i < p; i++)
            for (int j = 0; j < n; j++)
                Obsv[(k*p+i)*n + j] = CAk[i*n+j];
        mat_mul(A, Ak, tmp, n, n, n);
        mat_copy(Ak, tmp, n, n);
    }
    free(Ak); free(tmp); free(CAk);
    return 0;
}

/* Rank of a matrix via SVD-like approach (Gaussian elimination) */
static int mat_rank(const double *A, int r, int c)
{
    int mn = (r < c) ? r : c;
    double *W = (double *)malloc(r * c * sizeof(double));
    if (!W) return -1;
    mat_copy(W, A, r, c);
    int rank = 0;
    for (int col = 0; col < c && rank < r; col++) {
        int best = -1; double bv = CTRL_TOL;
        for (int row = rank; row < r; row++) {
            double v = fabs(W[row*c+col]);
            if (v > bv) { bv = v; best = row; }
        }
        if (best < 0) continue;
        if (best != rank)
            for (int j = 0; j < c; j++) {
                double t = W[rank*c+j]; W[rank*c+j] = W[best*c+j]; W[best*c+j] = t;
            }
        for (int row = rank+1; row < r; row++) {
            double f = W[row*c+col] / W[rank*c+col];
            for (int j = col; j < c; j++) W[row*c+j] -= f * W[rank*c+j];
        }
        rank++;
    }
    free(W);
    return rank;
}

/* Check controllability (rank of controllability matrix == n) */
int hala_is_controllable(const double *A, const double *B, int n, int m, int *ctrl)
{
    double *Ctrb = (double *)malloc(n * n * m * sizeof(double));
    if (!Ctrb) return -1;
    if (hala_controllability(A, B, Ctrb, n, m) != 0) { free(Ctrb); return -1; }
    int r = mat_rank(Ctrb, n, n*m);
    *ctrl = (r == n) ? 1 : 0;
    free(Ctrb);
    return 0;
}

/* Check observability (rank of observability matrix == n) */
int hala_is_observable(const double *A, const double *C, int n, int p, int *obsv)
{
    double *Obsv = (double *)malloc(n * p * n * sizeof(double));
    if (!Obsv) return -1;
    if (hala_observability(A, C, Obsv, n, p) != 0) { free(Obsv); return -1; }
    int r = mat_rank(Obsv, n*p, n);
    *obsv = (r == n) ? 1 : 0;
    free(Obsv);
    return 0;
}

/* State-space to transfer function (SISO): G(s) = C*(sI-A)^{-1}*B + D
   Returns numerator and denominator polynomial coefficients.
   den = det(sI - A), num computed via adjugate. */
int hala_ss2tf(const double *A, const double *B, const double *C, double D,
               double *num, int *num_deg, double *den, int *den_deg, int n)
{
    if (n <= 0 || n > CTRL_MAX_N) return -1;
    /* den = characteristic polynomial of A: det(sI - A) */
    /* Use Faddeev-LeVerrier algorithm */
    double *M = (double *)malloc(n*n*sizeof(double));
    double *AM = (double *)malloc(n*n*sizeof(double));
    double *I_n = (double *)malloc(n*n*sizeof(double));
    if (!M || !AM || !I_n) { free(M); free(AM); free(I_n); return -1; }
    mat_eye(I_n, n);
    den[0] = 1.0;
    mat_eye(M, n);
    for (int k = 1; k <= n; k++) {
        mat_mul(A, M, AM, n, n, n);
        double tr = 0.0;
        for (int i = 0; i < n; i++) tr += AM[i*n+i];
        den[k] = -tr / k;
        /* M = AM + den[k]*I */
        for (int i = 0; i < n*n; i++) M[i] = AM[i] + den[k] * I_n[i];
    }
    *den_deg = n;
    /* num: C * adj(sI-A) * B + D * det(sI-A) */
    /* Simplified: use Faddeev-LeVerrier adjugate matrices */
    /* N_k matrices: N_0 = I, N_k = A*N_{k-1} + den[k]*I */
    /* num[k] = C * N_{n-1-k} * B  (for k = 0..n-1), plus D*den */
    double *Nk = (double *)malloc(n*n*sizeof(double));
    double *ANk = (double *)malloc(n*n*sizeof(double));
    double *Narr = (double *)malloc(n*n*n*sizeof(double)); /* store N_0..N_{n-1} */
    if (!Nk || !ANk || !Narr) { free(M);free(AM);free(I_n);free(Nk);free(ANk);free(Narr); return -1; }
    mat_eye(Nk, n);
    mat_copy(Narr, Nk, n, n); /* N_0 = I */
    for (int k = 1; k < n; k++) {
        mat_mul(A, Nk, ANk, n, n, n);
        for (int i = 0; i < n*n; i++) Nk[i] = ANk[i] + den[k] * I_n[i];
        mat_copy(Narr + k*n*n, Nk, n, n);
    }
    /* num without D contribution */
    double cb_vals[CTRL_MAX_N];
    for (int k = 0; k < n; k++) {
        /* C * N_{n-1-k} * B */
        double *Ni = Narr + (n-1-k)*n*n;
        double val = 0.0;
        for (int i = 0; i < n; i++) {
            double NiB = 0.0;
            for (int j = 0; j < n; j++) NiB += Ni[i*n+j] * B[j];
            val += C[i] * NiB;
        }
        cb_vals[k] = val;
    }
    /* num = cb_vals + D * den */
    *num_deg = n;
    for (int k = 0; k <= n; k++) {
        num[k] = D * den[k];
        if (k < n) num[k] += cb_vals[k];
    }
    /* Trim leading zeros */
    while (*num_deg > 0 && fabs(num[0]) < CTRL_EPS) {
        for (int i = 0; i < *num_deg; i++) num[i] = num[i+1];
        (*num_deg)--;
    }
    free(M); free(AM); free(I_n); free(Nk); free(ANk); free(Narr);
    return 0;
}

/* ================================================================
 *  SECTION 5: TRANSFER FUNCTION ANALYSIS
 * ================================================================ */

/* Transfer function poles (roots of denominator) */
int hala_tf_poles(const double *den, int den_deg, double *re, double *im)
{
    return poly_roots(den, den_deg, re, im);
}

/* Transfer function zeros (roots of numerator) */
int hala_tf_zeros(const double *num, int num_deg, double *re, double *im)
{
    return poly_roots(num, num_deg, re, im);
}

/* Evaluate transfer function at s = jw (frequency response)
   Returns magnitude and phase (radians) */
int hala_tf_freqresp(const double *num, int num_deg,
                     const double *den, int den_deg,
                     double omega, double *mag, double *phase)
{
    double nr, ni, dr, di;
    poly_eval_complex(num, num_deg, 0.0, omega, &nr, &ni);
    poly_eval_complex(den, den_deg, 0.0, omega, &dr, &di);
    double dm2 = dr*dr + di*di;
    if (dm2 < CTRL_EPS) return -1;
    /* G(jw) = (nr+j*ni)/(dr+j*di) */
    double gr = (nr*dr + ni*di) / dm2;
    double gi = (ni*dr - nr*di) / dm2;
    *mag = sqrt(gr*gr + gi*gi);
    *phase = atan2(gi, gr);
    return 0;
}

/* Bode plot data: compute magnitude (dB) and phase (deg) over frequency range */
int hala_bode(const double *num, int num_deg,
              const double *den, int den_deg,
              double w_start, double w_end, int n_pts,
              double *w_out, double *mag_db, double *phase_deg)
{
    if (n_pts <= 0 || n_pts > CTRL_MAX_PTS) return -1;
    if (w_start <= 0 || w_end <= w_start) return -1;
    double log_start = log10(w_start), log_end = log10(w_end);
    for (int i = 0; i < n_pts; i++) {
        double log_w = log_start + (log_end - log_start) * i / (n_pts - 1);
        double w = pow(10.0, log_w);
        w_out[i] = w;
        double mag, phase;
        if (hala_tf_freqresp(num, num_deg, den, den_deg, w, &mag, &phase) != 0)
            return -1;
        mag_db[i] = 20.0 * log10(mag + CTRL_EPS);
        phase_deg[i] = phase * 180.0 / M_PI;
    }
    return 0;
}

/* Nyquist plot data: compute real and imaginary parts of G(jw) */
int hala_nyquist(const double *num, int num_deg,
                 const double *den, int den_deg,
                 double w_start, double w_end, int n_pts,
                 double *w_out, double *re_out, double *im_out)
{
    if (n_pts <= 0 || n_pts > CTRL_MAX_PTS) return -1;
    if (w_start <= 0 || w_end <= w_start) return -1;
    double log_start = log10(w_start), log_end = log10(w_end);
    for (int i = 0; i < n_pts; i++) {
        double log_w = log_start + (log_end - log_start) * i / (n_pts - 1);
        double w = pow(10.0, log_w);
        w_out[i] = w;
        double nr, ni, dr, di;
        poly_eval_complex(num, num_deg, 0.0, w, &nr, &ni);
        poly_eval_complex(den, den_deg, 0.0, w, &dr, &di);
        double dm2 = dr*dr + di*di;
        if (dm2 < CTRL_EPS) return -1;
        re_out[i] = (nr*dr + ni*di) / dm2;
        im_out[i] = (ni*dr - nr*di) / dm2;
    }
    return 0;
}

/* Gain margin and phase margin */
int hala_margins(const double *num, int num_deg,
                 const double *den, int den_deg,
                 double w_start, double w_end, int n_pts,
                 double *gain_margin_db, double *phase_margin_deg,
                 double *wgc, double *wpc)
{
    if (n_pts <= 0 || n_pts > CTRL_MAX_PTS) return -1;
    double log_start = log10(w_start), log_end = log10(w_end);
    /* Find gain crossover (|G|=1) and phase crossover (phase=-180) */
    double prev_mag = 0, prev_phase = 0;
    *gain_margin_db = 1e30; *phase_margin_deg = 1e30;
    *wgc = 0; *wpc = 0;
    int found_gc = 0, found_pc = 0;
    for (int i = 0; i < n_pts; i++) {
        double log_w = log_start + (log_end - log_start) * i / (n_pts - 1);
        double w = pow(10.0, log_w);
        double mag, phase;
        if (hala_tf_freqresp(num, num_deg, den, den_deg, w, &mag, &phase) != 0)
            continue;
        double phase_d = phase * 180.0 / M_PI;
        /* Gain crossover: mag crosses 1.0 */
        if (i > 0 && ((prev_mag - 1.0) * (mag - 1.0) < 0)) {
            /* Interpolate */
            double alpha = (1.0 - prev_mag) / (mag - prev_mag);
            double wgc_i = pow(10.0, log_start + (log_end-log_start)*(i-1+alpha)/(n_pts-1));
            double pm = phase_d + 180.0;
            if (!found_gc || fabs(pm) < fabs(*phase_margin_deg)) {
                *phase_margin_deg = pm;
                *wgc = wgc_i;
                found_gc = 1;
            }
        }
        /* Phase crossover: phase crosses -180 */
        if (i > 0 && ((prev_phase + 180.0) * (phase_d + 180.0) < 0)) {
            double alpha = (-180.0 - prev_phase) / (phase_d - prev_phase);
            double wpc_i = pow(10.0, log_start + (log_end-log_start)*(i-1+alpha)/(n_pts-1));
            double gm = -20.0 * log10(mag + CTRL_EPS);
            if (!found_pc || gm < *gain_margin_db) {
                *gain_margin_db = gm;
                *wpc = wpc_i;
                found_pc = 1;
            }
        }
        prev_mag = mag;
        prev_phase = phase_d;
    }
    return 0;
}

/* DC gain of transfer function: G(0) = num[num_deg] / den[den_deg] */
int hala_tf_dcgain(const double *num, int num_deg,
                   const double *den, int den_deg, double *gain)
{
    if (fabs(den[den_deg]) < CTRL_EPS) return -1;
    *gain = num[num_deg] / den[den_deg];
    return 0;
}

/* ================================================================
 *  SECTION 6: CONTROLLER DESIGN
 * ================================================================ */

/* PID controller: G_c(s) = Kp + Ki/s + Kd*s = (Kd*s^2 + Kp*s + Ki) / s
   Returns numerator and denominator polynomials. */
int hala_pid(double Kp, double Ki, double Kd,
             double *num, int *num_deg, double *den, int *den_deg)
{
    num[0] = Kd; num[1] = Kp; num[2] = Ki;
    *num_deg = 2;
    den[0] = 1.0; den[1] = 0.0;
    *den_deg = 1;
    /* Trim leading zeros in numerator */
    while (*num_deg > 0 && fabs(num[0]) < CTRL_EPS) {
        for (int i = 0; i < *num_deg; i++) num[i] = num[i+1];
        (*num_deg)--;
    }
    return 0;
}

/* PID with filter: Kp + Ki/s + Kd*s/(Tf*s+1)
   num = Kd*s^2 + (Kp*Tf + Kd)*s*... simplified to combined form */
int hala_pid_filter(double Kp, double Ki, double Kd, double Tf,
                    double *num, int *num_deg, double *den, int *den_deg)
{
    /* G = [Kp*(Tf*s+1)*s + Ki*(Tf*s+1) + Kd*s^2] / [s*(Tf*s+1)] */
    /* num = (Kp*Tf+Kd)*s^2 + (Kp+Ki*Tf)*s + Ki */
    num[0] = Kp*Tf + Kd;
    num[1] = Kp + Ki*Tf;
    num[2] = Ki;
    *num_deg = 2;
    /* den = Tf*s^2 + s */
    den[0] = Tf;
    den[1] = 1.0;
    den[2] = 0.0;
    *den_deg = 2;
    while (*num_deg > 0 && fabs(num[0]) < CTRL_EPS) {
        for (int i = 0; i < *num_deg; i++) num[i] = num[i+1];
        (*num_deg)--;
    }
    return 0;
}

/* Lead-lag compensator: G(s) = K * (s + z) / (s + p) */
int hala_lead_lag(double K, double z, double p,
                  double *num, int *num_deg, double *den, int *den_deg)
{
    num[0] = K; num[1] = K * z;
    *num_deg = 1;
    den[0] = 1.0; den[1] = p;
    *den_deg = 1;
    return 0;
}

/* Pole placement via Ackermann formula for SISO systems.
   Given (A, B) and desired poles dp[0..n-1] (real parts only for now),
   compute state feedback gain K such that eig(A - B*K) = dp.
   K is 1 x n output. */
int hala_ackermann(const double *A, const double *B, const double *dp,
                   double *K, int n)
{
    if (n <= 0 || n > CTRL_MAX_N) return -1;
    /* Compute desired characteristic polynomial */
    double poly[CTRL_MAX_POLY];
    poly[0] = 1.0;
    int pdeg = 0;
    for (int i = 0; i < n; i++) {
        /* Multiply by (s - dp[i]) */
        double factor[2] = {1.0, -dp[i]};
        double result[CTRL_MAX_POLY];
        int rdeg;
        poly_mul(poly, pdeg, factor, 1, result, &rdeg);
        memcpy(poly, result, (rdeg+1)*sizeof(double));
        pdeg = rdeg;
    }
    /* phi(A) = poly[0]*A^n + poly[1]*A^{n-1} + ... + poly[n]*I */
    double *phiA = (double *)calloc(n*n, sizeof(double));
    double *Ak = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    if (!phiA || !Ak || !tmp) { free(phiA); free(Ak); free(tmp); return -1; }
    mat_eye(Ak, n); /* A^0 = I */
    for (int k = n; k >= 0; k--) {
        for (int i = 0; i < n*n; i++) phiA[i] += poly[k] * Ak[i];
        if (k > 0) {
            mat_mul(A, Ak, tmp, n, n, n);
            mat_copy(Ak, tmp, n, n);
        }
    }
    /* Controllability matrix */
    double *Ctrb = (double *)malloc(n * n * sizeof(double));
    if (!Ctrb) { free(phiA); free(Ak); free(tmp); return -1; }
    /* Build [B, AB, ..., A^{n-1}B] for single-input */
    double *col = (double *)malloc(n * sizeof(double));
    if (!col) { free(phiA); free(Ak); free(tmp); free(Ctrb); return -1; }
    memcpy(col, B, n*sizeof(double));
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < n; i++) Ctrb[i*n+k] = col[i];
        if (k < n-1) {
            double *nc = (double *)malloc(n*sizeof(double));
            if (!nc) { free(phiA);free(Ak);free(tmp);free(Ctrb);free(col); return -1; }
            for (int i = 0; i < n; i++) {
                nc[i] = 0;
                for (int j = 0; j < n; j++) nc[i] += A[i*n+j] * col[j];
            }
            memcpy(col, nc, n*sizeof(double));
            free(nc);
        }
    }
    /* Ctrb_inv */
    double *Cinv = (double *)malloc(n*n*sizeof(double));
    if (!Cinv) { free(phiA);free(Ak);free(tmp);free(Ctrb);free(col); return -1; }
    if (mat_inv(Ctrb, Cinv, n) != 0) {
        free(phiA);free(Ak);free(tmp);free(Ctrb);free(col);free(Cinv);
        return -1;
    }
    /* K = e_n^T * Cinv * phiA, where e_n = [0,...,0,1] (last row of Cinv) */
    double *CinvPhiA = (double *)malloc(n*n*sizeof(double));
    if (!CinvPhiA) { free(phiA);free(Ak);free(tmp);free(Ctrb);free(col);free(Cinv); return -1; }
    mat_mul(Cinv, phiA, CinvPhiA, n, n, n);
    /* Last row */
    for (int j = 0; j < n; j++) K[j] = CinvPhiA[(n-1)*n+j];
    free(phiA);free(Ak);free(tmp);free(Ctrb);free(col);free(Cinv);free(CinvPhiA);
    return 0;
}

/* LQR: Linear Quadratic Regulator via CARE.
   Computes K = R^{-1} * B^T * X where X solves CARE. */
int hala_lqr(const double *A, const double *B, const double *Q,
             const double *R, double *K, double *X_out, int n, int m)
{
    if (n <= 0 || m <= 0) return -1;
    double *X = (double *)malloc(n*n*sizeof(double));
    double *Rinv = (double *)malloc(m*m*sizeof(double));
    double *Bt = (double *)malloc(m*n*sizeof(double));
    double *BtX = (double *)malloc(m*n*sizeof(double));
    if (!X||!Rinv||!Bt||!BtX) { free(X);free(Rinv);free(Bt);free(BtX); return -1; }
    if (hala_care(A, B, Q, R, X, n, m) != 0) {
        free(X);free(Rinv);free(Bt);free(BtX); return -1;
    }
    if (mat_inv(R, Rinv, m) != 0) {
        free(X);free(Rinv);free(Bt);free(BtX); return -1;
    }
    mat_transpose(B, Bt, n, m);
    mat_mul(Bt, X, BtX, m, n, n);
    mat_mul(Rinv, BtX, K, m, m, n);
    if (X_out) mat_copy(X_out, X, n, n);
    free(X);free(Rinv);free(Bt);free(BtX);
    return 0;
}

/* DLQR: Discrete LQR via DARE */
int hala_dlqr(const double *A, const double *B, const double *Q,
              const double *R, double *K, double *X_out, int n, int m)
{
    if (n <= 0 || m <= 0) return -1;
    double *X = (double *)malloc(n*n*sizeof(double));
    double *Bt = (double *)malloc(m*n*sizeof(double));
    double *BtX = (double *)malloc(m*n*sizeof(double));
    double *BtXB = (double *)malloc(m*m*sizeof(double));
    double *S = (double *)malloc(m*m*sizeof(double));
    double *Sinv = (double *)malloc(m*m*sizeof(double));
    double *BtXA = (double *)malloc(m*n*sizeof(double));
    double *XB = (double *)malloc(n*m*sizeof(double));
    double *XA = (double *)malloc(n*n*sizeof(double));
    if (!X||!Bt||!BtX||!BtXB||!S||!Sinv||!BtXA||!XB||!XA) {
        free(X);free(Bt);free(BtX);free(BtXB);free(S);free(Sinv);
        free(BtXA);free(XB);free(XA); return -1;
    }
    if (hala_dare(A, B, Q, R, X, n, m) != 0) {
        free(X);free(Bt);free(BtX);free(BtXB);free(S);free(Sinv);
        free(BtXA);free(XB);free(XA); return -1;
    }
    mat_transpose(B, Bt, n, m);
    mat_mul(X, B, XB, n, n, m);
    mat_mul(Bt, XB, BtXB, m, n, m);
    mat_add(R, BtXB, S, m, m);
    if (mat_inv(S, Sinv, m) != 0) {
        free(X);free(Bt);free(BtX);free(BtXB);free(S);free(Sinv);
        free(BtXA);free(XB);free(XA); return -1;
    }
    mat_mul(X, A, XA, n, n, n);
    mat_mul(Bt, XA, BtXA, m, n, n);
    mat_mul(Sinv, BtXA, K, m, m, n);
    if (X_out) mat_copy(X_out, X, n, n);
    free(X);free(Bt);free(BtX);free(BtXB);free(S);free(Sinv);
    free(BtXA);free(XB);free(XA);
    return 0;
}

/* ================================================================
 *  SECTION 7: OBSERVER DESIGN
 * ================================================================ */

/* Luenberger observer gain via pole placement (dual of Ackermann).
   Places observer poles at dp[]. L is n x p output.
   For SISO: uses Ackermann on (A^T, C^T). */
int hala_observer_gain(const double *A, const double *C, const double *dp,
                       double *L, int n, int p)
{
    if (p != 1) return -1; /* Only SISO for now */
    double *At = (double *)malloc(n*n*sizeof(double));
    double *Ct = (double *)malloc(n*sizeof(double));
    double *Kt = (double *)malloc(n*sizeof(double));
    if (!At || !Ct || !Kt) { free(At); free(Ct); free(Kt); return -1; }
    mat_transpose(A, At, n, n);
    for (int i = 0; i < n; i++) Ct[i] = C[i]; /* C^T for SISO */
    int ret = hala_ackermann(At, Ct, dp, Kt, n);
    if (ret == 0)
        for (int i = 0; i < n; i++) L[i] = Kt[i]; /* L = K^T */
    free(At); free(Ct); free(Kt);
    return ret;
}

/* Kalman filter gain (steady-state) via CARE on dual system.
   Solves A*P*A^T - P + Q = 0 (process noise Q), then K = P*C^T*(C*P*C^T+R)^{-1}
   For continuous: A*P + P*A^T + Qn = 0, K = P*C^T*Rn^{-1} */
int hala_kalman_gain(const double *A, const double *C,
                     const double *Qn, const double *Rn,
                     double *K, int n, int p)
{
    if (n <= 0 || p <= 0 || n > CTRL_MAX_N || p > CTRL_MAX_N) return -1;
    /* Solve CARE for dual: A^T*P + P*A - P*C^T*Rn^{-1}*C*P + Qn = 0 */
    double *At = (double *)malloc(n*n*sizeof(double));
    double *Ct = (double *)malloc(n*p*sizeof(double));
    double *P = (double *)malloc(n*n*sizeof(double));
    if (!At || !Ct || !P) { free(At); free(Ct); free(P); return -1; }
    mat_transpose(A, At, n, n);
    mat_transpose(C, Ct, p, n); /* Ct is n x p */
    if (hala_care(At, Ct, Qn, Rn, P, n, p) != 0) {
        free(At); free(Ct); free(P); return -1;
    }
    /* K = P * C^T * (C*P*C^T + Rn)^{-1} */
    double *PCt = (double *)malloc(n*p*sizeof(double));
    double *CPCt = (double *)malloc(p*p*sizeof(double));
    double *S = (double *)malloc(p*p*sizeof(double));
    double *Sinv = (double *)malloc(p*p*sizeof(double));
    double *CP = (double *)malloc(p*n*sizeof(double));
    if (!PCt||!CPCt||!S||!Sinv||!CP) {
        free(At);free(Ct);free(P);free(PCt);free(CPCt);free(S);free(Sinv);free(CP);
        return -1;
    }
    mat_mul(P, Ct, PCt, n, n, p);
    mat_mul(C, P, CP, p, n, n);
    mat_mul(CP, Ct, CPCt, p, n, p);
    mat_add(CPCt, Rn, S, p, p);
    if (mat_inv(S, Sinv, p) != 0) {
        free(At);free(Ct);free(P);free(PCt);free(CPCt);free(S);free(Sinv);free(CP);
        return -1;
    }
    mat_mul(PCt, Sinv, K, n, p, p);
    free(At);free(Ct);free(P);free(PCt);free(CPCt);free(S);free(Sinv);free(CP);
    return 0;
}

/* ================================================================
 *  SECTION 8: SYSTEM INTERCONNECTION
 * ================================================================ */

/* Series connection of two SISO transfer functions: G = G2 * G1 */
int hala_tf_series(const double *num1, int nd1, const double *den1, int dd1,
                   const double *num2, int nd2, const double *den2, int dd2,
                   double *num_out, int *nd_out, double *den_out, int *dd_out)
{
    poly_mul(num1, nd1, num2, nd2, num_out, nd_out);
    poly_mul(den1, dd1, den2, dd2, den_out, dd_out);
    return 0;
}

/* Parallel connection: G = G1 + G2 = (n1*d2 + n2*d1) / (d1*d2) */
int hala_tf_parallel(const double *num1, int nd1, const double *den1, int dd1,
                     const double *num2, int nd2, const double *den2, int dd2,
                     double *num_out, int *nd_out, double *den_out, int *dd_out)
{
    double t1[CTRL_MAX_POLY], t2[CTRL_MAX_POLY];
    int td1, td2;
    poly_mul(num1, nd1, den2, dd2, t1, &td1);
    poly_mul(num2, nd2, den1, dd1, t2, &td2);
    poly_add(t1, td1, t2, td2, num_out, nd_out);
    poly_mul(den1, dd1, den2, dd2, den_out, dd_out);
    return 0;
}

/* Negative feedback: G_cl = G1 / (1 + G1*G2)
   = (n1*d2) / (d1*d2 + n1*n2) */
int hala_tf_feedback(const double *num1, int nd1, const double *den1, int dd1,
                     const double *num2, int nd2, const double *den2, int dd2,
                     double *num_out, int *nd_out, double *den_out, int *dd_out)
{
    /* Numerator: n1 * d2 */
    poly_mul(num1, nd1, den2, dd2, num_out, nd_out);
    /* Denominator: d1*d2 + n1*n2 */
    double t1[CTRL_MAX_POLY], t2[CTRL_MAX_POLY];
    int td1, td2;
    poly_mul(den1, dd1, den2, dd2, t1, &td1);
    poly_mul(num1, nd1, num2, nd2, t2, &td2);
    poly_add(t1, td1, t2, td2, den_out, dd_out);
    return 0;
}

/* Unity feedback: G_cl = G / (1 + G) */
int hala_tf_unity_feedback(const double *num, int nd, const double *den, int dd,
                           double *num_out, int *nd_out, double *den_out, int *dd_out)
{
    double unity_num[1] = {1.0};
    double unity_den[1] = {1.0};
    return hala_tf_feedback(num, nd, den, dd, unity_num, 0, unity_den, 0,
                            num_out, nd_out, den_out, dd_out);
}

/* ================================================================
 *  SECTION 9: TIME-DOMAIN SIMULATION
 * ================================================================ */

/* Simulate continuous LTI state-space: dx/dt = Ax + Bu, y = Cx + Du
   using RK4 integration. */
int hala_ss_simulate(const double *A, const double *B, const double *C,
                     const double *D, const double *x0,
                     const double *u_data,
                     double dt, int n_steps,
                     double *t_out, double *y_out, double *x_out,
                     int n, int m, int p)
{
    if (n <= 0 || m <= 0 || p <= 0 || n_steps <= 0) return -1;
    double *x = (double *)malloc(n * sizeof(double));
    double *k1 = (double *)malloc(n * sizeof(double));
    double *k2 = (double *)malloc(n * sizeof(double));
    double *k3 = (double *)malloc(n * sizeof(double));
    double *k4 = (double *)malloc(n * sizeof(double));
    double *xt = (double *)malloc(n * sizeof(double));
    if (!x||!k1||!k2||!k3||!k4||!xt) {
        free(x);free(k1);free(k2);free(k3);free(k4);free(xt);
        return -1;
    }
    memcpy(x, x0, n * sizeof(double));
    for (int step = 0; step < n_steps; step++) {
        const double *u = u_data + step * m;
        double t = step * dt;
        t_out[step] = t;
        for (int i = 0; i < p; i++) {
            double yi = 0.0;
            for (int j = 0; j < n; j++) yi += C[i*n+j] * x[j];
            for (int j = 0; j < m; j++) yi += D[i*m+j] * u[j];
            y_out[step*p+i] = yi;
        }
        if (x_out) memcpy(x_out + step*n, x, n*sizeof(double));
        for (int i = 0; i < n; i++) {
            k1[i] = 0;
            for (int j = 0; j < n; j++) k1[i] += A[i*n+j] * x[j];
            for (int j = 0; j < m; j++) k1[i] += B[i*m+j] * u[j];
        }
        for (int i = 0; i < n; i++) xt[i] = x[i] + 0.5*dt*k1[i];
        for (int i = 0; i < n; i++) {
            k2[i] = 0;
            for (int j = 0; j < n; j++) k2[i] += A[i*n+j] * xt[j];
            for (int j = 0; j < m; j++) k2[i] += B[i*m+j] * u[j];
        }
        for (int i = 0; i < n; i++) xt[i] = x[i] + 0.5*dt*k2[i];
        for (int i = 0; i < n; i++) {
            k3[i] = 0;
            for (int j = 0; j < n; j++) k3[i] += A[i*n+j] * xt[j];
            for (int j = 0; j < m; j++) k3[i] += B[i*m+j] * u[j];
        }
        for (int i = 0; i < n; i++) xt[i] = x[i] + dt*k3[i];
        for (int i = 0; i < n; i++) {
            k4[i] = 0;
            for (int j = 0; j < n; j++) k4[i] += A[i*n+j] * xt[j];
            for (int j = 0; j < m; j++) k4[i] += B[i*m+j] * u[j];
        }
        for (int i = 0; i < n; i++)
            x[i] += dt/6.0 * (k1[i] + 2*k2[i] + 2*k3[i] + k4[i]);
    }
    free(x);free(k1);free(k2);free(k3);free(k4);free(xt);
    return 0;
}

/* Step response of SISO state-space system */
int hala_step_response(const double *A, const double *B, const double *C,
                       double D, double dt, int n_steps,
                       double *t_out, double *y_out, int n)
{
    double *x0 = (double *)calloc(n, sizeof(double));
    double *u_data = (double *)malloc(n_steps * sizeof(double));
    double D_mat = D;
    if (!x0 || !u_data) { free(x0); free(u_data); return -1; }
    for (int i = 0; i < n_steps; i++) u_data[i] = 1.0;
    int ret = hala_ss_simulate(A, B, C, &D_mat, x0, u_data, dt, n_steps,
                               t_out, y_out, NULL, n, 1, 1);
    free(x0); free(u_data);
    return ret;
}

/* Impulse response of SISO state-space system */
int hala_impulse_response(const double *A, const double *B, const double *C,
                          double D, double dt, int n_steps,
                          double *t_out, double *y_out, int n)
{
    double *x0 = (double *)calloc(n, sizeof(double));
    double *u_data = (double *)calloc(n_steps, sizeof(double));
    double D_mat = D;
    if (!x0 || !u_data) { free(x0); free(u_data); return -1; }
    u_data[0] = 1.0 / dt;
    int ret = hala_ss_simulate(A, B, C, &D_mat, x0, u_data, dt, n_steps,
                               t_out, y_out, NULL, n, 1, 1);
    free(x0); free(u_data);
    return ret;
}

/* ================================================================
 *  SECTION 10: DISCRETIZATION
 * ================================================================ */

/* Continuous to discrete via ZOH (zero-order hold).
   Ad = expm(A*T), Bd = A^{-1}*(Ad - I)*B */
int hala_c2d_zoh(const double *A, const double *B, double T,
                 double *Ad, double *Bd, int n, int m)
{
    if (n <= 0 || m <= 0) return -1;
    mat_expm(A, Ad, n, T);
    double *Ainv = (double *)malloc(n*n*sizeof(double));
    double *AdmI = (double *)malloc(n*n*sizeof(double));
    double *tmp = (double *)malloc(n*n*sizeof(double));
    if (!Ainv || !AdmI || !tmp) { free(Ainv); free(AdmI); free(tmp); return -1; }
    mat_copy(AdmI, Ad, n, n);
    for (int i = 0; i < n; i++) AdmI[i*n+i] -= 1.0;
    if (mat_inv(A, Ainv, n) == 0) {
        mat_mul(Ainv, AdmI, tmp, n, n, n);
        mat_mul(tmp, B, Bd, n, n, m);
    } else {
        /* Series approximation */
        double *Ak = (double *)malloc(n*n*sizeof(double));
        double *sum = (double *)calloc(n*n, sizeof(double));
        double *t2 = (double *)malloc(n*n*sizeof(double));
        if (Ak && sum && t2) {
            mat_eye(Ak, n);
            double Tk = T;
            double fact = 1.0;
            for (int k = 0; k < 20; k++) {
                for (int i = 0; i < n*n; i++) sum[i] += Tk / fact * Ak[i];
                mat_mul(A, Ak, t2, n, n, n);
                mat_copy(Ak, t2, n, n);
                Tk *= T;
                fact *= (k + 2);
            }
            mat_mul(sum, B, Bd, n, n, m);
        }
        free(Ak); free(sum); free(t2);
    }
    free(Ainv); free(AdmI); free(tmp);
    return 0;
}

/* Continuous to discrete via Tustin (bilinear) transform for transfer functions.
   s = 2/T * (z-1)/(z+1) */
int hala_c2d_tustin(const double *num_c, int nd_c, const double *den_c, int dd_c,
                    double T, double *num_d, int *nd_d, double *den_d, int *dd_d)
{
    int max_deg = (nd_c > dd_c) ? nd_c : dd_c;
    double alpha = 2.0 / T;
    double num_z[CTRL_MAX_POLY], den_z[CTRL_MAX_POLY];
    memset(num_z, 0, sizeof(num_z));
    memset(den_z, 0, sizeof(den_z));
    for (int poly_idx = 0; poly_idx < 2; poly_idx++) {
        const double *coeffs = (poly_idx == 0) ? num_c : den_c;
        int deg = (poly_idx == 0) ? nd_c : dd_c;
        double *out = (poly_idx == 0) ? num_z : den_z;
        for (int k = 0; k <= deg; k++) {
            int power = deg - k;
            double coeff = coeffs[k] * pow(alpha, power);
            double zm1[CTRL_MAX_POLY], zp1[CTRL_MAX_POLY], conv[CTRL_MAX_POLY];
            memset(zm1, 0, sizeof(zm1)); memset(zp1, 0, sizeof(zp1));
            zm1[0] = 1.0; int zm1_deg = 0;
            for (int i = 0; i < power; i++) {
                double factor[2] = {1.0, -1.0};
                double res[CTRL_MAX_POLY]; int rd;
                poly_mul(zm1, zm1_deg, factor, 1, res, &rd);
                memcpy(zm1, res, (rd+1)*sizeof(double));
                zm1_deg = rd;
            }
            zp1[0] = 1.0; int zp1_deg = 0;
            for (int i = 0; i < max_deg - power; i++) {
                double factor[2] = {1.0, 1.0};
                double res[CTRL_MAX_POLY]; int rd;
                poly_mul(zp1, zp1_deg, factor, 1, res, &rd);
                memcpy(zp1, res, (rd+1)*sizeof(double));
                zp1_deg = rd;
            }
            memset(conv, 0, sizeof(conv));
            int conv_deg;
            poly_mul(zm1, zm1_deg, zp1, zp1_deg, conv, &conv_deg);
            for (int i = 0; i <= conv_deg && i <= max_deg; i++)
                out[i] += coeff * conv[i];
        }
    }
    *nd_d = max_deg; *dd_d = max_deg;
    memcpy(num_d, num_z, (max_deg+1)*sizeof(double));
    memcpy(den_d, den_z, (max_deg+1)*sizeof(double));
    if (fabs(den_d[0]) > CTRL_EPS) {
        double s = den_d[0];
        for (int i = 0; i <= *dd_d; i++) den_d[i] /= s;
        for (int i = 0; i <= *nd_d; i++) num_d[i] /= s;
    }
    return 0;
}

/* Discrete to continuous via inverse Tustin: s = 2/T * (z-1)/(z+1) => z = (1+sT/2)/(1-sT/2) */
int hala_d2c_tustin(const double *num_d, int nd_d, const double *den_d, int dd_d,
                    double T, double *num_c, int *nd_c, double *den_c, int *dd_c)
{
    /* Substitute z = (1 + s*T/2) / (1 - s*T/2) */
    int max_deg = (nd_d > dd_d) ? nd_d : dd_d;
    double ht = T * 0.5;
    double num_s[CTRL_MAX_POLY], den_s[CTRL_MAX_POLY];
    memset(num_s, 0, sizeof(num_s));
    memset(den_s, 0, sizeof(den_s));
    for (int poly_idx = 0; poly_idx < 2; poly_idx++) {
        const double *coeffs = (poly_idx == 0) ? num_d : den_d;
        int deg = (poly_idx == 0) ? nd_d : dd_d;
        double *out = (poly_idx == 0) ? num_s : den_s;
        for (int k = 0; k <= deg; k++) {
            int power = deg - k;
            double coeff = coeffs[k];
            /* (1+ht*s)^power * (1-ht*s)^{max_deg-power} */
            double p1[CTRL_MAX_POLY], p2[CTRL_MAX_POLY], conv[CTRL_MAX_POLY];
            memset(p1, 0, sizeof(p1)); memset(p2, 0, sizeof(p2));
            p1[0] = 1.0; int p1_deg = 0;
            for (int i = 0; i < power; i++) {
                double factor[2] = {ht, 1.0}; /* ht*s + 1 */
                double res[CTRL_MAX_POLY]; int rd;
                poly_mul(p1, p1_deg, factor, 1, res, &rd);
                memcpy(p1, res, (rd+1)*sizeof(double));
                p1_deg = rd;
            }
            p2[0] = 1.0; int p2_deg = 0;
            for (int i = 0; i < max_deg - power; i++) {
                double factor[2] = {-ht, 1.0}; /* -ht*s + 1 */
                double res[CTRL_MAX_POLY]; int rd;
                poly_mul(p2, p2_deg, factor, 1, res, &rd);
                memcpy(p2, res, (rd+1)*sizeof(double));
                p2_deg = rd;
            }
            memset(conv, 0, sizeof(conv));
            int conv_deg;
            poly_mul(p1, p1_deg, p2, p2_deg, conv, &conv_deg);
            for (int i = 0; i <= conv_deg && i <= max_deg; i++)
                out[i] += coeff * conv[i];
        }
    }
    *nd_c = max_deg; *dd_c = max_deg;
    memcpy(num_c, num_s, (max_deg+1)*sizeof(double));
    memcpy(den_c, den_s, (max_deg+1)*sizeof(double));
    if (fabs(den_c[0]) > CTRL_EPS) {
        double s = den_c[0];
        for (int i = 0; i <= *dd_c; i++) den_c[i] /= s;
        for (int i = 0; i <= *nd_c; i++) num_c[i] /= s;
    }
    return 0;
}

/* ================================================================
 *  SECTION 11: ROOT LOCUS
 * ================================================================ */

/* Compute root locus: find roots of den(s) + K*num(s) = 0 for varying K.
   K_vals[i] are the gain values, roots_re/im[i*den_deg + j] are the roots. */
int hala_root_locus(const double *num, int num_deg,
                    const double *den, int den_deg,
                    const double *K_vals, int n_K,
                    double *roots_re, double *roots_im)
{
    if (num_deg > den_deg) return -1;
    for (int ki = 0; ki < n_K; ki++) {
        double K = K_vals[ki];
        /* Characteristic polynomial: den + K*num */
        double poly[CTRL_MAX_POLY];
        memset(poly, 0, sizeof(poly));
        /* Align polynomials to same degree (den_deg) */
        for (int i = 0; i <= den_deg; i++) poly[i] = den[i];
        int offset = den_deg - num_deg;
        for (int i = 0; i <= num_deg; i++) poly[offset + i] += K * num[i];
        double *re = roots_re + ki * den_deg;
        double *im = roots_im + ki * den_deg;
        if (poly_roots(poly, den_deg, re, im) != 0) {
            for (int j = 0; j < den_deg; j++) { re[j] = 0; im[j] = 0; }
        }
    }
    return 0;
}

/* ================================================================
 *  SECTION 12: ROBUST CONTROL (H-infinity simplified)
 * ================================================================ */

/* Compute H-infinity norm of a transfer function (peak of |G(jw)|).
   Uses bisection on frequency grid. */
int hala_hinf_norm(const double *num, int num_deg,
                   const double *den, int den_deg,
                   double w_start, double w_end, int n_pts,
                   double *hinf_norm)
{
    if (n_pts <= 0) return -1;
    double log_start = log10(w_start), log_end = log10(w_end);
    double max_mag = 0.0;
    for (int i = 0; i < n_pts; i++) {
        double log_w = log_start + (log_end - log_start) * i / (n_pts - 1);
        double w = pow(10.0, log_w);
        double mag, phase;
        if (hala_tf_freqresp(num, num_deg, den, den_deg, w, &mag, &phase) == 0) {
            if (mag > max_mag) max_mag = mag;
        }
    }
    *hinf_norm = max_mag;
    return 0;
}

/* Compute H2 norm of a stable SISO system via Parseval (numerical integration) */
int hala_h2_norm(const double *num, int num_deg,
                 const double *den, int den_deg,
                 double w_start, double w_end, int n_pts,
                 double *h2_norm)
{
    if (n_pts <= 2) return -1;
    double log_start = log10(w_start), log_end = log10(w_end);
    double integral = 0.0;
    double prev_w = 0, prev_mag2 = 0;
    for (int i = 0; i < n_pts; i++) {
        double log_w = log_start + (log_end - log_start) * i / (n_pts - 1);
        double w = pow(10.0, log_w);
        double mag, phase;
        if (hala_tf_freqresp(num, num_deg, den, den_deg, w, &mag, &phase) != 0)
            return -1;
        double mag2 = mag * mag;
        if (i > 0)
            integral += 0.5 * (prev_mag2 + mag2) * (w - prev_w);
        prev_w = w; prev_mag2 = mag2;
    }
    *h2_norm = sqrt(integral / M_PI);
    return 0;
}

/* ================================================================
 *  SECTION 13: MODEL PREDICTIVE CONTROL (MPC)
 * ================================================================ */

/* Simple unconstrained MPC for discrete LTI: x[k+1] = A*x[k] + B*u[k]
   Minimizes sum_{i=0}^{Np-1} x^T*Q*x + u^T*R*u over horizon Np.
   Returns first control input u_opt (m x 1). */
int hala_mpc_unconstrained(const double *A, const double *B,
                           const double *Q, const double *R,
                           const double *x0, int n, int m, int Np,
                           double *u_opt)
{
    if (n <= 0 || m <= 0 || Np <= 0) return -1;
    if (n > CTRL_MAX_N || m > CTRL_MAX_N || Np > 50) return -1;
    int Nm = Np * m;
    int Nn = Np * n;
    /* Build prediction matrices: X = Psi*x0 + Theta*U */
    /* Psi = [A; A^2; ...; A^Np] (Nn x n) */
    /* Theta = [B 0 ... 0; AB B ... 0; ...; A^{Np-1}B ... B] (Nn x Nm) */
    double *Psi = (double *)calloc(Nn * n, sizeof(double));
    double *Theta = (double *)calloc(Nn * Nm, sizeof(double));
    double *Ak = (double *)malloc(n*n*sizeof(double));
    double *tmp_nn = (double *)malloc(n*n*sizeof(double));
    double *AkB = (double *)malloc(n*m*sizeof(double));
    if (!Psi||!Theta||!Ak||!tmp_nn||!AkB) {
        free(Psi);free(Theta);free(Ak);free(tmp_nn);free(AkB);
        return -1;
    }
    mat_eye(Ak, n);
    for (int k = 0; k < Np; k++) {
        mat_mul(A, Ak, tmp_nn, n, n, n);
        mat_copy(Ak, tmp_nn, n, n);
        /* Psi row block k: A^{k+1} */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                Psi[(k*n+i)*n+j] = Ak[i*n+j];
        /* Theta: block (k, j) = A^{k-j} * B for j <= k */
        double *Apow = (double *)malloc(n*n*sizeof(double));
        double *tmp2 = (double *)malloc(n*n*sizeof(double));
        if (!Apow || !tmp2) { free(Apow); free(tmp2); break; }
        mat_eye(Apow, n);
        for (int j = k; j >= 0; j--) {
            mat_mul(Apow, B, AkB, n, n, m);
            for (int ii = 0; ii < n; ii++)
                for (int jj = 0; jj < m; jj++)
                    Theta[(k*n+ii)*Nm + j*m+jj] = AkB[ii*m+jj];
            mat_mul(A, Apow, tmp2, n, n, n);
            mat_copy(Apow, tmp2, n, n);
        }
        free(Apow); free(tmp2);
    }
    /* Build block diagonal Q_bar (Nn x Nn) and R_bar (Nm x Nm) */
    double *Qbar = (double *)calloc(Nn*Nn, sizeof(double));
    double *Rbar = (double *)calloc(Nm*Nm, sizeof(double));
    if (!Qbar || !Rbar) {
        free(Psi);free(Theta);free(Ak);free(tmp_nn);free(AkB);
        free(Qbar);free(Rbar);
        return -1;
    }
    for (int k = 0; k < Np; k++) {
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                Qbar[(k*n+i)*Nn + k*n+j] = Q[i*n+j];
        for (int i = 0; i < m; i++)
            for (int j = 0; j < m; j++)
                Rbar[(k*m+i)*Nm + k*m+j] = R[i*m+j];
    }
    /* H = Theta^T * Qbar * Theta + Rbar */
    double *TtQ = (double *)malloc(Nm*Nn*sizeof(double));
    double *H = (double *)malloc(Nm*Nm*sizeof(double));
    double *Tt = (double *)malloc(Nm*Nn*sizeof(double));
    if (!TtQ || !H || !Tt) {
        free(Psi);free(Theta);free(Ak);free(tmp_nn);free(AkB);
        free(Qbar);free(Rbar);free(TtQ);free(H);free(Tt);
        return -1;
    }
    mat_transpose(Theta, Tt, Nn, Nm);
    mat_mul(Tt, Qbar, TtQ, Nm, Nn, Nn);
    mat_mul(TtQ, Theta, H, Nm, Nn, Nm);
    mat_add(H, Rbar, H, Nm, Nm);
    /* f = Theta^T * Qbar * Psi * x0 */
    double *QP = (double *)malloc(Nn*n*sizeof(double));
    double *TtQP = (double *)malloc(Nm*n*sizeof(double));
    double *f_vec = (double *)malloc(Nm*sizeof(double));
    double *U_opt = (double *)malloc(Nm*sizeof(double));
    if (!QP || !TtQP || !f_vec || !U_opt) {
        free(Psi);free(Theta);free(Ak);free(tmp_nn);free(AkB);
        free(Qbar);free(Rbar);free(TtQ);free(H);free(Tt);
        free(QP);free(TtQP);free(f_vec);free(U_opt);
        return -1;
    }
    mat_mul(Qbar, Psi, QP, Nn, Nn, n);
    mat_mul(Tt, QP, TtQP, Nm, Nn, n);
    /* f = TtQP * x0 */
    for (int i = 0; i < Nm; i++) {
        f_vec[i] = 0;
        for (int j = 0; j < n; j++) f_vec[i] += TtQP[i*n+j] * x0[j];
    }
    /* Solve H * U = -f */
    for (int i = 0; i < Nm; i++) f_vec[i] = -f_vec[i];
    double *H_copy = (double *)malloc(Nm*Nm*sizeof(double));
    if (!H_copy) {
        free(Psi);free(Theta);free(Ak);free(tmp_nn);free(AkB);
        free(Qbar);free(Rbar);free(TtQ);free(H);free(Tt);
        free(QP);free(TtQP);free(f_vec);free(U_opt);free(H_copy);
        return -1;
    }
    mat_copy(H_copy, H, Nm, Nm);
    int ret = mat_solve(H_copy, f_vec, U_opt, Nm);
    if (ret == 0)
        memcpy(u_opt, U_opt, m * sizeof(double));
    free(Psi);free(Theta);free(Ak);free(tmp_nn);free(AkB);
    free(Qbar);free(Rbar);free(TtQ);free(H);free(Tt);
    free(QP);free(TtQP);free(f_vec);free(U_opt);free(H_copy);
    return ret;
}

/* ================================================================
 *  SECTION 14: ADAPTIVE CONTROL
 * ================================================================ */

/* Model Reference Adaptive Control (MRAC) - single step update.
   Updates parameter theta using MIT rule:
   theta_new = theta - gamma * e * x
   where e = y - y_ref, x is regressor vector. */
int hala_mrac_update(double *theta, const double *x, double y, double y_ref,
                     double gamma, int n_params)
{
    if (n_params <= 0) return -1;
    double e = y - y_ref;
    for (int i = 0; i < n_params; i++)
        theta[i] -= gamma * e * x[i];
    return 0;
}

/* Recursive Least Squares (RLS) parameter estimation.
   Updates theta and covariance P given new data (phi, y).
   theta is n x 1, P is n x n, phi is n x 1 regressor, y is scalar output.
   lambda is forgetting factor (0 < lambda <= 1). */
int hala_rls_update(double *theta, double *P, const double *phi,
                    double y, double lambda, int n)
{
    if (n <= 0 || n > CTRL_MAX_N || lambda <= 0) return -1;
    /* K = P*phi / (lambda + phi^T*P*phi) */
    double *Pphi = (double *)malloc(n * sizeof(double));
    double *K = (double *)malloc(n * sizeof(double));
    if (!Pphi || !K) { free(Pphi); free(K); return -1; }
    for (int i = 0; i < n; i++) {
        Pphi[i] = 0;
        for (int j = 0; j < n; j++) Pphi[i] += P[i*n+j] * phi[j];
    }
    double phiTPphi = 0;
    for (int i = 0; i < n; i++) phiTPphi += phi[i] * Pphi[i];
    double denom = lambda + phiTPphi;
    if (fabs(denom) < CTRL_EPS) { free(Pphi); free(K); return -1; }
    for (int i = 0; i < n; i++) K[i] = Pphi[i] / denom;
    /* e = y - phi^T * theta */
    double e = y;
    for (int i = 0; i < n; i++) e -= phi[i] * theta[i];
    /* theta += K * e */
    for (int i = 0; i < n; i++) theta[i] += K[i] * e;
    /* P = (P - K*phi^T*P) / lambda */
    double *KphiTP = (double *)malloc(n*n*sizeof(double));
    if (!KphiTP) { free(Pphi); free(K); return -1; }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            KphiTP[i*n+j] = K[i] * Pphi[j]; /* K * (P*phi)^T = K * Pphi^T ... need phi^T*P */
    /* Actually: K * phi^T * P => row i, col j = K[i] * sum_k phi[k]*P[k*n+j] */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            double val = 0;
            for (int k = 0; k < n; k++) val += phi[k] * P[k*n+j];
            KphiTP[i*n+j] = K[i] * val;
        }
    for (int i = 0; i < n*n; i++)
        P[i] = (P[i] - KphiTP[i]) / lambda;
    free(Pphi); free(K); free(KphiTP);
    return 0;
}

/* ================================================================
 *  SECTION 15: NONLINEAR CONTROL UTILITIES
 * ================================================================ */

/* Describing function for saturation nonlinearity.
   N(A) = (2/pi) * (arcsin(d/A) + (d/A)*sqrt(1-(d/A)^2)) for A > d
   N(A) = 1 for A <= d
   where d is the saturation limit and A is the input amplitude. */
int hala_describing_fn_saturation(double A, double d, double *N)
{
    if (A <= 0 || d <= 0) return -1;
    if (A <= d) { *N = 1.0; return 0; }
    double ratio = d / A;
    *N = (2.0 / M_PI) * (asin(ratio) + ratio * sqrt(1.0 - ratio*ratio));
    return 0;
}

/* Describing function for dead-zone nonlinearity.
   N(A) = 1 - (2/pi)*(arcsin(d/A) + (d/A)*sqrt(1-(d/A)^2)) for A > d
   N(A) = 0 for A <= d */
int hala_describing_fn_deadzone(double A, double d, double *N)
{
    if (A <= 0 || d <= 0) return -1;
    if (A <= d) { *N = 0.0; return 0; }
    double ratio = d / A;
    *N = 1.0 - (2.0 / M_PI) * (asin(ratio) + ratio * sqrt(1.0 - ratio*ratio));
    return 0;
}

/* Describing function for relay (on-off) nonlinearity.
   N(A) = 4*M / (pi*A) where M is relay amplitude. */
int hala_describing_fn_relay(double A, double M, double *N)
{
    if (A <= 0) return -1;
    *N = 4.0 * M / (M_PI * A);
    return 0;
}

/* Linearize a nonlinear system dx/dt = f(x,u) around operating point (x0, u0).
   Uses numerical Jacobian (central differences).
   f_func: function pointer that computes f(x, u, f_out, n, m, user_data).
   A_lin (n x n), B_lin (n x m) are output Jacobians. */
int hala_linearize(void (*f_func)(const double *x, const double *u,
                                   double *f_out, int n, int m, void *data),
                   const double *x0, const double *u0,
                   double *A_lin, double *B_lin,
                   int n, int m, double delta, void *user_data)
{
    if (n <= 0 || m <= 0 || delta <= 0) return -1;
    double *xp = (double *)malloc(n * sizeof(double));
    double *xm = (double *)malloc(n * sizeof(double));
    double *up = (double *)malloc(m * sizeof(double));
    double *um = (double *)malloc(m * sizeof(double));
    double *fp = (double *)malloc(n * sizeof(double));
    double *fm = (double *)malloc(n * sizeof(double));
    if (!xp||!xm||!up||!um||!fp||!fm) {
        free(xp);free(xm);free(up);free(um);free(fp);free(fm);
        return -1;
    }
    /* A = df/dx */
    for (int j = 0; j < n; j++) {
        memcpy(xp, x0, n*sizeof(double));
        memcpy(xm, x0, n*sizeof(double));
        xp[j] += delta;
        xm[j] -= delta;
        f_func(xp, u0, fp, n, m, user_data);
        f_func(xm, u0, fm, n, m, user_data);
        for (int i = 0; i < n; i++)
            A_lin[i*n+j] = (fp[i] - fm[i]) / (2.0 * delta);
    }
    /* B = df/du */
    for (int j = 0; j < m; j++) {
        memcpy(up, u0, m*sizeof(double));
        memcpy(um, u0, m*sizeof(double));
        up[j] += delta;
        um[j] -= delta;
        f_func(x0, up, fp, n, m, user_data);
        f_func(x0, um, fm, n, m, user_data);
        for (int i = 0; i < n; i++)
            B_lin[i*m+j] = (fp[i] - fm[i]) / (2.0 * delta);
    }
    free(xp);free(xm);free(up);free(um);free(fp);free(fm);
    return 0;
}

/* ================================================================
 *  SECTION 16: SYSTEM NORMS AND GRAMIANS
 * ================================================================ */

/* Controllability Gramian: solve A*Wc + Wc*A^T + B*B^T = 0 */
int hala_ctrl_gramian(const double *A, const double *B, double *Wc, int n, int m)
{
    double *Bt = (double *)malloc(m*n*sizeof(double));
    double *BBt = (double *)malloc(n*n*sizeof(double));
    if (!Bt || !BBt) { free(Bt); free(BBt); return -1; }
    mat_transpose(B, Bt, n, m);
    mat_mul(B, Bt, BBt, n, m, n);
    int ret = hala_lyapunov(A, BBt, Wc, n);
    free(Bt); free(BBt);
    return ret;
}

/* Observability Gramian: solve A^T*Wo + Wo*A + C^T*C = 0 */
int hala_obsv_gramian(const double *A, const double *C, double *Wo, int n, int p)
{
    double *At = (double *)malloc(n*n*sizeof(double));
    double *Ct = (double *)malloc(n*p*sizeof(double));
    double *CtC = (double *)malloc(n*n*sizeof(double));
    if (!At || !Ct || !CtC) { free(At); free(Ct); free(CtC); return -1; }
    mat_transpose(A, At, n, n);
    mat_transpose(C, Ct, p, n);
    mat_mul(Ct, C, CtC, n, p, n);
    int ret = hala_lyapunov(At, CtC, Wo, n);
    free(At); free(Ct); free(CtC);
    return ret;
}

/* ================================================================
 *  SECTION 17: BALANCED REALIZATION (TRUNCATION)
 * ================================================================ */

/* Compute Hankel singular values from Gramians Wc, Wo.
   hsv[i] = sqrt(eigenvalues of Wc*Wo)). */
int hala_hankel_sv(const double *Wc, const double *Wo, double *hsv, int n)
{
    double *WcWo = (double *)malloc(n*n*sizeof(double));
    double *re = (double *)malloc(n*sizeof(double));
    double *im = (double *)malloc(n*sizeof(double));
    if (!WcWo || !re || !im) { free(WcWo); free(re); free(im); return -1; }
    mat_mul(Wc, Wo, WcWo, n, n, n);
    if (mat_eig(WcWo, re, im, n) != 0) { free(WcWo); free(re); free(im); return -1; }
    for (int i = 0; i < n; i++)
        hsv[i] = sqrt(fabs(re[i]));
    /* Sort descending */
    for (int i = 0; i < n-1; i++)
        for (int j = i+1; j < n; j++)
            if (hsv[j] > hsv[i]) { double t = hsv[i]; hsv[i] = hsv[j]; hsv[j] = t; }
    free(WcWo); free(re); free(im);
    return 0;
}

/* ================================================================
 *  SECTION 18: DISCRETE-TIME SIMULATION
 * ================================================================ */

/* Simulate discrete LTI: x[k+1] = A*x[k] + B*u[k], y[k] = C*x[k] + D*u[k] */
int hala_dss_simulate(const double *A, const double *B, const double *C,
                      const double *D, const double *x0,
                      const double *u_data, int n_steps,
                      double *y_out, double *x_out,
                      int n, int m, int p)
{
    if (n <= 0 || m <= 0 || p <= 0 || n_steps <= 0) return -1;
    double *x = (double *)malloc(n * sizeof(double));
    double *xnew = (double *)malloc(n * sizeof(double));
    if (!x || !xnew) { free(x); free(xnew); return -1; }
    memcpy(x, x0, n * sizeof(double));
    for (int k = 0; k < n_steps; k++) {
        const double *u = u_data + k * m;
        /* y = Cx + Du */
        for (int i = 0; i < p; i++) {
            double yi = 0.0;
            for (int j = 0; j < n; j++) yi += C[i*n+j] * x[j];
            for (int j = 0; j < m; j++) yi += D[i*m+j] * u[j];
            y_out[k*p+i] = yi;
        }
        if (x_out) memcpy(x_out + k*n, x, n*sizeof(double));
        /* x_new = Ax + Bu */
        for (int i = 0; i < n; i++) {
            xnew[i] = 0;
            for (int j = 0; j < n; j++) xnew[i] += A[i*n+j] * x[j];
            for (int j = 0; j < m; j++) xnew[i] += B[i*m+j] * u[j];
        }
        memcpy(x, xnew, n*sizeof(double));
    }
    free(x); free(xnew);
    return 0;
}

/* Discrete step response */
int hala_dstep_response(const double *A, const double *B, const double *C,
                        double D, int n_steps, double *y_out, int n)
{
    double *x0 = (double *)calloc(n, sizeof(double));
    double *u_data = (double *)malloc(n_steps * sizeof(double));
    double D_mat = D;
    if (!x0 || !u_data) { free(x0); free(u_data); return -1; }
    for (int i = 0; i < n_steps; i++) u_data[i] = 1.0;
    int ret = hala_dss_simulate(A, B, C, &D_mat, x0, u_data, n_steps,
                                y_out, NULL, n, 1, 1);
    free(x0); free(u_data);
    return ret;
}

/* ================================================================
 *  SECTION 19: SENSITIVITY FUNCTIONS
 * ================================================================ */

/* Sensitivity function S(jw) = 1 / (1 + L(jw)) where L = G*K (loop TF) */
int hala_sensitivity(const double *num_L, int nd_L, const double *den_L, int dd_L,
                     double omega, double *mag_S, double *phase_S)
{
    double nr, ni, dr, di;
    poly_eval_complex(num_L, nd_L, 0.0, omega, &nr, &ni);
    poly_eval_complex(den_L, dd_L, 0.0, omega, &dr, &di);
    /* 1 + L = (dr + nr + j*(di + ni)) / (dr + j*di) */
    /* S = (dr + j*di) / (dr + nr + j*(di + ni)) */
    double sr = dr, si = di;
    double tr = dr + nr, ti = di + ni;
    double tm2 = tr*tr + ti*ti;
    if (tm2 < CTRL_EPS) return -1;
    double gr = (sr*tr + si*ti) / tm2;
    double gi = (si*tr - sr*ti) / tm2;
    *mag_S = sqrt(gr*gr + gi*gi);
    *phase_S = atan2(gi, gr);
    return 0;
}

/* Complementary sensitivity T(jw) = L(jw) / (1 + L(jw)) */
int hala_comp_sensitivity(const double *num_L, int nd_L, const double *den_L, int dd_L,
                          double omega, double *mag_T, double *phase_T)
{
    double nr, ni, dr, di;
    poly_eval_complex(num_L, nd_L, 0.0, omega, &nr, &ni);
    poly_eval_complex(den_L, dd_L, 0.0, omega, &dr, &di);
    /* T = L/(1+L) = (nr+j*ni) / (dr+nr + j*(di+ni)) */
    double tr = dr + nr, ti = di + ni;
    double tm2 = tr*tr + ti*ti;
    if (tm2 < CTRL_EPS) return -1;
    double gr = (nr*tr + ni*ti) / tm2;
    double gi = (ni*tr - nr*ti) / tm2;
    *mag_T = sqrt(gr*gr + gi*gi);
    *phase_T = atan2(gi, gr);
    return 0;
}

/* ================================================================
 *  SECTION 20: MISCELLANEOUS UTILITIES
 * ================================================================ */

/* Compute damping ratio and natural frequency from complex pole pair */
int hala_pole_damp(double re, double im, double *wn, double *zeta)
{
    *wn = sqrt(re*re + im*im);
    if (*wn < CTRL_EPS) { *zeta = 0; return 0; }
    *zeta = -re / (*wn);
    return 0;
}

/* Second-order system parameters from wn and zeta:
   G(s) = wn^2 / (s^2 + 2*zeta*wn*s + wn^2) */
int hala_second_order(double wn, double zeta,
                      double *num, int *num_deg, double *den, int *den_deg)
{
    num[0] = wn * wn;
    *num_deg = 0;
    den[0] = 1.0;
    den[1] = 2.0 * zeta * wn;
    den[2] = wn * wn;
    *den_deg = 2;
    return 0;
}

/* Time-domain specifications from step response data */
int hala_step_info(const double *t, const double *y, int n_pts,
                   double *rise_time, double *settling_time,
                   double *overshoot_pct, double *peak_time, double *steady_state)
{
    if (n_pts <= 1) return -1;
    /* Estimate steady-state as last value */
    double yss = y[n_pts - 1];
    *steady_state = yss;
    if (fabs(yss) < CTRL_EPS) return -1;
    /* Rise time: 10% to 90% of steady state */
    double y10 = 0.1 * yss, y90 = 0.9 * yss;
    double t10 = 0, t90 = 0;
    int found10 = 0, found90 = 0;
    for (int i = 1; i < n_pts; i++) {
        if (!found10 && y[i] >= y10 && y[i-1] < y10) {
            double alpha = (y10 - y[i-1]) / (y[i] - y[i-1]);
            t10 = t[i-1] + alpha * (t[i] - t[i-1]);
            found10 = 1;
        }
        if (!found90 && y[i] >= y90 && y[i-1] < y90) {
            double alpha = (y90 - y[i-1]) / (y[i] - y[i-1]);
            t90 = t[i-1] + alpha * (t[i] - t[i-1]);
            found90 = 1;
        }
    }
    *rise_time = (found10 && found90) ? (t90 - t10) : -1;
    /* Peak and overshoot */
    double ypeak = y[0], tpeak = t[0];
    for (int i = 1; i < n_pts; i++) {
        if (y[i] > ypeak) { ypeak = y[i]; tpeak = t[i]; }
    }
    *peak_time = tpeak;
    *overshoot_pct = (yss != 0) ? (ypeak - yss) / yss * 100.0 : 0;
    if (*overshoot_pct < 0) *overshoot_pct = 0;
    /* Settling time: last time |y - yss| > 2% of yss */
    double tol = 0.02 * fabs(yss);
    *settling_time = t[n_pts - 1];
    for (int i = n_pts - 1; i >= 0; i--) {
        if (fabs(y[i] - yss) > tol) {
            *settling_time = (i < n_pts - 1) ? t[i+1] : t[i];
            break;
        }
    }
    return 0;
}

/* Nichols chart data: compute open-loop magnitude (dB) vs phase (deg) */
int hala_nichols(const double *num, int num_deg,
                 const double *den, int den_deg,
                 double w_start, double w_end, int n_pts,
                 double *mag_db, double *phase_deg)
{
    if (n_pts <= 0 || n_pts > CTRL_MAX_PTS) return -1;
    double log_start = log10(w_start), log_end = log10(w_end);
    for (int i = 0; i < n_pts; i++) {
        double log_w = log_start + (log_end - log_start) * i / (n_pts - 1);
        double w = pow(10.0, log_w);
        double mag, phase;
        if (hala_tf_freqresp(num, num_deg, den, den_deg, w, &mag, &phase) != 0)
            return -1;
        mag_db[i] = 20.0 * log10(mag + CTRL_EPS);
        phase_deg[i] = phase * 180.0 / M_PI;
    }
    return 0;
}

/* Minimal realization: remove uncontrollable/unobservable modes.
   Simplified version: checks if system is already minimal. */
int hala_is_minimal(const double *A, const double *B, const double *C,
                    int n, int m, int p, int *minimal)
{
    int ctrl = 0, obsv = 0;
    if (hala_is_controllable(A, B, n, m, &ctrl) != 0) return -1;
    if (hala_is_observable(A, C, n, p, &obsv) != 0) return -1;
    *minimal = (ctrl && obsv) ? 1 : 0;
    return 0;
}

