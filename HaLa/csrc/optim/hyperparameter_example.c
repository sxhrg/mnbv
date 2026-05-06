/**
 * hyperparameter_example.c - Examples of using hyperparameter optimization
 *
 * Demonstrates usage of BOHB, ASHA, PBT, TPE, NSGA-II, and other algorithms.
 */

#include "hyperparameter_optim.h"
#include <stdio.h>
#include <math.h>

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 1: BOHB for Neural Network Hyperparameters
 * ═══════════════════════════════════════════════════════════════════════════ */

static double evaluate_nn_config(const double* params) {
    /* Simulate neural network training */
    double learning_rate = params[0];
    double dropout = params[1];
    int32_t n_layers = (int32_t)params[2];
    int32_t units = (int32_t)params[3];

    /* Simple synthetic objective */
    double score = 0.9 - fabs(log10(learning_rate) + 3.0) * 0.1;
    score -= dropout * 0.2;
    score += (n_layers - 3) * 0.01;
    score += (units - 128) / 1000.0;

    return score;
}

void example_bohb(void) {
    printf("=== BOHB Example ===\n");

    /* Create hyperparameter space */
    hala_hp_space_t* space = hala_hp_space_create(4);
    hala_hp_space_add_continuous(space, 0, "learning_rate", 1e-5, 1e-1, true);
    hala_hp_space_add_continuous(space, 1, "dropout", 0.0, 0.5, false);
    hala_hp_space_add_integer(space, 2, "n_layers", 2, 6);
    hala_hp_space_add_integer(space, 3, "units", 64, 512);

    /* Configure BOHB */
    hala_bohb_config_t config = {
        .min_budget = 10,
        .max_budget = 100,
        .eta = 3.0,
        .max_iterations = 50,
        .bandwidth_factor = 3.0,
        .n_samples = 64,
        .top_n_percent = 0.15,
        .random_fraction = 33
    };

    hala_bohb_optimizer_t* opt = hala_bohb_create(space, &config);

    /* Run optimization */
    for (int32_t i = 0; i < 20; i++) {
        hala_hp_trial_t trial = hala_bohb_suggest(opt);
        double score = evaluate_nn_config(trial.values);

        hala_bohb_report(opt, trial.trial_id, score, config.max_budget);

        printf("Trial %d: LR=%.6f, Dropout=%.3f, Layers=%d, Units=%d -> Score=%.4f\n",
               i, trial.values[0], trial.values[1],
               (int)trial.values[2], (int)trial.values[3], score);
    }

    hala_hp_trial_t best = hala_bohb_get_best(opt);
    printf("\nBest configuration: Score=%.4f\n", best.score);

    hala_bohb_free(opt);
    hala_hp_space_free(space);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 2: ASHA for Early Stopping
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_asha(void) {
    printf("\n=== ASHA Example ===\n");

    hala_hp_space_t* space = hala_hp_space_create(2);
    hala_hp_space_add_continuous(space, 0, "learning_rate", 1e-4, 1e-1, true);
    hala_hp_space_add_continuous(space, 1, "momentum", 0.5, 0.99, false);

    hala_asha_config_t config = {
        .max_rungs = 4,
        .reduction_factor = 4.0,
        .min_resource = 10,
        .max_resource = 160,
        .grace_period = 10
    };

    hala_asha_optimizer_t* opt = hala_asha_create(space, &config);

    /* Simulate training multiple trials */
    for (int32_t trial = 0; trial < 10; trial++) {
        hala_hp_trial_t t = hala_asha_suggest(opt);

        printf("Trial %d: LR=%.6f, Momentum=%.3f\n",
               trial, t.values[0], t.values[1]);

        /* Simulate progressive training */
        for (int32_t resource = 10; resource <= 160; resource += 10) {
            double score = 0.5 + t.values[0] * 100.0 + t.values[1] * 0.3;
            score += (double)resource / 1000.0;  /* Improves with more resources */

            bool should_stop = hala_asha_should_stop(opt, t.trial_id, score, resource);

            if (should_stop) {
                printf("  Stopped at resource %d (score=%.4f)\n", resource, score);
                break;
            }

            if (resource == 160) {
                printf("  Completed with score=%.4f\n", score);
            }
        }
    }

    hala_asha_free(opt);
    hala_hp_space_free(space);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 3: PBT for Online Hyperparameter Adaptation
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_pbt(void) {
    printf("\n=== PBT Example ===\n");

    hala_hp_space_t* space = hala_hp_space_create(2);
    hala_hp_space_add_continuous(space, 0, "learning_rate", 1e-4, 1e-1, true);
    hala_hp_space_add_continuous(space, 1, "temperature", 0.5, 2.0, false);

    hala_pbt_config_t config = {
        .population_size = 8,
        .exploit_fraction = 0.2,
        .explore_fraction = 0.2,
        .ready_interval = 10,
        .perturbation_factor = 1.2
    };

    hala_pbt_optimizer_t* opt = hala_pbt_create(space, &config);

    /* Simulate parallel training */
    for (int32_t step = 0; step < 50; step++) {
        for (int32_t member = 0; member < config.population_size; member++) {
            double* params = hala_pbt_get_hyperparams(opt, member);

            /* Simulate training step */
            double score = 0.5 + params[0] * 1000.0 + params[1] * 0.1;
            score += (double)step / 100.0;

            hala_pbt_step(opt, member, score);

            if (step % 10 == 0) {
                printf("Step %d, Member %d: LR=%.6f, Temp=%.3f, Score=%.4f\n",
                       step, member, params[0], params[1], score);
            }
        }
    }

    hala_pbt_free(opt);
    hala_hp_space_free(space);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 4: TPE for Bayesian Optimization
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_tpe(void) {
    printf("\n=== TPE Example ===\n");

    hala_hp_space_t* space = hala_hp_space_create(3);
    hala_hp_space_add_continuous(space, 0, "x", -5.0, 5.0, false);
    hala_hp_space_add_continuous(space, 1, "y", -5.0, 5.0, false);
    hala_hp_space_add_integer(space, 2, "z", 1, 10);

    hala_tpe_config_t config = {
        .n_startup_trials = 10,
        .n_ei_candidates = 24,
        .gamma = 0.25,
        .n_kde_samples = 100,
        .prior_weight = 1.0
    };

    hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);

    /* Optimize Rosenbrock-like function */
    for (int32_t i = 0; i < 50; i++) {
        hala_hp_trial_t trial = hala_tpe_suggest(opt);

        double x = trial.values[0];
        double y = trial.values[1];
        int32_t z = (int32_t)trial.values[2];

        /* Rosenbrock function */
        double score = -(100.0 * pow(y - x * x, 2) + pow(1.0 - x, 2)) / 1000.0;
        score -= fabs(z - 5) * 0.01;

        trial.score = score;
        hala_tpe_report(opt, &trial);

        if (i % 10 == 0) {
            printf("Iteration %d: x=%.3f, y=%.3f, z=%d -> Score=%.4f\n",
                   i, x, y, z, score);
        }
    }

    hala_tpe_free(opt);
    hala_hp_space_free(space);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 5: NSGA-II for Multi-Objective Optimization
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_nsga2(void) {
    printf("\n=== NSGA-II Example ===\n");

    hala_hp_space_t* space = hala_hp_space_create(2);
    hala_hp_space_add_continuous(space, 0, "x", 0.0, 1.0, false);
    hala_hp_space_add_continuous(space, 1, "y", 0.0, 1.0, false);

    hala_nsga2_config_t config = {
        .population_size = 50,
        .n_generations = 100,
        .crossover_prob = 0.9,
        .mutation_prob = 0.1,
        .mutation_eta = 20.0,
        .crossover_eta = 20.0
    };

    hala_nsga2_optimizer_t* opt = hala_nsga2_create(space, 2, &config);

    /* Evaluate initial population */
    for (int32_t i = 0; i < config.population_size; i++) {
        double x = opt->population[i].params[0];
        double y = opt->population[i].params[1];

        /* Two conflicting objectives */
        opt->population[i].objectives[0] = x * x + y * y;  /* Minimize distance from origin */
        opt->population[i].objectives[1] = pow(x - 1.0, 2) + pow(y - 1.0, 2);  /* Minimize distance from (1,1) */
    }

    /* Evolve */
    for (int32_t gen = 0; gen < 20; gen++) {
        hala_nsga2_evolve(opt);

        /* Evaluate offspring */
        for (int32_t i = 0; i < config.population_size; i++) {
            double x = opt->offspring[i].params[0];
            double y = opt->offspring[i].params[1];

            opt->offspring[i].objectives[0] = x * x + y * y;
            opt->offspring[i].objectives[1] = pow(x - 1.0, 2) + pow(y - 1.0, 2);
        }

        if (gen % 5 == 0) {
            printf("Generation %d completed\n", gen);
        }
    }

    /* Get Pareto front */
    int32_t n_pareto;
    hala_mo_solution_t* pareto = hala_nsga2_get_pareto_front(opt, &n_pareto);

    printf("\nPareto front (%d solutions):\n", n_pareto);
    for (int32_t i = 0; i < n_pareto && i < 10; i++) {
        printf("  x=%.3f, y=%.3f -> Obj1=%.4f, Obj2=%.4f\n",
               pareto[i].params[0], pareto[i].params[1],
               pareto[i].objectives[0], pareto[i].objectives[1]);
    }

    /* Compute hypervolume */
    double ref_point[2] = {2.0, 2.0};
    double hv = hala_nsga2_hypervolume(pareto, n_pareto, ref_point);
    printf("Hypervolume: %.4f\n", hv);

    hala_nsga2_free(opt);
    hala_hp_space_free(space);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 6: Early Stopping
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_early_stopping(void) {
    printf("\n=== Early Stopping Example ===\n");

    hala_early_stop_config_t config = {
        .type = HALA_STOP_CURVE_FITTING,
        .min_steps = 10,
        .percentile = 0.5,
        .warmup_steps = 5,
        .threshold = 0.7
    };

    hala_early_stop_state_t* state = hala_early_stop_create(&config);

    /* Simulate training with poor performance */
    printf("Simulating poor training run:\n");
    for (int32_t step = 0; step < 50; step++) {
        double score = 0.5 + (double)step / 200.0;  /* Slow improvement */

        bool should_stop = hala_early_stop_should_stop(state, &config, score, step);

        if (step % 5 == 0) {
            printf("  Step %d: Score=%.4f, Stop=%s\n",
                   step, score, should_stop ? "YES" : "NO");
        }

        if (should_stop) {
            printf("  Early stopping triggered at step %d\n", step);
            break;
        }
    }

    hala_early_stop_free(state);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 7: Neural Architecture Search
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_nas(void) {
    printf("\n=== Neural Architecture Search Example ===\n");

    hala_hp_space_t* space = hala_create_nas_space(2, 8, 32, 512);

    hala_tpe_config_t config = {
        .n_startup_trials = 5,
        .n_ei_candidates = 20,
        .gamma = 0.25,
        .n_kde_samples = 50,
        .prior_weight = 1.0
    };

    hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);

    printf("Searching for optimal architecture...\n");
    for (int32_t i = 0; i < 15; i++) {
        hala_hp_trial_t trial = hala_tpe_suggest(opt);

        int32_t n_layers = (int32_t)trial.values[0];
        int32_t units = (int32_t)trial.values[1];
        double dropout = trial.values[2];
        double lr = trial.values[3];
        int32_t activation = trial.categorical_indices[4];

        /* Simulate architecture evaluation */
        double score = 0.8;
        score += (n_layers - 4) * 0.02;
        score += (units - 200) / 5000.0;
        score -= dropout * 0.1;
        score -= fabs(log10(lr) + 3.0) * 0.05;

        trial.score = score;
        hala_tpe_report(opt, &trial);

        printf("Trial %d: Layers=%d, Units=%d, Dropout=%.3f, LR=%.6f -> Score=%.4f\n",
               i, n_layers, units, dropout, lr, score);
    }

    hala_tpe_free(opt);
    hala_hp_space_free(space);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Example 8: Learning Rate Schedule Optimization
 * ═══════════════════════════════════════════════════════════════════════════ */

void example_lr_schedule(void) {
    printf("\n=== Learning Rate Schedule Example ===\n");

    hala_lr_schedule_config_t config = {
        .initial_lr = 0.001,
        .final_lr = 0.00001,
        .warmup_steps = 1000,
        .total_steps = 10000,
        .schedule_type = "cosine"
    };

    printf("Learning rate schedule (cosine):\n");
    for (int32_t step = 0; step <= 10000; step += 1000) {
        double lr = hala_compute_lr(&config, step);
        printf("  Step %5d: LR=%.8f\n", step, lr);
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Main
 * ═══════════════════════════════════════════════════════════════════════════ */

int main(void) {
    printf("HaLa Hyperparameter Optimization Examples\n");
    printf("==========================================\n\n");

    example_bohb();
    example_asha();
    example_pbt();
    example_tpe();
    example_nsga2();
    example_early_stopping();
    example_nas();
    example_lr_schedule();

    printf("\n=== All examples completed ===\n");
    return 0;
}
