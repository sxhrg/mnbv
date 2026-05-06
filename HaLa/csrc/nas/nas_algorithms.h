/**
 * nas_algorithms.h - State-of-the-Art NAS Algorithms for HaLa
 *
 * Implements major NAS algorithms:
 *   - NASNet: Learning Transferable Architectures
 *   - ENAS: Efficient Neural Architecture Search via Parameter Sharing
 *   - DARTS: Differentiable Architecture Search
 *   - ProxylessNAS: Direct Neural Architecture Search on Target Task and Hardware
 *   - FBNet: Hardware-Aware Efficient ConvNet Design via Differentiable NAS
 *   - Once-for-All: Train One Network and Specialize it for Efficient Deployment
 *   - AutoML-Zero: Evolving Machine Learning Algorithms From Scratch
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_NAS_ALGORITHMS_H
#define HALA_NAS_ALGORITHMS_H

#include "nas_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  NASNet Algorithm                                                   */
/* ================================================================== */

typedef struct {
    int32_t num_cells;
    int32_t num_nodes_per_cell;
    int32_t num_blocks;
    int32_t initial_channels;
    double dropout_rate;
    bool use_auxiliary_head;
    double auxiliary_weight;
} hala_nasnet_config_t;

typedef struct {
    hala_nasnet_config_t config;
    hala_nas_search_space_t* search_space;
    hala_nas_strategy_t* controller;
    hala_nas_estimator_t* estimator;

    // Training state
    int32_t current_epoch;
    double* reward_history;
    int32_t history_size;
} hala_nasnet_t;

HALA_EXPORT hala_nasnet_t* hala_nasnet_create(
    const hala_nasnet_config_t* config
);

HALA_EXPORT hala_nas_architecture_t* hala_nasnet_search(
    hala_nasnet_t* nasnet,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels,
    int32_t num_iterations
);

HALA_EXPORT void hala_nasnet_destroy(hala_nasnet_t* nasnet);

/* ================================================================== */
/*  ENAS Algorithm                                                     */
/* ================================================================== */

typedef struct {
    int32_t num_layers;
    int32_t num_nodes_per_layer;
    int32_t controller_hidden_size;
    double controller_lr;
    double shared_lr;
    int32_t entropy_weight;
    int32_t baseline_decay;
    int32_t child_train_steps;
    int32_t controller_train_steps;
} hala_enas_config_t;

typedef struct {
    hala_enas_config_t config;
    hala_nas_search_space_t* search_space;

    // Controller (RNN-based)
    void* controller_lstm;
    hala_tensor_t* controller_weights;

    // Shared weights (supernet)
    hala_nas_architecture_t* supernet;
    void* shared_parameters;

    // Training state
    double baseline;
    int32_t current_step;
} hala_enas_t;

HALA_EXPORT hala_enas_t* hala_enas_create(
    const hala_enas_config_t* config
);

HALA_EXPORT hala_nas_architecture_t* hala_enas_search(
    hala_enas_t* enas,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels,
    int32_t num_iterations
);

HALA_EXPORT void hala_enas_train_shared_weights(
    hala_enas_t* enas,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    int32_t num_steps
);

HALA_EXPORT void hala_enas_train_controller(
    hala_enas_t* enas,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels,
    int32_t num_steps
);

HALA_EXPORT void hala_enas_destroy(hala_enas_t* enas);

/* ================================================================== */
/*  DARTS Algorithm                                                    */
/* ================================================================== */

typedef struct {
    int32_t num_cells;
    int32_t num_nodes_per_cell;
    int32_t num_layers;
    int32_t initial_channels;
    double arch_learning_rate;
    double weight_learning_rate;
    double arch_weight_decay;
    double weight_weight_decay;
    int32_t warmup_epochs;
    int32_t search_epochs;
    bool use_second_order;
    double grad_clip;
} hala_darts_config_t;

typedef struct {
    hala_darts_config_t config;
    hala_nas_search_space_t* search_space;

    // Architecture parameters (alpha)
    hala_tensor_t** alpha_normal;   // [num_edges][num_ops]
    hala_tensor_t** alpha_reduce;   // [num_edges][num_ops]

    // Network weights
    hala_nas_architecture_t* supernet;

    // Optimizers
    void* arch_optimizer;
    void* weight_optimizer;

    // Training state
    int32_t current_epoch;
    double* train_loss_history;
    double* val_loss_history;
} hala_darts_t;

HALA_EXPORT hala_darts_t* hala_darts_create(
    const hala_darts_config_t* config
);

HALA_EXPORT hala_nas_architecture_t* hala_darts_search(
    hala_darts_t* darts,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
);

HALA_EXPORT void hala_darts_train_step(
    hala_darts_t* darts,
    hala_tensor_t* train_batch,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_batch,
    hala_tensor_t* val_labels
);

HALA_EXPORT hala_nas_architecture_t* hala_darts_derive_architecture(
    hala_darts_t* darts
);

HALA_EXPORT void hala_darts_destroy(hala_darts_t* darts);

/* ================================================================== */
/*  ProxylessNAS Algorithm                                             */
/* ================================================================== */

typedef struct {
    int32_t num_blocks;
    int32_t initial_channels;
    double arch_learning_rate;
    double weight_learning_rate;
    int32_t warmup_epochs;
    int32_t search_epochs;
    double grad_reg_loss_alpha;
    double grad_reg_loss_beta;

    // Hardware constraints
    hala_nas_hardware_constraints_t* hw_constraints;
    double latency_weight;
} hala_proxylessnas_config_t;

typedef struct {
    hala_proxylessnas_config_t config;
    hala_nas_search_space_t* search_space;

    // Architecture parameters (binary gates)
    hala_tensor_t** arch_params;

    // Supernet
    hala_nas_architecture_t* supernet;

    // Latency lookup table
    double** latency_table;

    // Training state
    int32_t current_epoch;
    bool binary_mode;
} hala_proxylessnas_t;

HALA_EXPORT hala_proxylessnas_t* hala_proxylessnas_create(
    const hala_proxylessnas_config_t* config
);

HALA_EXPORT hala_nas_architecture_t* hala_proxylessnas_search(
    hala_proxylessnas_t* proxyless,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
);

HALA_EXPORT void hala_proxylessnas_build_latency_table(
    hala_proxylessnas_t* proxyless,
    const int32_t* input_shape,
    int32_t input_ndim
);

HALA_EXPORT void hala_proxylessnas_destroy(hala_proxylessnas_t* proxyless);

/* ================================================================== */
/*  FBNet Algorithm                                                    */
/* ================================================================== */

typedef struct {
    int32_t num_blocks;
    int32_t initial_channels;
    double arch_learning_rate;
    double weight_learning_rate;
    double temperature;
    double temperature_decay;
    int32_t search_epochs;

    // Hardware constraints
    hala_nas_hardware_constraints_t* hw_constraints;
    double latency_weight;
    double accuracy_weight;
} hala_fbnet_config_t;

typedef struct {
    hala_fbnet_config_t config;
    hala_nas_search_space_t* search_space;

    // Architecture parameters (Gumbel-Softmax)
    hala_tensor_t** theta;

    // Supernet
    hala_nas_architecture_t* supernet;

    // Latency model
    void* latency_predictor;

    // Training state
    int32_t current_epoch;
    double current_temperature;
} hala_fbnet_t;

HALA_EXPORT hala_fbnet_t* hala_fbnet_create(
    const hala_fbnet_config_t* config
);

HALA_EXPORT hala_nas_architecture_t* hala_fbnet_search(
    hala_fbnet_t* fbnet,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
);

HALA_EXPORT hala_tensor_t* hala_fbnet_gumbel_softmax(
    hala_tensor_t* logits,
    double temperature,
    bool hard
);

HALA_EXPORT void hala_fbnet_destroy(hala_fbnet_t* fbnet);

/* ================================================================== */
/*  Once-for-All Algorithm                                             */
/* ================================================================== */

typedef struct {
    int32_t max_depth;
    int32_t max_width;
    int32_t max_kernel_size;
    int32_t max_expand_ratio;
    int32_t num_subnets_per_step;
    int32_t progressive_shrinking_steps;
    double elastic_width_coef;
    double elastic_depth_coef;
    double elastic_kernel_coef;
} hala_ofa_config_t;

typedef struct {
    hala_ofa_config_t config;
    hala_nas_search_space_t* search_space;

    // Elastic supernet
    hala_nas_architecture_t* supernet;

    // Subnet sampling
    int32_t* active_subnet_config;

    // Training state
    int32_t current_stage;  // 0: full network, 1: elastic depth, 2: elastic width, 3: elastic kernel
    int32_t current_epoch;
} hala_ofa_t;

HALA_EXPORT hala_ofa_t* hala_ofa_create(
    const hala_ofa_config_t* config
);

HALA_EXPORT void hala_ofa_train_supernet(
    hala_ofa_t* ofa,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    int32_t num_epochs
);

HALA_EXPORT hala_nas_architecture_t* hala_ofa_search_subnet(
    hala_ofa_t* ofa,
    hala_nas_hardware_constraints_t* constraints,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
);

HALA_EXPORT hala_nas_architecture_t* hala_ofa_sample_subnet(
    hala_ofa_t* ofa,
    const int32_t* subnet_config
);

HALA_EXPORT void hala_ofa_destroy(hala_ofa_t* ofa);

/* ================================================================== */
/*  AutoML-Zero Algorithm                                              */
/* ================================================================== */

typedef enum {
    HALA_AUTOML_OP_ADD = 0,
    HALA_AUTOML_OP_SUB = 1,
    HALA_AUTOML_OP_MUL = 2,
    HALA_AUTOML_OP_DIV = 3,
    HALA_AUTOML_OP_MATMUL = 4,
    HALA_AUTOML_OP_RELU = 5,
    HALA_AUTOML_OP_SIGMOID = 6,
    HALA_AUTOML_OP_TANH = 7,
    HALA_AUTOML_OP_SOFTMAX = 8,
    HALA_AUTOML_OP_CONV = 9,
    HALA_AUTOML_OP_POOL = 10,
    HALA_AUTOML_OP_NORM = 11,
    HALA_AUTOML_OP_COUNT = 12
} hala_automl_op_t;

typedef struct {
    hala_automl_op_t op;
    int32_t input1_idx;
    int32_t input2_idx;
    int32_t output_idx;
    double* params;
    int32_t num_params;
} hala_automl_instruction_t;

typedef struct {
    hala_automl_instruction_t* setup_ops;
    int32_t num_setup_ops;
    hala_automl_instruction_t* predict_ops;
    int32_t num_predict_ops;
    hala_automl_instruction_t* learn_ops;
    int32_t num_learn_ops;
} hala_automl_algorithm_t;

typedef struct {
    int32_t population_size;
    int32_t num_generations;
    int32_t max_ops_per_function;
    double mutation_rate;
    int32_t tournament_size;
    int32_t num_train_examples;
    int32_t num_valid_examples;
} hala_automl_zero_config_t;

typedef struct {
    hala_automl_zero_config_t config;

    // Population
    hala_automl_algorithm_t** population;
    double* fitness_scores;

    // Best algorithm
    hala_automl_algorithm_t* best_algorithm;
    double best_fitness;

    // Training state
    int32_t current_generation;
} hala_automl_zero_t;

HALA_EXPORT hala_automl_zero_t* hala_automl_zero_create(
    const hala_automl_zero_config_t* config
);

HALA_EXPORT hala_automl_algorithm_t* hala_automl_zero_search(
    hala_automl_zero_t* automl,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
);

HALA_EXPORT hala_automl_algorithm_t* hala_automl_algorithm_random(
    int32_t max_ops_per_function
);

HALA_EXPORT void hala_automl_algorithm_mutate(
    hala_automl_algorithm_t* algorithm,
    double mutation_rate
);

HALA_EXPORT double hala_automl_algorithm_evaluate(
    hala_automl_algorithm_t* algorithm,
    hala_tensor_t* data,
    hala_tensor_t* labels
);

HALA_EXPORT void hala_automl_zero_destroy(hala_automl_zero_t* automl);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NAS_ALGORITHMS_H */
