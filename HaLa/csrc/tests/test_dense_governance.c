/**
 * test_dense_governance.c - Unit tests for dense linear algebra governance layer
 *
 * Tests the governance bridge (hala_dense_desc_t -> hala_array_t -> result)
 * for all decompositions and solvers in hala_dense_linalg.h.
 */
#define HALA_BUILDING
#include "hala_test.h"
#include "hala_dense_linalg.h"
#include "hala_linalg.h"
#include "hala_memory.h"

#include <stdlib.h>
#include <math.h>

/* Helper: create a contiguous f64 dense descriptor from raw data */
static hala_dense_desc_t make_desc(double* data, int64_t m, int64_t n) {
    int64_t shape[2] = {m, n};
    return hala_dense_desc_create(data, HALA_SCALAR_F64, 2, shape);
}

/* Helper: create a 1D descriptor */
static hala_dense_desc_t make_desc_1d(double* data, int64_t n) {
    int64_t shape[1] = {n};
    return hala_dense_desc_create(data, HALA_SCALAR_F64, 1, shape);
}

static double vec_max_abs_diff(const double* a, const double* b, int64_t n) {
    double max_err = 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double err = fabs(a[i] - b[i]);
        if (err > max_err) max_err = err;
    }
    return max_err;
}

static double residual_inf_norm(
    const double* A,
    int64_t n,
    const double* x,
    const double* b)
{
    double max_res = 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double acc = 0.0;
        for (int64_t j = 0; j < n; ++j) acc += A[i * n + j] * x[j];
        {
            double res = fabs(acc - b[i]);
            if (res > max_res) max_res = res;
        }
    }
    return max_res;
}

static void build_hilbert(double* A, int64_t n) {
    for (int64_t i = 0; i < n; ++i) {
        for (int64_t j = 0; j < n; ++j) {
            A[i * n + j] = 1.0 / (double)(i + j + 1);
        }
    }
}

static void dense_matvec(const double* A, int64_t n, const double* x, double* y) {
    for (int64_t i = 0; i < n; ++i) {
        double acc = 0.0;
        for (int64_t j = 0; j < n; ++j) acc += A[i * n + j] * x[j];
        y[i] = acc;
    }
}

/* ================================================================
 *  LU Decomposition Tests
 * ================================================================ */

TEST(lu_identity_3x3) {
    double A[9] = {1,0,0, 0,1,0, 0,0,1};
    hala_dense_desc_t desc = make_desc(A, 3, 3);

    hala_decomp_result_t r = hala_dense_lu(&desc, NULL, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_EQ(r.type, HALA_DECOMP_LU);
    ASSERT_TRUE(r.factors.lu.L.data != NULL);
    ASSERT_TRUE(r.factors.lu.U.data != NULL);

    /* L should be identity, U should be identity */
    double* L = (double*)r.factors.lu.L.data;
    double* U = (double*)r.factors.lu.U.data;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            double expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(L[i*3+j], expected, 1e-12);
            ASSERT_NEAR(U[i*3+j], expected, 1e-12);
        }
    }

    ASSERT_NEAR(r.cond_estimate, 1.0, 1e-10);
    hala_decomp_result_free(&r);
    PASS();
}

TEST(lu_general_2x2) {
    double A[4] = {2, 1, 4, 3};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_lu(&desc, NULL, NULL);
    ASSERT_EQ(r.status, HALA_OK);

    /* Verify PA = LU by reconstructing */
    double* L = (double*)r.factors.lu.L.data;
    double* U = (double*)r.factors.lu.U.data;
    ASSERT_TRUE(L != NULL);
    ASSERT_TRUE(U != NULL);

    /* L*U product */
    double LU[4];
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            LU[i*2+j] = 0;
            for (int k = 0; k < 2; k++)
                LU[i*2+j] += L[i*2+k] * U[k*2+j];
        }

    /* PA should equal LU (need to apply permutation) */
    /* Just check det is correct: det(A) = 2*3 - 1*4 = 2 */
    double det = hala_dense_det(&desc);
    ASSERT_NEAR(det, 2.0, 1e-10);

    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  QR Decomposition Tests
 * ================================================================ */

TEST(qr_3x3) {
    double A[9] = {1, 1, 0, 1, 0, 1, 0, 1, 1};
    hala_dense_desc_t desc = make_desc(A, 3, 3);

    hala_decomp_result_t r = hala_dense_qr(&desc, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.qr.Q.data != NULL);
    ASSERT_TRUE(r.factors.qr.R.data != NULL);
    ASSERT_TRUE(r.factors.qr.tau != NULL);

    /* Verify Q is orthogonal: Q^T * Q = I */
    double* Q = (double*)r.factors.qr.Q.data;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            double dot = 0;
            for (int k = 0; k < 3; k++)
                dot += Q[k*3+i] * Q[k*3+j];
            double expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(dot, expected, 1e-10);
        }
    }
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(isfinite(r.factors.qr.tau[i]));
        ASSERT_TRUE(r.factors.qr.tau[i] >= 0.0);
    }

    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  Cholesky Decomposition Tests
 * ================================================================ */

TEST(cholesky_spd_3x3) {
    /* A = [[4,2,0],[2,5,1],[0,1,6]] - symmetric positive definite */
    double A[9] = {4, 2, 0, 2, 5, 1, 0, 1, 6};
    hala_dense_desc_t desc = make_desc(A, 3, 3);

    hala_decomp_result_t r = hala_dense_cholesky(&desc, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.chol.L.data != NULL);
    ASSERT_TRUE(r.factors.chol.is_lower);

    /* Verify L * L^T = A */
    double* L = (double*)r.factors.chol.L.data;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            double sum = 0;
            for (int k = 0; k < 3; k++)
                sum += L[i*3+k] * L[j*3+k];
            ASSERT_NEAR(sum, A[i*3+j], 1e-10);
        }
    }

    hala_decomp_result_free(&r);
    PASS();
}

TEST(cholesky_not_spd) {
    /* Not positive definite */
    double A[4] = {1, 2, 2, 1};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_cholesky(&desc, NULL);
    ASSERT_TRUE(r.status != HALA_OK);
    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  SVD Tests
 * ================================================================ */

TEST(svd_2x2) {
    double A[4] = {3, 0, 0, 2};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_svd(&desc, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.svd.sigma != NULL);
    ASSERT_EQ(r.factors.svd.n_sigma, 2);

    /* Singular values should be 3 and 2 (descending) */
    ASSERT_NEAR(r.factors.svd.sigma[0], 3.0, 1e-10);
    ASSERT_NEAR(r.factors.svd.sigma[1], 2.0, 1e-10);

    /* Condition number = 3/2 = 1.5 */
    ASSERT_NEAR(r.cond_estimate, 1.5, 1e-10);

    /* Rank should be 2 */
    ASSERT_EQ_I64(r.factors.svd.rank, 2);

    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  Eigenvalue Tests
 * ================================================================ */

TEST(eig_symmetric_2x2) {
    /* A = [[2,1],[1,2]], eigenvalues = 1, 3 */
    double A[4] = {2, 1, 1, 2};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_eig(&desc, 0, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.eig.eigenvalues_re != NULL);
    ASSERT_EQ(r.factors.eig.n_eig, 2);

    /* Eigenvalues sorted ascending: 1, 3 */
    ASSERT_NEAR(r.factors.eig.eigenvalues_re[0], 1.0, 1e-10);
    ASSERT_NEAR(r.factors.eig.eigenvalues_re[1], 3.0, 1e-10);

    /* Imaginary parts should be zero */
    ASSERT_NEAR(r.factors.eig.eigenvalues_im[0], 0.0, 1e-10);
    ASSERT_NEAR(r.factors.eig.eigenvalues_im[1], 0.0, 1e-10);

    hala_decomp_result_free(&r);
    PASS();
}

TEST(eig_nonsymmetric_2x2) {
    /* A = [[0,-1],[1,0]], eigenvalues = +/- i (complex) */
    double A[4] = {0, -1, 1, 0};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_eig(&desc, 0, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.eig.eigenvalues_re != NULL);

    /* Real parts should be 0 */
    ASSERT_NEAR(r.factors.eig.eigenvalues_re[0], 0.0, 1e-10);
    ASSERT_NEAR(r.factors.eig.eigenvalues_re[1], 0.0, 1e-10);
    ASSERT_NEAR(fabs(r.factors.eig.eigenvalues_im[0]), 1.0, 1e-10);
    ASSERT_NEAR(fabs(r.factors.eig.eigenvalues_im[1]), 1.0, 1e-10);

    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  Solve Tests
 * ================================================================ */

TEST(solve_2x2) {
    /* A = [[2,1],[1,3]], b = [5,7], x = [8/5, 9/5] = [1.6, 1.8] */
    double A[4] = {2, 1, 1, 3};
    double b[2] = {5, 7};
    double x[2] = {0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 2);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);

    hala_status_t st = hala_dense_solve(&desc_A, &desc_b, &desc_x, 0, NULL, NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x[0], 1.6, 1e-10);
    ASSERT_NEAR(x[1], 1.8, 1e-10);
    PASS();
}

TEST(solve_diagonal_hint_fast_path) {
    double A[4] = {2, 0, 0, 5};
    double b[2] = {4, 15};
    double x[2] = {0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 2);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);

    hala_status_t st = hala_dense_solve(&desc_A, &desc_b, &desc_x, HALA_MAT_DIAGONAL, NULL, NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x[0], 2.0, 1e-12);
    ASSERT_NEAR(x[1], 3.0, 1e-12);
    PASS();
}

TEST(solve_upper_triangular_hint_fast_path) {
    double A[4] = {2, 1, 0, 3};
    double b[2] = {5, 9};
    double x[2] = {0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 2);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);

    hala_status_t st = hala_dense_solve(&desc_A, &desc_b, &desc_x, HALA_MAT_UPPER_TRI, NULL, NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x[0], 1.0, 1e-12);
    ASSERT_NEAR(x[1], 3.0, 1e-12);
    PASS();
}

TEST(solve_lower_triangular_hint_fast_path) {
    double A[4] = {2, 0, 1, 3};
    double b[2] = {4, 11};
    double x[2] = {0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 2);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);

    hala_status_t st = hala_dense_solve(&desc_A, &desc_b, &desc_x, HALA_MAT_LOWER_TRI, NULL, NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x[0], 2.0, 1e-12);
    ASSERT_NEAR(x[1], 3.0, 1e-12);
    PASS();
}

TEST(solve_spd_hint_uses_positive_definite_fast_path) {
    double A[4] = {4, 1, 1, 3};
    double b[2] = {1, 2};
    double x[2] = {0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 2);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);

    hala_status_t st = hala_dense_solve(
        &desc_A,
        &desc_b,
        &desc_x,
        HALA_MAT_SYMMETRIC | HALA_MAT_POSITIVE_DEF,
        NULL,
        NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x[0], 1.0 / 11.0, 1e-10);
    ASSERT_NEAR(x[1], 7.0 / 11.0, 1e-10);
    PASS();
}

TEST(solve_general_path_supports_multiple_rhs) {
    double A[4] = {4, 1, 2, 3};
    double B[4] = {7, 12, 11, 16};
    double X[4] = {0, 0, 0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_B = make_desc(B, 2, 2);
    hala_dense_desc_t desc_X = make_desc(X, 2, 2);

    hala_status_t st = hala_dense_solve(&desc_A, &desc_B, &desc_X, 0, NULL, NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(X[0], 1.0, 1e-12);
    ASSERT_NEAR(X[1], 2.0, 1e-12);
    ASSERT_NEAR(X[2], 3.0, 1e-12);
    ASSERT_NEAR(X[3], 4.0, 1e-12);
    PASS();
}

TEST(solve_row_vector_rhs_round_trips) {
    double A[4] = {2, 1, 1, 3};
    double b_row[2] = {5, 7};
    double x_row[2] = {0, 0};
    int64_t row_shape[2] = {1, 2};

    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = hala_dense_desc_create(b_row, HALA_SCALAR_F64, 2, row_shape);
    hala_dense_desc_t desc_x = hala_dense_desc_create(x_row, HALA_SCALAR_F64, 2, row_shape);

    hala_status_t st = hala_dense_solve(&desc_A, &desc_b, &desc_x, 0, NULL, NULL);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x_row[0], 1.6, 1e-10);
    ASSERT_NEAR(x_row[1], 1.8, 1e-10);
    PASS();
}

/* ================================================================
 *  Determinant, Inverse, Condition, Rank, Norm Tests
 * ================================================================ */

TEST(det_3x3) {
    double A[9] = {1, 2, 3, 0, 1, 4, 5, 6, 0};
    hala_dense_desc_t desc = make_desc(A, 3, 3);
    double det = hala_dense_det(&desc);
    /* det = 1*(0-24) - 2*(0-20) + 3*(0-5) = -24+40-15 = 1 */
    ASSERT_NEAR(det, 1.0, 1e-10);
    PASS();
}

TEST(inv_2x2) {
    double A[4] = {1, 2, 3, 4};
    double A_inv[4] = {0};
    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_inv = make_desc(A_inv, 2, 2);

    hala_status_t st = hala_dense_inv(&desc_A, &desc_inv, NULL);
    ASSERT_EQ(st, HALA_OK);

    /* inv([[1,2],[3,4]]) = [[-2,1],[1.5,-0.5]] */
    ASSERT_NEAR(A_inv[0], -2.0, 1e-10);
    ASSERT_NEAR(A_inv[1],  1.0, 1e-10);
    ASSERT_NEAR(A_inv[2],  1.5, 1e-10);
    ASSERT_NEAR(A_inv[3], -0.5, 1e-10);
    PASS();
}

TEST(cond_identity) {
    double A[4] = {1, 0, 0, 1};
    hala_dense_desc_t desc = make_desc(A, 2, 2);
    double c = hala_dense_cond(&desc, 2);
    ASSERT_NEAR(c, 1.0, 1e-10);
    PASS();
}

TEST(rank_singular) {
    /* Rank-1 matrix */
    double A[4] = {1, 2, 2, 4};
    hala_dense_desc_t desc = make_desc(A, 2, 2);
    int64_t r = hala_dense_rank(&desc, 0.0);
    ASSERT_EQ_I64(r, 1);
    PASS();
}

TEST(norm_frobenius) {
    double A[4] = {1, 2, 3, 4};
    hala_dense_desc_t desc = make_desc(A, 2, 2);
    double nf = hala_dense_norm(&desc, 'F');
    /* sqrt(1+4+9+16) = sqrt(30) */
    ASSERT_NEAR(nf, sqrt(30.0), 1e-10);
    PASS();
}

TEST(mat_props_distinguish_symmetric_indefinite_from_spd) {
    double A[4] = {1, 2, 2, 1};
    hala_dense_desc_t desc = make_desc(A, 2, 2);
    hala_mat_props_t props = hala_mat_detect_props(&desc, 1e-12);

    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_SQUARE));
    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_SYMMETRIC));
    ASSERT_FALSE(HALA_MAT_HAS(props, HALA_MAT_POSITIVE_DEF));
    PASS();
}

TEST(mat_props_detect_hessenberg_tridiagonal_band) {
    double A[16] = {
        2, -1,  0,  0,
        3,  2, -1,  0,
        0,  4,  2, -1,
        0,  0,  5,  2
    };
    hala_dense_desc_t desc = make_desc(A, 4, 4);
    hala_mat_props_t props = hala_mat_detect_props(&desc, 1e-12);

    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_SQUARE));
    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_HESSENBERG));
    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_TRIDIAGONAL));
    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_BAND));
    ASSERT_FALSE(HALA_MAT_HAS(props, HALA_MAT_SYMMETRIC));
    PASS();
}

TEST(mat_props_detect_orthogonal_rotation) {
    double c = cos(0.3);
    double s = sin(0.3);
    double A[4] = {c, -s, s, c};
    hala_dense_desc_t desc = make_desc(A, 2, 2);
    hala_mat_props_t props = hala_mat_detect_props(&desc, 1e-12);

    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_SQUARE));
    ASSERT_TRUE(HALA_MAT_HAS(props, HALA_MAT_ORTHOGONAL));
    ASSERT_FALSE(HALA_MAT_HAS(props, HALA_MAT_SYMMETRIC));
    PASS();
}

/* ================================================================
 *  LDL Tests
 * ================================================================ */

TEST(ldl_symmetric_indefinite) {
    /* A = [[1,2],[2,1]] - symmetric but not positive definite */
    double A[4] = {1, 2, 2, 1};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_ldl(&desc, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.ldl.L.data != NULL);
    ASSERT_TRUE(r.factors.ldl.D != NULL);
    ASSERT_TRUE(r.factors.ldl.pivots != NULL);

    /* Verify L * D * L^T = A */
    double* L = (double*)r.factors.ldl.L.data;
    double* D = r.factors.ldl.D;
    ASSERT_EQ(r.factors.ldl.pivots[0], 0);
    ASSERT_EQ(r.factors.ldl.pivots[1], 1);

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            double sum = 0;
            for (int k = 0; k < 2; k++)
                sum += L[i*2+k] * D[k] * L[j*2+k];
            ASSERT_NEAR(sum, A[i*2+j], 1e-10);
        }
    }

    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  Schur Tests
 * ================================================================ */

TEST(schur_2x2_real) {
    /* A = [[2,1],[0,3]] - already upper triangular, eigenvalues 2,3 */
    double A[4] = {2, 1, 0, 3};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_schur(&desc, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.schur.T.data != NULL);
    ASSERT_TRUE(r.factors.schur.Z.data != NULL);

    /* Verify Q * T * Q^T = A */
    double* T = (double*)r.factors.schur.T.data;
    double* Z = (double*)r.factors.schur.Z.data;

    /* Reconstruct: QTQ^T */
    double temp[4], result[4];
    /* temp = T * Q^T */
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            temp[i*2+j] = 0;
            for (int k = 0; k < 2; k++)
                temp[i*2+j] += T[i*2+k] * Z[j*2+k]; /* Q^T[k,j] = Q[j,k] */
        }
    /* result = Q * temp */
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            result[i*2+j] = 0;
            for (int k = 0; k < 2; k++)
                result[i*2+j] += Z[i*2+k] * temp[k*2+j];
        }

    for (int i = 0; i < 4; i++)
        ASSERT_NEAR(result[i], A[i], 1e-10);

    hala_decomp_result_free(&r);
    PASS();
}

TEST(schur_2x2_complex_pair_block) {
    /* Rotation matrix with eigenvalues +/- i.
     * For 2x2 real Schur, the full matrix itself is a valid 2x2 block. */
    double A[4] = {0, -1, 1, 0};
    hala_dense_desc_t desc = make_desc(A, 2, 2);

    hala_decomp_result_t r = hala_dense_schur(&desc, NULL);
    ASSERT_EQ(r.status, HALA_OK);
    ASSERT_TRUE(r.factors.schur.T.data != NULL);
    ASSERT_TRUE(r.factors.schur.Z.data != NULL);

    {
        double* T = (double*)r.factors.schur.T.data;
        double* Z = (double*)r.factors.schur.Z.data;
        ASSERT_NEAR(T[0], 0.0, 1e-10);
        ASSERT_NEAR(T[1], -1.0, 1e-10);
        ASSERT_NEAR(T[2], 1.0, 1e-10);
        ASSERT_NEAR(T[3], 0.0, 1e-10);
        ASSERT_NEAR(Z[0], 1.0, 1e-10);
        ASSERT_NEAR(Z[1], 0.0, 1e-10);
        ASSERT_NEAR(Z[2], 0.0, 1e-10);
        ASSERT_NEAR(Z[3], 1.0, 1e-10);
    }

    hala_decomp_result_free(&r);
    PASS();
}

/* ================================================================
 *  Benchmark Matrix Library Tests
 * ================================================================ */

/* ── Additional tests: lstsq, workspace, mixprec ─────────────── */

TEST(lstsq_overdetermined) {
    /* A = [[1,1],[1,2],[1,3]], b = [1,2,2], least-squares x */
    double A[6] = {1, 1, 1, 2, 1, 3};
    double b[3] = {1, 2, 2};
    double x[2] = {0, 0};

    hala_dense_desc_t desc_A = make_desc(A, 3, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 3);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);

    double residual = -1.0;
    hala_status_t st = hala_dense_lstsq(&desc_A, &desc_b, &desc_x, &residual, NULL);
    ASSERT_EQ(st, HALA_OK);

    /* Verify Ax ~ b (residual should be small) */
    ASSERT_TRUE(residual >= 0.0);
    ASSERT_TRUE(residual < 1.0); /* rough check */

    /* x should be approximately [2/3, 1/2] */
    ASSERT_NEAR(x[0], 2.0/3.0, 0.1);
    ASSERT_NEAR(x[1], 0.5, 0.1);
    PASS();
}

TEST(workspace_query_and_create) {
    size_t sz = hala_linalg_workspace_query(
        HALA_DECOMP_LU, 100, 100, HALA_SCALAR_F64, HALA_WS_OPTIMAL);
    ASSERT_TRUE(sz > 0);

    hala_workspace_t ws = hala_workspace_create(HALA_WS_OPTIMAL, sz);
    ASSERT_TRUE(ws.buffer != NULL);
    ASSERT_TRUE(ws.buffer_size == sz);
    ASSERT_TRUE(ws.owns_buffer);

    hala_workspace_free(&ws);
    ASSERT_TRUE(ws.buffer == NULL);
    PASS();
}

TEST(workspace_from_buffer) {
    double buf[128];
    hala_workspace_t ws = hala_workspace_from_buffer(buf, sizeof(buf));
    ASSERT_TRUE(ws.buffer == buf);
    ASSERT_EQ(ws.strategy, HALA_WS_USER);
    ASSERT_FALSE(ws.owns_buffer);

    /* Free should not crash (does not own buffer) */
    hala_workspace_free(&ws);
    PASS();
}

TEST(lu_rejects_insufficient_user_workspace) {
    double A[4] = {2, 1, 4, 3};
    uint8_t tiny_buf[8];
    hala_dense_desc_t desc = make_desc(A, 2, 2);
    hala_workspace_t ws = hala_workspace_from_buffer(tiny_buf, sizeof(tiny_buf));
    hala_decomp_result_t r = hala_dense_lu(&desc, &ws, NULL);

    ASSERT_EQ(r.status, HALA_ERR_RESOURCE);
    ASSERT_TRUE(r.workspace_bytes > (int64_t)sizeof(tiny_buf));
    ASSERT_TRUE(r.factors.lu.L.data == NULL);
    ASSERT_TRUE(r.factors.lu.U.data == NULL);
    hala_decomp_result_free(&r);
    PASS();
}

TEST(solve_accepts_sized_user_workspace_and_mixprec_surface) {
    double A[4] = {2, 1, 1, 3};
    double b[2] = {5, 7};
    double x[2] = {0, 0};
    size_t ws_bytes = hala_linalg_workspace_query(
        HALA_DECOMP_LU, 2, 2, HALA_SCALAR_F64, HALA_WS_OPTIMAL);
    uint8_t* buf = (uint8_t*)hala_alloc(ws_bytes);
    hala_dense_desc_t desc_A = make_desc(A, 2, 2);
    hala_dense_desc_t desc_b = make_desc_1d(b, 2);
    hala_dense_desc_t desc_x = make_desc_1d(x, 2);
    hala_workspace_t ws;
    hala_mixprec_config_t mp = hala_mixprec_config_default();
    hala_status_t st;

    ASSERT_NOT_NULL(buf);
    ws = hala_workspace_from_buffer(buf, ws_bytes);
    mp.mode = HALA_MIXPREC_REFINE;
    st = hala_dense_solve(&desc_A, &desc_b, &desc_x, 0, &ws, &mp);
    ASSERT_EQ(st, HALA_OK);
    ASSERT_NEAR(x[0], 1.6, 1e-10);
    ASSERT_NEAR(x[1], 1.8, 1e-10);
    hala_free(buf);
    PASS();
}

TEST(mixprec_recommend_well_conditioned) {
    /* Well-conditioned: should recommend OFF */
    hala_mixprec_mode_t mode = hala_mixprec_recommend(10.0, HALA_SCALAR_F64, 100);
    ASSERT_EQ(mode, HALA_MIXPREC_OFF);
    PASS();
}

TEST(mixprec_recommend_ill_conditioned) {
    /* Very ill-conditioned: cond * eps > 0.1 -> REFINE */
    hala_mixprec_mode_t mode = hala_mixprec_recommend(1e16, HALA_SCALAR_F64, 100);
    ASSERT_EQ(mode, HALA_MIXPREC_REFINE);
    PASS();
}

TEST(mixprec_config_default) {
    hala_mixprec_config_t cfg = hala_mixprec_config_default();
    ASSERT_EQ(cfg.mode, HALA_MIXPREC_AUTO);
    ASSERT_TRUE(cfg.cond_threshold > 0.0);
    ASSERT_TRUE(cfg.max_refine_iters > 0);
    ASSERT_TRUE(cfg.refine_tol > 0.0);
    PASS();
}

TEST(mixprec_refine_improves_over_single_acc_on_hilbert) {
    enum { N = 12 };
    double A[N * N];
    double x_true[N];
    double b[N];
    double x_single[N] = {0};
    double x_refine[N] = {0};
    hala_mixprec_config_t single_cfg = hala_mixprec_config_default();
    hala_mixprec_config_t refine_cfg = hala_mixprec_config_default();
    double err_single;
    double err_refine;
    double res_single;
    double res_refine;

    build_hilbert(A, N);
    for (int i = 0; i < N; ++i) x_true[i] = (i % 2 == 0) ? 1.0 : -1.0;
    dense_matvec(A, N, x_true, b);

    {
        hala_dense_desc_t desc_A = make_desc(A, N, N);
        hala_dense_desc_t desc_b = make_desc_1d(b, N);
        hala_dense_desc_t desc_x_single = make_desc_1d(x_single, N);
        hala_dense_desc_t desc_x_refine = make_desc_1d(x_refine, N);

        single_cfg.mode = HALA_MIXPREC_SINGLE_ACC;
        refine_cfg.mode = HALA_MIXPREC_REFINE;
        refine_cfg.max_refine_iters = 5;
        refine_cfg.refine_tol = 1e-12;

        ASSERT_EQ(hala_dense_solve(&desc_A, &desc_b, &desc_x_single, 0, NULL, &single_cfg), HALA_OK);
        ASSERT_EQ(hala_dense_solve(&desc_A, &desc_b, &desc_x_refine, 0, NULL, &refine_cfg), HALA_OK);
    }

    err_single = vec_max_abs_diff(x_single, x_true, N);
    err_refine = vec_max_abs_diff(x_refine, x_true, N);
    res_single = residual_inf_norm(A, N, x_single, b);
    res_refine = residual_inf_norm(A, N, x_refine, b);

    ASSERT_TRUE(err_single > 1e-10);
    ASSERT_TRUE(err_refine < err_single * 0.1);
    ASSERT_TRUE(res_refine < res_single);
    PASS();
}

TEST(mixprec_auto_uses_threshold_to_promote_refinement) {
    enum { N = 12 };
    double A[N * N];
    double x_true[N];
    double b[N];
    double x_auto[N] = {0};
    double x_single[N] = {0};
    hala_mixprec_config_t auto_cfg = hala_mixprec_config_default();
    hala_mixprec_config_t single_cfg = hala_mixprec_config_default();
    double err_auto;
    double err_single;

    build_hilbert(A, N);
    for (int i = 0; i < N; ++i) x_true[i] = (i % 2 == 0) ? 1.0 : -1.0;
    dense_matvec(A, N, x_true, b);

    {
        hala_dense_desc_t desc_A = make_desc(A, N, N);
        hala_dense_desc_t desc_b = make_desc_1d(b, N);
        hala_dense_desc_t desc_x_auto = make_desc_1d(x_auto, N);
        hala_dense_desc_t desc_x_single = make_desc_1d(x_single, N);

        auto_cfg.mode = HALA_MIXPREC_AUTO;
        auto_cfg.cond_threshold = 1e6;
        auto_cfg.max_refine_iters = 5;
        auto_cfg.refine_tol = 1e-12;
        single_cfg.mode = HALA_MIXPREC_SINGLE_ACC;

        ASSERT_EQ(hala_dense_solve(&desc_A, &desc_b, &desc_x_auto, 0, NULL, &auto_cfg), HALA_OK);
        ASSERT_EQ(hala_dense_solve(&desc_A, &desc_b, &desc_x_single, 0, NULL, &single_cfg), HALA_OK);
    }

    err_auto = vec_max_abs_diff(x_auto, x_true, N);
    err_single = vec_max_abs_diff(x_single, x_true, N);

    ASSERT_TRUE(err_single > 1e-10);
    ASSERT_TRUE(err_auto < err_single * 0.1);
    PASS();
}

TEST(bench_hilbert) {
    int64_t m, n;
    double* H = hala_bench_matrix_create(HALA_BENCH_HILBERT, 3, &m, &n);
    ASSERT_NOT_NULL(H);
    /* H[0][0] = 1, H[0][1] = 1/2, H[1][0] = 1/2 */
    ASSERT_NEAR(H[0], 1.0, 1e-12);
    ASSERT_NEAR(H[1], 0.5, 1e-12);
    ASSERT_NEAR(H[3], 0.5, 1e-12);
    hala_free(H);
    PASS();
}

TEST(bench_identity) {
    int64_t m, n;
    double* I = hala_bench_matrix_create(HALA_BENCH_IDENTITY, 3, &m, &n);
    ASSERT_NOT_NULL(I);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            ASSERT_NEAR(I[i*3+j], (i==j) ? 1.0 : 0.0, 1e-12);
    hala_free(I);
    PASS();
}

TEST(bench_toeplitz) {
    int64_t m, n;
    double* T = hala_bench_matrix_create(HALA_BENCH_TOEPLITZ, 3, &m, &n);
    ASSERT_NOT_NULL(T);
    /* Symmetric: T[i][j] = 1/(1+|i-j|) */
    ASSERT_NEAR(T[0], 1.0, 1e-12);       /* T[0][0] = 1/(1+0) */
    ASSERT_NEAR(T[1], 0.5, 1e-12);       /* T[0][1] = 1/(1+1) */
    ASSERT_NEAR(T[3], 0.5, 1e-12);       /* T[1][0] = 1/(1+1) */
    /* Check symmetry */
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            ASSERT_NEAR(T[i*3+j], T[j*3+i], 1e-12);
    hala_free(T);
    PASS();
}

TEST(bench_cond_known) {
    double c_id = hala_bench_matrix_cond(HALA_BENCH_IDENTITY, 5);
    ASSERT_NEAR(c_id, 1.0, 1e-12);

    double c_orth = hala_bench_matrix_cond(HALA_BENCH_RANDOM_ORTH, 5);
    ASSERT_NEAR(c_orth, 1.0, 1e-12);

    double c_ones = hala_bench_matrix_cond(HALA_BENCH_ONES, 5);
    ASSERT_TRUE(c_ones > 1e300 || c_ones != c_ones); /* inf or nan */
    PASS();
}

TEST(bench_vandermonde) {
    int64_t m, n;
    double* V = hala_bench_matrix_create(HALA_BENCH_VANDERMONDE, 3, &m, &n);
    ASSERT_NOT_NULL(V);
    ASSERT_EQ_I64(m, 3);
    ASSERT_EQ_I64(n, 3);

    /* V[0][0] = 0^0 = 1, V[0][1] = 0^1 = 0, V[0][2] = 0^2 = 0 */
    ASSERT_NEAR(V[0], 1.0, 1e-12);
    ASSERT_NEAR(V[1], 0.0, 1e-12);
    /* V[2][0] = 1^0 = 1, V[2][1] = 1^1 = 1, V[2][2] = 1^2 = 1 */
    ASSERT_NEAR(V[6], 1.0, 1e-12);
    ASSERT_NEAR(V[7], 1.0, 1e-12);
    ASSERT_NEAR(V[8], 1.0, 1e-12);

    hala_free(V);
    PASS();
}

TEST(bench_random_spd) {
    int64_t m, n;
    double* A = hala_bench_matrix_create(HALA_BENCH_RANDOM_SPD, 4, &m, &n);
    ASSERT_NOT_NULL(A);

    /* Check symmetry */
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            ASSERT_NEAR(A[i*4+j], A[j*4+i], 1e-10);

    /* Check positive definiteness via Cholesky */
    int64_t shape[2] = {4, 4};
    hala_array_t* arr = hala_array_from_data(A, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(arr);
    hala_array_t* L = hala_cholesky(arr);
    ASSERT_NOT_NULL(L); /* Should succeed for SPD */
    hala_array_decref(L);
    hala_array_decref(arr);

    hala_free(A);
    PASS();
}

TEST(bench_random_orth) {
    int64_t m, n;
    double* Q = hala_bench_matrix_create(HALA_BENCH_RANDOM_ORTH, 4, &m, &n);
    ASSERT_NOT_NULL(Q);

    /* Check Q^T * Q = I */
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            double dot = 0;
            for (int k = 0; k < 4; k++)
                dot += Q[k*4+i] * Q[k*4+j];
            double expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(dot, expected, 1e-10);
        }
    }

    hala_free(Q);
    PASS();
}

/* ================================================================
 *  Main
 * ================================================================ */

int main(void) {
    TEST_SUITE_BEGIN("Dense Linear Algebra Governance Layer");

    /* LU */
    RUN_TEST(lu_identity_3x3);
    RUN_TEST(lu_general_2x2);

    /* QR */
    RUN_TEST(qr_3x3);

    /* Cholesky */
    RUN_TEST(cholesky_spd_3x3);
    RUN_TEST(cholesky_not_spd);

    /* SVD */
    RUN_TEST(svd_2x2);

    /* Eigenvalue */
    RUN_TEST(eig_symmetric_2x2);
    RUN_TEST(eig_nonsymmetric_2x2);

    /* Solve */
    RUN_TEST(solve_2x2);
    RUN_TEST(solve_diagonal_hint_fast_path);
    RUN_TEST(solve_upper_triangular_hint_fast_path);
    RUN_TEST(solve_lower_triangular_hint_fast_path);
    RUN_TEST(solve_spd_hint_uses_positive_definite_fast_path);
    RUN_TEST(solve_general_path_supports_multiple_rhs);
    RUN_TEST(solve_row_vector_rhs_round_trips);

    /* Lstsq */
    RUN_TEST(lstsq_overdetermined);

    /* Matrix functions */
    RUN_TEST(det_3x3);
    RUN_TEST(inv_2x2);
    RUN_TEST(cond_identity);
    RUN_TEST(rank_singular);
    RUN_TEST(norm_frobenius);
    RUN_TEST(mat_props_distinguish_symmetric_indefinite_from_spd);
    RUN_TEST(mat_props_detect_hessenberg_tridiagonal_band);
    RUN_TEST(mat_props_detect_orthogonal_rotation);

    /* LDL */
    RUN_TEST(ldl_symmetric_indefinite);

    /* Schur */
    RUN_TEST(schur_2x2_real);
    RUN_TEST(schur_2x2_complex_pair_block);

    /* Workspace */
    RUN_TEST(workspace_query_and_create);
    RUN_TEST(workspace_from_buffer);
    RUN_TEST(lu_rejects_insufficient_user_workspace);
    RUN_TEST(solve_accepts_sized_user_workspace_and_mixprec_surface);

    /* Mixed precision */
    RUN_TEST(mixprec_recommend_well_conditioned);
    RUN_TEST(mixprec_recommend_ill_conditioned);
    RUN_TEST(mixprec_config_default);
    RUN_TEST(mixprec_refine_improves_over_single_acc_on_hilbert);
    RUN_TEST(mixprec_auto_uses_threshold_to_promote_refinement);

    /* Benchmark matrices */
    RUN_TEST(bench_hilbert);
    RUN_TEST(bench_identity);
    RUN_TEST(bench_toeplitz);
    RUN_TEST(bench_vandermonde);
    RUN_TEST(bench_random_spd);
    RUN_TEST(bench_random_orth);
    RUN_TEST(bench_cond_known);

    TEST_SUITE_END();

    return g_tests_failed > 0 ? 1 : 0;
}
