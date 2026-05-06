#ifndef HALA_API
#define HALA_API
#endif
#include "../include/hala_autoselect.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <string.h>

static void s_assert_best(const HalaProblemParams* params, const char* expected_name) {
    HalaAutoSelectReport* report = hala_autoselect_report_new(4);

    ASSERT_NOT_NULL(report);
    ASSERT_EQ(hala_auto_select(params, report), HALA_OK);
    ASSERT_EQ_I64((int64_t)report->best_index, 0);
    ASSERT_TRUE(report->n_candidates > 0u);
    ASSERT_TRUE(strcmp(report->candidates[0].name, expected_name) == 0);
    ASSERT_TRUE(strcmp(hala_best_algorithm(params), expected_name) == 0);

    hala_autoselect_report_free(report);
}

TEST(defaults_and_allocation_work) {
    HalaProblemParams defaults = hala_problem_params_default(HALA_PROB_INTEGRATION);
    HalaAutoSelectReport* report = hala_autoselect_report_new(4);

    ASSERT_EQ(defaults.type, HALA_PROB_INTEGRATION);
    ASSERT_EQ(defaults.dimension, 1);
    ASSERT_NEAR(defaults.domain_lo, 0.0, 0.0);
    ASSERT_NEAR(defaults.domain_hi, 1.0, 0.0);
    ASSERT_NEAR(defaults.tol, 1.0e-8, 1.0e-20);
    ASSERT_EQ(defaults.is_stiff, 0);
    ASSERT_EQ(defaults.smoothness, HALA_SMOOTH_ANALYTIC);
    ASSERT_EQ(defaults.has_singularities, 0);
    ASSERT_EQ(defaults.is_periodic, 0);
    ASSERT_NEAR(defaults.budget_ms, 0.0, 0.0);

    ASSERT_NOT_NULL(report);
    ASSERT_NOT_NULL(report->candidates);
    ASSERT_EQ_I64((int64_t)report->n_candidates, 4);
    ASSERT_EQ(report->best_index, -1);
    ASSERT_TRUE(report->reasoning == NULL);

    hala_autoselect_report_free(report);
    ASSERT_TRUE(hala_autoselect_report_new(0) == NULL);
    PASS();
}

TEST(recommendation_ranking_matches_problem_shape) {
    HalaProblemParams integration = hala_problem_params_default(HALA_PROB_INTEGRATION);
    HalaProblemParams singular_integration = hala_problem_params_default(HALA_PROB_INTEGRATION);
    HalaProblemParams ode = hala_problem_params_default(HALA_PROB_ODE);
    HalaProblemParams stiff_ode = hala_problem_params_default(HALA_PROB_ODE);
    HalaProblemParams optimization = hala_problem_params_default(HALA_PROB_OPTIMIZATION);

    singular_integration.has_singularities = 1;
    stiff_ode.is_stiff = 1;
    optimization.dimension = 1;

    s_assert_best(&integration, "gauss_kronrod_g7k15");
    s_assert_best(&singular_integration, "tanh_sinh");
    s_assert_best(&ode, "dopri5");
    s_assert_best(&stiff_ode, "radau_iia");
    s_assert_best(&optimization, "golden_section");
    PASS();
}

TEST(scoring_and_capacity_handling_work) {
    HalaProblemParams params = hala_problem_params_default(HALA_PROB_OPTIMIZATION);
    HalaAutoSelectReport report;
    HalaAlgorithmCandidate candidates[2];
    double lbfgs_score;
    double nelder_score;

    params.dimension = 32;
    params.budget_ms = 5.0;

    lbfgs_score = hala_score_candidate("lbfgs", &params);
    nelder_score = hala_score_candidate("nelder_mead", &params);
    ASSERT_TRUE(lbfgs_score > nelder_score);
    ASSERT_NEAR(hala_score_candidate("missing", &params), 0.0, 0.0);

    memset(&report, 0, sizeof(report));
    report.candidates = candidates;
    report.n_candidates = 2;
    ASSERT_EQ(hala_auto_select(&params, &report), HALA_OK);
    ASSERT_EQ_I64((int64_t)report.n_candidates, 2);
    ASSERT_EQ(report.best_index, 0);
    ASSERT_EQ(candidates[0].rank, 1);
    ASSERT_EQ(candidates[1].rank, 2);
    ASSERT_TRUE(strcmp(candidates[0].name, "lbfgs") == 0);
    PASS();
}

TEST(report_string_and_error_paths_work) {
    HalaProblemParams params = hala_problem_params_default(HALA_PROB_INTEGRATION);
    HalaAutoSelectReport* report = hala_autoselect_report_new(4);
    HalaAutoSelectReport stack_report;
    HalaAlgorithmCandidate stack_candidates[4];
    char buffer[1024];
    char tiny[16];
    int written;

    ASSERT_NOT_NULL(report);
    ASSERT_EQ(hala_auto_select(&params, report), HALA_OK);

    written = hala_autoselect_report_str(report, buffer, (int)sizeof(buffer));
    ASSERT_TRUE(written > 0);
    ASSERT_TRUE(strstr(buffer, "AutoSelectReport(best=gauss_kronrod_g7k15") != NULL);
    ASSERT_TRUE(strstr(buffer, "Adaptive Gauss-Kronrod") != NULL);
    ASSERT_TRUE(strstr(buffer, "1. gauss_kronrod_g7k15") != NULL);

    ASSERT_EQ(hala_autoselect_report_str(report, tiny, (int)sizeof(tiny)), HALA_ERR_SHAPE);
    ASSERT_EQ(hala_autoselect_report_str(NULL, buffer, (int)sizeof(buffer)), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_autoselect_report_str(report, NULL, (int)sizeof(buffer)), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_autoselect_report_str(report, buffer, 0), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_auto_select(NULL, report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_auto_select(&params, NULL), HALA_ERR_NULL_PTR);

    memset(&stack_report, 0, sizeof(stack_report));
    stack_report.candidates = stack_candidates;
    stack_report.n_candidates = 0;
    ASSERT_EQ(hala_auto_select(&params, &stack_report), HALA_ERR_INVALID_ARG);

    params.dimension = 0;
    ASSERT_EQ(hala_auto_select(&params, report), HALA_ERR_INVALID_ARG);

    hala_autoselect_report_free(report);
    PASS();
}

TEST(heap_report_flows_through_shared_memory_stats) {
    HalaProblemParams params = hala_problem_params_default(HALA_PROB_ODE);
    HalaAutoSelectReport* report;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    params.is_stiff = 1;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    report = hala_autoselect_report_new(4);
    ASSERT_NOT_NULL(report);
    ASSERT_EQ(hala_auto_select(&params, report), HALA_OK);
    ASSERT_TRUE(strcmp(report->candidates[0].name, "radau_iia") == 0);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_autoselect_report_free(report);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_autoselect");

    RUN_TEST(defaults_and_allocation_work);
    RUN_TEST(recommendation_ranking_matches_problem_shape);
    RUN_TEST(scoring_and_capacity_handling_work);
    RUN_TEST(report_string_and_error_paths_work);
    RUN_TEST(heap_report_flows_through_shared_memory_stats);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
