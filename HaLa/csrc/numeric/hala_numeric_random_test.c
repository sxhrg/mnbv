#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_random.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

static double s_linear_mc(const double* x, int32_t dim, void* ctx) {
    (void)dim;
    (void)ctx;
    return x[0];
}

TEST(seed_and_stream_are_reproducible) {
    hala_rng_state_t a;
    hala_rng_state_t b;
    uint64_t seeds[3] = {11u, 22u, 33u};

    ASSERT_EQ(hala_rng_seed(&a, 123456789u), HALA_OK);
    ASSERT_EQ(hala_rng_seed(&b, 123456789u), HALA_OK);

    for (int i = 0; i < 8; ++i) {
        ASSERT_EQ_I64((int64_t)hala_rng_next_u64(&a), (int64_t)hala_rng_next_u64(&b));
    }

    ASSERT_EQ(hala_rng_seed_array(&a, seeds, 3), HALA_OK);
    ASSERT_EQ(hala_rng_seed_array(&b, seeds, 3), HALA_OK);
    for (int i = 0; i < 8; ++i) {
        double u0 = hala_rng_next_f64(&a);
        double u1 = hala_rng_next_f64(&b);
        ASSERT_NEAR(u0, u1, 0.0);
        ASSERT_TRUE(u0 >= 0.0);
        ASSERT_TRUE(u0 < 1.0);
    }

    PASS();
}

TEST(random_runtime_temporary_allocations_flow_through_shared_memory_stats) {
    hala_rng_state_t state;
    double values[16];
    double picked[8];
    hala_mem_stats_t before;
    hala_mem_stats_t after_choice;

    ASSERT_EQ(hala_rng_seed(&state, 20260324u), HALA_OK);
    for (int i = 0; i < 16; ++i) {
        values[i] = (double)i;
    }

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(hala_rng_choice(&state, values, 16, picked, 8, 0), HALA_OK);
    after_choice = hala_mem_get_stats();
    ASSERT_TRUE(after_choice.alloc_count > before.alloc_count);
    ASSERT_EQ_I64(after_choice.bytes_allocated, 0);
    ASSERT_TRUE(after_choice.peak_bytes > 0);
    PASS();
}

TEST(sampling_helpers_preserve_contracts) {
    hala_rng_state_t state;
    double values[1030];
    double picked[1030];
    double shuffled[8] = {0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0};
    double filled[32];
    int seen[1030];
    double sum_before = 0.0;
    double sum_after = 0.0;

    ASSERT_EQ(hala_rng_seed(&state, 424242u), HALA_OK);

    for (int i = 0; i < 1030; ++i) {
        values[i] = (double)i;
        seen[i] = 0;
    }
    for (int i = 0; i < 8; ++i) {
        sum_before += shuffled[i];
    }

    ASSERT_EQ(hala_rng_choice(&state, values, 1030, picked, 1030, 0), HALA_OK);
    for (int i = 0; i < 1030; ++i) {
        int index = (int)picked[i];
        ASSERT_TRUE((double)index == picked[i]);
        ASSERT_TRUE(index >= 0);
        ASSERT_TRUE(index < 1030);
        ASSERT_EQ(seen[index], 0);
        seen[index] = 1;
    }

    ASSERT_EQ(hala_rng_shuffle(&state, shuffled, 8), HALA_OK);
    for (int i = 0; i < 8; ++i) {
        sum_after += shuffled[i];
    }
    ASSERT_NEAR(sum_before, sum_after, 0.0);

    ASSERT_EQ(hala_rng_fill_uniform(&state, filled, 32, -2.0, 3.0), HALA_OK);
    for (int i = 0; i < 32; ++i) {
        ASSERT_TRUE(filled[i] >= -2.0);
        ASSERT_TRUE(filled[i] < 3.0);
    }

    ASSERT_EQ(hala_rng_fill_normal(&state, filled, 32, 1.5, 0.25), HALA_OK);
    for (int i = 0; i < 32; ++i) {
        ASSERT_TRUE(isfinite(filled[i]));
    }

    ASSERT_TRUE(hala_rng_exponential(&state, 2.0) >= 0.0);
    ASSERT_TRUE(hala_rng_gamma_dist(&state, 2.5, 1.5) >= 0.0);
    {
        double beta = hala_rng_beta_dist(&state, 2.0, 5.0);
        ASSERT_TRUE(beta >= 0.0);
        ASSERT_TRUE(beta <= 1.0);
    }
    ASSERT_TRUE(isfinite(hala_rng_cauchy(&state, 0.0, 1.0)));
    ASSERT_TRUE(hala_rng_lognormal(&state, 0.0, 0.5) > 0.0);

    PASS();
}

TEST(monte_carlo_and_quasi_sequences_match_reference_structure) {
    hala_rng_state_t state;
    hala_rng_mc_result_t result;
    hala_rng_quasi_state_t quasi;
    const double lo[1] = {0.0};
    const double hi[1] = {1.0};
    double point[2];

    ASSERT_EQ(hala_rng_seed(&state, 20260321u), HALA_OK);
    ASSERT_EQ(hala_rng_monte_carlo(s_linear_mc, NULL, 1, 20000u, lo, hi, &state, &result), HALA_OK);
    ASSERT_NEAR(result.mean, 0.5, 0.02);
    ASSERT_TRUE(result.variance >= 0.0);
    ASSERT_TRUE(result.std_error >= 0.0);
    ASSERT_EQ_I64((int64_t)result.n_samples, 20000);
    ASSERT_EQ(result.converged, 1);

    ASSERT_EQ(hala_rng_halton(1, 2, point), HALA_OK);
    ASSERT_NEAR(point[0], 0.5, 1e-15);
    ASSERT_NEAR(point[1], 1.0 / 3.0, 1e-15);

    ASSERT_EQ(hala_rng_halton(2, 2, point), HALA_OK);
    ASSERT_NEAR(point[0], 0.25, 1e-15);
    ASSERT_NEAR(point[1], 2.0 / 3.0, 1e-15);

    ASSERT_EQ(hala_rng_quasi_init(&quasi, HALA_RNG_QUASI_HALTON, 2), HALA_OK);
    ASSERT_EQ(hala_rng_quasi_next(&quasi, point), HALA_OK);
    ASSERT_NEAR(point[0], 0.5, 1e-15);
    ASSERT_NEAR(point[1], 1.0 / 3.0, 1e-15);

    ASSERT_EQ(hala_rng_quasi_next(&quasi, point), HALA_OK);
    ASSERT_NEAR(point[0], 0.25, 1e-15);
    ASSERT_NEAR(point[1], 2.0 / 3.0, 1e-15);

    PASS();
}

TEST(error_paths_reject_invalid_arguments) {
    hala_rng_state_t state;
    hala_rng_mc_result_t result;
    hala_rng_quasi_state_t quasi;
    uint64_t seeds[2] = {1u, 2u};
    double values[4] = {1.0, 2.0, 3.0, 4.0};
    double out[8];
    const double lo[1] = {1.0};
    const double hi[1] = {0.0};

    ASSERT_EQ(hala_rng_seed(&state, 7u), HALA_OK);
    ASSERT_EQ(hala_rng_seed(NULL, 7u), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_rng_seed_array(&state, seeds, 0), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_seed_array(NULL, seeds, 2), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_rng_seed_array(&state, NULL, 2), HALA_ERR_NULL_PTR);

    ASSERT_EQ(hala_rng_shuffle(&state, values, -1), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_shuffle(NULL, values, 4), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_rng_choice(&state, values, 0, out, 1, 1), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_choice(&state, values, 4, out, 5, 0), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_choice(&state, values, 4, NULL, 1, 1), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_rng_fill_uniform(&state, out, -1, 0.0, 1.0), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_fill_normal(&state, out, -1, 0.0, 1.0), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_rng_monte_carlo(s_linear_mc, NULL, 0, 32u, values, values, &state, &result),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_monte_carlo(s_linear_mc, NULL, 1, 0u, values, values, &state, &result),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_monte_carlo(s_linear_mc, NULL, 1, 32u, lo, hi, &state, &result),
              HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_rng_halton(-1, 1, out), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_halton(0, 0, out), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_halton(0, 21, out), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_halton(0, 1, NULL), HALA_ERR_NULL_PTR);

    ASSERT_EQ(hala_rng_quasi_init(NULL, HALA_RNG_QUASI_HALTON, 2), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_rng_quasi_init(&quasi, HALA_RNG_QUASI_HALTON, 0), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_rng_quasi_init(&quasi, (hala_rng_quasi_type_t)99, 2), HALA_ERR_INVALID_ARG);

    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_random");

    RUN_TEST(seed_and_stream_are_reproducible);
    RUN_TEST(random_runtime_temporary_allocations_flow_through_shared_memory_stats);
    RUN_TEST(sampling_helpers_preserve_contracts);
    RUN_TEST(monte_carlo_and_quasi_sequences_match_reference_structure);
    RUN_TEST(error_paths_reject_invalid_arguments);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
