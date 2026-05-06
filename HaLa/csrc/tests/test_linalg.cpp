/**
 * test_linalg.cpp - Tests for hala_linalg
 */
#include "hala_test.h"
#include "hala.h"
#include "hala_linalg.h"
#include "hala_memory.h"

TEST(lu_decompose) {
    double data[] = {2, 1, 1, 3};
    int64_t shape[] = {2, 2};
    hala_array_t* A = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(A);

    hala_lu_result_t lu = hala_lu(A);
    ASSERT_NOT_NULL(lu.L);
    ASSERT_NOT_NULL(lu.U);

    /* L should be lower triangular with 1s on diagonal */
    ASSERT_NEAR(hala_array_get_f64(lu.L, 0), 1.0, 1e-12);

    /* U should be upper triangular */
    ASSERT_NEAR(hala_array_get_f64(lu.U, 0), 2.0, 1e-12);

    hala_array_decref(lu.L);
    hala_array_decref(lu.U);
    if (lu.P) hala_array_decref(lu.P);
    hala_array_decref(A);
    PASS();
}

TEST(solve_2x2) {
    double A_data[] = {2, 1, 1, 3};
    double b_data[] = {5, 10};
    int64_t A_shape[] = {2, 2};
    int64_t b_shape[] = {2};

    hala_array_t* A = hala_array_from_data(A_data, 2, A_shape, HALA_F64);
    hala_array_t* b = hala_array_from_data(b_data, 1, b_shape, HALA_F64);
    ASSERT_NOT_NULL(A);
    ASSERT_NOT_NULL(b);

    hala_array_t* x = hala_solve(A, b);
    ASSERT_NOT_NULL(x);

    /* Verify: 2*x0 + x1 = 5, x0 + 3*x1 = 10 => x0=1, x1=3 */
    ASSERT_NEAR(hala_array_get_f64(x, 0), 1.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(x, 1), 3.0, 1e-10);

    hala_array_decref(A);
    hala_array_decref(b);
    hala_array_decref(x);
    PASS();
}

TEST(det_2x2) {
    double data[] = {3, 8, 4, 6};
    int64_t shape[] = {2, 2};
    hala_array_t* A = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(A);

    double d = hala_det(A);
    /* det = 3*6 - 8*4 = 18 - 32 = -14 */
    ASSERT_NEAR(d, -14.0, 1e-10);

    hala_array_decref(A);
    PASS();
}

TEST(inv_2x2) {
    double data[] = {4, 7, 2, 6};
    int64_t shape[] = {2, 2};
    hala_array_t* A = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(A);

    hala_array_t* Ainv = hala_inv(A);
    ASSERT_NOT_NULL(Ainv);

    /* A * A^-1 should be identity */
    hala_array_t* I = hala_matmul(A, Ainv);
    ASSERT_NOT_NULL(I);
    ASSERT_NEAR(hala_array_get_f64(I, 0), 1.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(I, 1), 0.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(I, 2), 0.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(I, 3), 1.0, 1e-10);

    hala_array_decref(A);
    hala_array_decref(Ainv);
    hala_array_decref(I);
    PASS();
}

TEST(qr_decompose) {
    double data[] = {1, -1, 1, 1};
    int64_t shape[] = {2, 2};
    hala_array_t* A = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(A);

    hala_qr_result_t qr = hala_qr(A);
    ASSERT_NOT_NULL(qr.Q);
    ASSERT_NOT_NULL(qr.R);

    /* Q*R should reconstruct A */
    hala_array_t* QR = hala_matmul(qr.Q, qr.R);
    ASSERT_NOT_NULL(QR);
    for (int i = 0; i < 4; i++) {
        ASSERT_NEAR(hala_array_get_f64(QR, i), data[i], 1e-10);
    }

    hala_array_decref(A);
    hala_array_decref(qr.Q);
    hala_array_decref(qr.R);
    hala_array_decref(QR);
    PASS();
}

TEST(cholesky) {
    /* SPD matrix: [[4, 2], [2, 3]] */
    double data[] = {4, 2, 2, 3};
    int64_t shape[] = {2, 2};
    hala_array_t* A = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(A);

    hala_array_t* L = hala_cholesky(A);
    ASSERT_NOT_NULL(L);

    /* L * L^T should reconstruct A */
    hala_array_t* Lt = hala_array_transpose(L, NULL);
    hala_array_t* LLt = hala_matmul(L, Lt);
    ASSERT_NOT_NULL(LLt);
    for (int i = 0; i < 4; i++) {
        ASSERT_NEAR(hala_array_get_f64(LLt, i), data[i], 1e-10);
    }

    hala_array_decref(A);
    hala_array_decref(L);
    hala_array_decref(Lt);
    hala_array_decref(LLt);
    PASS();
}

TEST(norm_vector) {
    double data[] = {3, 4};
    int64_t shape[] = {2};
    hala_array_t* v = hala_array_from_data(data, 1, shape, HALA_F64);
    ASSERT_NOT_NULL(v);

    double n = hala_norm(v, 2);
    ASSERT_NEAR(n, 5.0, 1e-10);

    hala_array_decref(v);
    PASS();
}

TEST(linalg_factorization_workspaces_flow_through_shared_memory_stats) {
    double lu_data[] = {2, 1, 1, 3};
    double rhs_data[] = {5, 10};
    double spd_data[] = {4, 2, 2, 3};
    int64_t matrix_shape[] = {2, 2};
    int64_t rhs_shape[] = {2};
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* A = NULL;
    hala_array_t* b = NULL;
    hala_array_t* spd = NULL;
    hala_array_t* x = NULL;
    hala_array_t* chol = NULL;
    hala_lu_result_t lu;
    hala_qr_result_t qr;

    memset(&lu, 0, sizeof(lu));
    memset(&qr, 0, sizeof(qr));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    A = hala_array_from_data(lu_data, 2, matrix_shape, HALA_F64);
    b = hala_array_from_data(rhs_data, 1, rhs_shape, HALA_F64);
    spd = hala_array_from_data(spd_data, 2, matrix_shape, HALA_F64);
    ASSERT_NOT_NULL(A);
    ASSERT_NOT_NULL(b);
    ASSERT_NOT_NULL(spd);

    lu = hala_lu(A);
    ASSERT_NOT_NULL(lu.L);
    ASSERT_NOT_NULL(lu.U);
    ASSERT_NOT_NULL(lu.P);

    qr = hala_qr(A);
    ASSERT_NOT_NULL(qr.Q);
    ASSERT_NOT_NULL(qr.R);

    x = hala_solve(A, b);
    ASSERT_NOT_NULL(x);

    chol = hala_cholesky(spd);
    ASSERT_NOT_NULL(chol);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_array_decref(chol);
    hala_array_decref(x);
    hala_qr_free(&qr);
    hala_lu_free(&lu);
    hala_array_decref(spd);
    hala_array_decref(b);
    hala_array_decref(A);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    PASS();
}

TEST(linalg_spectral_workspaces_flow_through_shared_memory_stats) {
    double data[] = {4, 1, 1, 3};
    int64_t shape[] = {2, 2};
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;
    hala_array_t* A = NULL;
    hala_ldl_result_t ldl;
    hala_svd_result_t svd;
    hala_eig_result_t eigh;

    memset(&ldl, 0, sizeof(ldl));
    memset(&svd, 0, sizeof(svd));
    memset(&eigh, 0, sizeof(eigh));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    A = hala_array_from_data(data, 2, shape, HALA_F64);
    ASSERT_NOT_NULL(A);

    ldl = hala_ldl(A);
    ASSERT_TRUE(ldl.success);
    ASSERT_NOT_NULL(ldl.L);
    ASSERT_NOT_NULL(ldl.D);

    svd = hala_svd(A);
    ASSERT_NOT_NULL(svd.U);
    ASSERT_NOT_NULL(svd.S);
    ASSERT_NOT_NULL(svd.Vt);

    eigh = hala_eigh(A);
    ASSERT_NOT_NULL(eigh.values);
    ASSERT_NOT_NULL(eigh.vectors);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_eig_free(&eigh);
    hala_svd_free(&svd);
    hala_ldl_free(&ldl);
    hala_array_decref(A);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    PASS();
}

TEST(ldl_workspace_budget_surface_is_public_and_nonzero) {
    ASSERT_EQ(HALA_LINALG_BUDGET_LDL_LOCAL, 7);
    ASSERT_TRUE(strcmp(hala_linalg_budget_operation_name(HALA_LINALG_BUDGET_LDL_LOCAL), "ldl") == 0);
    ASSERT_TRUE(
        hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_LDL_LOCAL,
            4,
            4,
            0,
            HALA_LINALG_BUDGET_STRATEGY_MINIMAL) > 0);
    ASSERT_TRUE(
        hala_linalg_result_storage_bytes(
            HALA_LINALG_BUDGET_LDL_LOCAL,
            4,
            4,
            0,
            (uint64_t)sizeof(double)) > 0);
    PASS();
}

int main(void) {
    hala_init();
    TEST_SUITE_BEGIN("hala_linalg");

    RUN_TEST(lu_decompose);
    RUN_TEST(solve_2x2);
    RUN_TEST(det_2x2);
    RUN_TEST(inv_2x2);
    RUN_TEST(qr_decompose);
    RUN_TEST(cholesky);
    RUN_TEST(norm_vector);
    RUN_TEST(linalg_factorization_workspaces_flow_through_shared_memory_stats);
    RUN_TEST(linalg_spectral_workspaces_flow_through_shared_memory_stats);
    RUN_TEST(ldl_workspace_budget_surface_is_public_and_nonzero);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
