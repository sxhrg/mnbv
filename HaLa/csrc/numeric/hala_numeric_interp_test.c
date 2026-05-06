#include "../include/hala_interp.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>

static double s_square_plain(double x) {
    return x * x;
}

TEST(node_generation_and_pointwise_methods_match_quadratic) {
    const double x[] = {0.0, 1.0, 2.0};
    const double y[] = {0.0, 1.0, 4.0};
    double weights[3];
    double uniform[5];
    double cheb[5];

    ASSERT_EQ(hala_ip_nodes_uniform(-1.0, 1.0, 5, uniform), HALA_OK);
    ASSERT_NEAR(uniform[0], -1.0, 0.0);
    ASSERT_NEAR(uniform[2], 0.0, 0.0);
    ASSERT_NEAR(uniform[4], 1.0, 0.0);

    ASSERT_EQ(hala_ip_nodes_chebyshev(-1.0, 1.0, 5, cheb), HALA_OK);
    ASSERT_TRUE(cheb[0] <= 1.0 && cheb[0] >= -1.0);
    ASSERT_TRUE(cheb[4] <= 1.0 && cheb[4] >= -1.0);

    ASSERT_EQ(hala_ip_barycentric_weights(x, 3, weights), HALA_OK);
    ASSERT_NEAR(hala_ip_lagrange(x, y, 3, 1.5), 2.25, 1e-12);
    ASSERT_NEAR(hala_ip_newton_dd(x, y, 3, 1.5), 2.25, 1e-12);
    ASSERT_NEAR(hala_ip_barycentric(x, y, weights, 3, 1.5), 2.25, 1e-12);
    ASSERT_NEAR(hala_ip_neville(x, y, 3, 1.5), 2.25, 1e-12);
    PASS();
}

TEST(piecewise_and_polynomial_models_build_successfully) {
    const double x[] = {0.0, 1.0, 2.0, 3.0};
    const double y[] = {0.0, 1.0, 2.0, 3.0};
    const double fx[] = {-2.0, -1.0, 0.0, 1.0, 2.0};
    const double fy[] = {3.0, 2.0, 3.0, 6.0, 11.0};
    double slopes[4];
    double coeffs[3];

    ASSERT_EQ(hala_ip_pchip_build(x, y, 4, slopes), HALA_OK);
    ASSERT_NEAR(hala_ip_pchip_eval(x, y, slopes, 4, 1.5), 1.5, 1e-12);

    ASSERT_EQ(hala_ip_akima_build(x, y, 4, slopes), HALA_OK);
    ASSERT_NEAR(hala_ip_akima_eval(x, y, slopes, 4, 1.5), 1.5, 1e-12);

    ASSERT_EQ(hala_ip_polyfit(fx, fy, 5, 2, coeffs), HALA_OK);
    ASSERT_NEAR(coeffs[0], 3.0, 1e-12);
    ASSERT_NEAR(coeffs[1], 2.0, 1e-12);
    ASSERT_NEAR(coeffs[2], 1.0, 1e-12);
    ASSERT_NEAR(hala_ip_polyeval(coeffs, 2, 3.0), 18.0, 1e-10);
    PASS();
}

TEST(chebyshev_pade_and_rational_paths_are_exposed) {
    const double rx[] = {0.0, 1.0, 2.0};
    const double ry[] = {1.0, 0.5, 1.0 / 3.0};
    const double tc[] = {1.0, 1.0, 0.5};
    double cheb[3];
    double num[2];
    double den[2];
    double rho[3];
    double error_est = 0.0;

    ASSERT_EQ(hala_ip_cheb_approx(s_square_plain, -1.0, 1.0, 3, cheb), HALA_OK);
    ASSERT_NEAR(cheb[0], 0.5, 1e-10);
    ASSERT_NEAR(cheb[1], 0.0, 1e-10);
    ASSERT_NEAR(cheb[2], 0.5, 1e-10);
    ASSERT_NEAR(hala_ip_cheb_eval(cheb, 3, -1.0, 1.0, 0.25), 0.0625, 1e-10);

    ASSERT_EQ(hala_ip_pade(tc, 1, 1, num, den), HALA_OK);
    ASSERT_NEAR(num[0], 1.0, 1e-12);
    ASSERT_NEAR(num[1], 0.5, 1e-12);
    ASSERT_NEAR(den[0], 1.0, 1e-12);
    ASSERT_NEAR(den[1], -0.5, 1e-12);
    ASSERT_NEAR(hala_ip_rational_eval(num, 1, den, 1, 0.2), 1.2222222222222223, 1e-10);

    ASSERT_EQ(hala_ip_thiele_build(rx, ry, 3, rho), HALA_OK);
    ASSERT_NEAR(hala_ip_thiele_eval(rx, rho, 3, 0.5), 2.0 / 3.0, 1e-8);
    ASSERT_NEAR(hala_ip_rational_interp(rx, ry, 3, 0.5, &error_est), 2.0 / 3.0, 1e-8);
    ASSERT_TRUE(error_est >= 0.0);
    PASS();
}

TEST(error_estimation_and_model_lifecycle_work) {
    const double x[] = {-1.0, 0.0, 1.0};
    const double y[] = {1.0, 0.0, 1.0};
    hala_ip_error_bound_t error;
    hala_ip_model_t* model;

    ASSERT_EQ(hala_ip_estimate_error(s_square_plain, x, y, 3, 25, &error), HALA_OK);
    ASSERT_NEAR(error.max_error, 0.0, 1e-12);
    ASSERT_NEAR(error.rms_error, 0.0, 1e-12);
    ASSERT_TRUE(error.lebesgue_const >= 1.0);
    ASSERT_EQ(error.n_nodes, 3);
    ASSERT_EQ(error.n_test_points, 25);

    model = hala_ip_model_create(HALA_IP_BASIS_BARYCENTRIC, x, y, 3);
    ASSERT_NOT_NULL(model);
    ASSERT_EQ(model->node_strategy, HALA_IP_NODES_CUSTOM);
    ASSERT_NEAR(hala_ip_model_eval(model, 0.25), 0.0625, 1e-12);
    hala_ip_model_destroy(model);

    ASSERT_EQ(hala_ip_estimate_error(NULL, x, y, 3, 25, &error), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_ip_estimate_error(s_square_plain, x, y, 3, 0, &error), HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(temporary_and_model_allocations_flow_through_shared_memory_stats) {
    const double tc[] = {1.0, 1.0, 0.5};
    const double x[] = {-1.0, 0.0, 1.0};
    const double y[] = {1.0, 0.0, 1.0};
    double num[2];
    double den[2];
    hala_ip_model_t* model;
    hala_mem_stats_t before_pade;
    hala_mem_stats_t after_pade;
    hala_mem_stats_t during_model;
    hala_mem_stats_t after_destroy;

    hala_mem_reset_stats();

    before_pade = hala_mem_get_stats();
    ASSERT_EQ(hala_ip_pade(tc, 1, 1, num, den), HALA_OK);

    after_pade = hala_mem_get_stats();
    ASSERT_TRUE(after_pade.alloc_count > before_pade.alloc_count);
    ASSERT_EQ_I64(after_pade.bytes_allocated, 0);
    ASSERT_TRUE(after_pade.peak_bytes > 0);

    model = hala_ip_model_create(HALA_IP_BASIS_BARYCENTRIC, x, y, 3);
    ASSERT_NOT_NULL(model);

    during_model = hala_mem_get_stats();
    ASSERT_TRUE(during_model.alloc_count > after_pade.alloc_count);
    ASSERT_TRUE(during_model.bytes_allocated > 0);
    ASSERT_TRUE(during_model.peak_bytes >= during_model.bytes_allocated);

    hala_ip_model_destroy(model);

    after_destroy = hala_mem_get_stats();
    ASSERT_EQ_I64(after_destroy.bytes_allocated, 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_interp");

    RUN_TEST(node_generation_and_pointwise_methods_match_quadratic);
    RUN_TEST(piecewise_and_polynomial_models_build_successfully);
    RUN_TEST(chebyshev_pade_and_rational_paths_are_exposed);
    RUN_TEST(error_estimation_and_model_lifecycle_work);
    RUN_TEST(temporary_and_model_allocations_flow_through_shared_memory_stats);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
