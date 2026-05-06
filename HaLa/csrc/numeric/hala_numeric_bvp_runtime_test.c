#include "../include/hala_bvp.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

static void s_zero_rhs(double t, const double* y, double* dydt, int64_t n, void* ctx) {
    (void)t;
    (void)y;
    (void)ctx;
    for (int64_t i = 0; i < n; ++i) {
        dydt[i] = 0.0;
    }
}

static void s_terminal_one_bc(const double* ya, const double* yb, double* residual,
                              int64_t n, void* ctx) {
    (void)ya;
    (void)ctx;
    if (!yb || !residual || n <= 0) {
        return;
    }
    residual[0] = yb[0] - 1.0;
    for (int64_t i = 1; i < n; ++i) {
        residual[i] = yb[i];
    }
}

TEST(bvp_public_objects_and_shooting_solve_work) {
    hala_bvp_problem_t* prob;
    hala_bvp_result_t* res;
    hala_bvp_config_t cfg = hala_bvp_config_default();
    double guess[1] = {0.25};

    prob = hala_bvp_problem_create(1, s_zero_rhs, s_terminal_one_bc, 0.0, 1.0, NULL);
    ASSERT_NOT_NULL(prob);
    ASSERT_EQ_I64(prob->n_vars, 1);
    ASSERT_TRUE(prob->rhs == s_zero_rhs);
    ASSERT_TRUE(prob->bc == s_terminal_one_bc);

    ASSERT_EQ(cfg.method, HALA_BVP_SHOOTING);
    ASSERT_TRUE(cfg.max_iter > 0);
    ASSERT_TRUE(cfg.n_mesh > 1);

    cfg.max_iter = 16;
    cfg.n_mesh = 12;
    cfg.tol = 1e-8;

    res = hala_bvp_solve(prob, &cfg, guess);
    ASSERT_NOT_NULL(res);
    ASSERT_TRUE(res->converged);
    ASSERT_TRUE(strstr(res->message, "converged") != NULL);
    ASSERT_EQ_I64(res->n_vars, 1);
    ASSERT_TRUE(res->n_mesh >= 2);
    ASSERT_NOT_NULL(res->x_mesh);
    ASSERT_NOT_NULL(res->y_mesh);
    ASSERT_NEAR(res->x_mesh[0], 0.0, 1e-12);
    ASSERT_NEAR(res->x_mesh[res->n_mesh - 1], 1.0, 1e-12);
    ASSERT_NEAR(res->y_mesh[0], 1.0, 1e-6);
    ASSERT_NEAR(res->y_mesh[res->n_mesh - 1], 1.0, 1e-6);
    ASSERT_TRUE(res->residual_norm <= cfg.tol * 10.0);

    hala_bvp_result_destroy(res);
    hala_bvp_problem_destroy(prob);
    PASS();
}

TEST(bvp_runtime_allocations_flow_through_shared_memory_stats) {
    hala_bvp_problem_t* prob;
    hala_bvp_result_t* res;
    hala_bvp_config_t cfg = hala_bvp_config_default();
    hala_mem_stats_t before;
    hala_mem_stats_t after_problem;
    hala_mem_stats_t after_solve;
    hala_mem_stats_t after_destroy;
    double guess[1] = {0.0};

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    prob = hala_bvp_problem_create(1, s_zero_rhs, s_terminal_one_bc, 0.0, 1.0, NULL);
    ASSERT_NOT_NULL(prob);

    after_problem = hala_mem_get_stats();
    ASSERT_TRUE(after_problem.alloc_count > before.alloc_count);
    ASSERT_TRUE(after_problem.bytes_allocated > 0);
    ASSERT_TRUE(after_problem.peak_bytes >= after_problem.bytes_allocated);

    cfg.max_iter = 16;
    cfg.n_mesh = 16;
    cfg.tol = 1e-8;
    res = hala_bvp_solve(prob, &cfg, guess);
    ASSERT_NOT_NULL(res);
    ASSERT_TRUE(res->converged);

    after_solve = hala_mem_get_stats();
    ASSERT_TRUE(after_solve.alloc_count > after_problem.alloc_count);
    ASSERT_TRUE(after_solve.bytes_allocated > after_problem.bytes_allocated);
    ASSERT_TRUE(after_solve.peak_bytes >= after_solve.bytes_allocated);

    hala_bvp_result_destroy(res);
    hala_bvp_problem_destroy(prob);

    after_destroy = hala_mem_get_stats();
    ASSERT_EQ_I64(after_destroy.bytes_allocated, 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_bvp_runtime");

    RUN_TEST(bvp_public_objects_and_shooting_solve_work);
    RUN_TEST(bvp_runtime_allocations_flow_through_shared_memory_stats);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
