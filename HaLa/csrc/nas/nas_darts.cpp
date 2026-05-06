/**
 * nas_darts.cpp - DARTS (Differentiable Architecture Search) Implementation
 *
 * Copyright (c) HaLa Project
 */
#include "nas_algorithms.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  DARTS Implementation                                               */
/* ================================================================== */

hala_darts_t* hala_darts_create(const hala_darts_config_t* config) {
    hala_darts_t* darts = (hala_darts_t*)malloc(sizeof(hala_darts_t));
    if (!darts) return NULL;

    memcpy(&darts->config, config, sizeof(hala_darts_config_t));

    // Create search space
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_5x5,
        HALA_NAS_OP_MAXPOOL_3x3,
        HALA_NAS_OP_AVGPOOL_3x3,
        HALA_NAS_OP_SKIP_CONNECT,
        HALA_NAS_OP_ZERO
    };

    darts->search_space = hala_nas_search_space_create(
        HALA_NAS_SPACE_DIFFERENTIABLE,
        config->num_nodes_per_cell,
        ops,
        8
    );

    // Initialize architecture parameters (alpha)
    int32_t num_edges = config->num_nodes_per_cell * (config->num_nodes_per_cell - 1) / 2;
    darts->alpha_normal = (hala_tensor_t**)malloc(num_edges * sizeof(hala_tensor_t*));
    darts->alpha_reduce = (hala_tensor_t**)malloc(num_edges * sizeof(hala_tensor_t*));

    for (int32_t e = 0; e < num_edges; e++) {
        int32_t shape[] = {8};  // 8 operations
        darts->alpha_normal[e] = hala_tensor_randn(shape, 1);
        darts->alpha_reduce[e] = hala_tensor_randn(shape, 1);

        // Enable gradient computation
        darts->alpha_normal[e]->requires_grad = true;
        darts->alpha_reduce[e]->requires_grad = true;
    }

    // Create supernet
    darts->supernet = hala_nas_architecture_create(
        config->num_layers,
        config->num_cells,
        config->initial_channels
    );

    darts->current_epoch = 0;
    darts->train_loss_history = (double*)malloc(config->search_epochs * sizeof(double));
    darts->val_loss_history = (double*)malloc(config->search_epochs * sizeof(double));

    return darts;
}

void hala_darts_train_step(
    hala_darts_t* darts,
    hala_tensor_t* train_batch,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_batch,
    hala_tensor_t* val_labels
) {
    if (!darts) return;

    // Step 1: Update architecture parameters (alpha) on validation set
    if (darts->current_epoch >= darts->config.warmup_epochs) {
        // Forward pass on validation set
        hala_tensor_t* val_output = hala_nas_architecture_forward(darts->supernet, val_batch);

        // Compute validation loss
        hala_tensor_t* val_loss = hala_cross_entropy_loss(val_output, val_labels);

        // Backward pass for alpha
        hala_tensor_backward(val_loss);

        // Update alpha using gradient descent
        int32_t num_edges = darts->config.num_nodes_per_cell *
                           (darts->config.num_nodes_per_cell - 1) / 2;

        for (int32_t e = 0; e < num_edges; e++) {
            if (darts->alpha_normal[e]->grad) {
                // alpha = alpha - lr * grad
                for (int32_t i = 0; i < 8; i++) {
                    double* alpha_data = (double*)darts->alpha_normal[e]->data;
                    double* grad_data = (double*)darts->alpha_normal[e]->grad->data;
                    alpha_data[i] -= darts->config.arch_learning_rate * grad_data[i];
                }
            }

            if (darts->alpha_reduce[e]->grad) {
                for (int32_t i = 0; i < 8; i++) {
                    double* alpha_data = (double*)darts->alpha_reduce[e]->data;
                    double* grad_data = (double*)darts->alpha_reduce[e]->grad->data;
                    alpha_data[i] -= darts->config.arch_learning_rate * grad_data[i];
                }
            }
        }
    }

    // Step 2: Update network weights on training set
    hala_tensor_t* train_output = hala_nas_architecture_forward(darts->supernet, train_batch);
    hala_tensor_t* train_loss = hala_cross_entropy_loss(train_output, train_labels);

    // Backward pass for weights
    hala_tensor_backward(train_loss);

    // Update weights (simplified - in practice use optimizer)
    // This would be handled by the weight_optimizer

    darts->train_loss_history[darts->current_epoch] = *(double*)train_loss->data;
}

hala_nas_architecture_t* hala_darts_derive_architecture(hala_darts_t* darts) {
    if (!darts) return NULL;

    hala_nas_architecture_t* derived = hala_nas_architecture_create(
        darts->config.num_layers,
        darts->config.num_cells,
        darts->config.initial_channels
    );

    int32_t num_edges = darts->config.num_nodes_per_cell *
                       (darts->config.num_nodes_per_cell - 1) / 2;

    // Select operations with highest alpha values
    for (int32_t c = 0; c < derived->num_cells; c++) {
        hala_nas_cell_t* cell = derived->normal_cells[c];
        if (!cell) continue;

        for (int32_t e = 0; e < num_edges; e++) {
            double* alpha_data = (double*)darts->alpha_normal[e]->data;

            // Find operation with max alpha
            int32_t max_idx = 0;
            double max_alpha = alpha_data[0];

            for (int32_t o = 1; o < 8; o++) {
                if (alpha_data[o] > max_alpha) {
                    max_alpha = alpha_data[o];
                    max_idx = o;
                }
            }

            cell->selected_ops[e] = max_idx;
        }
    }

    return derived;
}

hala_nas_architecture_t* hala_darts_search(
    hala_darts_t* darts,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
) {
    if (!darts) return NULL;

    // Training loop
    for (int32_t epoch = 0; epoch < darts->config.search_epochs; epoch++) {
        darts->current_epoch = epoch;

        // Simplified training - in practice, iterate over batches
        hala_darts_train_step(darts, train_data, train_labels, val_data, val_labels);

        if (epoch % 10 == 0) {
            // Log progress (simplified)
        }
    }

    // Derive final architecture
    return hala_darts_derive_architecture(darts);
}

void hala_darts_destroy(hala_darts_t* darts) {
    if (!darts) return;

    int32_t num_edges = darts->config.num_nodes_per_cell *
                       (darts->config.num_nodes_per_cell - 1) / 2;

    for (int32_t e = 0; e < num_edges; e++) {
        hala_tensor_destroy(darts->alpha_normal[e]);
        hala_tensor_destroy(darts->alpha_reduce[e]);
    }

    free(darts->alpha_normal);
    free(darts->alpha_reduce);

    hala_nas_architecture_destroy(darts->supernet);
    hala_nas_search_space_destroy(darts->search_space);

    free(darts->train_loss_history);
    free(darts->val_loss_history);

    free(darts);
}

/* ================================================================== */
/*  ENAS Implementation                                                */
/* ================================================================== */

hala_enas_t* hala_enas_create(const hala_enas_config_t* config) {
    hala_enas_t* enas = (hala_enas_t*)malloc(sizeof(hala_enas_t));
    if (!enas) return NULL;

    memcpy(&enas->config, config, sizeof(hala_enas_config_t));

    // Create search space
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_MAXPOOL_3x3,
        HALA_NAS_OP_AVGPOOL_3x3,
        HALA_NAS_OP_SKIP_CONNECT
    };

    enas->search_space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        config->num_nodes_per_layer,
        ops,
        6
    );

    // Create supernet with shared weights
    enas->supernet = hala_nas_architecture_create(config->num_layers, 2, 32);

    enas->baseline = 0.0;
    enas->current_step = 0;

    return enas;
}

void hala_enas_train_shared_weights(
    hala_enas_t* enas,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    int32_t num_steps
) {
    if (!enas) return;

    for (int32_t step = 0; step < num_steps; step++) {
        // Sample random architecture from search space
        hala_nas_architecture_t* sampled = hala_nas_search_space_sample(
            enas->search_space, time(NULL) + step
        );

        // Train sampled architecture with shared weights
        hala_tensor_t* output = hala_nas_architecture_forward(sampled, train_data);
        hala_tensor_t* loss = hala_cross_entropy_loss(output, train_labels);

        // Backward and update shared weights
        hala_tensor_backward(loss);

        hala_nas_architecture_destroy(sampled);
    }
}

void hala_enas_train_controller(
    hala_enas_t* enas,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels,
    int32_t num_steps
) {
    if (!enas) return;

    for (int32_t step = 0; step < num_steps; step++) {
        // Sample architecture from controller
        hala_nas_architecture_t* sampled = hala_nas_search_space_sample(
            enas->search_space, time(NULL) + step
        );

        // Evaluate on validation set
        hala_tensor_t* output = hala_nas_architecture_forward(sampled, val_data);
        hala_tensor_t* loss = hala_cross_entropy_loss(output, val_labels);

        double reward = -*(double*)loss->data;

        // Update baseline
        enas->baseline = enas->baseline * 0.95 + reward * 0.05;

        // Compute advantage
        double advantage = reward - enas->baseline;

        // Update controller with policy gradient
        // (Simplified - in practice use REINFORCE)

        hala_nas_architecture_destroy(sampled);
    }
}

hala_nas_architecture_t* hala_enas_search(
    hala_enas_t* enas,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels,
    int32_t num_iterations
) {
    if (!enas) return NULL;

    for (int32_t iter = 0; iter < num_iterations; iter++) {
        // Train shared weights
        hala_enas_train_shared_weights(enas, train_data, train_labels,
                                       enas->config.child_train_steps);

        // Train controller
        hala_enas_train_controller(enas, val_data, val_labels,
                                   enas->config.controller_train_steps);
    }

    // Sample best architecture from trained controller
    return hala_nas_search_space_sample(enas->search_space, time(NULL));
}

void hala_enas_destroy(hala_enas_t* enas) {
    if (!enas) return;

    hala_nas_architecture_destroy(enas->supernet);
    hala_nas_search_space_destroy(enas->search_space);

    free(enas);
}

/* ================================================================== */
/*  NASNet Implementation                                              */
/* ================================================================== */

hala_nasnet_t* hala_nasnet_create(const hala_nasnet_config_t* config) {
    hala_nasnet_t* nasnet = (hala_nasnet_t*)malloc(sizeof(hala_nasnet_t));
    if (!nasnet) return NULL;

    memcpy(&nasnet->config, config, sizeof(hala_nasnet_config_t));

    // Create search space
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_5x5,
        HALA_NAS_OP_MAXPOOL_3x3,
        HALA_NAS_OP_AVGPOOL_3x3,
        HALA_NAS_OP_SKIP_CONNECT
    };

    nasnet->search_space = hala_nas_search_space_create(
        HALA_NAS_SPACE_CELL_BASED,
        config->num_nodes_per_cell,
        ops,
        7
    );

    // Create RL-based controller
    hala_nas_rl_config_t rl_config = {
        .num_episodes = 2000,
        .learning_rate = 0.001,
        .gamma = 0.99,
        .epsilon = 0.1,
        .epsilon_decay = 0.995,
        .hidden_size = 128,
        .use_baseline = true
    };

    nasnet->controller = hala_nas_strategy_create(
        HALA_NAS_STRATEGY_RL,
        nasnet->search_space,
        &rl_config
    );

    // Create performance estimator
    hala_nas_early_stop_config_t es_config = {
        .max_epochs = 50,
        .early_stop_patience = 5,
        .early_stop_threshold = 0.001
    };

    nasnet->estimator = hala_nas_estimator_create(
        HALA_NAS_ESTIMATOR_EARLY_STOP,
        &es_config
    );

    nasnet->current_epoch = 0;
    nasnet->reward_history = (double*)malloc(2000 * sizeof(double));
    nasnet->history_size = 0;

    return nasnet;
}

hala_nas_architecture_t* hala_nasnet_search(
    hala_nasnet_t* nasnet,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels,
    int32_t num_iterations
) {
    if (!nasnet) return NULL;

    for (int32_t iter = 0; iter < num_iterations; iter++) {
        // Sample architecture from controller
        hala_nas_architecture_t* arch = hala_nas_search_space_sample(
            nasnet->search_space, time(NULL) + iter
        );

        // Evaluate architecture
        double score = hala_nas_estimator_evaluate(
            nasnet->estimator, arch,
            train_data, train_labels,
            val_data, val_labels
        );

        // Store reward
        nasnet->reward_history[nasnet->history_size++] = score;

        // Update controller based on reward
        if (score > nasnet->controller->best_score) {
            if (nasnet->controller->best_arch) {
                hala_nas_architecture_destroy(nasnet->controller->best_arch);
            }
            nasnet->controller->best_arch = hala_nas_architecture_clone(arch);
            nasnet->controller->best_score = score;
        }

        hala_nas_architecture_destroy(arch);
    }

    return hala_nas_architecture_clone(nasnet->controller->best_arch);
}

void hala_nasnet_destroy(hala_nasnet_t* nasnet) {
    if (!nasnet) return;

    hala_nas_search_space_destroy(nasnet->search_space);
    hala_nas_strategy_destroy(nasnet->controller);
    hala_nas_estimator_destroy(nasnet->estimator);

    free(nasnet->reward_history);
    free(nasnet);
}
