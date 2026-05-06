/**
 * nas_proxyless.cpp - ProxylessNAS and FBNet Implementation
 *
 * Copyright (c) HaLa Project
 */
#include "nas_algorithms.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  ProxylessNAS Implementation                                        */
/* ================================================================== */

hala_proxylessnas_t* hala_proxylessnas_create(const hala_proxylessnas_config_t* config) {
    hala_proxylessnas_t* proxyless = (hala_proxylessnas_t*)malloc(sizeof(hala_proxylessnas_t));
    if (!proxyless) return NULL;

    memcpy(&proxyless->config, config, sizeof(hala_proxylessnas_config_t));

    // Create search space with mobile-friendly operations
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_CONV_7x7,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_5x5,
        HALA_NAS_OP_INVERTED_RESIDUAL,
        HALA_NAS_OP_SKIP_CONNECT,
        HALA_NAS_OP_ZERO
    };

    proxyless->search_space = hala_nas_search_space_create(
        HALA_NAS_SPACE_DIFFERENTIABLE,
        4,
        ops,
        8
    );

    // Initialize architecture parameters (binary gates)
    proxyless->arch_params = (hala_tensor_t**)malloc(config->num_blocks * sizeof(hala_tensor_t*));

    for (int32_t b = 0; b < config->num_blocks; b++) {
        int32_t shape[] = {8};  // 8 operations
        proxyless->arch_params[b] = hala_tensor_randn(shape, 1);
        proxyless->arch_params[b]->requires_grad = true;
    }

    // Create supernet
    proxyless->supernet = hala_nas_architecture_create(config->num_blocks, 2, config->initial_channels);

    // Initialize latency lookup table
    proxyless->latency_table = (double**)malloc(config->num_blocks * sizeof(double*));
    for (int32_t b = 0; b < config->num_blocks; b++) {
        proxyless->latency_table[b] = (double*)calloc(8, sizeof(double));
    }

    proxyless->current_epoch = 0;
    proxyless->binary_mode = false;

    return proxyless;
}

void hala_proxylessnas_build_latency_table(
    hala_proxylessnas_t* proxyless,
    const int32_t* input_shape,
    int32_t input_ndim
) {
    if (!proxyless) return;

    // Measure latency for each operation in each block
    for (int32_t b = 0; b < proxyless->config.num_blocks; b++) {
        for (int32_t o = 0; o < 8; o++) {
            // Create operation
            hala_nas_operation_t* op = hala_nas_operation_create(
                (hala_nas_op_type_t)o,
                proxyless->config.initial_channels,
                proxyless->config.initial_channels,
                1
            );

            // Measure latency (simplified - in practice, run on actual hardware)
            double latency = 0.0;

            switch (o) {
                case HALA_NAS_OP_CONV_3x3:
                    latency = 1.0;
                    break;
                case HALA_NAS_OP_CONV_5x5:
                    latency = 2.5;
                    break;
                case HALA_NAS_OP_CONV_7x7:
                    latency = 4.5;
                    break;
                case HALA_NAS_OP_DEPTHWISE_CONV_3x3:
                    latency = 0.5;
                    break;
                case HALA_NAS_OP_DEPTHWISE_CONV_5x5:
                    latency = 1.2;
                    break;
                case HALA_NAS_OP_INVERTED_RESIDUAL:
                    latency = 1.5;
                    break;
                case HALA_NAS_OP_SKIP_CONNECT:
                    latency = 0.1;
                    break;
                case HALA_NAS_OP_ZERO:
                    latency = 0.0;
                    break;
                default:
                    latency = 1.0;
                    break;
            }

            proxyless->latency_table[b][o] = latency;

            hala_nas_operation_destroy(op);
        }
    }
}

static double compute_expected_latency(hala_proxylessnas_t* proxyless) {
    double total_latency = 0.0;

    for (int32_t b = 0; b < proxyless->config.num_blocks; b++) {
        double* probs = (double*)malloc(8 * sizeof(double));
        double* arch_data = (double*)proxyless->arch_params[b]->data;

        // Softmax to get probabilities
        double sum = 0.0;
        for (int32_t o = 0; o < 8; o++) {
            probs[o] = exp(arch_data[o]);
            sum += probs[o];
        }
        for (int32_t o = 0; o < 8; o++) {
            probs[o] /= sum;
        }

        // Expected latency
        double block_latency = 0.0;
        for (int32_t o = 0; o < 8; o++) {
            block_latency += probs[o] * proxyless->latency_table[b][o];
        }

        total_latency += block_latency;
        free(probs);
    }

    return total_latency;
}

hala_nas_architecture_t* hala_proxylessnas_search(
    hala_proxylessnas_t* proxyless,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
) {
    if (!proxyless) return NULL;

    // Build latency lookup table
    int32_t input_shape[] = {1, 3, 224, 224};
    hala_proxylessnas_build_latency_table(proxyless, input_shape, 4);

    // Training loop
    for (int32_t epoch = 0; epoch < proxyless->config.search_epochs; epoch++) {
        proxyless->current_epoch = epoch;

        // Phase 1: Train with continuous relaxation
        if (epoch < proxyless->config.warmup_epochs) {
            // Sample one path and train
            hala_tensor_t* output = hala_nas_architecture_forward(proxyless->supernet, train_data);
            hala_tensor_t* loss = hala_cross_entropy_loss(output, train_labels);

            // Add latency regularization
            double expected_latency = compute_expected_latency(proxyless);
            double latency_loss = proxyless->config.latency_weight *
                                 fmax(0.0, expected_latency - proxyless->config.hw_constraints->max_latency_ms);

            // Total loss = CE loss + latency loss
            double total_loss = *(double*)loss->data + latency_loss;

            // Backward and update
            hala_tensor_backward(loss);
        }
        // Phase 2: Train with binary gates
        else {
            proxyless->binary_mode = true;

            // Sample binary gates
            for (int32_t b = 0; b < proxyless->config.num_blocks; b++) {
                double* arch_data = (double*)proxyless->arch_params[b]->data;

                // Find max probability operation
                int32_t max_idx = 0;
                double max_val = arch_data[0];
                for (int32_t o = 1; o < 8; o++) {
                    if (arch_data[o] > max_val) {
                        max_val = arch_data[o];
                        max_idx = o;
                    }
                }

                // Set binary gate
                for (int32_t o = 0; o < 8; o++) {
                    arch_data[o] = (o == max_idx) ? 1.0 : 0.0;
                }
            }
        }
    }

    // Derive final architecture
    hala_nas_architecture_t* derived = hala_nas_architecture_create(
        proxyless->config.num_blocks, 2, proxyless->config.initial_channels
    );

    for (int32_t b = 0; b < proxyless->config.num_blocks; b++) {
        double* arch_data = (double*)proxyless->arch_params[b]->data;

        int32_t max_idx = 0;
        double max_val = arch_data[0];
        for (int32_t o = 1; o < 8; o++) {
            if (arch_data[o] > max_val) {
                max_val = arch_data[o];
                max_idx = o;
            }
        }

        // Set selected operation
        if (derived->normal_cells[0]) {
            derived->normal_cells[0]->selected_ops[b] = max_idx;
        }
    }

    return derived;
}

void hala_proxylessnas_destroy(hala_proxylessnas_t* proxyless) {
    if (!proxyless) return;

    for (int32_t b = 0; b < proxyless->config.num_blocks; b++) {
        hala_tensor_destroy(proxyless->arch_params[b]);
        free(proxyless->latency_table[b]);
    }

    free(proxyless->arch_params);
    free(proxyless->latency_table);

    hala_nas_architecture_destroy(proxyless->supernet);
    hala_nas_search_space_destroy(proxyless->search_space);

    free(proxyless);
}

/* ================================================================== */
/*  FBNet Implementation                                               */
/* ================================================================== */

hala_fbnet_t* hala_fbnet_create(const hala_fbnet_config_t* config) {
    hala_fbnet_t* fbnet = (hala_fbnet_t*)malloc(sizeof(hala_fbnet_t));
    if (!fbnet) return NULL;

    memcpy(&fbnet->config, config, sizeof(hala_fbnet_config_t));

    // Create search space
    hala_nas_op_type_t ops[] = {
        HALA_NAS_OP_CONV_3x3,
        HALA_NAS_OP_CONV_5x5,
        HALA_NAS_OP_DEPTHWISE_CONV_3x3,
        HALA_NAS_OP_DEPTHWISE_CONV_5x5,
        HALA_NAS_OP_INVERTED_RESIDUAL,
        HALA_NAS_OP_SKIP_CONNECT
    };

    fbnet->search_space = hala_nas_search_space_create(
        HALA_NAS_SPACE_DIFFERENTIABLE,
        4,
        ops,
        6
    );

    // Initialize architecture parameters (theta)
    fbnet->theta = (hala_tensor_t**)malloc(config->num_blocks * sizeof(hala_tensor_t*));

    for (int32_t b = 0; b < config->num_blocks; b++) {
        int32_t shape[] = {6};  // 6 operations
        fbnet->theta[b] = hala_tensor_randn(shape, 1);
        fbnet->theta[b]->requires_grad = true;
    }

    // Create supernet
    fbnet->supernet = hala_nas_architecture_create(config->num_blocks, 2, config->initial_channels);

    fbnet->current_epoch = 0;
    fbnet->current_temperature = config->temperature;

    return fbnet;
}

hala_tensor_t* hala_fbnet_gumbel_softmax(
    hala_tensor_t* logits,
    double temperature,
    bool hard
) {
    if (!logits) return NULL;

    int32_t n = logits->shape[0];
    double* logits_data = (double*)logits->data;

    // Sample Gumbel noise
    double* gumbel = (double*)malloc(n * sizeof(double));
    for (int32_t i = 0; i < n; i++) {
        double u = (double)rand() / RAND_MAX;
        gumbel[i] = -log(-log(u + 1e-10) + 1e-10);
    }

    // Add Gumbel noise and apply softmax
    double* y = (double*)malloc(n * sizeof(double));
    double sum = 0.0;

    for (int32_t i = 0; i < n; i++) {
        y[i] = exp((logits_data[i] + gumbel[i]) / temperature);
        sum += y[i];
    }

    for (int32_t i = 0; i < n; i++) {
        y[i] /= sum;
    }

    // Hard mode: one-hot encoding
    if (hard) {
        int32_t max_idx = 0;
        double max_val = y[0];

        for (int32_t i = 1; i < n; i++) {
            if (y[i] > max_val) {
                max_val = y[i];
                max_idx = i;
            }
        }

        for (int32_t i = 0; i < n; i++) {
            y[i] = (i == max_idx) ? 1.0 : 0.0;
        }
    }

    // Create output tensor
    hala_tensor_t* output = hala_tensor_create(logits->shape, logits->ndim);
    memcpy(output->data, y, n * sizeof(double));

    free(gumbel);
    free(y);

    return output;
}

hala_nas_architecture_t* hala_fbnet_search(
    hala_fbnet_t* fbnet,
    hala_tensor_t* train_data,
    hala_tensor_t* train_labels,
    hala_tensor_t* val_data,
    hala_tensor_t* val_labels
) {
    if (!fbnet) return NULL;

    // Training loop
    for (int32_t epoch = 0; epoch < fbnet->config.search_epochs; epoch++) {
        fbnet->current_epoch = epoch;

        // Decay temperature
        fbnet->current_temperature = fbnet->config.temperature *
                                    pow(fbnet->config.temperature_decay, epoch);

        // Sample architecture using Gumbel-Softmax
        for (int32_t b = 0; b < fbnet->config.num_blocks; b++) {
            hala_tensor_t* probs = hala_fbnet_gumbel_softmax(
                fbnet->theta[b],
                fbnet->current_temperature,
                false
            );

            // Use probabilities to weight operations
            // (Simplified - in practice, use mixed operations)

            hala_tensor_destroy(probs);
        }

        // Forward pass
        hala_tensor_t* output = hala_nas_architecture_forward(fbnet->supernet, train_data);
        hala_tensor_t* loss = hala_cross_entropy_loss(output, train_labels);

        // Add latency loss
        double latency = 0.0;  // Compute from latency predictor
        double latency_loss = fbnet->config.latency_weight * latency;

        // Total loss
        double total_loss = *(double*)loss->data + latency_loss;

        // Backward and update
        hala_tensor_backward(loss);
    }

    // Derive final architecture
    hala_nas_architecture_t* derived = hala_nas_architecture_create(
        fbnet->config.num_blocks, 2, fbnet->config.initial_channels
    );

    for (int32_t b = 0; b < fbnet->config.num_blocks; b++) {
        double* theta_data = (double*)fbnet->theta[b]->data;

        int32_t max_idx = 0;
        double max_val = theta_data[0];
        for (int32_t o = 1; o < 6; o++) {
            if (theta_data[o] > max_val) {
                max_val = theta_data[o];
                max_idx = o;
            }
        }

        if (derived->normal_cells[0]) {
            derived->normal_cells[0]->selected_ops[b] = max_idx;
        }
    }

    return derived;
}

void hala_fbnet_destroy(hala_fbnet_t* fbnet) {
    if (!fbnet) return;

    for (int32_t b = 0; b < fbnet->config.num_blocks; b++) {
        hala_tensor_destroy(fbnet->theta[b]);
    }

    free(fbnet->theta);

    hala_nas_architecture_destroy(fbnet->supernet);
    hala_nas_search_space_destroy(fbnet->search_space);

    free(fbnet);
}
