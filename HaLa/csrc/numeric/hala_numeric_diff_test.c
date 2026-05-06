#include "../include/hala_diff.h"
#include "../tests/hala_test.h"

#include <math.h>

static double s_sin_fn(double x, void* ctx) {
    (void)ctx;
    return sin(x);
}

static double s_exp_fn(double x, void* ctx) {
    (void)ctx;
    return exp(x);
}

static double s_quad_form(const double* x, int32_t n, void* ctx) {
    (void)ctx;
    if (n != 2) {
        return 0.0;
    }
    return x[0] * x[0] + 3.0 * x[0] * x[1] + 2.0 * x[1] * x[1];
}

static double s_system_f0(const double* x, int32_t n, void* ctx) {
    (void)ctx;
    if (n != 2) {
        return 0.0;
    }
    return x[0] * x[0] + x[1];
}

static double s_system_f1(const double* x, int32_t n, void* ctx) {
    (void)ctx;
    if (n != 2) {
        return 0.0;
    }
    return x[0] - 2.0 * x[1] * x[1];
}

static hala_df_dual_t s_autodiff_scalar(hala_df_dual_t x, void* ctx) {
    (void)ctx;
    hala_df_dual_t shifted = hala_df_dual_add(x, hala_df_dual_constant(1.0));
    return hala_df_dual_mul(hala_df_dual_sin(x), hala_df_dual_exp(shifted));
}

static hala_df_dual_t s_autodiff_objective(const hala_df_dual_t* x, int32_t n, void* ctx) {
    (void)ctx;
    if (n != 2) {
        return hala_df_dual_constant(0.0);
    }
    return hala_df_dual_add(
        hala_df_dual_mul(x[0], x[0]),
        hala_df_dual_add(hala_df_dual_mul(x[0], x[1]), hala_df_dual_cos(x[1])));
}

TEST(scalar_derivative_stencils_match_reference) {
    const double x = 0.4;
    const double h = 1e-5;

    ASSERT_NEAR(hala_df_forward(s_sin_fn, NULL, x, h), cos(x), 2e-5);
    ASSERT_NEAR(hala_df_backward(s_sin_fn, NULL, x, h), cos(x), 2e-5);
    ASSERT_NEAR(hala_df_central(s_sin_fn, NULL, x, h), cos(x), 1e-10);
    ASSERT_NEAR(hala_df_central_4th(s_sin_fn, NULL, x, h), cos(x), 1e-12);
    ASSERT_NEAR(hala_df_richardson(s_sin_fn, NULL, x, h), cos(x), 2e-11);
    ASSERT_NEAR(hala_df_second(s_sin_fn, NULL, x, h), -sin(x), 1e-6);
    ASSERT_NEAR(hala_df_second_4th(s_sin_fn, NULL, x, h), -sin(x), 1e-6);
    PASS();
}

TEST(adaptive_and_step_selection_return_consistent_metadata) {
    hala_df_result_t result;
    hala_df_step_record_t step;

    ASSERT_EQ(hala_df_adaptive(s_exp_fn, NULL, 1.0, &result), HALA_OK);
    ASSERT_NEAR(result.derivative, exp(1.0), 1e-8);
    ASSERT_TRUE(result.error_estimate >= 0.0);
    ASSERT_TRUE(result.step_used > 0.0);
    ASSERT_EQ(result.order, 4);
    ASSERT_TRUE(result.function_evals >= 2);

    ASSERT_EQ(hala_df_optimal_step(s_exp_fn, NULL, 1.0, 2, &step), HALA_OK);
    ASSERT_TRUE(step.optimal_h > 0.0);
    ASSERT_TRUE(step.roundoff_error >= 0.0);
    ASSERT_TRUE(step.truncation_error >= 0.0);
    ASSERT_TRUE(step.total_error >= 0.0);
    ASSERT_EQ(step.order, 2);
    PASS();
}

TEST(gradient_jacobian_and_hessian_match_quadratic_reference) {
    const double x[2] = {1.0, -2.0};
    hala_df_mfunc_t funcs[2] = {s_system_f0, s_system_f1};
    double grad[2];
    double jac[4];
    double hess[4];

    ASSERT_EQ(hala_df_gradient(s_quad_form, NULL, x, 2, 1e-6, grad), HALA_OK);
    ASSERT_NEAR(grad[0], -4.0, 1e-6);
    ASSERT_NEAR(grad[1], -5.0, 1e-6);

    ASSERT_EQ(hala_df_jacobian(funcs, 2, NULL, x, 2, 1e-6, jac), HALA_OK);
    ASSERT_NEAR(jac[0], 2.0, 1e-6);
    ASSERT_NEAR(jac[1], 1.0, 1e-6);
    ASSERT_NEAR(jac[2], 1.0, 1e-6);
    ASSERT_NEAR(jac[3], 8.0, 1e-5);

    ASSERT_EQ(hala_df_hessian(s_quad_form, NULL, x, 2, 1e-5, hess), HALA_OK);
    ASSERT_NEAR(hess[0], 2.0, 1e-5);
    ASSERT_NEAR(hess[1], 3.0, 1e-5);
    ASSERT_NEAR(hess[2], 3.0, 1e-5);
    ASSERT_NEAR(hess[3], 4.0, 1e-5);
    PASS();
}

TEST(dual_number_autodiff_paths_match_analytic_reference) {
    const double x = 0.25;
    const double point[2] = {1.0, 0.5};
    double grad[2];
    double expected_scalar = exp(x + 1.0) * (sin(x) + cos(x));

    ASSERT_NEAR(hala_df_autodiff(s_autodiff_scalar, NULL, x), expected_scalar, 1e-10);

    ASSERT_EQ(hala_df_gradient_autodiff(s_autodiff_objective, NULL, point, 2, grad), HALA_OK);
    ASSERT_NEAR(grad[0], 2.5, 1e-12);
    ASSERT_NEAR(grad[1], 1.0 - sin(0.5), 1e-12);
    PASS();
}

TEST(error_paths_reject_null_inputs_and_oversized_dimension) {
    const double x[65] = {0.0};
    hala_df_mfunc_t funcs[1] = {s_system_f0};
    double grad[65];
    double jac[65];
    double hess[65];
    hala_df_result_t result;
    hala_df_step_record_t step;

    ASSERT_EQ(hala_df_adaptive(NULL, NULL, 0.0, &result), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_adaptive(s_exp_fn, NULL, 0.0, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_optimal_step(NULL, NULL, 0.0, 2, &step), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_optimal_step(s_exp_fn, NULL, 0.0, 2, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient(NULL, NULL, x, 2, 1e-6, grad), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient(s_quad_form, NULL, NULL, 2, 1e-6, grad), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient(s_quad_form, NULL, x, 2, 1e-6, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient(s_quad_form, NULL, x, 65, 1e-6, grad), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_df_jacobian(NULL, 2, NULL, x, 2, 1e-6, jac), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_jacobian(funcs, 1, NULL, NULL, 2, 1e-6, jac), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_jacobian(funcs, 1, NULL, x, 2, 1e-6, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_jacobian(funcs, 1, NULL, x, 65, 1e-6, jac), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_df_hessian(NULL, NULL, x, 2, 1e-6, hess), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_hessian(s_quad_form, NULL, NULL, 2, 1e-6, hess), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_hessian(s_quad_form, NULL, x, 2, 1e-6, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_hessian(s_quad_form, NULL, x, 65, 1e-6, hess), HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(isnan(hala_df_autodiff(NULL, NULL, 0.0)));
    ASSERT_EQ(hala_df_gradient_autodiff(NULL, NULL, x, 2, grad), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient_autodiff(s_autodiff_objective, NULL, NULL, 2, grad), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient_autodiff(s_autodiff_objective, NULL, x, 2, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_df_gradient_autodiff(s_autodiff_objective, NULL, x, 65, grad), HALA_ERR_INVALID_ARG);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_diff");

    RUN_TEST(scalar_derivative_stencils_match_reference);
    RUN_TEST(adaptive_and_step_selection_return_consistent_metadata);
    RUN_TEST(gradient_jacobian_and_hessian_match_quadratic_reference);
    RUN_TEST(dual_number_autodiff_paths_match_analytic_reference);
    RUN_TEST(error_paths_reject_null_inputs_and_oversized_dimension);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
