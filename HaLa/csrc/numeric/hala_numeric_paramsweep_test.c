#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_paramsweep.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>

static double s_square_sum(const double* params, int n_params, void* ctx) {
    double total = 0.0;
    int index;
    (void)ctx;

    for (index = 0; index < n_params; ++index) {
        total += params[index] * params[index];
    }
    return total;
}

static double s_fail_one_point(const double* params, int n_params, void* ctx) {
    (void)n_params;
    (void)ctx;
    if (params[0] == 0.0 && params[1] == 4.0) {
        return NAN;
    }
    return params[0] + params[1];
}

TEST(grid_builds_uniform_and_log_axes) {
    const HalaParamAxis axes[] = {
        {"x", 0.0, 1.0, 3, HALA_GRID_UNIFORM, NULL},
        {"y", 1.0, 1000.0, 4, HALA_GRID_LOG, NULL},
    };
    const HalaSweepPlan plan = {axes, 2, HALA_PARALLEL_SERIAL, 0, 0.0, 1};
    HalaParameterGrid* grid = hala_grid_new(&plan);

    ASSERT_NOT_NULL(grid);
    ASSERT_EQ_I64((int64_t)grid->n_points, 12);
    ASSERT_EQ(grid->n_axes, 2);
    ASSERT_EQ(grid->shape[0], 3);
    ASSERT_EQ(grid->shape[1], 4);
    ASSERT_NEAR(grid->coords[0], 0.0, 1e-15);
    ASSERT_NEAR(grid->coords[1], 1.0, 1e-12);
    ASSERT_NEAR(grid->coords[3], 10.0, 1e-11);
    ASSERT_NEAR(grid->coords[7], 1000.0, 1e-9);
    ASSERT_NEAR(grid->coords[22], 1.0, 1e-15);
    ASSERT_NEAR(grid->coords[23], 1000.0, 1e-9);

    hala_grid_free(grid);
    PASS();
}

TEST(paramsweep_runtime_allocations_flow_through_shared_memory_stats) {
    const HalaParamAxis axis = {"alpha", 0.0, 1.0, 5, HALA_GRID_UNIFORM, NULL};
    HalaSweepResult* result;
    hala_mem_stats_t before;
    hala_mem_stats_t after_result;
    hala_mem_stats_t after_sweep;
    hala_mem_stats_t after_free;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    result = hala_sweep_result_new(5);
    ASSERT_NOT_NULL(result);

    after_result = hala_mem_get_stats();
    ASSERT_TRUE(after_result.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_result.bytes_allocated > 0);
    ASSERT_TRUE(after_result.peak_bytes >= after_result.bytes_allocated);

    ASSERT_EQ(hala_sweep_1d(s_square_sum, NULL, &axis, HALA_PARALLEL_SERIAL, result), HALA_OK);

    after_sweep = hala_mem_get_stats();
    ASSERT_TRUE(after_sweep.alloc_count > after_result.alloc_count);
    ASSERT_TRUE(after_sweep.bytes_allocated > after_result.bytes_allocated);
    ASSERT_TRUE(after_sweep.peak_bytes >= after_sweep.bytes_allocated);

    hala_sweep_result_free(result);
    after_free = hala_mem_get_stats();
    ASSERT_EQ_I64(after_free.bytes_allocated, 0);
    PASS();
}

TEST(sweep_1d_records_values_and_full_convergence) {
    const HalaParamAxis axis = {"alpha", 0.0, 1.0, 5, HALA_GRID_UNIFORM, NULL};
    HalaSweepResult* result = hala_sweep_result_new(5);

    ASSERT_NOT_NULL(result);
    ASSERT_EQ(hala_sweep_1d(s_square_sum, NULL, &axis, HALA_PARALLEL_SERIAL, result), HALA_OK);
    ASSERT_NOT_NULL((void*)result->grid);
    ASSERT_EQ_I64((int64_t)result->grid->n_points, 5);
    ASSERT_NEAR(result->values[0], 0.0, 0.0);
    ASSERT_NEAR(result->values[2], 0.25, 1e-15);
    ASSERT_NEAR(result->values[4], 1.0, 1e-15);
    ASSERT_EQ(result->n_failed, 0);
    ASSERT_EQ(result->converged[0], 1);
    ASSERT_EQ(result->converged[4], 1);
    ASSERT_TRUE(result->elapsed_ms >= 0.0);
    ASSERT_NEAR(hala_sweep_convergence_rate(result), 1.0, 1e-15);

    hala_sweep_result_free(result);
    PASS();
}

TEST(sweep_2d_tracks_failures_on_custom_grid) {
    static const double x_points[] = {-1.0, 0.0, 1.0};
    static const double y_points[] = {2.0, 4.0};
    const HalaParamAxis axis_x = {"x", 0.0, 0.0, 3, HALA_GRID_CUSTOM, x_points};
    const HalaParamAxis axis_y = {"y", 0.0, 0.0, 2, HALA_GRID_CUSTOM, y_points};
    HalaSweepResult* result = hala_sweep_result_new(6);

    ASSERT_NOT_NULL(result);
    ASSERT_EQ(hala_sweep_2d(s_fail_one_point, NULL, &axis_x, &axis_y,
                            HALA_PARALLEL_THREAD, result),
              HALA_OK);
    ASSERT_EQ_I64((int64_t)result->grid->n_points, 6);
    ASSERT_NEAR(result->values[0], 1.0, 1e-15);
    ASSERT_NEAR(result->values[1], 3.0, 1e-15);
    ASSERT_NEAR(result->values[2], 2.0, 1e-15);
    ASSERT_TRUE(isnan(result->values[3]));
    ASSERT_NEAR(result->values[5], 5.0, 1e-15);
    ASSERT_EQ(result->n_failed, 1);
    ASSERT_EQ(result->converged[3], 0);
    ASSERT_NEAR(hala_sweep_convergence_rate(result), 5.0 / 6.0, 1e-15);

    hala_sweep_result_free(result);
    PASS();
}

TEST(error_paths_reject_invalid_inputs) {
    const HalaParamAxis bad_log_axis = {"beta", -1.0, 10.0, 4, HALA_GRID_LOG, NULL};
    const HalaParamAxis good_axis = {"beta", 0.0, 1.0, 3, HALA_GRID_UNIFORM, NULL};
    HalaSweepPlan bad_plan = {&bad_log_axis, 1, HALA_PARALLEL_SERIAL, 0, 0.0, 1};
    HalaSweepResult* result = hala_sweep_result_new(4);

    ASSERT_TRUE(hala_grid_new(NULL) == NULL);
    ASSERT_TRUE(hala_grid_new(&bad_plan) == NULL);
    ASSERT_TRUE(hala_sweep_result_new(0) == NULL);
    ASSERT_NOT_NULL(result);
    ASSERT_EQ(hala_sweep_1d(NULL, NULL, &good_axis, HALA_PARALLEL_SERIAL, result), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_sweep_1d(s_square_sum, NULL, &good_axis, HALA_PARALLEL_SIMD, result), HALA_ERR_SHAPE);

    hala_sweep_result_free(result);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_paramsweep");

    RUN_TEST(grid_builds_uniform_and_log_axes);
    RUN_TEST(paramsweep_runtime_allocations_flow_through_shared_memory_stats);
    RUN_TEST(sweep_1d_records_values_and_full_convergence);
    RUN_TEST(sweep_2d_tracks_failures_on_custom_grid);
    RUN_TEST(error_paths_reject_invalid_inputs);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
