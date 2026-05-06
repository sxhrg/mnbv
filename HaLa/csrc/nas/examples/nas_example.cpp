/**
 * nas_example.cpp - Neural Architecture Search Usage Examples
 *
 * Demonstrates how to use the NAS module for various tasks
 *
 * Copyright (c) HaLa Project
 */
#include "../nas_core.h"
#include "../nas_algorithms.h"
#include <stdio.h>
#include <stdlib.h>

/* ================================================================== */
/*  Example 1: Basic Random Search                                    */
/* ================================================================== */

void example_random_search() {
    printf("=== Example 1: Random Search ===\n");

    // Define available operations
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_MAXPOOL_3x3,
        HALA_NAS_OP_SKIP_CONNECT
    };

    // Create search space
    hala_nas_search_space_t* space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        5,  // 5 nodes per cell
        ops,
        5   // 5 operations
    );

    // Create random search strategy
    hala_nas_strategy_t* strategy = hala_nas_strategy_create(
        HALA_NAS_STRATEGY_RANDOM,
        space,
        NULL
    );

    // Search for architectures
    printf("Searching for architectures...\n");
    hala_nas_architecture_t* best_arch = hala_nas_strategy_search(strategy, 100);

    printf("Best architecture found:\n");
    printf("  Layers: %d\n", best_arch->num_layers);
    printf("  Cells: %d\n", best_arch->num_cells);

    // Save architecture
    hala_nas_architecture_save(best_arch, "best_random_arch.bin");
    printf("Architecture saved to best_random_arch.bin\n");

    // Cleanup
    hala_nas_architecture_destroy(best_arch);
    hala_nas_strategy_destroy(strategy);
    hala_nas_search_space_destroy(space);

    printf("\n");
}

/* ================================================================== */
/*  Example 2: Evolutionary Search                                    */
/* ================================================================== */

void example_evolutionary_search() {
    printf("=== Example 2: Evolutionary Search ===\n");

    // Define operations
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_5x5,
        HALA_NAS_OP_MAXPOOL_3x3,
        HALA_NAS_OP_AVGPOOL_3x3,
        HALA_NAS_OP_SKIP_CONNECT
    };

    // Create search space
    hala_nas_search_space_t* space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        6,
        ops,
        7
    );

    // Configure evolutionary algorithm
    hala_nas_evolution_config_t ea_config = {
        .population_size = 50,
        .num_generations = 20,
        .mutation_rate = 0.1,
        .crossover_rate = 0.7,
        .tournament_size = 3,
        .elitism = true
    };

    // Create evolutionary strategy
    hala_nas_strategy_t* strategy = hala_nas_strategy_create(
        HALA_NAS_STRATEGY_EVOLUTION,
        space,
        &ea_config
    );

    // Search
    printf("Running evolutionary search...\n");
    hala_nas_architecture_t* best_arch = hala_nas_strategy_search(strategy, 20);

    printf("Best architecture found:\n");
    printf("  Layers: %d\n", best_arch->num_layers);
    printf("  Initial channels: %d\n", best_arch->channels[0]);

    // Cleanup
    hala_nas_architecture_destroy(best_arch);
    hala_nas_strategy_destroy(strategy);
    hala_nas_search_space_destroy(space);

    printf("\n");
}

/* ================================================================== */
/*  Example 3: DARTS (Differentiable Architecture Search)             */
/* ================================================================== */

void example_darts() {
    printf("=== Example 3: DARTS ===\n");

    // Configure DARTS
    hala_darts_config_t config = {
        .num_cells = 8,
        .num_nodes_per_cell = 4,
        .num_layers = 20,
        .initial_channels = 16,
        .arch_learning_rate = 3e-4,
        .weight_learning_rate = 0.025,
        .arch_weight_decay = 1e-3,
        .weight_weight_decay = 3e-4,
        .warmup_epochs = 15,
        .search_epochs = 50,
        .use_second_order = false,
        .grad_clip = 5.0
    };

    // Create DARTS instance
    hala_darts_t* darts = hala_darts_create(&config);

    printf("DARTS initialized with:\n");
    printf("  Cells: %d\n", config.num_cells);
    printf("  Nodes per cell: %d\n", config.num_nodes_per_cell);
    printf("  Search epochs: %d\n", config.search_epochs);

    // In practice, you would load actual data here
    // For demonstration, we'll skip the actual search
    printf("Note: Actual training requires dataset\n");

    // Derive architecture from current alpha values
    hala_nas_architecture_t* derived = hala_darts_derive_architecture(darts);

    printf("Derived architecture:\n");
    printf("  Layers: %d\n", derived->num_layers);

    // Save architecture
    char* json = hala_nas_architecture_to_json(derived);
    printf("Architecture JSON: %s\n", json);
    free(json);

    // Cleanup
    hala_nas_architecture_destroy(derived);
    hala_darts_destroy(darts);

    printf("\n");
}

/* ================================================================== */
/*  Example 4: Hardware-Aware NAS (ProxylessNAS)                      */
/* ================================================================== */

void example_hardware_aware_nas() {
    printf("=== Example 4: Hardware-Aware NAS ===\n");

    // Define hardware constraints
    hala_nas_hardware_constraints_t constraints = {
        .max_latency_ms = 50.0,      // 50ms latency
        .max_energy_mj = 100.0,      // 100mJ energy
        .max_memory_mb = 100,        // 100MB memory
        .max_flops = 600000000,      // 600M FLOPs
        .target_device = "mobile"
    };

    // Configure ProxylessNAS
    hala_proxylessnas_config_t config = {
        .num_blocks = 20,
        .initial_channels = 32,
        .arch_learning_rate = 1e-3,
        .weight_learning_rate = 0.025,
        .warmup_epochs = 10,
        .search_epochs = 30,
        .grad_reg_loss_alpha = 0.2,
        .grad_reg_loss_beta = 0.3,
        .hw_constraints = &constraints,
        .latency_weight = 0.1
    };

    // Create ProxylessNAS instance
    hala_proxylessnas_t* proxyless = hala_proxylessnas_create(&config);

    printf("ProxylessNAS configured with constraints:\n");
    printf("  Max latency: %.1f ms\n", constraints.max_latency_ms);
    printf("  Max energy: %.1f mJ\n", constraints.max_energy_mj);
    printf("  Max memory: %zu MB\n", constraints.max_memory_mb);
    printf("  Target device: %s\n", constraints.target_device);

    // Build latency lookup table
    int32_t input_shape[] = {1, 3, 224, 224};
    hala_proxylessnas_build_latency_table(proxyless, input_shape, 4);
    printf("Latency lookup table built\n");

    // In practice, search would be performed here
    printf("Note: Actual search requires dataset\n");

    // Cleanup
    hala_proxylessnas_destroy(proxyless);

    printf("\n");
}

/* ================================================================== */
/*  Example 5: Once-for-All Network                                   */
/* ================================================================== */

void example_once_for_all() {
    printf("=== Example 5: Once-for-All Network ===\n");

    // Configure OFA
    hala_ofa_config_t config = {
        .max_depth = 20,
        .max_width = 256,
        .max_kernel_size = 7,
        .max_expand_ratio = 6,
        .num_subnets_per_step = 4,
        .progressive_shrinking_steps = 4,
        .elastic_width_coef = 1.0,
        .elastic_depth_coef = 1.0,
        .elastic_kernel_coef = 1.0
    };

    // Create OFA instance
    hala_ofa_t* ofa = hala_ofa_create(&config);

    printf("Once-for-All network created:\n");
    printf("  Max depth: %d\n", config.max_depth);
    printf("  Max width: %d\n", config.max_width);
    printf("  Progressive shrinking steps: %d\n", config.progressive_shrinking_steps);

    // Define hardware constraints for subnet search
    hala_nas_hardware_constraints_t constraints = {
        .max_latency_ms = 30.0,
        .max_energy_mj = 80.0,
        .max_memory_mb = 80,
        .max_flops = 400000000,
        .target_device = "mobile"
    };

    printf("\nSearching for subnet under constraints:\n");
    printf("  Max latency: %.1f ms\n", constraints.max_latency_ms);
    printf("  Max FLOPs: %ld M\n", constraints.max_flops / 1000000);

    // In practice, search would be performed here
    printf("Note: Actual search requires trained supernet\n");

    // Cleanup
    hala_ofa_destroy(ofa);

    printf("\n");
}

/* ================================================================== */
/*  Example 6: Performance Estimation                                 */
/* ================================================================== */

void example_performance_estimation() {
    printf("=== Example 6: Performance Estimation ===\n");

    // Create a sample architecture
    hala_nas_architecture_t* arch = hala_nas_architecture_create(12, 2, 32);

    printf("Sample architecture created:\n");
    printf("  Layers: %d\n", arch->num_layers);
    printf("  Initial channels: %d\n", arch->channels[0]);

    // Test different estimators
    printf("\nTesting different performance estimators:\n");

    // 1. Early stopping
    hala_nas_early_stop_config_t es_config = {
        .max_epochs = 50,
        .early_stop_patience = 5,
        .early_stop_threshold = 0.001
    };

    hala_nas_estimator_t* es_estimator = hala_nas_estimator_create(
        HALA_NAS_ESTIMATOR_EARLY_STOP,
        &es_config
    );

    double es_score = hala_nas_estimator_evaluate(es_estimator, arch, NULL, NULL, NULL, NULL);
    printf("  Early stopping score: %.4f\n", es_score);

    // 2. Weight sharing
    hala_nas_weight_sharing_config_t ws_config = {
        .share_weights = true,
        .supernet_epochs = 100,
        .subnet_epochs = 10,
        .dropout_rate = 0.2
    };

    hala_nas_estimator_t* ws_estimator = hala_nas_estimator_create(
        HALA_NAS_ESTIMATOR_WEIGHT_SHARING,
        &ws_config
    );

    double ws_score = hala_nas_estimator_evaluate(ws_estimator, arch, NULL, NULL, NULL, NULL);
    printf("  Weight sharing score: %.4f\n", ws_score);

    // 3. Zero-cost proxy
    hala_nas_zero_cost_config_t zc_config = {
        .proxy_metric = "grad_norm",
        .num_samples = 100,
        .normalize = true
    };

    hala_nas_estimator_t* zc_estimator = hala_nas_estimator_create(
        HALA_NAS_ESTIMATOR_ZERO_COST,
        &zc_config
    );

    double zc_score = hala_nas_estimator_evaluate(zc_estimator, arch, NULL, NULL, NULL, NULL);
    printf("  Zero-cost proxy score: %.4f\n", zc_score);

    // Cleanup
    hala_nas_estimator_destroy(es_estimator);
    hala_nas_estimator_destroy(ws_estimator);
    hala_nas_estimator_destroy(zc_estimator);
    hala_nas_architecture_destroy(arch);

    printf("\n");
}

/* ================================================================== */
/*  Example 7: Hardware Metrics Measurement                           */
/* ================================================================== */

void example_hardware_metrics() {
    printf("=== Example 7: Hardware Metrics Measurement ===\n");

    // Create architecture
    hala_nas_architecture_t* arch = hala_nas_architecture_create(16, 2, 48);

    printf("Architecture created:\n");
    printf("  Layers: %d\n", arch->num_layers);
    printf("  Initial channels: %d\n", arch->channels[0]);

    // Measure hardware metrics
    int32_t input_shape[] = {1, 3, 224, 224};
    hala_nas_hardware_metrics_t* metrics = hala_nas_measure_hardware_metrics(
        arch, input_shape, 4, "gpu"
    );

    printf("\nHardware metrics:\n");
    printf("  FLOPs: %ld M\n", metrics->flops / 1000000);
    printf("  Parameters: %ld M\n", metrics->params / 1000000);
    printf("  Latency: %.2f ms\n", metrics->latency_ms);
    printf("  Energy: %.2f mJ\n", metrics->energy_mj);
    printf("  Memory: %zu MB\n", metrics->memory_mb);

    // Check against constraints
    hala_nas_hardware_constraints_t constraints = {
        .max_latency_ms = 100.0,
        .max_energy_mj = 200.0,
        .max_memory_mb = 200,
        .max_flops = 1000000000,
        .target_device = "gpu"
    };

    bool satisfies = hala_nas_check_hardware_constraints(metrics, &constraints);
    printf("\nSatisfies constraints: %s\n", satisfies ? "Yes" : "No");

    // Compute multi-objective score
    double accuracy = 0.92;
    double score = hala_nas_compute_multi_objective_score(
        accuracy, metrics, &constraints,
        0.7,  // accuracy weight
        0.1,  // latency weight
        0.1,  // energy weight
        0.1   // memory weight
    );

    printf("Multi-objective score: %.4f\n", score);

    // Cleanup
    free(metrics);
    hala_nas_architecture_destroy(arch);

    printf("\n");
}

/* ================================================================== */
/*  Main Function                                                      */
/* ================================================================== */

int main() {
    printf("HaLa Neural Architecture Search Examples\n");
    printf("=========================================\n\n");

    // Run examples
    example_random_search();
    example_evolutionary_search();
    example_darts();
    example_hardware_aware_nas();
    example_once_for_all();
    example_performance_estimation();
    example_hardware_metrics();

    printf("All examples completed successfully!\n");

    return 0;
}
