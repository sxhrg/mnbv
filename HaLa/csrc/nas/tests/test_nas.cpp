/**
 * test_nas.cpp - Neural Architecture Search Unit Tests
 *
 * Copyright (c) HaLa Project
 */
#include "../nas_core.h"
#include "../nas_algorithms.h"
#include <stdio.h>
#include <assert.h>
#include <math.h>

#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            printf("FAILED: %s\n", message); \
            return false; \
        } \
    } while(0)

#define TEST_PASS(name) \
    printf("PASSED: %s\n", name); \
    return true

/* ================================================================== */
/*  Search Space Tests                                                 */
/* ================================================================== */

bool test_search_space_creation() {
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_MAXPOOL_3x3
    };

    hala_nas_search_space_t* space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        4,
        ops,
        3
    );

    TEST_ASSERT(space != NULL, "Search space creation failed");
    TEST_ASSERT(space->num_nodes_per_cell == 4, "Incorrect number of nodes");
    TEST_ASSERT(space->num_ops == 3, "Incorrect number of operations");

    hala_nas_search_space_destroy(space);
    TEST_PASS("test_search_space_creation");
}

bool test_search_space_sampling() {
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_SKIP_CONNECT
    };

    hala_nas_search_space_t* space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        5,
        ops,
        3
    );

    hala_nas_architecture_t* arch = hala_nas_search_space_sample(space, 12345);

    TEST_ASSERT(arch != NULL, "Architecture sampling failed");
    TEST_ASSERT(arch->num_layers > 0, "Architecture has no layers");
    TEST_ASSERT(arch->num_cells > 0, "Architecture has no cells");

    hala_nas_architecture_destroy(arch);
    hala_nas_search_space_destroy(space);
    TEST_PASS("test_search_space_sampling");
}

/* ================================================================== */
/*  Operation Tests                                                    */
/* ================================================================== */

bool test_operation_creation() {
    hala_nas_operation_t* op = hala_nas_operation_create(
        HALA_NAS_OP_CONV_3x3,
        32,  // in_channels
        64,  // out_channels
        1    // stride
    );

    TEST_ASSERT(op != NULL, "Operation creation failed");
    TEST_ASSERT(op->type == HALA_NAS_OP_CONV_3x3, "Incorrect operation type");
    TEST_ASSERT(op->in_channels == 32, "Incorrect input channels");
    TEST_ASSERT(op->out_channels == 64, "Incorrect output channels");

    hala_nas_operation_destroy(op);
    TEST_PASS("test_operation_creation");
}

bool test_skip_connection() {
    hala_nas_operation_t* op = hala_nas_operation_create(
        HALA_NAS_OP_SKIP_CONNECT,
        64,
        64,
        1
    );

    TEST_ASSERT(op != NULL, "Skip connection creation failed");
    TEST_ASSERT(op->type == HALA_NAS_OP_SKIP_CONNECT, "Incorrect operation type");

    hala_nas_operation_destroy(op);
    TEST_PASS("test_skip_connection");
}

/* ================================================================== */
/*  Cell Tests                                                         */
/* ================================================================== */

bool test_cell_creation() {
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_MAXPOOL_3x3
    };

    hala_nas_cell_t* cell = hala_nas_cell_create(4, 2, ops);

    TEST_ASSERT(cell != NULL, "Cell creation failed");
    TEST_ASSERT(cell->num_nodes == 4, "Incorrect number of nodes");
    TEST_ASSERT(cell->num_ops == 2, "Incorrect number of operations");

    int32_t expected_edges = 4 * (4 - 1) / 2;
    TEST_ASSERT(cell->selected_ops != NULL, "Selected ops not initialized");

    hala_nas_cell_destroy(cell);
    TEST_PASS("test_cell_creation");
}

/* ================================================================== */
/*  Architecture Tests                                                 */
/* ================================================================== */

bool test_architecture_creation() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(
        12,  // num_layers
        2,   // num_cells
        32   // initial_channels
    );

    TEST_ASSERT(arch != NULL, "Architecture creation failed");
    TEST_ASSERT(arch->num_layers == 12, "Incorrect number of layers");
    TEST_ASSERT(arch->num_cells == 2, "Incorrect number of cells");
    TEST_ASSERT(arch->channels[0] == 32, "Incorrect initial channels");

    hala_nas_architecture_destroy(arch);
    TEST_PASS("test_architecture_creation");
}

bool test_architecture_clone() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(8, 2, 16);
    hala_nas_architecture_t* clone = hala_nas_architecture_clone(arch);

    TEST_ASSERT(clone != NULL, "Architecture cloning failed");
    TEST_ASSERT(clone->num_layers == arch->num_layers, "Cloned layers mismatch");
    TEST_ASSERT(clone->num_cells == arch->num_cells, "Cloned cells mismatch");
    TEST_ASSERT(clone->channels[0] == arch->channels[0], "Cloned channels mismatch");

    hala_nas_architecture_destroy(arch);
    hala_nas_architecture_destroy(clone);
    TEST_PASS("test_architecture_clone");
}

bool test_architecture_mutation() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(10, 2, 24);

    // Mutate with high rate
    hala_nas_architecture_mutate(arch, 0.5);

    TEST_ASSERT(arch != NULL, "Architecture mutation failed");

    hala_nas_architecture_destroy(arch);
    TEST_PASS("test_architecture_mutation");
}

bool test_architecture_crossover() {
    hala_nas_architecture_t* parent1 = hala_nas_architecture_create(10, 2, 32);
    hala_nas_architecture_t* parent2 = hala_nas_architecture_create(10, 2, 32);

    hala_nas_architecture_t* child = hala_nas_architecture_crossover(parent1, parent2);

    TEST_ASSERT(child != NULL, "Architecture crossover failed");
    TEST_ASSERT(child->num_layers == parent1->num_layers, "Child layers mismatch");

    hala_nas_architecture_destroy(parent1);
    hala_nas_architecture_destroy(parent2);
    hala_nas_architecture_destroy(child);
    TEST_PASS("test_architecture_crossover");
}

/* ================================================================== */
/*  Strategy Tests                                                     */
/* ================================================================== */

bool test_random_strategy() {
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_MAXPOOL_3x3
    };

    hala_nas_search_space_t* space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        4,
        ops,
        2
    );

    hala_nas_strategy_t* strategy = hala_nas_strategy_create(
        HALA_NAS_STRATEGY_RANDOM,
        space,
        NULL
    );

    TEST_ASSERT(strategy != NULL, "Random strategy creation failed");
    TEST_ASSERT(strategy->type == HALA_NAS_STRATEGY_RANDOM, "Incorrect strategy type");

    hala_nas_architecture_t* result = hala_nas_strategy_search(strategy, 10);
    TEST_ASSERT(result != NULL, "Random search failed");

    hala_nas_architecture_destroy(result);
    hala_nas_strategy_destroy(strategy);
    hala_nas_search_space_destroy(space);
    TEST_PASS("test_random_strategy");
}

bool test_evolution_strategy() {
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_SKIP_CONNECT
    };

    hala_nas_search_space_t* space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        4,
        ops,
        3
    );

    hala_nas_evolution_config_t config = {
        .population_size = 10,
        .num_generations = 5,
        .mutation_rate = 0.1,
        .crossover_rate = 0.7,
        .tournament_size = 3,
        .elitism = true
    };

    hala_nas_strategy_t* strategy = hala_nas_strategy_create(
        HALA_NAS_STRATEGY_EVOLUTION,
        space,
        &config
    );

    TEST_ASSERT(strategy != NULL, "Evolution strategy creation failed");
    TEST_ASSERT(strategy->population_size == 10, "Incorrect population size");

    hala_nas_architecture_t* result = hala_nas_strategy_search(strategy, 5);
    TEST_ASSERT(result != NULL, "Evolution search failed");

    hala_nas_architecture_destroy(result);
    hala_nas_strategy_destroy(strategy);
    hala_nas_search_space_destroy(space);
    TEST_PASS("test_evolution_strategy");
}

/* ================================================================== */
/*  Performance Estimator Tests                                        */
/* ================================================================== */

bool test_early_stop_estimator() {
    hala_nas_early_stop_config_t config = {
        .max_epochs = 50,
        .early_stop_patience = 5,
        .early_stop_threshold = 0.001
    };

    hala_nas_estimator_t* estimator = hala_nas_estimator_create(
        HALA_NAS_ESTIMATOR_EARLY_STOP,
        &config
    );

    TEST_ASSERT(estimator != NULL, "Early stop estimator creation failed");
    TEST_ASSERT(estimator->type == HALA_NAS_ESTIMATOR_EARLY_STOP, "Incorrect estimator type");

    hala_nas_architecture_t* arch = hala_nas_architecture_create(8, 2, 32);
    double score = hala_nas_estimator_evaluate(estimator, arch, NULL, NULL, NULL, NULL);

    TEST_ASSERT(score >= 0.0 && score <= 1.0, "Invalid score range");

    hala_nas_architecture_destroy(arch);
    hala_nas_estimator_destroy(estimator);
    TEST_PASS("test_early_stop_estimator");
}

bool test_zero_cost_estimator() {
    hala_nas_zero_cost_config_t config = {
        .proxy_metric = "grad_norm",
        .num_samples = 100,
        .normalize = true
    };

    hala_nas_estimator_t* estimator = hala_nas_estimator_create(
        HALA_NAS_ESTIMATOR_ZERO_COST,
        &config
    );

    TEST_ASSERT(estimator != NULL, "Zero-cost estimator creation failed");

    hala_nas_architecture_t* arch = hala_nas_architecture_create(10, 2, 24);
    double score = hala_nas_estimator_evaluate(estimator, arch, NULL, NULL, NULL, NULL);

    TEST_ASSERT(score >= 0.0, "Invalid score");

    hala_nas_architecture_destroy(arch);
    hala_nas_estimator_destroy(estimator);
    TEST_PASS("test_zero_cost_estimator");
}

/* ================================================================== */
/*  Hardware-Aware Tests                                               */
/* ================================================================== */

bool test_hardware_metrics() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(12, 2, 32);

    int32_t input_shape[] = {1, 3, 224, 224};
    hala_nas_hardware_metrics_t* metrics = hala_nas_measure_hardware_metrics(
        arch, input_shape, 4, "cpu"
    );

    TEST_ASSERT(metrics != NULL, "Hardware metrics measurement failed");
    TEST_ASSERT(metrics->flops > 0, "Invalid FLOPs");
    TEST_ASSERT(metrics->params > 0, "Invalid parameters");
    TEST_ASSERT(metrics->latency_ms > 0, "Invalid latency");

    free(metrics);
    hala_nas_architecture_destroy(arch);
    TEST_PASS("test_hardware_metrics");
}

bool test_hardware_constraints() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(8, 2, 16);

    int32_t input_shape[] = {1, 3, 224, 224};
    hala_nas_hardware_metrics_t* metrics = hala_nas_measure_hardware_metrics(
        arch, input_shape, 4, "mobile"
    );

    hala_nas_hardware_constraints_t constraints = {
        .max_latency_ms = 1000.0,
        .max_energy_mj = 1000.0,
        .max_memory_mb = 1000,
        .max_flops = 10000000000,
        .target_device = "mobile"
    };

    bool satisfies = hala_nas_check_hardware_constraints(metrics, &constraints);
    TEST_ASSERT(satisfies == true, "Should satisfy loose constraints");

    free(metrics);
    hala_nas_architecture_destroy(arch);
    TEST_PASS("test_hardware_constraints");
}

bool test_multi_objective_score() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(10, 2, 24);

    int32_t input_shape[] = {1, 3, 224, 224};
    hala_nas_hardware_metrics_t* metrics = hala_nas_measure_hardware_metrics(
        arch, input_shape, 4, "gpu"
    );

    hala_nas_hardware_constraints_t constraints = {
        .max_latency_ms = 100.0,
        .max_energy_mj = 200.0,
        .max_memory_mb = 200,
        .max_flops = 1000000000,
        .target_device = "gpu"
    };

    double accuracy = 0.90;
    double score = hala_nas_compute_multi_objective_score(
        accuracy, metrics, &constraints,
        0.7, 0.1, 0.1, 0.1
    );

    TEST_ASSERT(score > 0.0, "Invalid multi-objective score");

    free(metrics);
    hala_nas_architecture_destroy(arch);
    TEST_PASS("test_multi_objective_score");
}

/* ================================================================== */
/*  Serialization Tests                                                */
/* ================================================================== */

bool test_architecture_save_load() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(10, 2, 32);

    const char* filepath = "test_arch.bin";
    int result = hala_nas_architecture_save(arch, filepath);
    TEST_ASSERT(result == 0, "Architecture save failed");

    hala_nas_architecture_t* loaded = hala_nas_architecture_load(filepath);
    TEST_ASSERT(loaded != NULL, "Architecture load failed");
    TEST_ASSERT(loaded->num_layers == arch->num_layers, "Loaded layers mismatch");
    TEST_ASSERT(loaded->num_cells == arch->num_cells, "Loaded cells mismatch");

    hala_nas_architecture_destroy(arch);
    hala_nas_architecture_destroy(loaded);
    TEST_PASS("test_architecture_save_load");
}

bool test_architecture_json() {
    hala_nas_architecture_t* arch = hala_nas_architecture_create(8, 2, 24);

    char* json = hala_nas_architecture_to_json(arch);
    TEST_ASSERT(json != NULL, "JSON serialization failed");
    TEST_ASSERT(strlen(json) > 0, "Empty JSON string");

    free(json);
    hala_nas_architecture_destroy(arch);
    TEST_PASS("test_architecture_json");
}

/* ================================================================== */
/*  DARTS Tests                                                        */
/* ================================================================== */

bool test_darts_creation() {
    hala_darts_config_t config = {
        .num_cells = 4,
        .num_nodes_per_cell = 4,
        .num_layers = 8,
        .initial_channels = 16,
        .arch_learning_rate = 3e-4,
        .weight_learning_rate = 0.025,
        .arch_weight_decay = 1e-3,
        .weight_weight_decay = 3e-4,
        .warmup_epochs = 5,
        .search_epochs = 10,
        .use_second_order = false,
        .grad_clip = 5.0
    };

    hala_darts_t* darts = hala_darts_create(&config);

    TEST_ASSERT(darts != NULL, "DARTS creation failed");
    TEST_ASSERT(darts->supernet != NULL, "DARTS supernet not created");

    hala_darts_destroy(darts);
    TEST_PASS("test_darts_creation");
}

bool test_darts_derive() {
    hala_darts_config_t config = {
        .num_cells = 2,
        .num_nodes_per_cell = 3,
        .num_layers = 6,
        .initial_channels = 16,
        .arch_learning_rate = 3e-4,
        .weight_learning_rate = 0.025,
        .arch_weight_decay = 1e-3,
        .weight_weight_decay = 3e-4,
        .warmup_epochs = 5,
        .search_epochs = 10,
        .use_second_order = false,
        .grad_clip = 5.0
    };

    hala_darts_t* darts = hala_darts_create(&config);
    hala_nas_architecture_t* derived = hala_darts_derive_architecture(darts);

    TEST_ASSERT(derived != NULL, "DARTS architecture derivation failed");
    TEST_ASSERT(derived->num_layers == config.num_layers, "Derived layers mismatch");

    hala_nas_architecture_destroy(derived);
    hala_darts_destroy(darts);
    TEST_PASS("test_darts_derive");
}

/* ================================================================== */
/*  Main Test Runner                                                   */
/* ================================================================== */

int main() {
    printf("Running HaLa NAS Unit Tests\n");
    printf("============================\n\n");

    int passed = 0;
    int total = 0;

    // Search space tests
    total++; if (test_search_space_creation()) passed++;
    total++; if (test_search_space_sampling()) passed++;

    // Operation tests
    total++; if (test_operation_creation()) passed++;
    total++; if (test_skip_connection()) passed++;

    // Cell tests
    total++; if (test_cell_creation()) passed++;

    // Architecture tests
    total++; if (test_architecture_creation()) passed++;
    total++; if (test_architecture_clone()) passed++;
    total++; if (test_architecture_mutation()) passed++;
    total++; if (test_architecture_crossover()) passed++;

    // Strategy tests
    total++; if (test_random_strategy()) passed++;
    total++; if (test_evolution_strategy()) passed++;

    // Estimator tests
    total++; if (test_early_stop_estimator()) passed++;
    total++; if (test_zero_cost_estimator()) passed++;

    // Hardware-aware tests
    total++; if (test_hardware_metrics()) passed++;
    total++; if (test_hardware_constraints()) passed++;
    total++; if (test_multi_objective_score()) passed++;

    // Serialization tests
    total++; if (test_architecture_save_load()) passed++;
    total++; if (test_architecture_json()) passed++;

    // DARTS tests
    total++; if (test_darts_creation()) passed++;
    total++; if (test_darts_derive()) passed++;

    printf("\n============================\n");
    printf("Test Results: %d/%d passed\n", passed, total);

    return (passed == total) ? 0 : 1;
}
