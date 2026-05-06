/**
 * nas_core.h - Neural Architecture Search Core Module for HaLa
 *
 * Comprehensive NAS framework supporting:
 *   - Multiple search spaces (cell-based, macro, hierarchical, differentiable)
 *   - Various search strategies (random, EA, RL, Bayesian, gradient-based)
 *   - State-of-the-art NAS algorithms (NASNet, ENAS, DARTS, ProxylessNAS, etc.)
 *   - Performance estimation techniques (early stopping, weight sharing, predictors)
 *   - Hardware-aware optimization (latency, energy, memory, FLOPs constraints)
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_NAS_CORE_H
#define HALA_NAS_CORE_H

#include "../autograd/hala_autograd.h"
#include "../ml/hala_nn_layers.h"
#include "../ml/hala_optimizers.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Core Data Structures                                               */
/* ================================================================== */

typedef enum {
    HALA_NAS_OP_CONV_3x3 = 0,
    HALA_NAS_OP_CONV_5x5 = 1,
    HALA_NAS_OP_CONV_7x7 = 2,
    HALA_NAS_OP_DEPTHWISE_CONV_3x3 = 3,
    HALA_NAS_OP_DEPTHWISE_CONV_5x5 = 4,
    HALA_NAS_OP_DILATED_CONV_3x3 = 5,
    HALA_NAS_OP_DILATED_CONV_5x5 = 6,
    HALA_NAS_OP_MAXPOOL_3x3 = 7,
    HALA_NAS_OP_AVGPOOL_3x3 = 8,
    HALA_NAS_OP_SKIP_CONNECT = 9,
    HALA_NAS_OP_ZERO = 10,
    HALA_NAS_OP_BOTTLENECK = 11,
    HALA_NAS_OP_INVERTED_RESIDUAL = 12,
    HALA_NAS_OP_SQUEEZE_EXCITE = 13,
    HALA_NAS_OP_ATTENTION = 14,
    HALA_NAS_OP_COUNT = 15
} hala_nas_op_type_t;

typedef struct {
    hala_nas_op_type_t type;
    int32_t in_channels;
    int32_t out_channels;
    int32_t stride;
    int32_t expansion_ratio;  // For inverted residual
    double se_ratio;          // For squeeze-excite
    void* op_impl;            // Actual layer implementation
} hala_nas_operation_t;

typedef struct {
    int32_t num_nodes;
    int32_t num_ops;
    int32_t** edges;          // [num_nodes][num_nodes] adjacency matrix
    hala_nas_operation_t** operations;  // [num_edges][num_ops] operations
    double** alpha;           // [num_edges][num_ops] architecture parameters
    int32_t* selected_ops;    // [num_edges] selected operation indices
} hala_nas_cell_t;

typedef struct {
    int32_t num_cells;
    int32_t num_layers;
    hala_nas_cell_t** normal_cells;
    hala_nas_cell_t** reduction_cells;
    int32_t* channels;        // [num_layers] channels per layer
    int32_t* strides;         // [num_layers] strides per layer
} hala_nas_architecture_t;

/* ================================================================== */
/*  Search Space Definitions                                           */
/* ================================================================== */

typedef enum {
    HALA_NAS_SPACE_CELL_BASED = 0,
    HALA_NAS_SPACE_MACRO = 1,
    HALA_NAS_SPACE_HIERARCHICAL = 2,
    HALA_NAS_SPACE_DIFFERENTIABLE = 3,
    HALA_NAS_SPACE_COMPOUND = 4
} hala_nas_search_space_type_t;

typedef struct {
    hala_nas_search_space_type_t type;
    int32_t num_nodes_per_cell;
    int32_t num_ops;
    hala_nas_op_type_t* available_ops;
    int32_t max_layers;
    int32_t min_channels;
    int32_t max_channels;
    int32_t channel_multiplier;
    bool allow_skip_connections;
    bool allow_zero_ops;
} hala_nas_search_space_t;

HALA_EXPORT hala_nas_search_space_t* hala_nas_search_space_create(
    hala_nas_search_space_type_t type,
    int32_t num_nodes_per_cell,
    const hala_nas_op_type_t* available_ops,
    int32_t num_ops
);

HALA_EXPORT hala_nas_architecture_t* hala_nas_search_space_sample(
    hala_nas_search_space_t* space,
    uint64_t seed
);

HALA_EXPORT void hala_nas_search_space_destroy(hala_nas_search_space_t* space);

/* ================================================================== */
/*  Search Strategy                                                    */
/* ================================================================== */

typedef enum {
    HALA_NAS_STRATEGY_RANDOM = 0,
    HALA_NAS_STRATEGY_EVOLUTION = 1,
    HALA_NAS_STRATEGY_RL = 2,
    HALA_NAS_STRATEGY_BAYESIAN = 3,
    HALA_NAS_STRATEGY_GRADIENT = 4,
    HALA_NAS_STRATEGY_HYBRID = 5
} hala_nas_strategy_type_t;

typedef struct {
    int32_t population_size;
    int32_t num_generations;
    double mutation_rate;
    double crossover_rate;
    int32_t tournament_size;
    bool elitism;
} hala_nas_evolution_config_t;

typedef struct {
    int32_t num_episodes;
    double learning_rate;
    double gamma;           // Discount factor
    double epsilon;         // Exploration rate
    double epsilon_decay;
    int32_t hidden_size;
    bool use_baseline;
} hala_nas_rl_config_t;

typedef struct {
    int32_t num_iterations;
    int32_t num_init_samples;
    const char* acquisition_func;  // "EI", "UCB", "PI"
    double exploration_weight;
    bool use_gp;
} hala_nas_bayesian_config_t;

typedef struct {
    int32_t num_epochs;
    double arch_learning_rate;
    double weight_learning_rate;
    double arch_weight_decay;
    double weight_weight_decay;
    int32_t warmup_epochs;
    bool use_second_order;
} hala_nas_gradient_config_t;

typedef struct {
    hala_nas_strategy_type_t type;
    hala_nas_search_space_t* search_space;
    void* config;  // Points to specific config struct

    // Current search state
    hala_nas_architecture_t** population;
    int32_t population_size;
    double* fitness_scores;
    int32_t current_generation;

    // Best architecture found
    hala_nas_architecture_t* best_arch;
    double best_score;
} hala_nas_strategy_t;

HALA_EXPORT hala_nas_strategy_t* hala_nas_strategy_create(
    hala_nas_strategy_type_t type,
    hala_nas_search_space_t* search_space,
    void* config
);

HALA_EXPORT hala_nas_architecture_t* hala_nas_strategy_search(
    hala_nas_strategy_t* strategy,
    int32_t num_iterations
);

HALA_EXPORT void hala_nas_strategy_destroy(hala_nas_strategy_t* strategy);

/* ================================================================== */
/*  Performance Estimator                                              */
/* ================================================================== */

typedef enum {
    HALA_NAS_ESTIMATOR_FULL_TRAIN = 0,
    HALA_NAS_ESTIMATOR_EARLY_STOP = 1,
    HALA_NAS_ESTIMATOR_WEIGHT_SHARING = 2,
    HALA_NAS_ESTIMATOR_PREDICTOR = 3,
    HALA_NAS_ESTIMATOR_ZERO_COST = 4
} hala_nas_estimator_type_t;

typedef struct {
    int32_t max_epochs;
    int32_t early_stop_patience;
    double early_stop_threshold;
} hala_nas_early_stop_config_t;

typedef struct {
    bool share_weights;
    int32_t supernet_epochs;
    int32_t subnet_epochs;
    double dropout_rate;
} hala_nas_weight_sharing_config_t;

typedef struct {
    const char* predictor_type;  // "MLP", "GCN", "LSTM"
    int32_t hidden_dim;
    int32_t num_layers;
    int32_t num_train_samples;
} hala_nas_predictor_config_t;

typedef struct {
    const char* proxy_metric;  // "grad_norm", "jacob_cov", "snip", "synflow"
    int32_t num_samples;
    bool normalize;
} hala_nas_zero_cost_config_t;

typedef struct {
    hala_nas_estimator_type_t type;
    void* config;

    // Supernet for weight sharing
    hala_nas_architecture_t* supernet;
    void* shared_weights;

    // Predictor model
    void* predictor_model;
    bool predictor_trained;
} hala_nas_estimator_t;

HALA_EXPORT hala_nas_estimator_t* hala_nas_estimator_create(
    hala_nas_estimator_type_t type,
    void* config
);

HALA_EXPORT double hala_nas_estimator_evaluate(
    hala_nas_estimator_t* estimator,
    hala_nas_architecture_t* arch,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
);

HALA_EXPORT void hala_nas_estimator_destroy(hala_nas_estimator_t* estimator);

/* ================================================================== */
/*  Hardware-Aware Optimization                                        */
/* ================================================================== */

typedef struct {
    double max_latency_ms;
    double max_energy_mj;
    size_t max_memory_mb;
    int64_t max_flops;
    const char* target_device;  // "cpu", "gpu", "mobile", "edge"
} hala_nas_hardware_constraints_t;

typedef struct {
    double latency_ms;
    double energy_mj;
    size_t memory_mb;
    int64_t flops;
    int64_t params;
} hala_nas_hardware_metrics_t;

HALA_EXPORT hala_nas_hardware_metrics_t* hala_nas_measure_hardware_metrics(
    hala_nas_architecture_t* arch,
    const int32_t* input_shape,
    int32_t input_ndim,
    const char* device
);

HALA_EXPORT bool hala_nas_check_hardware_constraints(
    hala_nas_hardware_metrics_t* metrics,
    hala_nas_hardware_constraints_t* constraints
);

HALA_EXPORT double hala_nas_compute_multi_objective_score(
    double accuracy,
    hala_nas_hardware_metrics_t* metrics,
    hala_nas_hardware_constraints_t* constraints,
    double accuracy_weight,
    double latency_weight,
    double energy_weight,
    double memory_weight
);

/* ================================================================== */
/*  Architecture Operations                                            */
/* ================================================================== */

HALA_EXPORT hala_nas_operation_t* hala_nas_operation_create(
    hala_nas_op_type_t type,
    int32_t in_channels,
    int32_t out_channels,
    int32_t stride
);

HALA_EXPORT hala_tensor_t* hala_nas_operation_forward(
    hala_nas_operation_t* op,
    hala_tensor_t* input
);

HALA_EXPORT void hala_nas_operation_destroy(hala_nas_operation_t* op);

HALA_EXPORT hala_nas_cell_t* hala_nas_cell_create(
    int32_t num_nodes,
    int32_t num_ops,
    const hala_nas_op_type_t* available_ops
);

HALA_EXPORT hala_tensor_t* hala_nas_cell_forward(
    hala_nas_cell_t* cell,
    hala_tensor_t* input1,
    hala_tensor_t* input2
);

HALA_EXPORT void hala_nas_cell_destroy(hala_nas_cell_t* cell);

HALA_EXPORT hala_nas_architecture_t* hala_nas_architecture_create(
    int32_t num_layers,
    int32_t num_cells,
    int32_t initial_channels
);

HALA_EXPORT hala_tensor_t* hala_nas_architecture_forward(
    hala_nas_architecture_t* arch,
    hala_tensor_t* input
);

HALA_EXPORT hala_nas_architecture_t* hala_nas_architecture_clone(
    hala_nas_architecture_t* arch
);

HALA_EXPORT void hala_nas_architecture_mutate(
    hala_nas_architecture_t* arch,
    double mutation_rate
);

HALA_EXPORT hala_nas_architecture_t* hala_nas_architecture_crossover(
    hala_nas_architecture_t* parent1,
    hala_nas_architecture_t* parent2
);

HALA_EXPORT void hala_nas_architecture_destroy(hala_nas_architecture_t* arch);

/* ================================================================== */
/*  Serialization                                                      */
/* ================================================================== */

HALA_EXPORT int hala_nas_architecture_save(
    hala_nas_architecture_t* arch,
    const char* filepath
);

HALA_EXPORT hala_nas_architecture_t* hala_nas_architecture_load(
    const char* filepath
);

HALA_EXPORT char* hala_nas_architecture_to_json(
    hala_nas_architecture_t* arch
);

HALA_EXPORT hala_nas_architecture_t* hala_nas_architecture_from_json(
    const char* json_str
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NAS_CORE_H */
