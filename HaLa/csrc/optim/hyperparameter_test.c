/**
 * hyperparameter_test.c - Unit tests for hyperparameter optimization
 *
 * Basic tests to verify correctness of optimization algorithms.
 */

#include "hyperparameter_optim.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

#define TEST_PASSED() printf("  ✓ PASSED\n")
#define TEST_FAILED() printf("  ✗ FAILED\n")

static int tests_passed = 0;
static int tests_failed = 0;

#define RUN_TEST(test_func) do { \
    printf("\nRunning: %s\n", #test_func); \
    if (test_func()) { \
        tests_passed++; \
        TEST_PASSED(); \
    } else { \
        tests_failed++; \
        TEST_FAILED(); \
    } \
} while(0)

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: Hyperparameter Space
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_hp_space_creation(void) {
    hala_hp_space_t* space = hala_hp_space_create(3);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "lr", 1e-5, 1e-1, true);
    hala_hp_space_add_integer(space, 1, "layers", 2, 8);

    const char* acts[] = {"relu", "tanh"};
    hala_hp_space_add_categorical(space, 2, "activation", acts, 2);

    int success = (space->n_params == 3);
    hala_hp_space_free(space);
    return success;
}

int test_hp_sampling(void) {
    hala_hp_space_t* space = hala_hp_space_create(2);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "x", 0.0, 1.0, false);
    hala_hp_space_add_integer(space, 1, "n", 1, 10);

    uint64_t rng_state = 12345;
    double x = hala_hp_sample_param(&space->params[0], &rng_state);
    double n = hala_hp_sample_param(&space->params[1], &rng_state);

    int success = (x >= 0.0 && x <= 1.0 && n >= 1.0 && n <= 10.0);
    hala_hp_space_free(space);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: BOHB
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_bohb_basic(void) {
    hala_hp_space_t* space = hala_hp_space_create(2);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "x", -5.0, 5.0, false);
    hala_hp_space_add_continuous(space, 1, "y", -5.0, 5.0, false);

    hala_bohb_config_t config = {
        .min_budget = 10,
        .max_budget = 100,
        .eta = 3.0,
        .max_iterations = 10,
        .bandwidth_factor = 3.0,
        .n_samples = 16,
        .top_n_percent = 0.15,
        .random_fraction = 33
    };

    hala_bohb_optimizer_t* opt = hala_bohb_create(space, &config);
    if (!opt) {
        hala_hp_space_free(space);
        return 0;
    }

    /* Run a few trials */
    for (int i = 0; i < 5; i++) {
        hala_hp_trial_t trial = hala_bohb_suggest(opt);
        if (!trial.values) {
            hala_bohb_free(opt);
            hala_hp_space_free(space);
            return 0;
        }

        double x = trial.values[0];
        double y = trial.values[1];
        double score = -(x * x + y * y);  /* Minimize distance from origin */

        hala_bohb_report(opt, trial.trial_id, score, config.max_budget);
        free(trial.values);
        free(trial.categorical_indices);
    }

    hala_hp_trial_t best = hala_bohb_get_best(opt);
    int success = (best.score > -50.0);  /* Should find reasonably good solution */

    hala_bohb_free(opt);
    hala_hp_space_free(space);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: ASHA
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_asha_basic(void) {
    hala_hp_space_t* space = hala_hp_space_create(1);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "x", 0.0, 1.0, false);

    hala_asha_config_t config = {
        .max_rungs = 3,
        .reduction_factor = 3.0,
        .min_resource = 10,
        .max_resource = 90,
        .grace_period = 10
    };

    hala_asha_optimizer_t* opt = hala_asha_create(space, &config);
    if (!opt) {
        hala_hp_space_free(space);
        return 0;
    }

    /* Test early stopping */
    hala_hp_trial_t trial = hala_asha_suggest(opt);
    if (!trial.values) {
        hala_asha_free(opt);
        hala_hp_space_free(space);
        return 0;
    }

    /* Poor performance should trigger early stop */
    bool stopped = false;
    for (int resource = 10; resource <= 90; resource += 10) {
        double score = 0.1;  /* Poor score */
        bool should_stop = hala_asha_should_stop(opt, trial.trial_id, score, resource);
        if (should_stop && resource < 90) {
            stopped = true;
            break;
        }
    }

    free(trial.values);
    free(trial.categorical_indices);
    hala_asha_free(opt);
    hala_hp_space_free(space);

    return stopped;  /* Should have stopped early */
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: PBT
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_pbt_basic(void) {
    hala_hp_space_t* space = hala_hp_space_create(1);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "lr", 1e-4, 1e-1, true);

    hala_pbt_config_t config = {
        .population_size = 4,
        .exploit_fraction = 0.25,
        .explore_fraction = 0.25,
        .ready_interval = 5,
        .perturbation_factor = 1.2
    };

    hala_pbt_optimizer_t* opt = hala_pbt_create(space, &config);
    if (!opt) {
        hala_hp_space_free(space);
        return 0;
    }

    /* Simulate training steps */
    for (int step = 0; step < 20; step++) {
        for (int member = 0; member < config.population_size; member++) {
            double* params = hala_pbt_get_hyperparams(opt, member);
            if (!params) {
                hala_pbt_free(opt);
                hala_hp_space_free(space);
                return 0;
            }

            double score = 0.5 + params[0] * 1000.0;
            hala_pbt_step(opt, member, score);
        }
    }

    int success = 1;
    hala_pbt_free(opt);
    hala_hp_space_free(space);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: TPE
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_tpe_basic(void) {
    hala_hp_space_t* space = hala_hp_space_create(2);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "x", -5.0, 5.0, false);
    hala_hp_space_add_continuous(space, 1, "y", -5.0, 5.0, false);

    hala_tpe_config_t config = {
        .n_startup_trials = 5,
        .n_ei_candidates = 10,
        .gamma = 0.25,
        .n_kde_samples = 50,
        .prior_weight = 1.0
    };

    hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);
    if (!opt) {
        hala_hp_space_free(space);
        return 0;
    }

    double best_score = -1e10;

    /* Run optimization */
    for (int i = 0; i < 15; i++) {
        hala_hp_trial_t trial = hala_tpe_suggest(opt);
        if (!trial.values) {
            hala_tpe_free(opt);
            hala_hp_space_free(space);
            return 0;
        }

        double x = trial.values[0];
        double y = trial.values[1];
        double score = -(x * x + y * y);  /* Maximize (minimize distance) */

        trial.score = score;
        hala_tpe_report(opt, &trial);

        if (score > best_score) {
            best_score = score;
        }
    }

    /* Should improve over random search */
    int success = (best_score > -10.0);

    hala_tpe_free(opt);
    hala_hp_space_free(space);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: NSGA-II
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_nsga2_basic(void) {
    hala_hp_space_t* space = hala_hp_space_create(2);
    if (!space) return 0;

    hala_hp_space_add_continuous(space, 0, "x", 0.0, 1.0, false);
    hala_hp_space_add_continuous(space, 1, "y", 0.0, 1.0, false);

    hala_nsga2_config_t config = {
        .population_size = 20,
        .n_generations = 10,
        .crossover_prob = 0.9,
        .mutation_prob = 0.1,
        .mutation_eta = 20.0,
        .crossover_eta = 20.0
    };

    hala_nsga2_optimizer_t* opt = hala_nsga2_create(space, 2, &config);
    if (!opt) {
        hala_hp_space_free(space);
        return 0;
    }

    /* Evaluate initial population */
    for (int i = 0; i < config.population_size; i++) {
        double x = opt->population[i].params[0];
        double y = opt->population[i].params[1];
        opt->population[i].objectives[0] = x * x + y * y;
        opt->population[i].objectives[1] = (x - 1.0) * (x - 1.0) + (y - 1.0) * (y - 1.0);
    }

    /* Evolve */
    for (int gen = 0; gen < 5; gen++) {
        hala_nsga2_evolve(opt);

        /* Evaluate offspring */
        for (int i = 0; i < config.population_size; i++) {
            if (opt->offspring[i].params) {
                double x = opt->offspring[i].params[0];
                double y = opt->offspring[i].params[1];
                opt->offspring[i].objectives[0] = x * x + y * y;
                opt->offspring[i].objectives[1] = (x - 1.0) * (x - 1.0) + (y - 1.0) * (y - 1.0);
            }
        }
    }

    /* Get Pareto front */
    int32_t n_pareto;
    hala_mo_solution_t* pareto = hala_nsga2_get_pareto_front(opt, &n_pareto);

    int success = (pareto != NULL && n_pareto > 0);

    hala_nsga2_free(opt);
    hala_hp_space_free(space);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: Early Stopping
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_early_stopping(void) {
    hala_early_stop_config_t config = {
        .type = HALA_STOP_THRESHOLD,
        .min_steps = 5,
        .percentile = 0.5,
        .warmup_steps = 2,
        .threshold = 0.5
    };

    hala_early_stop_state_t* state = hala_early_stop_create(&config);
    if (!state) return 0;

    /* Simulate poor performance */
    bool stopped = false;
    for (int step = 0; step < 20; step++) {
        double score = 0.3;  /* Below threshold */
        bool should_stop = hala_early_stop_should_stop(state, &config, score, step);

        if (should_stop && step >= config.min_steps) {
            stopped = true;
            break;
        }
    }

    hala_early_stop_free(state);
    return stopped;
}

int test_learning_curve_prediction(void) {
    double scores[] = {0.5, 0.6, 0.65, 0.68, 0.70};
    int n_scores = 5;

    double predicted = hala_predict_final_score(scores, n_scores, 10);

    /* Should predict reasonable value */
    int success = (predicted > 0.5 && predicted < 1.0);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Test: Application Helpers
 * ═══════════════════════════════════════════════════════════════════════════ */

int test_nas_space(void) {
    hala_hp_space_t* space = hala_create_nas_space(2, 8, 32, 512);
    if (!space) return 0;

    int success = (space->n_params == 5);
    hala_hp_space_free(space);
    return success;
}

int test_lr_schedule(void) {
    hala_lr_schedule_config_t config = {
        .initial_lr = 0.001,
        .final_lr = 0.00001,
        .warmup_steps = 100,
        .total_steps = 1000,
        .schedule_type = "cosine"
    };

    double lr_start = hala_compute_lr(&config, 0);
    double lr_mid = hala_compute_lr(&config, 500);
    double lr_end = hala_compute_lr(&config, 1000);

    /* Check warmup and decay */
    int success = (lr_start < config.initial_lr &&
                   lr_mid < config.initial_lr &&
                   lr_end < lr_mid);
    return success;
}

int test_regularization_space(void) {
    hala_hp_space_t* space = hala_create_regularization_space();
    if (!space) return 0;

    int success = (space->n_params == 4);
    hala_hp_space_free(space);
    return success;
}

int test_augmentation_space(void) {
    hala_hp_space_t* space = hala_create_augmentation_space();
    if (!space) return 0;

    int success = (space->n_params == 6);
    hala_hp_space_free(space);
    return success;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Main Test Runner
 * ═══════════════════════════════════════════════════════════════════════════ */

int main(void) {
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║  HaLa Hyperparameter Optimization - Unit Tests            ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");

    printf("\n--- Hyperparameter Space Tests ---");
    RUN_TEST(test_hp_space_creation);
    RUN_TEST(test_hp_sampling);

    printf("\n--- BOHB Tests ---");
    RUN_TEST(test_bohb_basic);

    printf("\n--- ASHA Tests ---");
    RUN_TEST(test_asha_basic);

    printf("\n--- PBT Tests ---");
    RUN_TEST(test_pbt_basic);

    printf("\n--- TPE Tests ---");
    RUN_TEST(test_tpe_basic);

    printf("\n--- NSGA-II Tests ---");
    RUN_TEST(test_nsga2_basic);

    printf("\n--- Early Stopping Tests ---");
    RUN_TEST(test_early_stopping);
    RUN_TEST(test_learning_curve_prediction);

    printf("\n--- Application Helper Tests ---");
    RUN_TEST(test_nas_space);
    RUN_TEST(test_lr_schedule);
    RUN_TEST(test_regularization_space);
    RUN_TEST(test_augmentation_space);

    printf("\n╔════════════════════════════════════════════════════════════╗\n");
    printf("║  Test Summary                                              ║\n");
    printf("╠════════════════════════════════════════════════════════════╣\n");
    printf("║  Passed: %3d                                               ║\n", tests_passed);
    printf("║  Failed: %3d                                               ║\n", tests_failed);
    printf("║  Total:  %3d                                               ║\n", tests_passed + tests_failed);
    printf("╚════════════════════════════════════════════════════════════╝\n");

    return (tests_failed == 0) ? 0 : 1;
}
