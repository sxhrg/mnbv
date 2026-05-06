#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "hala_sparse_linalg.h"
#include "hala_test.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

static void init_coo_desc(
    hala_sparse_desc_t* desc,
    int64_t nrows,
    int64_t ncols,
    int64_t nnz,
    double* values,
    int32_t* rows,
    int32_t* cols)
{
    memset(desc, 0, sizeof(*desc));
    desc->nrows = nrows;
    desc->ncols = ncols;
    desc->nnz = nnz;
    desc->format = HALA_SPARSE_COO;
    desc->scalar_type = HALA_SCALAR_F64;
    desc->elem_size = (uint32_t)sizeof(double);
    desc->index_type = HALA_SCALAR_IDX32;
    desc->index_size = (uint32_t)sizeof(int32_t);
    desc->values = values;
    desc->idx.coo.row_indices = rows;
    desc->idx.coo.col_indices = cols;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
}

static void init_csr_desc(
    hala_sparse_desc_t* desc,
    int64_t nrows,
    int64_t ncols,
    int64_t nnz,
    double* values,
    int32_t* row_ptrs,
    int32_t* cols)
{
    memset(desc, 0, sizeof(*desc));
    desc->nrows = nrows;
    desc->ncols = ncols;
    desc->nnz = nnz;
    desc->format = HALA_SPARSE_CSR;
    desc->scalar_type = HALA_SCALAR_F64;
    desc->elem_size = (uint32_t)sizeof(double);
    desc->index_type = HALA_SCALAR_IDX32;
    desc->index_size = (uint32_t)sizeof(int32_t);
    desc->values = values;
    desc->idx.csr.row_ptrs = row_ptrs;
    desc->idx.csr.col_indices = cols;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
}

static void init_bsr_desc(
    hala_sparse_desc_t* desc,
    int64_t nrows,
    int64_t ncols,
    int64_t nnzb,
    double* values,
    int32_t* row_ptrs,
    int32_t* cols,
    int32_t block_rows,
    int32_t block_cols)
{
    memset(desc, 0, sizeof(*desc));
    desc->nrows = nrows;
    desc->ncols = ncols;
    desc->nnz = nnzb;
    desc->format = HALA_SPARSE_BSR;
    desc->scalar_type = HALA_SCALAR_F64;
    desc->elem_size = (uint32_t)sizeof(double);
    desc->index_type = HALA_SCALAR_IDX32;
    desc->index_size = (uint32_t)sizeof(int32_t);
    desc->values = values;
    desc->idx.bsr.row_ptrs = row_ptrs;
    desc->idx.bsr.col_indices = cols;
    desc->idx.bsr.block_rows = block_rows;
    desc->idx.bsr.block_cols = block_cols;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
}

static void init_dia_desc(
    hala_sparse_desc_t* desc,
    int64_t nrows,
    int64_t ncols,
    int64_t nnz,
    double* values,
    int32_t* offsets,
    int32_t n_diagonals,
    int32_t stride)
{
    memset(desc, 0, sizeof(*desc));
    desc->nrows = nrows;
    desc->ncols = ncols;
    desc->nnz = nnz;
    desc->format = HALA_SPARSE_DIA;
    desc->scalar_type = HALA_SCALAR_F64;
    desc->elem_size = (uint32_t)sizeof(double);
    desc->index_type = HALA_SCALAR_IDX32;
    desc->index_size = (uint32_t)sizeof(int32_t);
    desc->values = values;
    desc->idx.dia.offsets = offsets;
    desc->idx.dia.n_diagonals = n_diagonals;
    desc->idx.dia.stride = stride;
    desc->device_kind = HALA_DEVICE_CPU;
    desc->device_id = -1;
}

static hala_status_t copy_precond_apply(const void* user_data, const double* r, double* z, int64_t n) {
    double scale = user_data ? *(const double*)user_data : 1.0;
    int64_t i;
    for (i = 0; i < n; ++i) {
        z[i] = r[i] * scale;
    }
    return HALA_OK;
}

TEST(contract_sort_sum_and_convert_work) {
    double values[5] = {4.0, 2.0, 3.0, 5.0, 1.0};
    int32_t rows[5] = {1, 0, 1, 1, 0};
    int32_t cols[5] = {0, 1, 0, 1, 1};
    hala_sparse_desc_t coo;
    hala_sparse_contract_t contract;
    hala_sparse_desc_t csr;
    double csr_values[5] = {0.0};
    int32_t csr_indices[5] = {0};
    int32_t csr_ptrs[3] = {0};

    init_coo_desc(&coo, 2, 2, 5, values, rows, cols);

    memset(&contract, 0, sizeof(contract));
    contract.format = HALA_SPARSE_COO;
    contract.sort_order = HALA_SPARSE_UNSORTED;
    contract.has_duplicates = true;
    contract.is_symmetric = false;
    contract.is_pattern_only = false;
    contract.index_type = HALA_SCALAR_IDX32;
    contract.value_type = HALA_SCALAR_F64;
    contract.nrows = 2;
    contract.ncols = 2;
    contract.nnz = 5;

    ASSERT_EQ(hala_sparse_validate_contract(&coo, &contract), HALA_OK);
    ASSERT_EQ(hala_sparse_sort(&coo, HALA_SPARSE_FULL_SORTED), HALA_OK);
    ASSERT_TRUE(rows[0] == 0 && cols[0] == 1);
    ASSERT_EQ(hala_sparse_sum_duplicates(&coo), HALA_OK);
    ASSERT_EQ_I64(coo.nnz, 3);
    ASSERT_NEAR(values[0], 3.0, 1e-12);
    ASSERT_NEAR(values[1], 7.0, 1e-12);
    ASSERT_NEAR(values[2], 5.0, 1e-12);

    init_csr_desc(&csr, 2, 2, 5, csr_values, csr_ptrs, csr_indices);
    ASSERT_EQ(hala_sparse_convert(&coo, &csr, HALA_SPARSE_CSR), HALA_OK);
    ASSERT_EQ_I64(csr.nnz, 3);
    ASSERT_EQ(csr_ptrs[0], 0);
    ASSERT_EQ(csr_ptrs[1], 1);
    ASSERT_EQ(csr_ptrs[2], 3);
    ASSERT_NEAR(csr_values[0], 3.0, 1e-12);
    ASSERT_NEAR(csr_values[1], 7.0, 1e-12);
    ASSERT_NEAR(csr_values[2], 5.0, 1e-12);
    PASS();
}

TEST(pattern_only_contract_validation_accepts_structure_only_governance) {
    double values[3] = {2.0, 3.0, 4.0};
    int32_t rows[3] = {0, 1, 1};
    int32_t cols[3] = {0, 0, 1};
    hala_sparse_desc_t coo;
    hala_sparse_contract_t contract;

    init_coo_desc(&coo, 2, 2, 3, values, rows, cols);

    memset(&contract, 0, sizeof(contract));
    contract.format = HALA_SPARSE_COO;
    contract.sort_order = HALA_SPARSE_UNSORTED;
    contract.has_duplicates = false;
    contract.is_symmetric = false;
    contract.is_pattern_only = true;
    contract.index_type = HALA_SCALAR_IDX32;
    contract.value_type = HALA_SCALAR_BOOL;
    contract.nrows = 2;
    contract.ncols = 2;
    contract.nnz = 3;

    ASSERT_EQ(hala_sparse_validate_contract(&coo, &contract), HALA_OK);
    PASS();
}

TEST(reorder_permute_and_spmv_work) {
    double values[10] = {4.0, 1.0, 1.0, 4.0, 1.0, 1.0, 4.0, 1.0, 1.0, 4.0};
    int32_t rows[10] = {0, 0, 1, 1, 2, 2, 3, 3, 1, 3};
    int32_t cols[10] = {0, 3, 3, 1, 1, 2, 2, 3, 0, 1};
    hala_sparse_desc_t coo;
    hala_reorder_result_t reorder;
    hala_sparse_desc_t permuted;
    double perm_values[10] = {0.0};
    int32_t perm_ptrs[5] = {0};
    int32_t perm_indices[10] = {0};
    double x[4] = {1.0, 2.0, 3.0, 4.0};
    double y[4] = {1.0, 1.0, 1.0, 1.0};

    init_coo_desc(&coo, 4, 4, 10, values, rows, cols);

    reorder = hala_sparse_reorder(&coo, HALA_REORDER_RCM);
    ASSERT_NOT_NULL(reorder.perm);
    ASSERT_NOT_NULL(reorder.iperm);
    ASSERT_TRUE(reorder.bandwidth_after <= reorder.bandwidth_before);

    init_csr_desc(&permuted, 4, 4, 10, perm_values, perm_ptrs, perm_indices);
    ASSERT_EQ(hala_sparse_permute(&coo, reorder.perm, &permuted), HALA_OK);
    ASSERT_EQ(hala_sparse_spmv(&permuted, 1.0, x, 1.0, y), HALA_OK);
    ASSERT_TRUE(y[0] != 1.0 || y[1] != 1.0 || y[2] != 1.0 || y[3] != 1.0);
    hala_reorder_result_free(&reorder);
    PASS();
}

static void assert_reorder_permutation_valid(const hala_reorder_result_t* reorder, int32_t n) {
    int32_t seen[32];
    int32_t i;
    memset(seen, 0, sizeof(seen));
    ASSERT_NOT_NULL(reorder);
    ASSERT_NOT_NULL(reorder->perm);
    ASSERT_NOT_NULL(reorder->iperm);
    ASSERT_EQ((int)reorder->n, n);
    for (i = 0; i < n; ++i) {
        ASSERT_TRUE(reorder->perm[i] >= 0 && reorder->perm[i] < n);
        ASSERT_TRUE(reorder->iperm[i] >= 0 && reorder->iperm[i] < n);
        ASSERT_EQ(seen[reorder->perm[i]], 0);
        seen[reorder->perm[i]] = 1;
    }
}

TEST(reorder_extended_algorithms_emit_formal_permutations) {
    double values[10] = {4.0, 1.0, 1.0, 4.0, 1.0, 1.0, 4.0, 1.0, 1.0, 4.0};
    int32_t rows[10] = {0, 0, 1, 1, 2, 2, 3, 3, 1, 3};
    int32_t cols[10] = {0, 3, 3, 1, 1, 2, 2, 3, 0, 1};
    hala_sparse_desc_t coo;
    hala_reorder_result_t amd;
    hala_reorder_result_t colamd;
    hala_reorder_result_t metis;
    hala_reorder_result_t scotch;

    init_coo_desc(&coo, 4, 4, 10, values, rows, cols);

    amd = hala_sparse_reorder(&coo, HALA_REORDER_AMD);
    colamd = hala_sparse_reorder(&coo, HALA_REORDER_COLAMD);
    metis = hala_sparse_reorder(&coo, HALA_REORDER_METIS);
    scotch = hala_sparse_reorder(&coo, HALA_REORDER_SCOTCH);

    assert_reorder_permutation_valid(&amd, 4);
    assert_reorder_permutation_valid(&colamd, 4);
    assert_reorder_permutation_valid(&metis, 4);
    assert_reorder_permutation_valid(&scotch, 4);

    ASSERT_EQ((int)amd.algo_used, (int)HALA_REORDER_AMD);
    ASSERT_EQ((int)colamd.algo_used, (int)HALA_REORDER_COLAMD);
    ASSERT_EQ((int)metis.algo_used, (int)HALA_REORDER_METIS);
    ASSERT_EQ((int)scotch.algo_used, (int)HALA_REORDER_SCOTCH);
    ASSERT_TRUE(amd.bandwidth_after <= amd.bandwidth_before);
    ASSERT_TRUE(colamd.bandwidth_after <= colamd.bandwidth_before);

    hala_reorder_result_free(&amd);
    hala_reorder_result_free(&colamd);
    hala_reorder_result_free(&metis);
    hala_reorder_result_free(&scotch);
    PASS();
}

TEST(bsr_convert_and_spmv_work) {
    double csr_values[4] = {1.0, 2.0, 3.0, 4.0};
    int32_t csr_row_ptrs[3] = {0, 2, 4};
    int32_t csr_cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_sparse_desc_t bsr;
    hala_sparse_desc_t csr_roundtrip;
    double bsr_values[4] = {0.0};
    int32_t bsr_row_ptrs[2] = {0};
    int32_t bsr_cols[1] = {0};
    double csr_roundtrip_values[4] = {0.0};
    int32_t csr_roundtrip_row_ptrs[3] = {0};
    int32_t csr_roundtrip_cols[4] = {0};
    double x[2] = {1.0, 1.0};
    double y[2] = {0.0, 0.0};

    init_csr_desc(&csr, 2, 2, 4, csr_values, csr_row_ptrs, csr_cols);
    init_bsr_desc(&bsr, 2, 2, 1, bsr_values, bsr_row_ptrs, bsr_cols, 2, 2);

    ASSERT_EQ(hala_sparse_convert(&csr, &bsr, HALA_SPARSE_BSR), HALA_OK);
    ASSERT_EQ_I64(bsr.nnz, 1);
    ASSERT_EQ(bsr_row_ptrs[0], 0);
    ASSERT_EQ(bsr_row_ptrs[1], 1);
    ASSERT_EQ(bsr_cols[0], 0);
    ASSERT_NEAR(bsr_values[0], 1.0, 1e-12);
    ASSERT_NEAR(bsr_values[1], 2.0, 1e-12);
    ASSERT_NEAR(bsr_values[2], 3.0, 1e-12);
    ASSERT_NEAR(bsr_values[3], 4.0, 1e-12);

    ASSERT_EQ(hala_sparse_spmv(&bsr, 1.0, x, 0.0, y), HALA_OK);
    ASSERT_NEAR(y[0], 3.0, 1e-12);
    ASSERT_NEAR(y[1], 7.0, 1e-12);

    init_csr_desc(&csr_roundtrip, 2, 2, 4, csr_roundtrip_values, csr_roundtrip_row_ptrs, csr_roundtrip_cols);
    ASSERT_EQ(hala_sparse_convert(&bsr, &csr_roundtrip, HALA_SPARSE_CSR), HALA_OK);
    ASSERT_EQ_I64(csr_roundtrip.nnz, 4);
    ASSERT_EQ(csr_roundtrip_row_ptrs[0], 0);
    ASSERT_EQ(csr_roundtrip_row_ptrs[1], 2);
    ASSERT_EQ(csr_roundtrip_row_ptrs[2], 4);
    ASSERT_NEAR(csr_roundtrip_values[0], 1.0, 1e-12);
    ASSERT_NEAR(csr_roundtrip_values[1], 2.0, 1e-12);
    ASSERT_NEAR(csr_roundtrip_values[2], 3.0, 1e-12);
    ASSERT_NEAR(csr_roundtrip_values[3], 4.0, 1e-12);
    PASS();
}

TEST(dia_convert_and_spmv_work) {
    double csr_values[7] = {2.0, -1.0, -1.0, 2.0, -1.0, -1.0, 2.0};
    int32_t csr_row_ptrs[4] = {0, 2, 5, 7};
    int32_t csr_cols[7] = {0, 1, 0, 1, 2, 1, 2};
    hala_sparse_desc_t csr;
    hala_sparse_desc_t dia;
    double dia_values[9] = {0.0};
    int32_t dia_offsets[3] = {0, 0, 0};
    double x[3] = {1.0, 2.0, 3.0};
    double y[3] = {0.0, 0.0, 0.0};

    init_csr_desc(&csr, 3, 3, 7, csr_values, csr_row_ptrs, csr_cols);
    init_dia_desc(&dia, 3, 3, 7, dia_values, dia_offsets, 3, 3);

    ASSERT_EQ(hala_sparse_convert(&csr, &dia, HALA_SPARSE_DIA), HALA_OK);
    ASSERT_EQ_I64(dia.nnz, 7);
    ASSERT_EQ(dia_offsets[0], -1);
    ASSERT_EQ(dia_offsets[1], 0);
    ASSERT_EQ(dia_offsets[2], 1);
    ASSERT_NEAR(dia_values[0], 0.0, 1e-12);
    ASSERT_NEAR(dia_values[1], -1.0, 1e-12);
    ASSERT_NEAR(dia_values[2], -1.0, 1e-12);
    ASSERT_NEAR(dia_values[3], 2.0, 1e-12);
    ASSERT_NEAR(dia_values[4], 2.0, 1e-12);
    ASSERT_NEAR(dia_values[5], 2.0, 1e-12);
    ASSERT_NEAR(dia_values[6], -1.0, 1e-12);
    ASSERT_NEAR(dia_values[7], -1.0, 1e-12);
    ASSERT_NEAR(dia_values[8], 0.0, 1e-12);

    ASSERT_EQ(hala_sparse_spmv(&dia, 1.0, x, 0.0, y), HALA_OK);
    ASSERT_NEAR(y[0], 0.0, 1e-12);
    ASSERT_NEAR(y[1], 0.0, 1e-12);
    ASSERT_NEAR(y[2], 4.0, 1e-12);
    PASS();
}

TEST(preconditioner_log_and_iterative_solve_work) {
    double values[4] = {4.0, 1.0, 1.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t jacobi_cfg;
    hala_precond_t* jacobi;
    hala_precond_t* user_pc;
    double rhs_precond[2] = {4.0, 9.0};
    double z[2] = {0.0, 0.0};
    hala_iter_log_t* log;
    hala_conv_diagnostic_t diagnostic;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};
    double user_scale = 0.5;

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    jacobi_cfg = hala_precond_config_default(HALA_PRECOND_JACOBI);
    jacobi = hala_precond_create(&csr, &jacobi_cfg);
    ASSERT_NOT_NULL(jacobi);
    ASSERT_EQ(hala_precond_apply(jacobi, rhs_precond, z, 2), HALA_OK);
    ASSERT_NEAR(z[0], 1.0, 1e-12);
    ASSERT_NEAR(z[1], 3.0, 1e-12);

    user_pc = hala_precond_create_user(copy_precond_apply, &user_scale, 2);
    ASSERT_NOT_NULL(user_pc);
    ASSERT_EQ(hala_precond_apply(user_pc, rhs_precond, z, 2), HALA_OK);
    ASSERT_NEAR(z[0], 2.0, 1e-12);
    ASSERT_NEAR(z[1], 4.5, 1e-12);

    log = hala_iter_log_create(8);
    ASSERT_NOT_NULL(log);
    hala_iter_log_append(log, 0, 1.0, 1.0);
    hala_iter_log_append(log, 1, 0.1, 0.1);
    hala_iter_log_append(log, 2, 1e-6, 1e-6);
    diagnostic = hala_conv_analyze(log, 1e-5, 8, "cg", "jacobi");
    ASSERT_EQ(diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(hala_conv_status_name(diagnostic.status), "converged") == 0);
    hala_iter_log_destroy(log);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_CG);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, jacobi, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 1.0 / 11.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 7.0 / 11.0, 1e-8);
    hala_iter_result_free(&result);

    hala_precond_destroy(user_pc);
    hala_precond_destroy(jacobi);
    PASS();
}

TEST(ic0_preconditioner_supports_spd_systems) {
    double values[4] = {4.0, 1.0, 1.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t ic0_cfg;
    hala_precond_t* ic0;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double rhs[2] = {1.0, 2.0};
    double z[2] = {0.0, 0.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    ic0_cfg = hala_precond_config_default(HALA_PRECOND_IC0);
    ic0 = hala_precond_create(&csr, &ic0_cfg);
    ASSERT_NOT_NULL(ic0);
    ASSERT_EQ(hala_precond_get_type(ic0), HALA_PRECOND_IC0);
    ASSERT_TRUE(strcmp(hala_precond_type_name(hala_precond_get_type(ic0)), "ic0") == 0);

    ASSERT_EQ(hala_precond_apply(ic0, rhs, z, 2), HALA_OK);
    ASSERT_NEAR(z[0], 1.0 / 11.0, 1e-8);
    ASSERT_NEAR(z[1], 7.0 / 11.0, 1e-8);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_CG);
    iter_cfg.max_iter = 16;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, rhs, NULL, ic0, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 1.0 / 11.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 7.0 / 11.0, 1e-8);
    hala_iter_result_free(&result);

    hala_precond_destroy(ic0);
    PASS();
}

TEST(ilut_preconditioner_supports_general_nonsymmetric_systems) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t ilut_cfg;
    hala_precond_t* ilut;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double rhs[2] = {1.0, 2.0};
    double z[2] = {0.0, 0.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    ilut_cfg = hala_precond_config_default(HALA_PRECOND_ILUT);
    ilut_cfg.drop_tol = 1e-12;
    ilut = hala_precond_create(&csr, &ilut_cfg);
    ASSERT_NOT_NULL(ilut);
    ASSERT_EQ(hala_precond_get_type(ilut), HALA_PRECOND_ILUT);
    ASSERT_TRUE(strcmp(hala_precond_type_name(hala_precond_get_type(ilut)), "ilut") == 0);

    ASSERT_EQ(hala_precond_apply(ilut, rhs, z, 2), HALA_OK);
    ASSERT_NEAR(z[0], 0.1, 1e-8);
    ASSERT_NEAR(z[1], 0.6, 1e-8);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_BICGSTAB);
    iter_cfg.max_iter = 24;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, rhs, NULL, ilut, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);

    hala_precond_destroy(ilut);
    PASS();
}

TEST(spai_preconditioner_supports_general_nonsymmetric_systems) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t spai_cfg;
    hala_precond_t* spai;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double rhs[2] = {1.0, 2.0};
    double z[2] = {0.0, 0.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    spai_cfg = hala_precond_config_default(HALA_PRECOND_SPAI);
    spai_cfg.drop_tol = 1e-12;
    spai = hala_precond_create(&csr, &spai_cfg);
    ASSERT_NOT_NULL(spai);
    ASSERT_EQ(hala_precond_get_type(spai), HALA_PRECOND_SPAI);
    ASSERT_TRUE(strcmp(hala_precond_type_name(hala_precond_get_type(spai)), "spai") == 0);

    ASSERT_EQ(hala_precond_apply(spai, rhs, z, 2), HALA_OK);
    ASSERT_NEAR(z[0], 0.1, 1e-8);
    ASSERT_NEAR(z[1], 0.6, 1e-8);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_BICGSTAB);
    iter_cfg.max_iter = 24;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, rhs, NULL, spai, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);

    hala_precond_destroy(spai);
    PASS();
}

TEST(amg_preconditioner_supports_spd_systems) {
    double values[10] = {4.0, -1.0, -1.0, 4.0, -1.0, -1.0, 4.0, -1.0, -1.0, 3.0};
    int32_t row_ptrs[5] = {0, 2, 5, 8, 10};
    int32_t cols[10] = {0, 1, 0, 1, 2, 1, 2, 3, 2, 3};
    hala_sparse_desc_t csr;
    hala_precond_config_t amg_cfg;
    hala_precond_t* amg;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double rhs_probe[4] = {1.0, 2.0, 2.0, 1.0};
    double z[4] = {0.0, 0.0, 0.0, 0.0};
    double b[4] = {1.0, 0.0, 0.0, 1.0};

    init_csr_desc(&csr, 4, 4, 10, values, row_ptrs, cols);

    amg_cfg = hala_precond_config_default(HALA_PRECOND_AMG);
    amg_cfg.amg_levels = 2;
    amg_cfg.amg_smoother_iters = 2;
    amg_cfg.omega = 0.8;
    amg = hala_precond_create(&csr, &amg_cfg);
    ASSERT_NOT_NULL(amg);
    ASSERT_EQ(hala_precond_get_type(amg), HALA_PRECOND_AMG);
    ASSERT_TRUE(strcmp(hala_precond_type_name(hala_precond_get_type(amg)), "amg") == 0);

    ASSERT_EQ(hala_precond_apply(amg, rhs_probe, z, 4), HALA_OK);
    ASSERT_TRUE(fabs(z[0]) > 1e-12 || fabs(z[1]) > 1e-12 || fabs(z[2]) > 1e-12 || fabs(z[3]) > 1e-12);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_CG);
    iter_cfg.max_iter = 48;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, amg, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 0.27450980392156865, 1e-6);
    ASSERT_NEAR(result.solution[1], 0.09803921568627451, 1e-6);
    ASSERT_NEAR(result.solution[2], 0.1176470588235294, 1e-6);
    ASSERT_NEAR(result.solution[3], 0.3725490196078431, 1e-6);
    hala_iter_result_free(&result);

    hala_precond_destroy(amg);
    PASS();
}

TEST(cgs_iterative_solve_handles_general_nonsymmetric_system) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t jacobi_cfg;
    hala_precond_t* jacobi;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    jacobi_cfg = hala_precond_config_default(HALA_PRECOND_JACOBI);
    jacobi = hala_precond_create(&csr, &jacobi_cfg);
    ASSERT_NOT_NULL(jacobi);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_CGS);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, jacobi, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);

    hala_precond_destroy(jacobi);
    PASS();
}

TEST(minres_iterative_solve_handles_symmetric_indefinite_system) {
    double values[4] = {0.0, 1.0, 1.0, 0.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_MINRES);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 2.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 1.0, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(minres_supports_jacobi_preconditioning_for_symmetric_indefinite_system) {
    double values[4] = {2.0, 3.0, 3.0, 1.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t jacobi_cfg;
    hala_precond_t* jacobi;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {5.0, 4.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    jacobi_cfg = hala_precond_config_default(HALA_PRECOND_JACOBI);
    jacobi = hala_precond_create(&csr, &jacobi_cfg);
    ASSERT_NOT_NULL(jacobi);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_MINRES);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, jacobi, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 1.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 1.0, 1e-8);
    hala_iter_result_free(&result);
    hala_precond_destroy(jacobi);
    PASS();
}

TEST(minres_rejects_nonsymmetric_systems_with_clear_diagnostic) {
    double values[4] = {1.0, 2.0, 0.0, 1.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {3.0, 1.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_MINRES);
    iter_cfg.max_iter = 16;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log == NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_BREAKDOWN);
    ASSERT_TRUE(strstr(result.diagnostic.diagnosis, "symmetric") != NULL);
    hala_iter_result_free(&result);
    PASS();
}

TEST(tfqmr_iterative_solve_handles_general_nonsymmetric_system) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t jacobi_cfg;
    hala_precond_t* jacobi;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    jacobi_cfg = hala_precond_config_default(HALA_PRECOND_JACOBI);
    jacobi = hala_precond_create(&csr, &jacobi_cfg);
    ASSERT_NOT_NULL(jacobi);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_TFQMR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, jacobi, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "tfqmr") == 0);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);

    hala_precond_destroy(jacobi);
    PASS();
}

TEST(qmr_iterative_solve_handles_general_nonsymmetric_system) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_QMR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "qmr") == 0);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsqr_iterative_solve_handles_general_square_system) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSQR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsqr") == 0);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsqr_iterative_solve_handles_overdetermined_system) {
    double values[4] = {1.0, 1.0, 1.0, 1.0};
    int32_t row_ptrs[4] = {0, 1, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[3] = {1.0, 2.0, 2.0};

    init_csr_desc(&csr, 3, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSQR);
    iter_cfg.max_iter = 64;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsqr") == 0);
    ASSERT_NEAR(result.solution[0], 2.0 / 3.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 5.0 / 3.0, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsqr_iterative_solve_handles_overdetermined_system_with_jacobi_preconditioner) {
    double values[4] = {1.0, 1.0, 1.0, 1.0};
    int32_t row_ptrs[4] = {0, 1, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t jacobi_cfg;
    hala_precond_t* jacobi;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[3] = {1.0, 2.0, 2.0};
    double z[2] = {0.0, 0.0};

    init_csr_desc(&csr, 3, 2, 4, values, row_ptrs, cols);

    jacobi_cfg = hala_precond_config_default(HALA_PRECOND_JACOBI);
    jacobi = hala_precond_create(&csr, &jacobi_cfg);
    ASSERT_NOT_NULL(jacobi);
    ASSERT_EQ(hala_precond_apply(jacobi, (double[]){1.0, 2.0}, z, 2), HALA_OK);
    ASSERT_TRUE(fabs(z[0]) > 1e-12 || fabs(z[1]) > 1e-12);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSQR);
    iter_cfg.max_iter = 64;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, jacobi, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_NEAR(result.solution[0], 2.0 / 3.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 5.0 / 3.0, 1e-8);
    hala_iter_result_free(&result);
    hala_precond_destroy(jacobi);
    PASS();
}

TEST(lsmr_iterative_solve_handles_general_square_system) {
    double values[4] = {4.0, 1.0, 2.0, 3.0};
    int32_t row_ptrs[3] = {0, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {1.0, 2.0};

    init_csr_desc(&csr, 2, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSMR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsmr") == 0);
    ASSERT_NEAR(result.solution[0], 0.1, 1e-8);
    ASSERT_NEAR(result.solution[1], 0.6, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsmr_iterative_solve_handles_overdetermined_system) {
    double values[4] = {1.0, 1.0, 1.0, 1.0};
    int32_t row_ptrs[4] = {0, 1, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[3] = {1.0, 2.0, 2.0};

    init_csr_desc(&csr, 3, 2, 4, values, row_ptrs, cols);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSMR);
    iter_cfg.max_iter = 64;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsmr") == 0);
    ASSERT_NEAR(result.solution[0], 2.0 / 3.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 5.0 / 3.0, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsqr_iterative_solve_handles_bsr_square_system) {
    double csr_values[4] = {1.0, 2.0, 3.0, 4.0};
    int32_t csr_row_ptrs[3] = {0, 2, 4};
    int32_t csr_cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_sparse_desc_t bsr;
    double bsr_values[4] = {0.0};
    int32_t bsr_row_ptrs[2] = {0};
    int32_t bsr_cols[1] = {0};
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {5.0, 11.0};

    init_csr_desc(&csr, 2, 2, 4, csr_values, csr_row_ptrs, csr_cols);
    init_bsr_desc(&bsr, 2, 2, 1, bsr_values, bsr_row_ptrs, bsr_cols, 2, 2);
    ASSERT_EQ(hala_sparse_convert(&csr, &bsr, HALA_SPARSE_BSR), HALA_OK);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSQR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&bsr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsqr") == 0);
    ASSERT_NEAR(result.solution[0], 1.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 2.0, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsqr_iterative_solve_handles_dia_square_system) {
    double csr_values[4] = {1.0, 2.0, 3.0, 4.0};
    int32_t csr_row_ptrs[3] = {0, 2, 4};
    int32_t csr_cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_sparse_desc_t dia;
    double dia_values[6] = {0.0};
    int32_t dia_offsets[3] = {0};
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {5.0, 11.0};

    init_csr_desc(&csr, 2, 2, 4, csr_values, csr_row_ptrs, csr_cols);
    init_dia_desc(&dia, 2, 2, 4, dia_values, dia_offsets, 3, 2);
    ASSERT_EQ(hala_sparse_convert(&csr, &dia, HALA_SPARSE_DIA), HALA_OK);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSQR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&dia, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsqr") == 0);
    ASSERT_NEAR(result.solution[0], 1.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 2.0, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsmr_iterative_solve_handles_bsr_square_system) {
    double csr_values[4] = {1.0, 2.0, 3.0, 4.0};
    int32_t csr_row_ptrs[3] = {0, 2, 4};
    int32_t csr_cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_sparse_desc_t bsr;
    double bsr_values[4] = {0.0};
    int32_t bsr_row_ptrs[2] = {0};
    int32_t bsr_cols[1] = {0};
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[2] = {5.0, 11.0};

    init_csr_desc(&csr, 2, 2, 4, csr_values, csr_row_ptrs, csr_cols);
    init_bsr_desc(&bsr, 2, 2, 1, bsr_values, bsr_row_ptrs, bsr_cols, 2, 2);
    ASSERT_EQ(hala_sparse_convert(&csr, &bsr, HALA_SPARSE_BSR), HALA_OK);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSMR);
    iter_cfg.max_iter = 32;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&bsr, b, NULL, NULL, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsmr") == 0);
    ASSERT_NEAR(result.solution[0], 1.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 2.0, 1e-8);
    hala_iter_result_free(&result);
    PASS();
}

TEST(lsmr_iterative_solve_handles_overdetermined_system_with_amg_preconditioner) {
    double values[4] = {1.0, 1.0, 1.0, 1.0};
    int32_t row_ptrs[4] = {0, 1, 2, 4};
    int32_t cols[4] = {0, 1, 0, 1};
    hala_sparse_desc_t csr;
    hala_precond_config_t amg_cfg;
    hala_precond_t* amg;
    hala_iter_config_t iter_cfg;
    hala_iter_result_t result;
    double b[3] = {1.0, 2.0, 2.0};
    double z[2] = {0.0, 0.0};

    init_csr_desc(&csr, 3, 2, 4, values, row_ptrs, cols);

    amg_cfg = hala_precond_config_default(HALA_PRECOND_AMG);
    amg_cfg.amg_levels = 2;
    amg_cfg.amg_smoother_iters = 2;
    amg_cfg.omega = 0.8;
    amg = hala_precond_create(&csr, &amg_cfg);
    ASSERT_NOT_NULL(amg);
    ASSERT_EQ(hala_precond_apply(amg, (double[]){1.0, 2.0}, z, 2), HALA_OK);
    ASSERT_TRUE(fabs(z[0]) > 1e-12 || fabs(z[1]) > 1e-12);

    iter_cfg = hala_iter_config_default(HALA_SOLVER_LSMR);
    iter_cfg.max_iter = 64;
    iter_cfg.log_convergence = true;
    result = hala_sparse_solve_iter(&csr, b, NULL, amg, &iter_cfg);
    ASSERT_NOT_NULL(result.solution);
    ASSERT_TRUE(result.log != NULL);
    ASSERT_EQ(result.diagnostic.status, HALA_CONV_CONVERGED);
    ASSERT_TRUE(strcmp(result.diagnostic.solver_name, "lsmr") == 0);
    ASSERT_NEAR(result.solution[0], 2.0 / 3.0, 1e-8);
    ASSERT_NEAR(result.solution[1], 5.0 / 3.0, 1e-8);
    hala_iter_result_free(&result);
    hala_precond_destroy(amg);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("HaLa Sparse Linalg Governance");

    RUN_TEST(contract_sort_sum_and_convert_work);
    RUN_TEST(pattern_only_contract_validation_accepts_structure_only_governance);
    RUN_TEST(reorder_permute_and_spmv_work);
    RUN_TEST(reorder_extended_algorithms_emit_formal_permutations);
    RUN_TEST(bsr_convert_and_spmv_work);
    RUN_TEST(dia_convert_and_spmv_work);
    RUN_TEST(preconditioner_log_and_iterative_solve_work);
    RUN_TEST(ic0_preconditioner_supports_spd_systems);
    RUN_TEST(ilut_preconditioner_supports_general_nonsymmetric_systems);
    RUN_TEST(spai_preconditioner_supports_general_nonsymmetric_systems);
    RUN_TEST(amg_preconditioner_supports_spd_systems);
    RUN_TEST(cgs_iterative_solve_handles_general_nonsymmetric_system);
    RUN_TEST(minres_iterative_solve_handles_symmetric_indefinite_system);
    RUN_TEST(minres_supports_jacobi_preconditioning_for_symmetric_indefinite_system);
    RUN_TEST(minres_rejects_nonsymmetric_systems_with_clear_diagnostic);
    RUN_TEST(tfqmr_iterative_solve_handles_general_nonsymmetric_system);
    RUN_TEST(qmr_iterative_solve_handles_general_nonsymmetric_system);
    RUN_TEST(lsqr_iterative_solve_handles_general_square_system);
    RUN_TEST(lsqr_iterative_solve_handles_overdetermined_system);
    RUN_TEST(lsqr_iterative_solve_handles_overdetermined_system_with_jacobi_preconditioner);
    RUN_TEST(lsqr_iterative_solve_handles_bsr_square_system);
    RUN_TEST(lsqr_iterative_solve_handles_dia_square_system);
    RUN_TEST(lsmr_iterative_solve_handles_general_square_system);
    RUN_TEST(lsmr_iterative_solve_handles_overdetermined_system);
    RUN_TEST(lsmr_iterative_solve_handles_bsr_square_system);
    RUN_TEST(lsmr_iterative_solve_handles_overdetermined_system_with_amg_preconditioner);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
