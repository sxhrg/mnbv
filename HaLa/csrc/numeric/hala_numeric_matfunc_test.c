#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "../include/hala_matfunc.h"
#include "../tests/hala_test.h"

#include <math.h>

static hala_array_t* s_make_matrix2(const double* values) {
    int64_t shape[2] = {2, 2};
    return hala_array_from_data(values, 2, shape, HALA_F64);
}

TEST(frozen_objects_capture_operator_error_evidence) {
    const double identity_values[4] = {1.0, 0.0, 0.0, 1.0};
    hala_array_t* identity = s_make_matrix2(identity_values);
    hala_matfunc_result_t result;

    ASSERT_TRUE(identity != NULL);
    result = hala_expm(identity);

    ASSERT_EQ(result.status, HALA_OK);
    ASSERT_TRUE(result.result != NULL);
    ASSERT_NEAR(hala_array_get_f64(result.result, 0), 1.0, 1e-12);
    ASSERT_NEAR(hala_array_get_f64(result.result, 3), 1.0, 1e-12);
    ASSERT_TRUE(result.evidence.frobenius_residual >= 0.0);
    ASSERT_TRUE(result.evidence.spectral_norm_est >= 0.0);
    ASSERT_TRUE(result.evidence.pade_order >= 0);

    hala_matfunc_result_free(&result);
    hala_array_decref(identity);
    PASS();
}

TEST(dispatch_and_diagonal_matrix_functions_match_reference_structure) {
    const double diagonal_values[4] = {1.0, 0.0, 0.0, 4.0};
    hala_array_t* diagonal = s_make_matrix2(diagonal_values);
    hala_matfunc_req_t req;
    hala_matfunc_result_t sqrt_result;
    hala_matfunc_result_t pow_result;

    ASSERT_TRUE(diagonal != NULL);

    req.A = diagonal;
    req.func = HALA_MFUNC_SQRT;
    req.param = 0.0;
    req.flags = 0;
    sqrt_result = hala_matfunc(&req);
    ASSERT_EQ(sqrt_result.status, HALA_OK);
    ASSERT_NEAR(hala_array_get_f64(sqrt_result.result, 0), 1.0, 1e-10);
    ASSERT_NEAR(hala_array_get_f64(sqrt_result.result, 3), 2.0, 1e-10);

    pow_result = hala_powm(diagonal, 0.5);
    ASSERT_EQ(pow_result.status, HALA_OK);
    ASSERT_NEAR(hala_array_get_f64(pow_result.result, 0), 1.0, 1e-9);
    ASSERT_NEAR(hala_array_get_f64(pow_result.result, 3), 2.0, 1e-9);

    hala_matfunc_result_free(&sqrt_result);
    hala_matfunc_result_free(&pow_result);
    hala_array_decref(diagonal);
    PASS();
}

TEST(trigonometric_matrix_functions_match_rotation_generator_reference) {
    const double generator_values[4] = {0.0, -1.0, 1.0, 0.0};
    hala_array_t* generator = s_make_matrix2(generator_values);
    hala_matfunc_result_t sin_result;
    hala_matfunc_result_t cos_result;

    ASSERT_TRUE(generator != NULL);

    sin_result = hala_sinm(generator);
    cos_result = hala_cosm(generator);

    ASSERT_EQ(sin_result.status, HALA_OK);
    ASSERT_EQ(cos_result.status, HALA_OK);
    ASSERT_NEAR(hala_array_get_f64(sin_result.result, 0), 0.0, 1e-9);
    ASSERT_NEAR(hala_array_get_f64(sin_result.result, 1), -sinh(1.0), 1e-8);
    ASSERT_NEAR(hala_array_get_f64(sin_result.result, 2), sinh(1.0), 1e-8);
    ASSERT_NEAR(hala_array_get_f64(cos_result.result, 0), cosh(1.0), 1e-8);
    ASSERT_NEAR(hala_array_get_f64(cos_result.result, 3), cosh(1.0), 1e-8);

    hala_matfunc_result_free(&sin_result);
    hala_matfunc_result_free(&cos_result);
    hala_array_decref(generator);
    PASS();
}

TEST(error_paths_reject_invalid_inputs) {
    const double flat_values[4] = {1.0, 2.0, 3.0, 4.0};
    int64_t vector_shape[1] = {4};
    hala_array_t* vector = hala_array_from_data(flat_values, 1, vector_shape, HALA_F64);
    hala_matfunc_req_t req = {0};
    hala_matfunc_result_t result;

    ASSERT_TRUE(vector != NULL);

    result = hala_expm(NULL);
    ASSERT_EQ(result.status, HALA_ERR_NULL_PTR);

    result = hala_expm(vector);
    ASSERT_EQ(result.status, HALA_ERR_SHAPE);

    req.A = vector;
    req.func = 99;
    req.param = 0.0;
    req.flags = 0;
    result = hala_matfunc(&req);
    ASSERT_EQ(result.status, HALA_ERR_SHAPE);

    ASSERT_EQ(hala_expm_small(NULL, 2, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_expm_small(flat_values, HALA_MATFUNC_SMALL_N + 1, (double*)flat_values), HALA_ERR_INVALID_ARG);

    hala_array_decref(vector);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_matfunc");

    RUN_TEST(frozen_objects_capture_operator_error_evidence);
    RUN_TEST(dispatch_and_diagonal_matrix_functions_match_reference_structure);
    RUN_TEST(trigonometric_matrix_functions_match_rotation_generator_reference);
    RUN_TEST(error_paths_reject_invalid_inputs);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
