#include "../include/hala_rootfind.h"
#include "../tests/hala_test.h"

#include <math.h>

static double s_sqrt2_poly(double x, void* ctx) {
    (void)ctx;
    return x * x - 2.0;
}

static void s_sqrt2_poly_fdf(double x, void* ctx, double* f, double* df) {
    (void)ctx;
    *f = x * x - 2.0;
    *df = 2.0 * x;
}

static double s_double_root(double x, void* ctx) {
    (void)ctx;
    return (x - 1.0) * (x - 1.0);
}

TEST(options_and_bracketing_helpers_work) {
    hala_rf_options_t opts;
    hala_rf_bracket_t bracket;
    hala_rf_bracket_t brackets[4];
    hala_rf_multiplicity_report_t report;
    uint32_t count = 0;

    ASSERT_EQ(hala_rf_options_default(&opts), HALA_OK);
    ASSERT_NEAR(opts.tol_abs, 1e-12, 0.0);
    ASSERT_NEAR(opts.tol_rel, 1e-12, 0.0);
    ASSERT_NEAR(opts.tol_f, 1e-15, 0.0);
    ASSERT_EQ(opts.max_iter, 100);
    ASSERT_EQ(opts.record_history, 1);

    ASSERT_EQ(hala_rf_bracket_find(s_sqrt2_poly, NULL, 0.0, 0.5, 10, &bracket), HALA_OK);
    ASSERT_EQ(bracket.valid, 1);
    ASSERT_TRUE(bracket.fa * bracket.fb < 0.0);

    ASSERT_EQ(hala_rf_bracket_subdivide(s_sqrt2_poly, NULL, 0.0, 3.0, 6, brackets, &count), HALA_OK);
    ASSERT_EQ(count, 1u);
    ASSERT_TRUE(brackets[0].fa * brackets[0].fb < 0.0);

    ASSERT_EQ(hala_rf_detect_multiplicity(s_double_root, NULL, 1.0, &report), HALA_OK);
    ASSERT_EQ(report.confirmed, 1);
    ASSERT_EQ(report.multiplicity, 2);
    PASS();
}

TEST(history_recording_does_not_change_eval_counts) {
    hala_rf_options_t with_history;
    hala_rf_options_t without_history;
    hala_rf_convergence_card_t bisection_a;
    hala_rf_convergence_card_t bisection_b;
    hala_rf_convergence_card_t secant_a;
    hala_rf_convergence_card_t secant_b;

    ASSERT_EQ(hala_rf_options_default(&with_history), HALA_OK);
    without_history = with_history;
    without_history.record_history = 0;

    ASSERT_EQ(hala_rf_bisection(s_sqrt2_poly, NULL, 0.0, 2.0, &with_history, &bisection_a), HALA_OK);
    ASSERT_EQ(hala_rf_bisection(s_sqrt2_poly, NULL, 0.0, 2.0, &without_history, &bisection_b), HALA_OK);
    ASSERT_EQ(bisection_a.function_evals, bisection_b.function_evals);
    ASSERT_NEAR(bisection_a.final_x, sqrt(2.0), 1e-10);

    ASSERT_EQ(hala_rf_secant(s_sqrt2_poly, NULL, 1.0, 2.0, &with_history, &secant_a), HALA_OK);
    ASSERT_EQ(hala_rf_secant(s_sqrt2_poly, NULL, 1.0, 2.0, &without_history, &secant_b), HALA_OK);
    ASSERT_EQ(secant_a.function_evals, secant_b.function_evals);
    ASSERT_NEAR(secant_a.final_x, sqrt(2.0), 1e-10);
    PASS();
}

TEST(open_methods_report_consistent_final_values) {
    hala_rf_options_t opts;
    hala_rf_convergence_card_t newton;
    hala_rf_convergence_card_t halley;
    hala_rf_convergence_card_t brent;

    ASSERT_EQ(hala_rf_options_default(&opts), HALA_OK);

    ASSERT_EQ(hala_rf_newton(s_sqrt2_poly_fdf, NULL, 1.5, &opts, &newton), HALA_OK);
    ASSERT_EQ(newton.status, HALA_RF_CONVERGED);
    ASSERT_NEAR(newton.final_x, sqrt(2.0), 1e-12);
    ASSERT_NEAR(newton.final_fx, s_sqrt2_poly(newton.final_x, NULL), 1e-15);

    ASSERT_EQ(hala_rf_halley(s_sqrt2_poly, NULL, 1.5, &opts, &halley), HALA_OK);
    ASSERT_EQ(halley.status, HALA_RF_CONVERGED);
    ASSERT_NEAR(halley.final_x, sqrt(2.0), 1e-12);
    ASSERT_NEAR(halley.final_fx, s_sqrt2_poly(halley.final_x, NULL), 1e-15);

    ASSERT_EQ(hala_rf_brent(s_sqrt2_poly, NULL, 0.0, 2.0, &opts, &brent), HALA_OK);
    ASSERT_EQ(brent.status, HALA_RF_CONVERGED);
    ASSERT_NEAR(brent.final_x, sqrt(2.0), 1e-12);
    PASS();
}

TEST(polynomial_roots_sets_and_rate_estimation_work) {
    const double coeffs[] = {-1.0, 0.0, 1.0};
    double rr[2];
    double ri[2];
    int32_t n_roots = 0;
    hala_rf_root_set_t roots;
    hala_rf_convergence_card_t card;
    double rate;

    ASSERT_EQ(hala_rf_poly_roots(coeffs, 2, rr, ri, &n_roots), HALA_OK);
    ASSERT_EQ(n_roots, 2);
    ASSERT_NEAR(ri[0], 0.0, 1e-12);
    ASSERT_NEAR(ri[1], 0.0, 1e-12);
    ASSERT_NEAR(rr[0] * rr[1], -1.0, 1e-10);

    ASSERT_EQ(hala_rf_root_set_init(&roots), HALA_OK);
    ASSERT_EQ(hala_rf_root_set_add(&roots, 1.0, 0.0, 1e-12, 1), HALA_OK);
    ASSERT_EQ(hala_rf_root_set_add(&roots, 1.0001, 0.0, 1e-12, 1), HALA_OK);
    ASSERT_EQ(hala_rf_root_set_add(&roots, -1.0, 0.0, 1e-12, 1), HALA_OK);
    ASSERT_EQ(hala_rf_root_set_dedup(&roots, 1e-3), HALA_OK);
    ASSERT_EQ(roots.count, 2u);
    ASSERT_TRUE(roots.roots[0].x < roots.roots[1].x);

    ASSERT_EQ(hala_rf_root_set_add(NULL, 0.0, 0.0, 0.0, 1), HALA_ERR_NULL_PTR);

    card.count = 3;
    card.entries[0].error_est = 1e-1;
    card.entries[1].error_est = 1e-2;
    card.entries[2].error_est = 1e-4;
    rate = hala_rf_estimate_convergence_rate(&card);
    ASSERT_NEAR(rate, 2.0, 1e-12);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_rootfind");

    RUN_TEST(options_and_bracketing_helpers_work);
    RUN_TEST(history_recording_does_not_change_eval_counts);
    RUN_TEST(open_methods_report_consistent_final_values);
    RUN_TEST(polynomial_roots_sets_and_rate_estimation_work);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
