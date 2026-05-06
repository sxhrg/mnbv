#include "../include/hala_series.h"
#include "../tests/hala_test.h"

#include <math.h>

typedef struct {
    double ratio;
} s_geom_ctx_t;

static double s_geom_term(int64_t n, void* ctx) {
    s_geom_ctx_t fallback = {0.5};
    s_geom_ctx_t* geom = ctx ? (s_geom_ctx_t*)ctx : &fallback;
    return pow(geom->ratio, (double)n);
}

static double s_leibniz_abs(int64_t n, void* ctx) {
    (void)ctx;
    return 1.0 / (double)(2 * n + 1);
}

static void s_build_partial_sums(const double* terms, int32_t n, double* partials) {
    double sum = 0.0;
    for (int32_t i = 0; i < n; ++i) {
        sum += terms[i];
        partials[i] = sum;
    }
}

TEST(frozen_objects_capture_convergence_evidence) {
    s_geom_ctx_t geom = {0.5};
    hala_sr_criterion_card_t card;
    hala_sr_term_cache_t cache;
    hala_sr_truncation_desc_t truncation;
    hala_sr_result_t result;

    ASSERT_EQ(hala_sr_criterion_default(&card), HALA_OK);
    ASSERT_EQ(hala_sr_term_cache_reset(&cache, 0), HALA_OK);

    card.tol_abs = 1e-12;
    card.tol_rel = 1e-12;
    card.min_terms = 4;
    card.consecutive_passes = 1;

    ASSERT_EQ(hala_sr_sum_with_card(s_geom_term, &geom, 0, 128, &card, &cache, &truncation, &result), HALA_OK);
    ASSERT_EQ(result.status, HALA_SR_CONVERGED);
    ASSERT_NEAR(result.partial_sum, 2.0, 1e-11);
    ASSERT_EQ_I64(result.terms_used, cache.terms_used);
    ASSERT_EQ_I64(cache.first_index, 0);
    ASSERT_TRUE(cache.abs_sum >= cache.partial_sum);
    ASSERT_TRUE(cache.max_abs_term >= fabs(cache.last_term));
    ASSERT_TRUE(truncation.model == HALA_SR_TAIL_GEOMETRIC || truncation.model == HALA_SR_TAIL_LAST_TERM);
    ASSERT_TRUE(truncation.bound >= 0.0);
    PASS();
}

TEST(alternating_series_and_acceleration_paths_improve_accuracy) {
    const double pi_over_4 = acos(-1.0) * 0.25;
    hala_sr_result_t alternating;
    hala_sr_accel_record_t euler_record;
    double leibniz_terms[12];
    double partials[12];
    double raw_error;
    double euler = 0.0;

    ASSERT_EQ(hala_sr_sum_alternating(s_leibniz_abs, NULL, 30000, 2e-5, &alternating), HALA_OK);
    ASSERT_EQ(alternating.status, HALA_SR_CONVERGED);
    ASSERT_NEAR(alternating.partial_sum, pi_over_4, 8e-5);
    ASSERT_TRUE(alternating.error_estimate >= 0.0);

    for (int32_t i = 0; i < 12; ++i) {
        double abs_term = s_leibniz_abs(i, NULL);
        leibniz_terms[i] = (i & 1) ? -abs_term : abs_term;
    }
    s_build_partial_sums(leibniz_terms, 12, partials);
    raw_error = fabs(partials[11] - pi_over_4);

    ASSERT_EQ(hala_sr_accelerate_record(partials, 12, HALA_SR_ACCEL_EULER, &euler, &euler_record), HALA_OK);
    ASSERT_TRUE(fabs(euler - pi_over_4) < raw_error);
    ASSERT_EQ(euler_record.method, HALA_SR_ACCEL_EULER);
    ASSERT_EQ(euler_record.inputs_used, 12);
    PASS();
}

TEST(common_series_match_standard_library_reference) {
    ASSERT_NEAR(hala_sr_exp_series(1.0, 48, 1e-15), exp(1.0), 1e-13);
    ASSERT_NEAR(hala_sr_sin_series(0.7, 48, 1e-15), sin(0.7), 1e-13);
    ASSERT_NEAR(hala_sr_cos_series(0.7, 48, 1e-15), cos(0.7), 1e-13);
    ASSERT_NEAR(hala_sr_ln1p_series(0.5, 64, 1e-15), log1p(0.5), 1e-13);
    ASSERT_NEAR(hala_sr_atan_series(1.0, 64, 1e-15), atan(1.0), 1e-12);
    PASS();
}

TEST(acceleration_and_convergence_tests_match_reference_sequences) {
    s_geom_ctx_t quarter = {0.25};
    s_geom_ctx_t growth = {1.25};
    double geom_terms[6] = {1.0, 0.5, 0.25, 0.125, 0.0625, 0.03125};
    double geom_partials[6];
    double aitken = 0.0;
    double epsilon = 0.0;
    double richardson = 0.0;
    double levin = 0.0;

    s_build_partial_sums(geom_terms, 6, geom_partials);

    ASSERT_EQ(hala_sr_accelerate(geom_partials, 6, HALA_SR_ACCEL_AITKEN, &aitken), HALA_OK);
    ASSERT_NEAR(aitken, 2.0, 1e-12);

    ASSERT_EQ(hala_sr_wynn_epsilon(geom_partials, 6, &epsilon), HALA_OK);
    ASSERT_NEAR(epsilon, 2.0, 1e-10);

    ASSERT_EQ(hala_sr_richardson(geom_partials, 6, 2.0, &richardson), HALA_OK);
    ASSERT_NEAR(richardson, 2.0, 1e-12);

    ASSERT_EQ(hala_sr_levin_u(geom_terms, 6, &levin), HALA_OK);
    ASSERT_NEAR(levin, 2.0, 1e-10);

    ASSERT_EQ(hala_sr_ratio_test(s_geom_term, &quarter, 4, 8), 1);
    ASSERT_EQ(hala_sr_root_test(s_geom_term, &quarter, 4, 8), 1);
    ASSERT_EQ(hala_sr_ratio_test(s_geom_term, &growth, 4, 8), -1);
    ASSERT_EQ(hala_sr_root_test(s_geom_term, &growth, 4, 8), -1);
    PASS();
}

TEST(error_paths_reject_invalid_inputs) {
    hala_sr_criterion_card_t bad_card;
    hala_sr_result_t result;
    double accel = 0.0;
    double partials[2] = {1.0, 1.5};

    ASSERT_EQ(hala_sr_criterion_default(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_term_cache_reset(NULL, 0), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_sum_with_card(NULL, NULL, 0, 16, NULL, NULL, NULL, &result), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_sum_with_card(s_geom_term, NULL, 0, 0, NULL, NULL, NULL, &result), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_sr_sum(s_geom_term, NULL, 0, 16, 1e-8, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_sum_alternating(NULL, NULL, 16, 1e-8, &result), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_accelerate(NULL, 3, HALA_SR_ACCEL_AITKEN, &accel), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_accelerate(partials, 2, HALA_SR_ACCEL_AITKEN, &accel), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_sr_wynn_epsilon(NULL, 3, &accel), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_euler_transform(NULL, NULL, 4, &accel), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sr_richardson(partials, 2, 1.0, &accel), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_sr_levin_u(partials, 1, &accel), HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(isnan(hala_sr_ln1p_series(-1.0, 16, 1e-12)));

    ASSERT_EQ(hala_sr_criterion_default(&bad_card), HALA_OK);
    bad_card.kind = (hala_sr_criterion_kind_t)99;
    ASSERT_EQ(hala_sr_sum_with_card(s_geom_term, NULL, 0, 16, &bad_card, NULL, NULL, &result), HALA_ERR_INVALID_ARG);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_series");

    RUN_TEST(frozen_objects_capture_convergence_evidence);
    RUN_TEST(alternating_series_and_acceleration_paths_improve_accuracy);
    RUN_TEST(common_series_match_standard_library_reference);
    RUN_TEST(acceleration_and_convergence_tests_match_reference_sequences);
    RUN_TEST(error_paths_reject_invalid_inputs);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
