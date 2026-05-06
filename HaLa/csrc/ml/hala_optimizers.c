/**
 * hala_optimizers.c - Implementation of Advanced Optimizers
 *
 * Implements modern optimization algorithms:
 *   - SGD with momentum and Nesterov
 *   - Adam / AdamW
 *   - RMSprop
 *   - LAMB
 *   - Learning rate schedulers
 *
 * Copyright (c) HaLa Project
 */

#include "hala_optimizers.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  SGD with Momentum                                                  */
/* ================================================================== */

hala_sgd_optimizer_t* hala_sgd_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double momentum,
    double dampening,
    double weight_decay,
    bool nesterov
) {
    hala_sgd_optimizer_t* optim = (hala_sgd_optimizer_t*)malloc(sizeof(hala_sgd_optimizer_t));
    if (!optim) return NULL;

    optim->lr = lr;
    optim->momentum = momentum;
    optim->dampening = dampening;
    optim->weight_decay = weight_decay;
    optim->nesterov = nesterov;
    optim->step_count = 0;

    // Create single parameter group
    optim->num_groups = 1;
    optim->param_groups = (hala_param_group_t*)malloc(sizeof(hala_param_group_t));
    optim->param_groups[0].params = params;
    optim->param_groups[0].num_params = num_params;
    optim->param_groups[0].lr = lr;
    optim->param_groups[0].weight_decay = weight_decay;

    // Initialize momentum buffers
    optim->num_buffers = num_params;
    optim->momentum_buffers = (hala_array_t**)calloc(num_params, sizeof(hala_array_t*));

    if (momentum > 0.0) {
        for (int32_t i = 0; i < num_params; i++) {
            if (params[i] && params[i]->data) {
                size_t size = 1;
                for (int32_t j = 0; j < params[i]->ndim; j++) {
                    size *= params[i]->shape[j];
                }
                optim->momentum_buffers[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
                memset(optim->momentum_buffers[i]->data, 0, size * sizeof(float));
            }
        }
    }

    return optim;
}

hala_status_t hala_sgd_step(hala_sgd_optimizer_t* optim) {
    if (!optim) return HALA_ERROR_INVALID_ARGUMENT;

    optim->step_count++;

    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_param_group_t* group = &optim->param_groups[g];

        for (int32_t i = 0; i < group->num_params; i++) {
            hala_tensor_t* param = group->params[i];
            if (!param || !param->grad) continue;

            float* param_data = (float*)param->data->data;
            float* grad_data = (float*)param->grad->data->data;

            size_t size = 1;
            for (int32_t j = 0; j < param->ndim; j++) {
                size *= param->shape[j];
            }

            // Apply weight decay
            if (group->weight_decay > 0.0) {
                for (size_t j = 0; j < size; j++) {
                    grad_data[j] += group->weight_decay * param_data[j];
                }
            }

            // Apply momentum
            if (optim->momentum > 0.0 && optim->momentum_buffers[i]) {
                float* buf_data = (float*)optim->momentum_buffers[i]->data;

                for (size_t j = 0; j < size; j++) {
                    buf_data[j] = optim->momentum * buf_data[j] + (1.0 - optim->dampening) * grad_data[j];

                    if (optim->nesterov) {
                        grad_data[j] = grad_data[j] + optim->momentum * buf_data[j];
                    } else {
                        grad_data[j] = buf_data[j];
                    }
                }
            }

            // Update parameters
            for (size_t j = 0; j < size; j++) {
                param_data[j] -= group->lr * grad_data[j];
            }
        }
    }

    return HALA_SUCCESS;
}

void hala_sgd_zero_grad(hala_sgd_optimizer_t* optim) {
    if (!optim) return;

    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_param_group_t* group = &optim->param_groups[g];
        hala_zero_grad(group->params, group->num_params);
    }
}

void hala_sgd_destroy(hala_sgd_optimizer_t* optim) {
    if (!optim) return;

    if (optim->momentum_buffers) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->momentum_buffers[i]) {
                hala_array_destroy(optim->momentum_buffers[i]);
            }
        }
        free(optim->momentum_buffers);
    }

    if (optim->param_groups) free(optim->param_groups);
    free(optim);
}

/* ================================================================== */
/*  Adam / AdamW                                                       */
/* ================================================================== */

hala_adam_optimizer_t* hala_adam_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double beta1,
    double beta2,
    double eps,
    double weight_decay,
    bool amsgrad
) {
    hala_adam_optimizer_t* optim = (hala_adam_optimizer_t*)malloc(sizeof(hala_adam_optimizer_t));
    if (!optim) return NULL;

    optim->lr = lr;
    optim->beta1 = beta1;
    optim->beta2 = beta2;
    optim->eps = eps;
    optim->weight_decay = weight_decay;
    optim->amsgrad = amsgrad;
    optim->decoupled_weight_decay = false;
    optim->step_count = 0;

    // Create parameter group
    optim->num_groups = 1;
    optim->param_groups = (hala_param_group_t*)malloc(sizeof(hala_param_group_t));
    optim->param_groups[0].params = params;
    optim->param_groups[0].num_params = num_params;
    optim->param_groups[0].lr = lr;
    optim->param_groups[0].weight_decay = weight_decay;

    // Initialize moment buffers
    optim->num_buffers = num_params;
    optim->exp_avg = (hala_array_t**)calloc(num_params, sizeof(hala_array_t*));
    optim->exp_avg_sq = (hala_array_t**)calloc(num_params, sizeof(hala_array_t*));
    optim->max_exp_avg_sq = amsgrad ? (hala_array_t**)calloc(num_params, sizeof(hala_array_t*)) : NULL;

    for (int32_t i = 0; i < num_params; i++) {
        if (params[i] && params[i]->data) {
            size_t size = 1;
            for (int32_t j = 0; j < params[i]->ndim; j++) {
                size *= params[i]->shape[j];
            }

            optim->exp_avg[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
            optim->exp_avg_sq[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
            memset(optim->exp_avg[i]->data, 0, size * sizeof(float));
            memset(optim->exp_avg_sq[i]->data, 0, size * sizeof(float));

            if (amsgrad) {
                optim->max_exp_avg_sq[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
                memset(optim->max_exp_avg_sq[i]->data, 0, size * sizeof(float));
            }
        }
    }

    return optim;
}

hala_adam_optimizer_t* hala_adamw_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double beta1,
    double beta2,
    double eps,
    double weight_decay,
    bool amsgrad
) {
    hala_adam_optimizer_t* optim = hala_adam_create(params, num_params, lr, beta1, beta2, eps, weight_decay, amsgrad);
    if (optim) {
        optim->decoupled_weight_decay = true;
    }
    return optim;
}

hala_status_t hala_adam_step(hala_adam_optimizer_t* optim) {
    if (!optim) return HALA_ERROR_INVALID_ARGUMENT;

    optim->step_count++;

    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_param_group_t* group = &optim->param_groups[g];

        for (int32_t i = 0; i < group->num_params; i++) {
            hala_tensor_t* param = group->params[i];
            if (!param || !param->grad) continue;

            float* param_data = (float*)param->data->data;
            float* grad_data = (float*)param->grad->data->data;
            float* exp_avg_data = (float*)optim->exp_avg[i]->data;
            float* exp_avg_sq_data = (float*)optim->exp_avg_sq[i]->data;

            size_t size = 1;
            for (int32_t j = 0; j < param->ndim; j++) {
                size *= param->shape[j];
            }

            // Apply weight decay (L2 regularization for Adam, decoupled for AdamW)
            if (group->weight_decay > 0.0) {
                if (optim->decoupled_weight_decay) {
                    // AdamW: decoupled weight decay
                    for (size_t j = 0; j < size; j++) {
                        param_data[j] -= group->lr * group->weight_decay * param_data[j];
                    }
                } else {
                    // Adam: L2 regularization
                    for (size_t j = 0; j < size; j++) {
                        grad_data[j] += group->weight_decay * param_data[j];
                    }
                }
            }

            // Update biased first moment estimate
            for (size_t j = 0; j < size; j++) {
                exp_avg_data[j] = optim->beta1 * exp_avg_data[j] + (1.0 - optim->beta1) * grad_data[j];
            }

            // Update biased second raw moment estimate
            for (size_t j = 0; j < size; j++) {
                exp_avg_sq_data[j] = optim->beta2 * exp_avg_sq_data[j] + (1.0 - optim->beta2) * grad_data[j] * grad_data[j];
            }

            // Bias correction
            double bias_correction1 = 1.0 - pow(optim->beta1, optim->step_count);
            double bias_correction2 = 1.0 - pow(optim->beta2, optim->step_count);

            double step_size = group->lr * sqrt(bias_correction2) / bias_correction1;

            // Update parameters
            if (optim->amsgrad && optim->max_exp_avg_sq[i]) {
                float* max_exp_avg_sq_data = (float*)optim->max_exp_avg_sq[i]->data;
                for (size_t j = 0; j < size; j++) {
                    max_exp_avg_sq_data[j] = fmaxf(max_exp_avg_sq_data[j], exp_avg_sq_data[j]);
                    param_data[j] -= step_size * exp_avg_data[j] / (sqrtf(max_exp_avg_sq_data[j]) + optim->eps);
                }
            } else {
                for (size_t j = 0; j < size; j++) {
                    param_data[j] -= step_size * exp_avg_data[j] / (sqrtf(exp_avg_sq_data[j]) + optim->eps);
                }
            }
        }
    }

    return HALA_SUCCESS;
}

void hala_adam_zero_grad(hala_adam_optimizer_t* optim) {
    if (!optim) return;

    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_param_group_t* group = &optim->param_groups[g];
        hala_zero_grad(group->params, group->num_params);
    }
}

void hala_adam_destroy(hala_adam_optimizer_t* optim) {
    if (!optim) return;

    if (optim->exp_avg) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->exp_avg[i]) hala_array_destroy(optim->exp_avg[i]);
        }
        free(optim->exp_avg);
    }

    if (optim->exp_avg_sq) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->exp_avg_sq[i]) hala_array_destroy(optim->exp_avg_sq[i]);
        }
        free(optim->exp_avg_sq);
    }

    if (optim->max_exp_avg_sq) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->max_exp_avg_sq[i]) hala_array_destroy(optim->max_exp_avg_sq[i]);
        }
        free(optim->max_exp_avg_sq);
    }

    if (optim->param_groups) free(optim->param_groups);
    free(optim);
}

/* ================================================================== */
/*  RMSprop                                                            */
/* ================================================================== */

hala_rmsprop_optimizer_t* hala_rmsprop_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double alpha,
    double eps,
    double weight_decay,
    double momentum,
    bool centered
) {
    hala_rmsprop_optimizer_t* optim = (hala_rmsprop_optimizer_t*)malloc(sizeof(hala_rmsprop_optimizer_t));
    if (!optim) return NULL;

    optim->lr = lr;
    optim->alpha = alpha;
    optim->eps = eps;
    optim->weight_decay = weight_decay;
    optim->momentum = momentum;
    optim->centered = centered;
    optim->step_count = 0;

    optim->num_groups = 1;
    optim->param_groups = (hala_param_group_t*)malloc(sizeof(hala_param_group_t));
    optim->param_groups[0].params = params;
    optim->param_groups[0].num_params = num_params;
    optim->param_groups[0].lr = lr;
    optim->param_groups[0].weight_decay = weight_decay;

    optim->num_buffers = num_params;
    optim->square_avg = (hala_array_t**)calloc(num_params, sizeof(hala_array_t*));
    optim->momentum_buffer = momentum > 0.0 ? (hala_array_t**)calloc(num_params, sizeof(hala_array_t*)) : NULL;
    optim->grad_avg = centered ? (hala_array_t**)calloc(num_params, sizeof(hala_array_t*)) : NULL;

    for (int32_t i = 0; i < num_params; i++) {
        if (params[i] && params[i]->data) {
            size_t size = 1;
            for (int32_t j = 0; j < params[i]->ndim; j++) {
                size *= params[i]->shape[j];
            }

            optim->square_avg[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
            memset(optim->square_avg[i]->data, 0, size * sizeof(float));

            if (momentum > 0.0) {
                optim->momentum_buffer[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
                memset(optim->momentum_buffer[i]->data, 0, size * sizeof(float));
            }

            if (centered) {
                optim->grad_avg[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
                memset(optim->grad_avg[i]->data, 0, size * sizeof(float));
            }
        }
    }

    return optim;
}

hala_status_t hala_rmsprop_step(hala_rmsprop_optimizer_t* optim) {
    if (!optim) return HALA_ERROR_INVALID_ARGUMENT;

    optim->step_count++;

    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_param_group_t* group = &optim->param_groups[g];

        for (int32_t i = 0; i < group->num_params; i++) {
            hala_tensor_t* param = group->params[i];
            if (!param || !param->grad) continue;

            float* param_data = (float*)param->data->data;
            float* grad_data = (float*)param->grad->data->data;
            float* square_avg_data = (float*)optim->square_avg[i]->data;

            size_t size = 1;
            for (int32_t j = 0; j < param->ndim; j++) {
                size *= param->shape[j];
            }

            if (group->weight_decay > 0.0) {
                for (size_t j = 0; j < size; j++) {
                    grad_data[j] += group->weight_decay * param_data[j];
                }
            }

            for (size_t j = 0; j < size; j++) {
                square_avg_data[j] = optim->alpha * square_avg_data[j] + (1.0 - optim->alpha) * grad_data[j] * grad_data[j];
            }

            float* avg_data = NULL;
            if (optim->centered && optim->grad_avg[i]) {
                avg_data = (float*)optim->grad_avg[i]->data;
                for (size_t j = 0; j < size; j++) {
                    avg_data[j] = optim->alpha * avg_data[j] + (1.0 - optim->alpha) * grad_data[j];
                }
            }

            if (optim->momentum > 0.0 && optim->momentum_buffer[i]) {
                float* buf_data = (float*)optim->momentum_buffer[i]->data;
                for (size_t j = 0; j < size; j++) {
                    float denom = optim->centered ?
                        sqrtf(square_avg_data[j] - avg_data[j] * avg_data[j] + optim->eps) :
                        sqrtf(square_avg_data[j] + optim->eps);
                    buf_data[j] = optim->momentum * buf_data[j] + grad_data[j] / denom;
                    param_data[j] -= group->lr * buf_data[j];
                }
            } else {
                for (size_t j = 0; j < size; j++) {
                    float denom = optim->centered ?
                        sqrtf(square_avg_data[j] - avg_data[j] * avg_data[j] + optim->eps) :
                        sqrtf(square_avg_data[j] + optim->eps);
                    param_data[j] -= group->lr * grad_data[j] / denom;
                }
            }
        }
    }

    return HALA_SUCCESS;
}

void hala_rmsprop_zero_grad(hala_rmsprop_optimizer_t* optim) {
    if (!optim) return;
    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_zero_grad(optim->param_groups[g].params, optim->param_groups[g].num_params);
    }
}

void hala_rmsprop_destroy(hala_rmsprop_optimizer_t* optim) {
    if (!optim) return;

    if (optim->square_avg) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->square_avg[i]) hala_array_destroy(optim->square_avg[i]);
        }
        free(optim->square_avg);
    }

    if (optim->momentum_buffer) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->momentum_buffer[i]) hala_array_destroy(optim->momentum_buffer[i]);
        }
        free(optim->momentum_buffer);
    }

    if (optim->grad_avg) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->grad_avg[i]) hala_array_destroy(optim->grad_avg[i]);
        }
        free(optim->grad_avg);
    }

    if (optim->param_groups) free(optim->param_groups);
    free(optim);
}

/* ================================================================== */
/*  LAMB Optimizer                                                     */
/* ================================================================== */

hala_lamb_optimizer_t* hala_lamb_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double beta1,
    double beta2,
    double eps,
    double weight_decay,
    bool bias_correction
) {
    hala_lamb_optimizer_t* optim = (hala_lamb_optimizer_t*)malloc(sizeof(hala_lamb_optimizer_t));
    if (!optim) return NULL;

    optim->lr = lr;
    optim->beta1 = beta1;
    optim->beta2 = beta2;
    optim->eps = eps;
    optim->weight_decay = weight_decay;
    optim->bias_correction = bias_correction;
    optim->step_count = 0;

    optim->num_groups = 1;
    optim->param_groups = (hala_param_group_t*)malloc(sizeof(hala_param_group_t));
    optim->param_groups[0].params = params;
    optim->param_groups[0].num_params = num_params;
    optim->param_groups[0].lr = lr;
    optim->param_groups[0].weight_decay = weight_decay;

    optim->num_buffers = num_params;
    optim->exp_avg = (hala_array_t**)calloc(num_params, sizeof(hala_array_t*));
    optim->exp_avg_sq = (hala_array_t**)calloc(num_params, sizeof(hala_array_t*));

    for (int32_t i = 0; i < num_params; i++) {
        if (params[i] && params[i]->data) {
            size_t size = 1;
            for (int32_t j = 0; j < params[i]->ndim; j++) {
                size *= params[i]->shape[j];
            }

            optim->exp_avg[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
            optim->exp_avg_sq[i] = hala_array_create(size, HALA_DTYPE_FLOAT32);
            memset(optim->exp_avg[i]->data, 0, size * sizeof(float));
            memset(optim->exp_avg_sq[i]->data, 0, size * sizeof(float));
        }
    }

    return optim;
}

hala_status_t hala_lamb_step(hala_lamb_optimizer_t* optim) {
    if (!optim) return HALA_ERROR_INVALID_ARGUMENT;

    optim->step_count++;

    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_param_group_t* group = &optim->param_groups[g];

        for (int32_t i = 0; i < group->num_params; i++) {
            hala_tensor_t* param = group->params[i];
            if (!param || !param->grad) continue;

            float* param_data = (float*)param->data->data;
            float* grad_data = (float*)param->grad->data->data;
            float* exp_avg_data = (float*)optim->exp_avg[i]->data;
            float* exp_avg_sq_data = (float*)optim->exp_avg_sq[i]->data;

            size_t size = 1;
            for (int32_t j = 0; j < param->ndim; j++) {
                size *= param->shape[j];
            }

            if (group->weight_decay > 0.0) {
                for (size_t j = 0; j < size; j++) {
                    grad_data[j] += group->weight_decay * param_data[j];
                }
            }

            for (size_t j = 0; j < size; j++) {
                exp_avg_data[j] = optim->beta1 * exp_avg_data[j] + (1.0 - optim->beta1) * grad_data[j];
                exp_avg_sq_data[j] = optim->beta2 * exp_avg_sq_data[j] + (1.0 - optim->beta2) * grad_data[j] * grad_data[j];
            }

            double step_size = group->lr;
            if (optim->bias_correction) {
                double bias_correction1 = 1.0 - pow(optim->beta1, optim->step_count);
                double bias_correction2 = 1.0 - pow(optim->beta2, optim->step_count);
                step_size *= sqrt(bias_correction2) / bias_correction1;
            }

            double weight_norm = 0.0;
            double adam_norm = 0.0;

            for (size_t j = 0; j < size; j++) {
                weight_norm += param_data[j] * param_data[j];
                float adam_step = exp_avg_data[j] / (sqrtf(exp_avg_sq_data[j]) + optim->eps);
                adam_norm += adam_step * adam_step;
            }

            weight_norm = sqrt(weight_norm);
            adam_norm = sqrt(adam_norm);

            double trust_ratio = (weight_norm > 0.0 && adam_norm > 0.0) ? weight_norm / adam_norm : 1.0;

            for (size_t j = 0; j < size; j++) {
                float adam_step = exp_avg_data[j] / (sqrtf(exp_avg_sq_data[j]) + optim->eps);
                param_data[j] -= step_size * trust_ratio * adam_step;
            }
        }
    }

    return HALA_SUCCESS;
}

void hala_lamb_zero_grad(hala_lamb_optimizer_t* optim) {
    if (!optim) return;
    for (int32_t g = 0; g < optim->num_groups; g++) {
        hala_zero_grad(optim->param_groups[g].params, optim->param_groups[g].num_params);
    }
}

void hala_lamb_destroy(hala_lamb_optimizer_t* optim) {
    if (!optim) return;

    if (optim->exp_avg) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->exp_avg[i]) hala_array_destroy(optim->exp_avg[i]);
        }
        free(optim->exp_avg);
    }

    if (optim->exp_avg_sq) {
        for (int32_t i = 0; i < optim->num_buffers; i++) {
            if (optim->exp_avg_sq[i]) hala_array_destroy(optim->exp_avg_sq[i]);
        }
        free(optim->exp_avg_sq);
    }

    if (optim->param_groups) free(optim->param_groups);
    free(optim);
}

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

void hala_zero_grad(hala_tensor_t** params, int32_t num_params) {
    for (int32_t i = 0; i < num_params; i++) {
        if (params[i] && params[i]->grad) {
            size_t size = 1;
            for (int32_t j = 0; j < params[i]->grad->ndim; j++) {
                size *= params[i]->grad->shape[j];
            }
            memset(params[i]->grad->data->data, 0, size * sizeof(float));
        }
    }
}

hala_status_t hala_clip_grad_norm(
    hala_tensor_t** params,
    int32_t num_params,
    double max_norm,
    double norm_type,
    double* total_norm_out
) {
    if (!params || num_params <= 0) return HALA_ERROR_INVALID_ARGUMENT;

    double total_norm = 0.0;

    for (int32_t i = 0; i < num_params; i++) {
        if (!params[i] || !params[i]->grad) continue;

        float* grad_data = (float*)params[i]->grad->data->data;
        size_t size = 1;
        for (int32_t j = 0; j < params[i]->grad->ndim; j++) {
            size *= params[i]->grad->shape[j];
        }

        for (size_t j = 0; j < size; j++) {
            if (norm_type == 2.0) {
                total_norm += grad_data[j] * grad_data[j];
            } else {
                total_norm += pow(fabs(grad_data[j]), norm_type);
            }
        }
    }

    total_norm = pow(total_norm, 1.0 / norm_type);
    if (total_norm_out) *total_norm_out = total_norm;

    double clip_coef = max_norm / (total_norm + 1e-6);
    if (clip_coef < 1.0) {
        for (int32_t i = 0; i < num_params; i++) {
            if (!params[i] || !params[i]->grad) continue;

            float* grad_data = (float*)params[i]->grad->data->data;
            size_t size = 1;
            for (int32_t j = 0; j < params[i]->grad->ndim; j++) {
                size *= params[i]->grad->shape[j];
            }

            for (size_t j = 0; j < size; j++) {
                grad_data[j] *= clip_coef;
            }
        }
    }

    return HALA_SUCCESS;
}

hala_status_t hala_clip_grad_value(
    hala_tensor_t** params,
    int32_t num_params,
    double clip_value
) {
    if (!params || num_params <= 0) return HALA_ERROR_INVALID_ARGUMENT;

    for (int32_t i = 0; i < num_params; i++) {
        if (!params[i] || !params[i]->grad) continue;

        float* grad_data = (float*)params[i]->grad->data->data;
        size_t size = 1;
        for (int32_t j = 0; j < params[i]->grad->ndim; j++) {
            size *= params[i]->grad->shape[j];
        }

        for (size_t j = 0; j < size; j++) {
            if (grad_data[j] > clip_value) {
                grad_data[j] = clip_value;
            } else if (grad_data[j] < -clip_value) {
                grad_data[j] = -clip_value;
            }
        }
    }

    return HALA_SUCCESS;
}

