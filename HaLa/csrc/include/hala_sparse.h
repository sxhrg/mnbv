/**
 * hala_sparse.h - Sparse matrix library
 */
#ifndef HALA_SPARSE_H
#define HALA_SPARSE_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Sparse formats ─────────────────────────────────────────────── */
typedef struct {
    hala_array_t* data;      /* Non-zero values */
    hala_array_t* indices;   /* Column indices (CSR) or row indices (CSC) */
    hala_array_t* indptr;    /* Row/col pointer array */
    int64_t       nrows;
    int64_t       ncols;
    int64_t       nnz;
    hala_dtype_t  dtype;
    int32_t       refcount;
} hala_sparse_t;

typedef struct {
    hala_array_t* data;
    hala_array_t* row;
    hala_array_t* col;
    int64_t       nrows;
    int64_t       ncols;
    int64_t       nnz;
    hala_dtype_t  dtype;
} hala_coo_t;

/* BSR (Block Sparse Row) format */
typedef struct {
    hala_array_t* data;
    hala_array_t* indices;
    hala_array_t* indptr;
    int64_t       nrows;
    int64_t       ncols;
    int64_t       nnz;
    int32_t       block_size;
    int64_t       nblockrows;
    int64_t       nblockcols;
    hala_dtype_t  dtype;
    int32_t       refcount;
} hala_sparse_bsr_t;

/* ELL (ELLPACK) format */
typedef struct {
    hala_array_t* data;
    hala_array_t* indices;
    int64_t       nrows;
    int64_t       ncols;
    int32_t       max_nnz_per_row;
    hala_dtype_t  dtype;
    int32_t       refcount;
} hala_sparse_ell_t;

/* HYB (Hybrid ELL+COO) format */
typedef struct {
    hala_array_t* ell_data;
    hala_array_t* ell_indices;
    int32_t       max_nnz_per_row;
    hala_array_t* coo_data;
    hala_array_t* coo_row;
    hala_array_t* coo_col;
    int64_t       coo_nnz;
    int64_t       nrows;
    int64_t       ncols;
    hala_dtype_t  dtype;
    int32_t       refcount;
} hala_sparse_hyb_t;

/* ── Lifecycle ──────────────────────────────────────────────────── */
HALA_EXPORT hala_sparse_t* hala_sparse_csr(const hala_array_t* data, const hala_array_t* indices,
                                            const hala_array_t* indptr, int64_t nrows, int64_t ncols);
HALA_EXPORT hala_sparse_t* hala_sparse_csc(const hala_array_t* data, const hala_array_t* indices,
                                            const hala_array_t* indptr, int64_t nrows, int64_t ncols);
HALA_EXPORT hala_coo_t*    hala_sparse_coo(const hala_array_t* data, const hala_array_t* row,
                                            const hala_array_t* col, int64_t nrows, int64_t ncols);
HALA_EXPORT hala_sparse_bsr_t* hala_sparse_bsr(const hala_array_t* data, const hala_array_t* indices,
                                                const hala_array_t* indptr, int64_t nrows, int64_t ncols,
                                                int32_t block_size);
HALA_EXPORT hala_sparse_ell_t* hala_sparse_ell(const hala_array_t* data, const hala_array_t* indices,
                                                int64_t nrows, int64_t ncols, int32_t max_nnz_per_row);
HALA_EXPORT hala_sparse_hyb_t* hala_sparse_hyb(const hala_sparse_ell_t* ell, const hala_coo_t* coo);

HALA_EXPORT hala_sparse_t* hala_sparse_ref(hala_sparse_t* s);
HALA_EXPORT void hala_sparse_unref(hala_sparse_t* s);
HALA_EXPORT void hala_sparse_free(hala_sparse_t* s);
HALA_EXPORT void hala_coo_free(hala_coo_t* s);
HALA_EXPORT void hala_sparse_bsr_free(hala_sparse_bsr_t* bsr);
HALA_EXPORT void hala_sparse_ell_free(hala_sparse_ell_t* ell);
HALA_EXPORT void hala_sparse_hyb_free(hala_sparse_hyb_t* hyb);

HALA_EXPORT hala_handle_t hala_sparse_borrow(hala_sparse_t* s);
HALA_EXPORT hala_handle_t hala_sparse_share(hala_sparse_t* s);
HALA_EXPORT hala_handle_t hala_sparse_borrow_handle(const hala_handle_t* handle);
HALA_EXPORT hala_handle_t hala_sparse_share_handle(const hala_handle_t* handle);

/* ── Conversions ────────────────────────────────────────────────── */
HALA_EXPORT hala_sparse_t* hala_coo_to_csr(const hala_coo_t* coo);
HALA_EXPORT hala_sparse_t* hala_csr_to_csc(const hala_sparse_t* csr);
HALA_EXPORT hala_sparse_t* hala_csc_to_csr(const hala_sparse_t* csc);
HALA_EXPORT hala_sparse_bsr_t* hala_csr_to_bsr(const hala_sparse_t* csr, int32_t block_size);
HALA_EXPORT hala_sparse_ell_t* hala_csr_to_ell(const hala_sparse_t* csr);
HALA_EXPORT hala_array_t*  hala_sparse_to_dense(const hala_sparse_t* s);
HALA_EXPORT hala_sparse_t* hala_dense_to_csr(const hala_array_t* A, double tol);

/* ── Operations ─────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t*  hala_spmv(const hala_sparse_t* A, const hala_array_t* x);
HALA_EXPORT hala_array_t*  hala_spmm(const hala_sparse_t* A, const hala_array_t* B);

/* ── Iterative solvers ──────────────────────────────────────────── */
typedef struct {
    hala_array_t* x;
    int32_t       n_iter;
    double        residual;
    int32_t       converged;
} hala_sparse_solve_result_t;

HALA_EXPORT hala_sparse_solve_result_t hala_sparse_cg(const hala_sparse_t* A, const hala_array_t* b,
                                                       double tol, int32_t maxiter);
HALA_EXPORT hala_sparse_solve_result_t hala_sparse_gmres(const hala_sparse_t* A, const hala_array_t* b,
                                                          int32_t restart, double tol, int32_t maxiter);
HALA_EXPORT hala_sparse_solve_result_t hala_sparse_bicgstab(const hala_sparse_t* A, const hala_array_t* b,
                                                             double tol, int32_t maxiter);

/* ── Direct solvers ─────────────────────────────────────────────── */
typedef struct {
    hala_array_t* L_data;
    hala_array_t* L_indices;
    hala_array_t* L_indptr;
    hala_array_t* U_data;
    hala_array_t* U_indices;
    hala_array_t* U_indptr;
    hala_array_t* perm;
    int64_t       n;
} hala_sparse_lu_t;

typedef struct {
    hala_array_t* L_data;
    hala_array_t* L_indices;
    hala_array_t* L_indptr;
    int64_t       n;
} hala_sparse_cholesky_t;

HALA_EXPORT hala_sparse_lu_t* hala_sparse_lu(const hala_sparse_t* A);
HALA_EXPORT hala_sparse_cholesky_t* hala_sparse_cholesky(const hala_sparse_t* A);
HALA_EXPORT hala_array_t* hala_sparse_lu_solve(const hala_sparse_lu_t* lu, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_sparse_cholesky_solve(const hala_sparse_cholesky_t* chol, const hala_array_t* b);
HALA_EXPORT void hala_sparse_lu_free(hala_sparse_lu_t* lu);
HALA_EXPORT void hala_sparse_cholesky_free(hala_sparse_cholesky_t* chol);

/* ── Preconditioners ────────────────────────────────────────────── */
typedef enum {
    HALA_PRECOND_JACOBI,
    HALA_PRECOND_SSOR,
    HALA_PRECOND_ILU,
    HALA_PRECOND_ICC
} hala_precond_type_t;

typedef struct {
    hala_precond_type_t type;
    hala_array_t* diag;
    hala_array_t* L_data;
    hala_array_t* L_indices;
    hala_array_t* L_indptr;
    hala_array_t* U_data;
    hala_array_t* U_indices;
    hala_array_t* U_indptr;
    double        omega;
    int64_t       n;
} hala_sparse_precond_t;

HALA_EXPORT hala_sparse_precond_t* hala_sparse_precond_jacobi(const hala_sparse_t* A);
HALA_EXPORT hala_sparse_precond_t* hala_sparse_precond_ssor(const hala_sparse_t* A, double omega);
HALA_EXPORT hala_sparse_precond_t* hala_sparse_precond_ilu0(const hala_sparse_t* A);
HALA_EXPORT hala_sparse_precond_t* hala_sparse_precond_icc0(const hala_sparse_t* A);
HALA_EXPORT hala_array_t* hala_sparse_precond_apply(const hala_sparse_precond_t* pc, const hala_array_t* r);
HALA_EXPORT void hala_sparse_precond_free(hala_sparse_precond_t* pc);

/* ── Graph algorithms ───────────────────────────────────────────── */
typedef struct {
    hala_array_t* part;
    int32_t       nparts;
    int64_t       n;
} hala_sparse_partition_t;

HALA_EXPORT hala_array_t* hala_sparse_graph_coloring(const hala_sparse_t* A);
HALA_EXPORT hala_array_t* hala_sparse_cuthill_mckee(const hala_sparse_t* A, int32_t reverse);
HALA_EXPORT hala_array_t* hala_sparse_minimum_degree(const hala_sparse_t* A);
HALA_EXPORT hala_sparse_partition_t* hala_sparse_graph_partition(const hala_sparse_t* A, int32_t nparts);
HALA_EXPORT void hala_sparse_partition_free(hala_sparse_partition_t* partition);
HALA_EXPORT int64_t hala_sparse_bandwidth(const hala_sparse_t* A);
HALA_EXPORT hala_sparse_t* hala_sparse_permute(const hala_sparse_t* A, const hala_array_t* perm);

/* ── Eigensolvers ───────────────────────────────────────────────── */
typedef struct {
    double        eigenvalue;
    hala_array_t* eigenvector;
    int32_t       n_iter;
    double        residual;
    int32_t       converged;
} hala_sparse_eigen_result_t;

HALA_EXPORT hala_sparse_eigen_result_t hala_sparse_power_iteration(const hala_sparse_t* A,
                                                                     double tol, int32_t maxiter);
HALA_EXPORT hala_sparse_eigen_result_t hala_sparse_inverse_power(const hala_sparse_t* A,
                                                                   double shift, double tol, int32_t maxiter);
HALA_EXPORT hala_sparse_eigen_result_t hala_sparse_lanczos(const hala_sparse_t* A,
                                                             int32_t k, double tol, int32_t maxiter);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SPARSE_H */
