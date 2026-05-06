#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_winsimd.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

#define ASSERT_VECTOR_NEAR(actual, expected, count, tol) do { \
    for (int32_t hala_vec_i = 0; hala_vec_i < (count); ++hala_vec_i) { \
        ASSERT_NEAR((actual)[hala_vec_i], (expected)[hala_vec_i], (tol)); \
    } \
} while (0)

TEST(reduction_kernels_match_reference_math) {
    const double x[] = {1.0, -2.0, 3.5, 4.0, -0.5};
    const double y[] = {2.0, 0.5, -1.0, 1.5, 4.0};

    ASSERT_NEAR(hala_simd_sum_f64(x, 5), 6.0, 1e-12);
    ASSERT_NEAR(hala_simd_asum_f64(x, 5), 11.0, 1e-12);
    ASSERT_NEAR(hala_simd_dot_f64(x, y, 5), 1.5, 1e-12);
    ASSERT_NEAR(hala_simd_nrm2_f64(x, 5), sqrt(33.5), 1e-12);
    PASS();
}

TEST(vector_kernels_transform_buffers_in_place) {
    const double src[] = {1.0, -2.0, 3.5, 4.0};
    const double mul_rhs[] = {2.0, 3.0, -1.0, 0.5};
    double copied[] = {0.0, 0.0, 0.0, 0.0};
    double scaled[] = {1.0, -2.0, 3.5, 4.0};
    double axpy_target[] = {4.0, 5.0, 6.0, 7.0};
    double multiplied[] = {0.0, 0.0, 0.0, 0.0};
    double added[] = {0.0, 0.0, 0.0, 0.0};
    double filled[] = {1.0, 2.0, 3.0, 4.0};
    const double expected_axpy[] = {4.5, 4.0, 7.75, 9.0};
    const double expected_mul[] = {2.0, -6.0, -3.5, 2.0};
    const double expected_add[] = {3.0, 1.0, 2.5, 4.5};
    const double expected_fill[] = {-3.0, -3.0, -3.0, -3.0};

    hala_simd_copy_f64(src, copied, 4);
    hala_simd_scal_f64(-2.0, scaled, 4);
    hala_simd_axpy_f64(0.5, src, axpy_target, 4);
    hala_simd_vmul_f64(src, mul_rhs, multiplied, 4);
    hala_simd_vadd_f64(src, mul_rhs, added, 4);
    hala_simd_fill_f64(-3.0, filled, 4);

    ASSERT_VECTOR_NEAR(copied, src, 4, 0.0);
    ASSERT_VECTOR_NEAR(scaled, ((const double[]){-2.0, 4.0, -7.0, -8.0}), 4, 1e-12);
    ASSERT_VECTOR_NEAR(axpy_target, expected_axpy, 4, 1e-12);
    ASSERT_VECTOR_NEAR(multiplied, expected_mul, 4, 1e-12);
    ASSERT_VECTOR_NEAR(added, expected_add, 4, 1e-12);
    ASSERT_VECTOR_NEAR(filled, expected_fill, 4, 0.0);
    PASS();
}

TEST(compensated_sum_is_not_worse_than_plain_sum) {
    const double cancellation[] = {
        1.0e16, 1.0, -1.0e16, 0.0,
        1.0e16, 1.0, -1.0e16, 0.0
    };
    const double plain = hala_simd_sum_f64(cancellation, 8);
    const double compensated = hala_simd_kahan_sum_f64(cancellation, 8);

    ASSERT_TRUE(fabs(compensated - 2.0) <= fabs(plain - 2.0));
    ASSERT_NEAR(hala_simd_max_f64(cancellation, 8), 1.0e16, 0.0);
    ASSERT_NEAR(hala_simd_min_f64(cancellation, 8), -1.0e16, 0.0);
    PASS();
}

TEST(frozen_objects_expose_fallback_contract) {
    hala_simd_fallback_statement_t fallback;
    hala_simd_isa_dispatch_record_t dispatch;
    int32_t count = hala_simd_vector_path_asset_count();
    const hala_simd_vector_path_asset_t* first = hala_simd_vector_path_asset_get(0);
    const hala_simd_vector_path_asset_t* last = hala_simd_vector_path_asset_get(count - 1);

    ASSERT_EQ(hala_simd_fallback_statement_init(&fallback), HALA_OK);
    ASSERT_EQ(hala_simd_dispatch_record_init(&dispatch), HALA_OK);
    ASSERT_TRUE(count >= 13);
    ASSERT_NOT_NULL(first);
    ASSERT_NOT_NULL(last);
    ASSERT_TRUE(strcmp(fallback.backend_name, "hala.windows.scalar") == 0);
    ASSERT_TRUE(strcmp(first->kernel_name, "sum_f64") == 0);
    ASSERT_TRUE(fallback.enabled == 1);
    ASSERT_TRUE(fallback.overlap_safe_copy == 1);
    ASSERT_TRUE(dispatch.uses_scalar_fallback == 1);
    ASSERT_EQ(dispatch.asset_count, count);
    ASSERT_TRUE(hala_simd_vector_path_asset_get(-1) == NULL);
    ASSERT_TRUE(hala_simd_vector_path_asset_get(count) == NULL);
    PASS();
}

TEST(dispatch_evidence_and_drift_reports_match_reference) {
    const double cancellation[] = {
        1.0e16, 1.0, -1.0e16, 0.0,
        1.0e16, 1.0, -1.0e16, 0.0
    };
    const double lhs[] = {1.0, -2.0, 3.0, -4.0};
    const double rhs[] = {0.5, 2.0, -1.0, 1.5};
    hala_simd_numeric_drift_t sum_drift;
    hala_simd_numeric_drift_t dot_drift;
    hala_simd_numeric_drift_t add_drift;
    hala_simd_numeric_drift_t fill_drift;

    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_SUM_F64, 0.0, cancellation, NULL, 8, 0.0, 0.0, &sum_drift), HALA_OK);
    ASSERT_TRUE(sum_drift.within_tolerance == 1);
    ASSERT_NEAR(sum_drift.reference_metric, 2.0, 1e-12);
    ASSERT_NEAR(sum_drift.candidate_metric, 2.0, 1e-12);

    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_DOT_F64, 0.0, lhs, rhs, 4, 0.0, 0.0, &dot_drift), HALA_OK);
    ASSERT_TRUE(dot_drift.within_tolerance == 1);
    ASSERT_NEAR(dot_drift.max_abs_diff, 0.0, 0.0);

    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_VADD_F64, 0.0, lhs, rhs, 4, 0.0, 0.0, &add_drift), HALA_OK);
    ASSERT_TRUE(add_drift.compared_as_vector == 1);
    ASSERT_TRUE(add_drift.within_tolerance == 1);
    ASSERT_NEAR(add_drift.aggregate_abs_diff, 0.0, 0.0);

    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_FILL_F64, -2.5, NULL, NULL, 4, 0.0, 0.0, &fill_drift), HALA_OK);
    ASSERT_TRUE(fill_drift.compared_as_vector == 1);
    ASSERT_TRUE(fill_drift.within_tolerance == 1);
    ASSERT_NEAR(fill_drift.reference_metric, 10.0, 1e-12);
    PASS();
}

TEST(empty_and_null_inputs_follow_fallback_contract) {
    double untouched[] = {7.0, 8.0, 9.0};

    hala_simd_copy_f64(NULL, untouched, 3);
    hala_simd_scal_f64(2.0, untouched, 0);
    hala_simd_axpy_f64(2.0, NULL, untouched, 3);
    hala_simd_fill_f64(1.0, untouched, -1);

    ASSERT_VECTOR_NEAR(untouched, ((const double[]){7.0, 8.0, 9.0}), 3, 0.0);
    ASSERT_NEAR(hala_simd_sum_f64(NULL, 3), 0.0, 0.0);
    ASSERT_NEAR(hala_simd_dot_f64(NULL, untouched, 3), 0.0, 0.0);
    ASSERT_NEAR(hala_simd_nrm2_f64(NULL, 3), 0.0, 0.0);
    ASSERT_NEAR(hala_simd_asum_f64(NULL, 3), 0.0, 0.0);
    ASSERT_NEAR(hala_simd_max_f64(NULL, 0), -1.0e308, 0.0);
    ASSERT_NEAR(hala_simd_min_f64(NULL, 0), 1.0e308, 0.0);
    PASS();
}

TEST(object_error_paths_reject_invalid_inputs) {
    const double one[] = {1.0};
    hala_simd_numeric_drift_t drift;

    ASSERT_EQ(hala_simd_fallback_statement_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_simd_dispatch_record_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_SUM_F64, 0.0, NULL, NULL, 1, 1e-12, 1e-12, &drift), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_DOT_F64, 0.0, one, NULL, 1, 1e-12, 1e-12, &drift), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_SUM_F64, 0.0, one, NULL, -1, 1e-12, 1e-12, &drift), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_simd_numeric_drift_compare(HALA_SIMD_KERNEL_SUM_F64, 0.0, one, NULL, 1, -1.0, 1e-12, &drift), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_simd_numeric_drift_compare((hala_simd_kernel_t)99, 0.0, NULL, NULL, 0, 1e-12, 1e-12, &drift), HALA_ERR_INVALID_ARG);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_winsimd");

    RUN_TEST(reduction_kernels_match_reference_math);
    RUN_TEST(vector_kernels_transform_buffers_in_place);
    RUN_TEST(compensated_sum_is_not_worse_than_plain_sum);
    RUN_TEST(frozen_objects_expose_fallback_contract);
    RUN_TEST(dispatch_evidence_and_drift_reports_match_reference);
    RUN_TEST(empty_and_null_inputs_follow_fallback_contract);
    RUN_TEST(object_error_paths_reject_invalid_inputs);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
