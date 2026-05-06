#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "blas1.h"
#include "../tests/hala_test.h"

#include <math.h>

#define ASSERT_VECTOR_NEAR(actual, expected, count, tol) do { \
    for (int32_t hala_vec_i = 0; hala_vec_i < (count); ++hala_vec_i) { \
        ASSERT_NEAR((actual)[hala_vec_i], (expected)[hala_vec_i], (tol)); \
    } \
} while (0)

TEST(basic_blas1_bridge_kernels_match_reference_math) {
    const double x[] = {1.0, -2.0, 3.5, 4.0};
    const double y[] = {2.0, 0.5, -1.0, 1.5};
    const double expected_scaled[] = {-2.0, 4.0, -7.0, -8.0};
    const double expected_axpy[] = {4.5, 4.0, 7.75, 9.0};
    const double expected_added[] = {3.0, -1.5, 2.5, 5.5};
    const double expected_multiplied[] = {2.0, -1.0, -3.5, 6.0};
    const double expected_filled[] = {-3.0, -3.0, -3.0, -3.0};
    const hala_dense_vector_view_t x_view = {x, 4, HALA_F64};
    const hala_dense_vector_view_t y_view = {y, 4, HALA_F64};
    double copied[] = {0.0, 0.0, 0.0, 0.0};
    double filled[] = {9.0, 9.0, 9.0, 9.0};
    double scaled[] = {1.0, -2.0, 3.5, 4.0};
    double axpy_target[] = {4.0, 5.0, 6.0, 7.0};
    double added[] = {0.0, 0.0, 0.0, 0.0};
    double multiplied[] = {0.0, 0.0, 0.0, 0.0};
    const hala_dense_vector_view_mut_t copied_view = {copied, 4, HALA_F64};
    const hala_dense_vector_view_mut_t filled_view = {filled, 4, HALA_F64};
    const hala_dense_vector_view_mut_t scaled_view = {scaled, 4, HALA_F64};
    const hala_dense_vector_view_mut_t axpy_view = {axpy_target, 4, HALA_F64};
    const hala_dense_vector_view_mut_t added_view = {added, 4, HALA_F64};
    const hala_dense_vector_view_mut_t multiplied_view = {multiplied, 4, HALA_F64};

    ASSERT_EQ(hala_dense_vector_copy(&x_view, &copied_view), HALA_OK);
    ASSERT_EQ(hala_dense_vector_fill(-3.0, &filled_view), HALA_OK);
    ASSERT_EQ(hala_dense_vector_scal(-2.0, &scaled_view), HALA_OK);
    ASSERT_EQ(hala_dense_vector_axpy(0.5, &x_view, &axpy_view), HALA_OK);
    ASSERT_EQ(hala_dense_vector_vadd(&x_view, &y_view, &added_view), HALA_OK);
    ASSERT_EQ(hala_dense_vector_vmul(&x_view, &y_view, &multiplied_view), HALA_OK);

    ASSERT_VECTOR_NEAR(copied, x, 4, 0.0);
    ASSERT_VECTOR_NEAR(filled, expected_filled, 4, 0.0);
    ASSERT_VECTOR_NEAR(scaled, expected_scaled, 4, 1e-12);
    ASSERT_VECTOR_NEAR(axpy_target, expected_axpy, 4, 1e-12);
    ASSERT_VECTOR_NEAR(added, expected_added, 4, 1e-12);
    ASSERT_VECTOR_NEAR(multiplied, expected_multiplied, 4, 1e-12);
    PASS();
}

TEST(exact_alias_is_supported_when_elementwise_safe) {
    double alias_copy[] = {1.0, -2.0, 3.5};
    double alias_axpy[] = {1.0, -2.0, 3.5};
    double alias_add[] = {1.0, -2.0, 3.5};
    double alias_mul[] = {1.0, -2.0, 3.5};
    const double rhs[] = {2.0, 0.5, -1.0};
    const double expected_copy[] = {1.0, -2.0, 3.5};
    const double expected_axpy[] = {1.5, -3.0, 5.25};
    const double expected_add[] = {3.0, -1.5, 2.5};
    const double expected_mul[] = {2.0, -1.0, -3.5};
    const hala_dense_vector_view_t alias_copy_view = {alias_copy, 3, HALA_F64};
    const hala_dense_vector_view_t alias_axpy_view = {alias_axpy, 3, HALA_F64};
    const hala_dense_vector_view_t alias_add_left = {alias_add, 3, HALA_F64};
    const hala_dense_vector_view_t alias_mul_left = {alias_mul, 3, HALA_F64};
    const hala_dense_vector_view_t rhs_view = {rhs, 3, HALA_F64};
    const hala_dense_vector_view_mut_t alias_copy_mut = {alias_copy, 3, HALA_F64};
    const hala_dense_vector_view_mut_t alias_axpy_mut = {alias_axpy, 3, HALA_F64};
    const hala_dense_vector_view_mut_t alias_add_mut = {alias_add, 3, HALA_F64};
    const hala_dense_vector_view_mut_t alias_mul_mut = {alias_mul, 3, HALA_F64};

    ASSERT_EQ(hala_dense_vector_copy(&alias_copy_view, &alias_copy_mut), HALA_OK);
    ASSERT_VECTOR_NEAR(alias_copy, expected_copy, 3, 0.0);

    ASSERT_EQ(hala_dense_vector_axpy(0.5, &alias_axpy_view, &alias_axpy_mut), HALA_OK);
    ASSERT_VECTOR_NEAR(alias_axpy, expected_axpy, 3, 1e-12);

    ASSERT_EQ(hala_dense_vector_vadd(&alias_add_left, &rhs_view, &alias_add_mut), HALA_OK);
    ASSERT_VECTOR_NEAR(alias_add, expected_add, 3, 1e-12);

    ASSERT_EQ(hala_dense_vector_vmul(&alias_mul_left, &rhs_view, &alias_mul_mut), HALA_OK);
    ASSERT_VECTOR_NEAR(alias_mul, expected_mul, 3, 1e-12);
    PASS();
}

TEST(partial_overlap_is_rejected_for_writable_outputs) {
    double copy_overlap[] = {1.0, 2.0, 3.0, 4.0};
    double axpy_overlap[] = {1.0, 2.0, 3.0, 4.0};
    double add_overlap[] = {1.0, 2.0, 3.0, 4.0};
    double mul_overlap[] = {1.0, 2.0, 3.0, 4.0};
    const double rhs[] = {10.0, 20.0, 30.0};
    const hala_dense_vector_view_t copy_src = {copy_overlap, 3, HALA_F64};
    const hala_dense_vector_view_t axpy_src = {axpy_overlap, 3, HALA_F64};
    const hala_dense_vector_view_t add_src = {add_overlap, 3, HALA_F64};
    const hala_dense_vector_view_t mul_src = {mul_overlap, 3, HALA_F64};
    const hala_dense_vector_view_t rhs_view = {rhs, 3, HALA_F64};
    const hala_dense_vector_view_mut_t copy_dst = {copy_overlap + 1, 3, HALA_F64};
    const hala_dense_vector_view_mut_t axpy_dst = {axpy_overlap + 1, 3, HALA_F64};
    const hala_dense_vector_view_mut_t add_dst = {add_overlap + 1, 3, HALA_F64};
    const hala_dense_vector_view_mut_t mul_dst = {mul_overlap + 1, 3, HALA_F64};

    ASSERT_EQ(hala_dense_vector_copy(&copy_src, &copy_dst), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_dense_vector_axpy(1.0, &axpy_src, &axpy_dst), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_dense_vector_vadd(&add_src, &rhs_view, &add_dst), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_dense_vector_vmul(&mul_src, &rhs_view, &mul_dst), HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(empty_vectors_and_special_values_follow_bridge_contract) {
    const hala_dense_vector_view_t empty = {NULL, 0, HALA_F64};
    const hala_dense_vector_view_mut_t empty_mut = {NULL, 0, HALA_F64};
    const double add_left[] = {INFINITY, 1.0};
    const double add_right[] = {1.0, -INFINITY};
    const double mul_left[] = {0.0, -2.0};
    const double mul_right[] = {INFINITY, -INFINITY};
    double out[] = {7.0, 8.0};
    const hala_dense_vector_view_t add_left_view = {add_left, 2, HALA_F64};
    const hala_dense_vector_view_t add_right_view = {add_right, 2, HALA_F64};
    const hala_dense_vector_view_t mul_left_view = {mul_left, 2, HALA_F64};
    const hala_dense_vector_view_t mul_right_view = {mul_right, 2, HALA_F64};
    const hala_dense_vector_view_mut_t out_view = {out, 2, HALA_F64};

    ASSERT_EQ(hala_dense_vector_fill(3.0, &empty_mut), HALA_OK);
    ASSERT_EQ(hala_dense_vector_copy(&empty, &empty_mut), HALA_OK);
    ASSERT_EQ(hala_dense_vector_axpy(2.0, &empty, &empty_mut), HALA_OK);
    ASSERT_EQ(hala_dense_vector_vadd(&empty, &empty, &empty_mut), HALA_OK);
    ASSERT_EQ(hala_dense_vector_vmul(&empty, &empty, &empty_mut), HALA_OK);

    ASSERT_EQ(hala_dense_vector_fill(NAN, &out_view), HALA_OK);
    ASSERT_TRUE(out[0] != out[0]);
    ASSERT_TRUE(out[1] != out[1]);

    ASSERT_EQ(hala_dense_vector_vadd(&add_left_view, &add_right_view, &out_view), HALA_OK);
    ASSERT_TRUE(isinf(out[0]) && out[0] > 0.0);
    ASSERT_TRUE(isinf(out[1]) && out[1] < 0.0);

    ASSERT_EQ(hala_dense_vector_vmul(&mul_left_view, &mul_right_view, &out_view), HALA_OK);
    ASSERT_TRUE(out[0] != out[0]);
    ASSERT_TRUE(isinf(out[1]) && out[1] > 0.0);
    PASS();
}

TEST(error_paths_validate_views_and_lengths) {
    const double one[] = {1.0};
    const double two[] = {1.0, 2.0};
    double out_data[] = {0.0};
    const hala_dense_vector_view_t good = {one, 1, HALA_F64};
    const hala_dense_vector_view_t mismatch = {two, 2, HALA_F64};
    const hala_dense_vector_view_t bad_dtype = {one, 1, HALA_F32};
    const hala_dense_vector_view_mut_t good_mut = {out_data, 1, HALA_F64};
    const hala_dense_vector_view_mut_t bad_mut_dtype = {out_data, 1, HALA_F32};

    ASSERT_EQ(hala_dense_vector_fill(1.0, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_fill(1.0, &bad_mut_dtype), HALA_ERR_DTYPE);

    ASSERT_EQ(hala_dense_vector_vadd(NULL, &good, &good_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_vadd(&good, NULL, &good_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_vadd(&good, &good, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_vadd(&bad_dtype, &good, &good_mut), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_vadd(&good, &mismatch, &good_mut), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_dense_vector_vmul(NULL, &good, &good_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_vmul(&good, NULL, &good_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_vmul(&good, &good, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_vmul(&good, &bad_dtype, &good_mut), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_vmul(&good, &mismatch, &good_mut), HALA_ERR_INVALID_ARG);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_blas1_bridge");

    RUN_TEST(basic_blas1_bridge_kernels_match_reference_math);
    RUN_TEST(exact_alias_is_supported_when_elementwise_safe);
    RUN_TEST(partial_overlap_is_rejected_for_writable_outputs);
    RUN_TEST(empty_vectors_and_special_values_follow_bridge_contract);
    RUN_TEST(error_paths_validate_views_and_lengths);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
