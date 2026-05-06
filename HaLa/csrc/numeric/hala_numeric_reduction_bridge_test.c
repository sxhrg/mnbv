#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "reduction.h"
#include "../tests/hala_test.h"

#include <math.h>

TEST(basic_reduction_kernels_match_reference_math) {
    const double x[] = {1.0, -2.0, 3.5, 4.0, -0.5};
    const double y[] = {2.0, 0.5, -1.0, 1.5, 4.0};
    const hala_dense_vector_view_t x_view = {x, 5, HALA_F64};
    const hala_dense_vector_view_t y_view = {y, 5, HALA_F64};
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&x_view, &value), HALA_OK);
    ASSERT_NEAR(value, 6.0, 1e-12);

    ASSERT_EQ(hala_dense_vector_asum(&x_view, &value), HALA_OK);
    ASSERT_NEAR(value, 11.0, 1e-12);

    ASSERT_EQ(hala_dense_vector_nrm2(&x_view, &value), HALA_OK);
    ASSERT_NEAR(value, sqrt(33.5), 1e-12);

    ASSERT_EQ(hala_dense_vector_dot(&x_view, &y_view, &value), HALA_OK);
    ASSERT_NEAR(value, 1.5, 1e-12);
    PASS();
}

TEST(special_values_follow_the_reduction_contract) {
    const double with_nan[] = {1.0, NAN, 2.0};
    const double mixed_inf[] = {INFINITY, -INFINITY};
    const double abs_inf[] = {1.0, -INFINITY};
    const double dot_inf_left[] = {INFINITY, INFINITY};
    const double dot_inf_right[] = {1.0, -1.0};
    const double norm_inf[] = {3.0, INFINITY};
    const hala_dense_vector_view_t nan_view = {with_nan, 3, HALA_F64};
    const hala_dense_vector_view_t mixed_inf_view = {mixed_inf, 2, HALA_F64};
    const hala_dense_vector_view_t abs_inf_view = {abs_inf, 2, HALA_F64};
    const hala_dense_vector_view_t dot_left_view = {dot_inf_left, 2, HALA_F64};
    const hala_dense_vector_view_t dot_right_view = {dot_inf_right, 2, HALA_F64};
    const hala_dense_vector_view_t norm_inf_view = {norm_inf, 2, HALA_F64};
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&nan_view, &value), HALA_OK);
    ASSERT_TRUE(value != value);

    ASSERT_EQ(hala_dense_vector_sum(&mixed_inf_view, &value), HALA_OK);
    ASSERT_TRUE(value != value);

    ASSERT_EQ(hala_dense_vector_asum(&abs_inf_view, &value), HALA_OK);
    ASSERT_TRUE(isinf(value) && value > 0.0);

    ASSERT_EQ(hala_dense_vector_nrm2(&norm_inf_view, &value), HALA_OK);
    ASSERT_TRUE(isinf(value) && value > 0.0);

    ASSERT_EQ(hala_dense_vector_dot(&dot_left_view, &dot_right_view, &value), HALA_OK);
    ASSERT_TRUE(value != value);
    PASS();
}

TEST(empty_vectors_reduce_to_zero) {
    const hala_dense_vector_view_t empty = {NULL, 0, HALA_F64};
    double value = -1.0;

    ASSERT_EQ(hala_dense_vector_sum(&empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);

    ASSERT_EQ(hala_dense_vector_asum(&empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);

    ASSERT_EQ(hala_dense_vector_nrm2(&empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);

    ASSERT_EQ(hala_dense_vector_dot(&empty, &empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);
    PASS();
}

TEST(error_paths_validate_views_and_lengths) {
    const double one[] = {1.0};
    const double two[] = {1.0, 2.0};
    const hala_dense_vector_view_t good = {one, 1, HALA_F64};
    const hala_dense_vector_view_t bad_dtype = {one, 1, HALA_F32};
    const hala_dense_vector_view_t bad_length = {one, -1, HALA_F64};
    const hala_dense_vector_view_t mismatch = {two, 2, HALA_F64};
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(NULL, &value), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_sum(&good, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_sum(&bad_dtype, &value), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_sum(&bad_length, &value), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_dense_vector_dot(NULL, &good, &value), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_dot(&good, NULL, &value), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_dot(&good, &good, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_dot(&good, &mismatch, &value), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_dense_vector_dot(&bad_dtype, &good, &value), HALA_ERR_DTYPE);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_reduction_bridge");

    RUN_TEST(basic_reduction_kernels_match_reference_math);
    RUN_TEST(special_values_follow_the_reduction_contract);
    RUN_TEST(empty_vectors_reduce_to_zero);
    RUN_TEST(error_paths_validate_views_and_lengths);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
