#include "../include/hala_anomaly.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

static double s_pole_function(double x, void* ctx) {
    (void)ctx;
    return 1.0 / (x - 1.0);
}

static double s_step_function(double x, void* ctx) {
    (void)ctx;
    return x < 0.0 ? 0.0 : 1.0;
}

static double s_removable_function(double x, void* ctx) {
    (void)ctx;
    if (x == 1.0) {
        return NAN;
    }
    return ((x * x) - 1.0) / (x - 1.0);
}

static double s_high_freq_function(double x, void* ctx) {
    (void)ctx;
    return sin(50000.0 * x);
}

static const HalaAnomalyRecord* s_find_type(const HalaAnomalyReport* report,
                                            HalaAnomalyType type) {
    size_t i;

    for (i = 0; i < report->n_records; ++i) {
        if (report->records[i].type == type) {
            return &report->records[i];
        }
    }
    return NULL;
}

TEST(config_report_and_action_hints_work) {
    HalaAnomalyDetectorConfig cfg = hala_anomaly_config_default();
    HalaAnomalyReport* report = hala_anomaly_report_new(8);

    ASSERT_TRUE(cfg.n_samples >= 5);
    ASSERT_TRUE(cfg.threshold_inf > 0.0);
    ASSERT_TRUE(cfg.threshold_jump > 0.0);
    ASSERT_TRUE(cfg.oscillation_freq_thresh > 0.0);

    ASSERT_NOT_NULL(report);
    ASSERT_NOT_NULL(report->records);
    ASSERT_EQ_I64((int64_t)report->capacity, 8);
    ASSERT_EQ_I64((int64_t)report->n_records, 0);
    ASSERT_TRUE(strcmp(hala_anomaly_action_hint(HALA_ACTION_SUBDIVIDE),
                       "subdivide_interval") == 0);
    ASSERT_TRUE(strcmp(hala_anomaly_action_hint(HALA_ACTION_CAUCHY_PV),
                       "use_cauchy_principal_value") == 0);
    ASSERT_TRUE(strcmp(hala_anomaly_action_hint((HalaAnomalyAction)99),
                       "unknown_action") == 0);

    hala_anomaly_report_free(report);
    ASSERT_TRUE(hala_anomaly_report_new(0) == NULL);
    PASS();
}

TEST(anomaly_runtime_allocations_flow_through_shared_memory_stats) {
    HalaAnomalyDetectorConfig cfg = hala_anomaly_config_default();
    HalaAnomalyReport* report;
    hala_mem_stats_t before;
    hala_mem_stats_t after_report;
    hala_mem_stats_t after_detect;
    hala_mem_stats_t after_free;

    cfg.n_samples = 129;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    report = hala_anomaly_report_new(16);
    ASSERT_NOT_NULL(report);

    after_report = hala_mem_get_stats();
    ASSERT_TRUE(after_report.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_report.bytes_allocated > 0);
    ASSERT_TRUE(after_report.peak_bytes >= after_report.bytes_allocated);

    ASSERT_EQ(hala_detect_all(s_high_freq_function, NULL, -0.01, 0.01, &cfg, report), HALA_OK);

    after_detect = hala_mem_get_stats();
    ASSERT_TRUE(after_detect.alloc_count > after_report.alloc_count);
    ASSERT_TRUE(after_detect.bytes_allocated > 0);
    ASSERT_TRUE(after_detect.peak_bytes >= after_detect.bytes_allocated);

    hala_anomaly_report_free(report);
    after_free = hala_mem_get_stats();
    ASSERT_EQ_I64(after_free.bytes_allocated, 0);
    PASS();
}

TEST(pole_and_discontinuity_detection_work) {
    HalaAnomalyDetectorConfig cfg = hala_anomaly_config_default();
    HalaAnomalyRecord pole_records[16];
    HalaAnomalyRecord jump_records[16];
    HalaAnomalyReport pole_report = {pole_records, 0, 16, 0.0, 0.0, 0};
    HalaAnomalyReport jump_report = {jump_records, 0, 16, 0.0, 0.0, 0};
    const HalaAnomalyRecord* pole;
    const HalaAnomalyRecord* jump;

    cfg.n_samples = 201;
    cfg.threshold_inf = 25.0;
    cfg.threshold_jump = 0.5;

    ASSERT_EQ(hala_detect_poles(s_pole_function, NULL, 0.8, 1.2, &cfg, &pole_report), HALA_OK);
    ASSERT_TRUE(pole_report.n_records > 0);
    pole = s_find_type(&pole_report, HALA_ANOMALY_POLE);
    ASSERT_NOT_NULL(pole);
    ASSERT_NEAR(pole->location, 1.0, 0.02);
    ASSERT_EQ(pole->suggested_action, HALA_ACTION_CAUCHY_PV);
    ASSERT_TRUE(pole->severity > 0.0);
    ASSERT_TRUE(pole_report.interval_lo >= 0.8);
    ASSERT_TRUE(pole_report.interval_hi <= 1.2);

    ASSERT_EQ(hala_detect_discontinuity(s_step_function, NULL, -1.0, 1.0, &cfg, &jump_report), HALA_OK);
    ASSERT_TRUE(jump_report.n_records > 0);
    jump = s_find_type(&jump_report, HALA_ANOMALY_DISCONTINUITY);
    ASSERT_NOT_NULL(jump);
    ASSERT_NEAR(jump->location, 0.0, 0.03);
    ASSERT_EQ(jump->suggested_action, HALA_ACTION_SUBDIVIDE);
    ASSERT_TRUE(jump->jump_magnitude >= 1.0);
    PASS();
}

TEST(classification_and_detect_all_cover_removable_and_oscillation) {
    HalaAnomalyDetectorConfig cfg = hala_anomaly_config_default();
    HalaAnomalyRecord records[32];
    HalaAnomalyRecord osc_records[32];
    HalaAnomalyReport removable_report = {records, 0, 32, 0.0, 0.0, 0};
    HalaAnomalyReport oscillation_report = {osc_records, 0, 32, 0.0, 0.0, 0};
    const HalaAnomalyRecord* removable;
    const HalaAnomalyRecord* oscillation;

    ASSERT_EQ(hala_classify_singularity(s_removable_function, NULL, 1.0, 1.0e-3),
              HALA_ANOMALY_REMOVABLE_SING);
    ASSERT_EQ(hala_classify_singularity(s_pole_function, NULL, 1.0, 1.0e-3),
              HALA_ANOMALY_POLE);
    ASSERT_EQ(hala_classify_singularity(s_step_function, NULL, 0.0, 1.0e-3),
              HALA_ANOMALY_DISCONTINUITY);

    cfg.n_samples = 101;
    cfg.threshold_inf = 100.0;
    cfg.threshold_jump = 0.5;
    ASSERT_EQ(hala_detect_all(s_removable_function, NULL, 0.5, 1.5, &cfg, &removable_report), HALA_OK);
    removable = s_find_type(&removable_report, HALA_ANOMALY_REMOVABLE_SING);
    ASSERT_NOT_NULL(removable);
    ASSERT_NEAR(removable->location, 1.0, 1.0e-12);
    ASSERT_EQ(removable->suggested_action, HALA_ACTION_REGULARIZE);
    ASSERT_TRUE(s_find_type(&removable_report, HALA_ANOMALY_POLE) == NULL);

    cfg.n_samples = 257;
    cfg.threshold_inf = 1.0e6;
    cfg.threshold_jump = 10.0;
    cfg.oscillation_freq_thresh = 0.6;
    ASSERT_EQ(hala_detect_all(s_high_freq_function, NULL, -0.01, 0.01, &cfg, &oscillation_report), HALA_OK);
    oscillation = s_find_type(&oscillation_report, HALA_ANOMALY_OSCILLATION);
    ASSERT_NOT_NULL(oscillation);
    ASSERT_TRUE(oscillation->severity >= 0.6);
    ASSERT_EQ(oscillation->suggested_action, HALA_ACTION_SUBDIVIDE);
    PASS();
}

TEST(error_paths_work) {
    HalaAnomalyDetectorConfig cfg = hala_anomaly_config_default();
    HalaAnomalyRecord records[8];
    HalaAnomalyReport report = {records, 0, 8, 0.0, 0.0, 0};
    HalaAnomalyReport empty = {NULL, 0, 0, 0.0, 0.0, 0};

    ASSERT_EQ(hala_detect_poles(NULL, NULL, 0.0, 1.0, &cfg, &report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_detect_poles(s_pole_function, NULL, 1.0, 0.0, &cfg, &report), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_detect_poles(s_pole_function, NULL, 0.0, 1.0, &cfg, NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_detect_poles(s_pole_function, NULL, 0.0, 1.0, &cfg, &empty), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_detect_discontinuity(NULL, NULL, 0.0, 1.0, &cfg, &report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_detect_all(NULL, NULL, 0.0, 1.0, &cfg, &report), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_classify_singularity(NULL, NULL, 0.0, 1.0e-3), HALA_ANOMALY_NONE);
    ASSERT_EQ(hala_classify_singularity(s_pole_function, NULL, 1.0, 0.0), HALA_ANOMALY_NONE);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_anomaly");

    RUN_TEST(config_report_and_action_hints_work);
    RUN_TEST(anomaly_runtime_allocations_flow_through_shared_memory_stats);
    RUN_TEST(pole_and_discontinuity_detection_work);
    RUN_TEST(classification_and_detect_all_cover_removable_and_oscillation);
    RUN_TEST(error_paths_work);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
