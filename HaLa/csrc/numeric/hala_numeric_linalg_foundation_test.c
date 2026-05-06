#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_linalg_foundation.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

TEST(version_and_budget_contract_are_stable) {
    const uint64_t elem = (uint64_t)sizeof(double);

    ASSERT_TRUE(strcmp(hala_linalg_foundation_version(), "dense-linalg.foundation.v1") == 0);

    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_LU, 3, 4, 0, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        (int64_t)(12 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_QR, 3, 4, 0, HALA_LINALG_BUDGET_STRATEGY_MINIMAL),
        (int64_t)(15 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_CHOLESKY, 4, 4, 0, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        (int64_t)(16 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_SVD, 3, 2, 0, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        (int64_t)(19 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_EIG, 5, 5, 0, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        (int64_t)(75 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_SOLVE, 3, 3, 2, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        (int64_t)(15 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_LSTSQ, 4, 2, 3, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        (int64_t)(16 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_LU, 3, 4, 0, HALA_LINALG_BUDGET_STRATEGY_OPTIMAL),
        (int64_t)(24 * elem));
    ASSERT_EQ_I64(
        (int64_t)hala_linalg_workspace_budget_bytes(
            HALA_LINALG_BUDGET_LU, 0, 4, 0, HALA_LINALG_BUDGET_STRATEGY_AUTO),
        0);

    PASS();
}

TEST(validation_metrics_cover_reference_and_shape_rules) {
    const int64_t shape2[1] = {2};
    const int64_t shape3[1] = {3};
    const double left_data[2] = {2.0, 4.0};
    const double right_data[2] = {1.0, 2.0};
    const double zero_ref_data[2] = {0.0, 0.0};
    const double mismatch_data[3] = {1.0, 2.0, 3.0};
    hala_array_t* left = hala_array_from_data(left_data, 1, shape2, HALA_F64);
    hala_array_t* right = hala_array_from_data(right_data, 1, shape2, HALA_F64);
    hala_array_t* zero_ref = hala_array_from_data(zero_ref_data, 1, shape2, HALA_F64);
    hala_array_t* mismatch = hala_array_from_data(mismatch_data, 1, shape3, HALA_F64);

    ASSERT_NOT_NULL(left);
    ASSERT_NOT_NULL(right);
    ASSERT_NOT_NULL(zero_ref);
    ASSERT_NOT_NULL(mismatch);

    ASSERT_NEAR(hala_linalg_validation_max_abs_diff(left, right), 2.0, 1e-15);
    ASSERT_NEAR(hala_linalg_validation_relative_diff(left, right), 1.0, 1e-15);
    ASSERT_NEAR(hala_linalg_validation_relative_diff(left, zero_ref), 4.47213595499958, 1e-12);
    ASSERT_TRUE(isinf(hala_linalg_validation_max_abs_diff(left, mismatch)));
    ASSERT_TRUE(isinf(hala_linalg_validation_relative_diff(left, mismatch)));

    hala_array_decref(mismatch);
    hala_array_decref(zero_ref);
    hala_array_decref(right);
    hala_array_decref(left);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_linalg_foundation");

    RUN_TEST(version_and_budget_contract_are_stable);
    RUN_TEST(validation_metrics_cover_reference_and_shape_rules);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
