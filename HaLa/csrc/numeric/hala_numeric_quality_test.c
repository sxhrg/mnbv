#include "../include/hala_quality.h"
#include "../tests/hala_test.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

static double s_offset_by_ulps(double value, int64_t ulps) {
    uint64_t bits = 0;
    if (value != value || ulps == 0) {
        return value;
    }
    memcpy(&bits, &value, sizeof(bits));
    if (ulps > 0) {
        bits += (uint64_t)ulps;
    } else {
        bits -= (uint64_t)(-ulps);
    }
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static double s_quality_compute(const char* case_name, double input) {
    if (case_name != NULL && strcmp(case_name, "plus_one_ulp") == 0) {
        return s_offset_by_ulps(input, 1);
    }
    if (case_name != NULL && strcmp(case_name, "nan_case") == 0) {
        return 0.0 / 0.0;
    }
    return input;
}

static double s_quality_failure_compute(const char* case_name, double input) {
    if (case_name != NULL && strcmp(case_name, "shifted") == 0) {
        return input + 1.0;
    }
    return input;
}

TEST(run_collects_per_case_evidence) {
    const hala_qb_case_t cases[] = {
        {"exact_zero", 0.0, 0.0, 0},
        {"plus_one_ulp", 2.0, 2.0, 1},
        {"exact_negative", -3.5, -3.5, 0},
    };
    hala_qb_result_t results[3];
    hala_qb_report_t report;

    ASSERT_EQ(hala_qb_run(cases, 3, s_quality_compute, results, &report), HALA_OK);

    ASSERT_EQ(report.total, 3);
    ASSERT_EQ(report.passed, 3);
    ASSERT_EQ(report.failed, 0);
    ASSERT_EQ_I64(report.worst_ulp, 1);
    ASSERT_NEAR(report.mean_ulp, 1.0 / 3.0, 1e-15);

    ASSERT_TRUE(strcmp(results[0].name, "exact_zero") == 0);
    ASSERT_NEAR(results[0].computed, 0.0, 0.0);
    ASSERT_NEAR(results[0].expected, 0.0, 0.0);
    ASSERT_NEAR(results[0].abs_error, 0.0, 0.0);
    ASSERT_NEAR(results[0].rel_error, 0.0, 0.0);
    ASSERT_EQ_I64(results[0].ulp_error, 0);
    ASSERT_EQ(results[0].passed, 1);

    ASSERT_TRUE(strcmp(results[1].name, "plus_one_ulp") == 0);
    ASSERT_TRUE(results[1].computed > results[1].expected);
    ASSERT_TRUE(results[1].abs_error > 0.0);
    ASSERT_TRUE(results[1].rel_error > 0.0);
    ASSERT_EQ_I64(results[1].ulp_error, 1);
    ASSERT_EQ(results[1].passed, 1);

    ASSERT_TRUE(strcmp(results[2].name, "exact_negative") == 0);
    ASSERT_NEAR(results[2].computed, -3.5, 0.0);
    ASSERT_NEAR(results[2].expected, -3.5, 0.0);
    ASSERT_EQ_I64(results[2].ulp_error, 0);
    ASSERT_EQ(results[2].passed, 1);
    PASS();
}

TEST(run_marks_failures_and_nan_results) {
    const hala_qb_case_t failure_case[] = {
        {"shifted", 8.0, 8.0, 0},
    };
    const hala_qb_case_t nan_case[] = {
        {"nan_case", 1.0, 1.0, 0},
    };
    hala_qb_result_t failure_result;
    hala_qb_result_t nan_result;
    hala_qb_report_t failure_report;
    hala_qb_report_t nan_report;

    ASSERT_EQ(hala_qb_run(failure_case, 1, s_quality_failure_compute, &failure_result, &failure_report), HALA_OK);
    ASSERT_EQ(hala_qb_run(nan_case, 1, s_quality_compute, &nan_result, &nan_report), HALA_OK);

    ASSERT_EQ(failure_report.total, 1);
    ASSERT_EQ(failure_report.passed, 0);
    ASSERT_EQ(failure_report.failed, 1);
    ASSERT_NEAR(failure_result.computed, 9.0, 0.0);
    ASSERT_EQ(failure_result.passed, 0);
    ASSERT_TRUE(failure_result.ulp_error > 0);

    ASSERT_EQ(nan_report.total, 1);
    ASSERT_EQ(nan_report.passed, 0);
    ASSERT_EQ(nan_report.failed, 1);
    ASSERT_TRUE(nan_result.computed != nan_result.computed);
    ASSERT_TRUE(nan_result.abs_error != nan_result.abs_error);
    ASSERT_TRUE(nan_result.rel_error != nan_result.rel_error);
    ASSERT_EQ_I64(nan_result.ulp_error, INT64_MAX);
    ASSERT_EQ(nan_result.passed, 0);
    PASS();
}

TEST(regression_check_flags_real_degradation) {
    const hala_qb_report_t baseline = {4, 4, 0, 4, 1.0};
    const hala_qb_report_t current = {4, 3, 1, 9, 2.0};

    ASSERT_EQ(hala_qb_regression_check(&baseline, &current), 3);
    ASSERT_EQ(hala_qb_regression_check(&baseline, &baseline), 0);
    PASS();
}

TEST(error_paths) {
    const hala_qb_case_t cases[] = {
        {"exact", 1.0, 1.0, 0},
    };
    hala_qb_result_t result;
    hala_qb_report_t report;

    ASSERT_EQ(hala_qb_run(NULL, 1, s_quality_compute, &result, &report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qb_run(cases, 1, NULL, &result, &report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qb_run(cases, 1, s_quality_compute, NULL, &report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qb_run(cases, 1, s_quality_compute, &result, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_qb_run(cases, -1, s_quality_compute, &result, &report), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_qb_regression_check(NULL, &report), -1);
    ASSERT_EQ(hala_qb_regression_check(&report, NULL), -1);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_quality");

    RUN_TEST(run_collects_per_case_evidence);
    RUN_TEST(run_marks_failures_and_nan_results);
    RUN_TEST(regression_check_flags_real_degradation);
    RUN_TEST(error_paths);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
