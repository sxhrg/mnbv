/**
 * hala_linalg.h - Linear algebra library
 */
#ifndef HALA_LINALG_H
#define HALA_LINALG_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_EIG_NATIVE_CONTRACT_SYMMETRIC_REAL_ONLY 1
#define HALA_QR_NATIVE_MODE_COMPLETE_ONLY 1
#define HALA_QR_NATIVE_WIDE_MATRIX_SUPPORTED 1

/* ── Decompositions ─────────────────────────────────────────────── */

/** LU decomposition with partial pivoting: PA = LU */
typedef struct {
    hala_array_t* L;
    hala_array_t* U;
    hala_array_t* P;    /* Permutation matrix */
    int64_t*      piv;  /* Pivot indices */
    int32_t       n_swaps;
} hala_lu_result_t;

HALA_EXPORT hala_lu_result_t hala_lu(const hala_array_t* A);
HALA_EXPORT void hala_lu_free(hala_lu_result_t* r);

/** QR decomposition with complete-factor ABI: Q:(m,m), R:(m,n). */
typedef struct {
    hala_array_t* Q;
    hala_array_t* R;
} hala_qr_result_t;

/** QR decomposition for any real m x n matrix, always returning complete factors. */
HALA_EXPORT hala_qr_result_t hala_qr(const hala_array_t* A);

/** Economy QR: Q:(m,k), R:(k,n) where k = min(m,n). Saves memory for m >> n. */
HALA_EXPORT hala_qr_result_t hala_qr_econ(const hala_array_t* A);

HALA_EXPORT void hala_qr_free(hala_qr_result_t* r);

/** Cholesky decomposition: A = L * L^T (legacy, lower triangular only) */
HALA_EXPORT hala_array_t* hala_cholesky(const hala_array_t* A);

/** Extended Cholesky with uplo selection, failure position, symmetry check.
 *  uplo: 'L' for A=L*L^T, 'U' for A=U^T*U.
 *  info: 0=success, >0=1-based index of non-positive pivot, <0=input error.
 *  check_sym: if true, verify symmetry before factoring. */
HALA_EXPORT hala_array_t* hala_cholesky_ex(
    const hala_array_t* A, char uplo, int64_t* info, bool check_sym);

/** SVD: A = U * diag(S) * V^T */
typedef struct {
    hala_array_t* U;
    hala_array_t* S;    /* Singular values (1D) */
    hala_array_t* Vt;   /* V transpose */
} hala_svd_result_t;

/** Full SVD: U:(m,m), S:(min(m,n)), Vt:(n,n). */
HALA_EXPORT hala_svd_result_t hala_svd(const hala_array_t* A);

/** Economy SVD: U:(m,k), S:(k), Vt:(k,n) where k = min(m,n). */
HALA_EXPORT hala_svd_result_t hala_svd_econ(const hala_array_t* A);

/** Singular values only (no U/V computation). Returns S as 1D array, U=Vt=NULL. */
HALA_EXPORT hala_svd_result_t hala_svd_values(const hala_array_t* A);

HALA_EXPORT void hala_svd_free(hala_svd_result_t* r);

/** Eigenvalue decomposition with the current symmetric-real native ABI contract. */
typedef struct {
    hala_array_t* values;   /* Real eigenvalues */
    hala_array_t* vectors;  /* Real eigenvectors as columns */
} hala_eig_result_t;

/* General nonsymmetric eig is now supported via Hessenberg QR iteration. */
HALA_EXPORT hala_eig_result_t hala_eig(const hala_array_t* A);
HALA_EXPORT hala_eig_result_t hala_eigh(const hala_array_t* A); /* Symmetric real input only */
HALA_EXPORT void hala_eig_free(hala_eig_result_t* r);

/** LDL decomposition: A = L * D * L^T for symmetric (possibly indefinite) matrices.
 *  L is unit lower triangular, D is diagonal. */
typedef struct {
    hala_array_t* L;        /* Unit lower triangular (n x n) */
    hala_array_t* D;        /* Diagonal entries (1D, length n) */
    int64_t*      piv;      /* Pivot indices (for Bunch-Kaufman, NULL if no pivoting) */
    int32_t       n;        /* Matrix dimension */
    bool          success;  /* true if decomposition succeeded */
} hala_ldl_result_t;

HALA_EXPORT hala_ldl_result_t hala_ldl(const hala_array_t* A);
HALA_EXPORT void hala_ldl_free(hala_ldl_result_t* r);

/** Schur decomposition: A = Q * T * Q^T where T is quasi-upper-triangular.
 *  Real eigenvalues on diagonal, complex pairs in 2x2 blocks. */
typedef struct {
    hala_array_t* T;        /* Quasi-upper-triangular Schur form (n x n) */
    hala_array_t* Q;        /* Orthogonal Schur vectors (n x n) */
    hala_array_t* eig_re;   /* Real parts of eigenvalues (1D, length n) */
    hala_array_t* eig_im;   /* Imaginary parts of eigenvalues (1D, length n) */
} hala_schur_result_t;

HALA_EXPORT hala_schur_result_t hala_schur(const hala_array_t* A);
HALA_EXPORT void hala_schur_free(hala_schur_result_t* r);

/* ── Solvers ────────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_solve(const hala_array_t* A, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_lstsq(const hala_array_t* A, const hala_array_t* b);

/* ── Matrix functions ───────────────────────────────────────────── */
HALA_EXPORT double         hala_det(const hala_array_t* A);
HALA_EXPORT hala_array_t*  hala_inv(const hala_array_t* A);
HALA_EXPORT hala_array_t*  hala_pinv(const hala_array_t* A);
HALA_EXPORT double         hala_norm(const hala_array_t* A, int ord);
HALA_EXPORT double         hala_trace(const hala_array_t* A);
HALA_EXPORT int64_t        hala_rank(const hala_array_t* A, double tol);
HALA_EXPORT double         hala_cond(const hala_array_t* A);

#ifdef __cplusplus
}
#endif

#endif /* HALA_LINALG_H */
