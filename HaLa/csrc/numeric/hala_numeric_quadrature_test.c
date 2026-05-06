#include "../include/hala_quadrature.h"
#include "../tests/hala_test.h"

#include <math.h>

static double s_square(double x, void* ctx) {
    (void)ctx;
    return x * x;
}

static double s_one(double x, void* ctx) {
    (void)x;
    (void)ctx;
    return 1.0;
}

static double s_exp_decay(double x, void* ctx) {
    (void)ctx;
    return exp(-x);
}

static double s_plane(double x, double y, void* ctx) {
    (void)ctx;
    return x + y;
}

static double s_fast_decay(double x, void* ctx) {
    (void)ctx;
    return exp(-50.0 * x);
}

TEST(basic_rules_match_polynomial_integrals) {
    hala_qd_result_t romberg;

    ASSERT_NEAR(hala_qd_trapezoid(s_square, NULL, 0.0, 1.0, 4096), 1.0 / 3.0, 1e-7);
    ASSERT_NEAR(hala_qd_simpson(s_square, NULL, 0.0, 1.0, 64), 1.0 / 3.0, 1e-12);
    ASSERT_NEAR(hala_qd_gauss_legendre(s_square, NULL, 0.0, 1.0, 5), 1.0 / 3.0, 1e-12);
    ASSERT_NEAR(hala_qd_clenshaw_curtis(s_square, NULL, 0.0, 1.0, 32), 1.0 / 3.0, 1e-10);

    ASSERT_NEAR(hala_qd_gauss_hermite(s_one, NULL, 5), sqrt(acos(-1.0)), 1e-12);
    ASSERT_NEAR(hala_qd_gauss_laguerre(s_one, NULL, 5), 1.0, 1e-12);

    ASSERT_NEAR(hala_qd_romberg(s_square, NULL, 0.0, 1.0, 1e-14, 8, &romberg), 1.0 / 3.0, 1e-12);
    ASSERT_TRUE(romberg.n_subdivisions > 0);
    ASSERT_TRUE(romberg.n_evals >= 2);
    PASS();
}

TEST(adaptive_integrators_report_evidence) {
    hala_qd_options_t opts;
    hala_qd_result_t adaptive;
    hala_qd_result_t simpson;
    hala_qd_result_t semi;

    ASSERT_EQ(hala_qd_options_default(&opts), HALA_OK);
    opts.tol_abs = 1e-10;
    opts.tol_rel = 1e-10;

    ASSERT_EQ(hala_qd_adaptive(s_square, NULL, 0.0, 1.0, &opts, &adaptive), HALA_OK);
    ASSERT_NEAR(adaptive.value, 1.0 / 3.0, 1e-10);
    ASSERT_EQ(adaptive.converged, 1);
    ASSERT_TRUE(adaptive.n_evals > 0);
    ASSERT_TRUE(adaptive.n_subdivisions > 0);

    ASSERT_EQ(hala_qd_adaptive_simpson(s_square, NULL, 0.0, 1.0, 1e-12, &simpson), HALA_OK);
    ASSERT_NEAR(simpson.value, 1.0 / 3.0, 1e-10);
    ASSERT_EQ(simpson.converged, 1);
    ASSERT_TRUE(simpson.n_subdivisions > 0);

    opts.tol_abs = 1e-8;
    opts.tol_rel = 1e-8;
    ASSERT_EQ(hala_qd_semi_infinite(s_exp_decay, NULL, 0.0, &opts, &semi), HALA_OK);
    ASSERT_NEAR(semi.value, 1.0, 1e-6);
    ASSERT_TRUE(semi.n_evals > 0);
    PASS();
}

TEST(special_domains_and_error_paths_work) {
    hala_qd_options_t opts;
    hala_qd_result_t dbl;
    hala_qd_result_t tanh_sinh;

    ASSERT_EQ(hala_qd_options_default(&opts), HALA_OK);
    opts.tol_abs = 1e-9;
    opts.tol_rel = 1e-9;

    ASSERT_EQ(hala_qd_dblquad(s_plane, NULL, 0.0, 1.0, 0.0, 1.0, &opts, &dbl), HALA_OK);
    ASSERT_NEAR(dbl.value, 1.0, 1e-8);
    ASSERT_EQ(dbl.converged, 1);

    ASSERT_EQ(hala_qd_tanh_sinh(s_square, NULL, 0.0, 1.0, 1e-10, &tanh_sinh), HALA_OK);
    ASSERT_NEAR(tanh_sinh.value, 1.0 / 3.0, 1e-8);
    ASSERT_TRUE(tanh_sinh.n_evals > 0);

    ASSERT_EQ(hala_qd_options_default(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_adaptive(NULL, NULL, 0.0, 1.0, &opts, &dbl), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_dblquad(NULL, NULL, 0.0, 1.0, 0.0, 1.0, &opts, &dbl), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_semi_infinite(NULL, NULL, 0.0, &opts, &dbl), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_adaptive_simpson(NULL, NULL, 0.0, 1.0, 1e-6, &dbl), HALA_ERR_NULL_PTR);
    PASS();
}

TEST(frozen_objects_and_trace_evidence_work) {
    hala_qd_domain_t domain;
    hala_qd_trace_record_t trace;
    hala_qd_options_t opts;
    hala_qd_result_t traced;

    ASSERT_EQ(hala_qd_domain_make(&domain, HALA_QD_DOMAIN_FINITE, 2.0, -1.0), HALA_OK);
    ASSERT_EQ(domain.kind, HALA_QD_DOMAIN_FINITE);
    ASSERT_NEAR(domain.a, -1.0, 0.0);
    ASSERT_NEAR(domain.b, 2.0, 0.0);
    ASSERT_EQ(domain.orientation, -1);
    ASSERT_EQ(domain.uses_transform, 0);

    ASSERT_EQ(hala_qd_trace_record_init(&trace, &domain), HALA_OK);
    ASSERT_EQ(trace.tree.root_index, -1);
    ASSERT_EQ(trace.count, 0);

    ASSERT_EQ(hala_qd_options_default(&opts), HALA_OK);
    opts.tol_abs = 1e-12;
    opts.tol_rel = 1e-12;
    opts.max_subdivisions = 64;

    ASSERT_EQ(hala_qd_adaptive_trace(s_fast_decay, NULL, 0.0, 1.0, &opts, &traced, &trace), HALA_OK);
    ASSERT_NEAR(traced.value, (1.0 - exp(-50.0)) / 50.0, 1e-12);
    ASSERT_EQ(trace.tree.root_index, 0);
    ASSERT_TRUE(trace.tree.count > 0);
    ASSERT_TRUE(trace.tree.count > trace.tree.leaf_count);
    ASSERT_TRUE(trace.tree.leaf_count == traced.n_subdivisions);
    ASSERT_TRUE(trace.errors.count > 0);
    ASSERT_TRUE(trace.errors.buckets[0].visits > 0);
    ASSERT_TRUE(trace.count > 0);
    ASSERT_EQ(trace.converged, traced.converged);
    ASSERT_EQ(trace.entries[0].depth, 0);
    ASSERT_TRUE(trace.entries[0].evals > 0);

    ASSERT_EQ(hala_qd_domain_make(NULL, HALA_QD_DOMAIN_FINITE, 0.0, 1.0), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_subinterval_tree_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_error_table_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qd_trace_record_init(NULL, &domain), HALA_ERR_NULL_PTR);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_quadrature");

    RUN_TEST(basic_rules_match_polynomial_integrals);
    RUN_TEST(adaptive_integrators_report_evidence);
    RUN_TEST(special_domains_and_error_paths_work);
    RUN_TEST(frozen_objects_and_trace_evidence_work);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
