/**
 * hala_training.c - Training Utilities Implementation
 *
 * Provides high-level training utilities:
 *   - Training loops
 *   - Learning rate schedulers
 *   - Model checkpointing
 *   - Metrics tracking
 *
 * Copyright (c) HaLa Project
 */

#include "hala_training.h"
#include "hala_optimizers.h"
#include "hala_loss_functions.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  Learning Rate Schedulers                                           */
/* ================================================================== */

static void update_optimizer_lr(hala_lr_scheduler_t* scheduler, double new_lr) {
    if (!scheduler) return;

    switch (scheduler->optim_type) {
        case HALA_OPTIM_SGD:
        case HALA_OPTIM_MOMENTUM:
        case HALA_OPTIM_NESTEROV: {
            hala_sgd_optimizer_t* optim = (hala_sgd_optimizer_t*)scheduler->optimizer;
            optim->lr = new_lr;
            for (int32_t i = 0; i < optim->num_groups; i++) {
                optim->param_groups[i].lr = new_lr;
            }
            break;
        }
        case HALA_OPTIM_ADAM:
        case HALA_OPTIM_ADAMW: {
            hala_adam_optimizer_t* optim = (hala_adam_optimizer_t*)scheduler->optimizer;
            optim->lr = new_lr;
            for (int32_t i = 0; i < optim->num_groups; i++) {
                optim->param_groups[i].lr = new_lr;
            }
            break;
        }
        case HALA_OPTIM_RMSPROP: {
            hala_rmsprop_optimizer_t* optim = (hala_rmsprop_optimizer_t*)scheduler->optimizer;
            optim->lr = new_lr;
            for (int32_t i = 0; i < optim->num_groups; i++) {
                optim->param_groups[i].lr = new_lr;
            }
            break;
        }
        case HALA_OPTIM_LAMB: {
            hala_lamb_optimizer_t* optim = (hala_lamb_optimizer_t*)scheduler->optimizer;
            optim->lr = new_lr;
            for (int32_t i = 0; i < optim->num_groups; i++) {
                optim->param_groups[i].lr = new_lr;
            }
            break;
        }
    }

    scheduler->current_lr = new_lr;
}

/* ── Step LR ───────────────────────────────────────────────────── */

hala_lr_scheduler_t* hala_scheduler_step_lr_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    int32_t step_size,
    double gamma
) {
    hala_lr_scheduler_t* scheduler = (hala_lr_scheduler_t*)malloc(sizeof(hala_lr_scheduler_t));
    if (!scheduler) return NULL;

    scheduler->type = HALA_SCHEDULER_STEP;
    scheduler->optimizer = optimizer;
    scheduler->optim_type = optim_type;
    scheduler->last_epoch = 0;

    // Get base learning rate from optimizer
    switch (optim_type) {
        case HALA_OPTIM_SGD:
        case HALA_OPTIM_MOMENTUM:
        case HALA_OPTIM_NESTEROV:
            scheduler->base_lr = ((hala_sgd_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_ADAM:
        case HALA_OPTIM_ADAMW:
            scheduler->base_lr = ((hala_adam_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_RMSPROP:
            scheduler->base_lr = ((hala_rmsprop_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_LAMB:
            scheduler->base_lr = ((hala_lamb_optimizer_t*)optimizer)->lr;
            break;
        default:
            scheduler->base_lr = 0.001;
    }

    scheduler->current_lr = scheduler->base_lr;
    scheduler->params.step.step_size = step_size;
    scheduler->params.step.gamma = gamma;

    return scheduler;
}

/* ── Exponential LR ────────────────────────────────────────────── */

hala_lr_scheduler_t* hala_scheduler_exponential_lr_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    double gamma
) {
    hala_lr_scheduler_t* scheduler = (hala_lr_scheduler_t*)malloc(sizeof(hala_lr_scheduler_t));
    if (!scheduler) return NULL;

    scheduler->type = HALA_SCHEDULER_EXPONENTIAL;
    scheduler->optimizer = optimizer;
    scheduler->optim_type = optim_type;
    scheduler->last_epoch = 0;

    switch (optim_type) {
        case HALA_OPTIM_SGD:
        case HALA_OPTIM_MOMENTUM:
        case HALA_OPTIM_NESTEROV:
            scheduler->base_lr = ((hala_sgd_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_ADAM:
        case HALA_OPTIM_ADAMW:
            scheduler->base_lr = ((hala_adam_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_RMSPROP:
            scheduler->base_lr = ((hala_rmsprop_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_LAMB:
            scheduler->base_lr = ((hala_lamb_optimizer_t*)optimizer)->lr;
            break;
        default:
            scheduler->base_lr = 0.001;
    }

    scheduler->current_lr = scheduler->base_lr;
    scheduler->params.exponential.gamma = gamma;

    return scheduler;
}

/* ── Cosine Annealing ──────────────────────────────────────────── */

hala_lr_scheduler_t* hala_scheduler_cosine_annealing_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    int32_t T_max,
    double eta_min
) {
    hala_lr_scheduler_t* scheduler = (hala_lr_scheduler_t*)malloc(sizeof(hala_lr_scheduler_t));
    if (!scheduler) return NULL;

    scheduler->type = HALA_SCHEDULER_COSINE_ANNEALING;
    scheduler->optimizer = optimizer;
    scheduler->optim_type = optim_type;
    scheduler->last_epoch = 0;

    switch (optim_type) {
        case HALA_OPTIM_SGD:
        case HALA_OPTIM_MOMENTUM:
        case HALA_OPTIM_NESTEROV:
            scheduler->base_lr = ((hala_sgd_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_ADAM:
        case HALA_OPTIM_ADAMW:
            scheduler->base_lr = ((hala_adam_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_RMSPROP:
            scheduler->base_lr = ((hala_rmsprop_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_LAMB:
            scheduler->base_lr = ((hala_lamb_optimizer_t*)optimizer)->lr;
            break;
        default:
            scheduler->base_lr = 0.001;
    }

    scheduler->current_lr = scheduler->base_lr;
    scheduler->params.cosine.T_max = T_max;
    scheduler->params.cosine.eta_min = eta_min;

    return scheduler;
}

/* ── Warmup Cosine ─────────────────────────────────────────────── */

hala_lr_scheduler_t* hala_scheduler_warmup_cosine_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    int32_t warmup_steps,
    int32_t total_steps,
    double min_lr
) {
    hala_lr_scheduler_t* scheduler = (hala_lr_scheduler_t*)malloc(sizeof(hala_lr_scheduler_t));
    if (!scheduler) return NULL;

    scheduler->type = HALA_SCHEDULER_WARMUP_COSINE;
    scheduler->optimizer = optimizer;
    scheduler->optim_type = optim_type;
    scheduler->last_epoch = 0;

    switch (optim_type) {
        case HALA_OPTIM_SGD:
        case HALA_OPTIM_MOMENTUM:
        case HALA_OPTIM_NESTEROV:
            scheduler->base_lr = ((hala_sgd_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_ADAM:
        case HALA_OPTIM_ADAMW:
            scheduler->base_lr = ((hala_adam_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_RMSPROP:
            scheduler->base_lr = ((hala_rmsprop_optimizer_t*)optimizer)->lr;
            break;
        case HALA_OPTIM_LAMB:
            scheduler->base_lr = ((hala_lamb_optimizer_t*)optimizer)->lr;
            break;
        default:
            scheduler->base_lr = 0.001;
    }

    scheduler->current_lr = scheduler->base_lr;
    scheduler->params.warmup_cosine.warmup_steps = warmup_steps;
    scheduler->params.warmup_cosine.total_steps = total_steps;
    scheduler->params.warmup_cosine.min_lr = min_lr;

    return scheduler;
}

/* ── Scheduler Step ────────────────────────────────────────────── */

hala_status_t hala_scheduler_step(hala_lr_scheduler_t* scheduler) {
    if (!scheduler) return HALA_ERROR_INVALID_ARGUMENT;

    scheduler->last_epoch++;
    double new_lr = scheduler->base_lr;

    switch (scheduler->type) {
        case HALA_SCHEDULER_STEP: {
            int32_t num_drops = scheduler->last_epoch / scheduler->params.step.step_size;
            new_lr = scheduler->base_lr * pow(scheduler->params.step.gamma, num_drops);
            break;
        }

        case HALA_SCHEDULER_EXPONENTIAL: {
            new_lr = scheduler->base_lr * pow(scheduler->params.exponential.gamma, scheduler->last_epoch);
            break;
        }

        case HALA_SCHEDULER_COSINE_ANNEALING: {
            double eta_min = scheduler->params.cosine.eta_min;
            int32_t T_max = scheduler->params.cosine.T_max;
            double progress = (double)scheduler->last_epoch / T_max;
            new_lr = eta_min + (scheduler->base_lr - eta_min) * (1.0 + cos(M_PI * progress)) / 2.0;
            break;
        }

        case HALA_SCHEDULER_WARMUP_COSINE: {
            int32_t warmup_steps = scheduler->params.warmup_cosine.warmup_steps;
            int32_t total_steps = scheduler->params.warmup_cosine.total_steps;
            double min_lr = scheduler->params.warmup_cosine.min_lr;

            if (scheduler->last_epoch < warmup_steps) {
                // Linear warmup
                new_lr = scheduler->base_lr * ((double)scheduler->last_epoch / warmup_steps);
            } else {
                // Cosine decay
                double progress = (double)(scheduler->last_epoch - warmup_steps) / (total_steps - warmup_steps);
                new_lr = min_lr + (scheduler->base_lr - min_lr) * (1.0 + cos(M_PI * progress)) / 2.0;
            }
            break;
        }

        default:
            return HALA_ERROR_INVALID_ARGUMENT;
    }

    update_optimizer_lr(scheduler, new_lr);
    return HALA_SUCCESS;
}

double hala_scheduler_get_lr(const hala_lr_scheduler_t* scheduler) {
    return scheduler ? scheduler->current_lr : 0.0;
}

void hala_scheduler_destroy(hala_lr_scheduler_t* scheduler) {
    if (!scheduler) return;

    if (scheduler->type == HALA_SCHEDULER_MULTISTEP && scheduler->params.multistep.milestones) {
        free(scheduler->params.multistep.milestones);
    }

    free(scheduler);
}

/* ================================================================== */
/*  Model Utilities                                                    */
/* ================================================================== */

void hala_model_train(void* model) {
    // Set all layers to training mode
    // This would need to traverse the model structure
    // For now, this is a placeholder
    (void)model;
}

void hala_model_eval(void* model) {
    // Set all layers to evaluation mode
    // This would need to traverse the model structure
    // For now, this is a placeholder
    (void)model;
}

int64_t hala_model_count_parameters(void* model, bool trainable_only) {
    // Count total parameters in model
    // This would need to traverse the model structure
    // For now, this is a placeholder
    (void)model;
    (void)trainable_only;
    return 0;
}
