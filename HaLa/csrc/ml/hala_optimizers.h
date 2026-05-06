/**
 * hala_optimizers.h - Advanced Optimizers for HaLa
 *
 * Implements modern optimization algorithms:
 *   - SGD with momentum and Nesterov
 *   - Adam / AdamW
 *   - RMSprop
 *   - LAMB (Layer-wise Adaptive Moments)
 *   - Learning rate schedulers
 *
 * All optimizers support:
 *   - Weight decay / L2 regularization
 *   - Gradient clipping
 *   - Mixed precision training
 *   - Parameter groups with different learning rates
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_OPTIMIZERS_H
#define HALA_OPTIMIZERS_H

#include "../autograd/hala_autograd.h"
#include "../include/hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Optimizer Base Types                                               */
/* ================================================================== */

typedef enum {
    HALA_OPTIM_SGD = 0,
    HALA_OPTIM_MOMENTUM,
    HALA_OPTIM_NESTEROV,
    HALA_OPTIM_ADAM,
    HALA_OPTIM_ADAMW,
    HALA_OPTIM_RMSPROP,
    HALA_OPTIM_LAMB
} hala_optim_type_t;

/* Parameter group for different learning rates */
typedef struct {
    hala_tensor_t** params;
    int32_t num_params;
    double lr;
    double weight_decay;
} hala_param_group_t;

/* ================================================================== */
/*  SGD with Momentum                                                  */
/* ================================================================== */

typedef struct {
    hala_param_group_t* param_groups;
    int32_t num_groups;

    double lr;
    double momentum;
    double dampening;
    double weight_decay;
    bool nesterov;

    /* Momentum buffers: one per parameter */
    hala_array_t** momentum_buffers;
    int32_t num_buffers;

    int64_t step_count;
} hala_sgd_optimizer_t;

HALA_EXPORT hala_sgd_optimizer_t* hala_sgd_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double momentum,
    double dampening,
    double weight_decay,
    bool nesterov
);

HALA_EXPORT hala_status_t hala_sgd_step(hala_sgd_optimizer_t* optim);
HALA_EXPORT void hala_sgd_zero_grad(hala_sgd_optimizer_t* optim);
HALA_EXPORT void hala_sgd_destroy(hala_sgd_optimizer_t* optim);

/* ================================================================== */
/*  Adam / AdamW                                                       */
/* ================================================================== */

typedef struct {
    hala_param_group_t* param_groups;
    int32_t num_groups;

    double lr;
    double beta1;
    double beta2;
    double eps;
    double weight_decay;
    bool amsgrad;
    bool decoupled_weight_decay;  /* true for AdamW */

    /* First moment estimates (momentum) */
    hala_array_t** exp_avg;
    /* Second moment estimates (variance) */
    hala_array_t** exp_avg_sq;
    /* Max of second moment (for AMSGrad) */
    hala_array_t** max_exp_avg_sq;

    int32_t num_buffers;
    int64_t step_count;
} hala_adam_optimizer_t;

HALA_EXPORT hala_adam_optimizer_t* hala_adam_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double beta1,
    double beta2,
    double eps,
    double weight_decay,
    bool amsgrad
);

HALA_EXPORT hala_adam_optimizer_t* hala_adamw_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double beta1,
    double beta2,
    double eps,
    double weight_decay,
    bool amsgrad
);

HALA_EXPORT hala_status_t hala_adam_step(hala_adam_optimizer_t* optim);
HALA_EXPORT void hala_adam_zero_grad(hala_adam_optimizer_t* optim);
HALA_EXPORT void hala_adam_destroy(hala_adam_optimizer_t* optim);

/* ================================================================== */
/*  RMSprop                                                            */
/* ================================================================== */

typedef struct {
    hala_param_group_t* param_groups;
    int32_t num_groups;

    double lr;
    double alpha;           /* smoothing constant */
    double eps;
    double weight_decay;
    double momentum;
    bool centered;

    /* Square average */
    hala_array_t** square_avg;
    /* Momentum buffer */
    hala_array_t** momentum_buffer;
    /* Gradient average (for centered variant) */
    hala_array_t** grad_avg;

    int32_t num_buffers;
    int64_t step_count;
} hala_rmsprop_optimizer_t;

HALA_EXPORT hala_rmsprop_optimizer_t* hala_rmsprop_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double alpha,
    double eps,
    double weight_decay,
    double momentum,
    bool centered
);

HALA_EXPORT hala_status_t hala_rmsprop_step(hala_rmsprop_optimizer_t* optim);
HALA_EXPORT void hala_rmsprop_zero_grad(hala_rmsprop_optimizer_t* optim);
HALA_EXPORT void hala_rmsprop_destroy(hala_rmsprop_optimizer_t* optim);

/* ================================================================== */
/*  LAMB (Layer-wise Adaptive Moments)                                 */
/* ================================================================== */

typedef struct {
    hala_param_group_t* param_groups;
    int32_t num_groups;

    double lr;
    double beta1;
    double beta2;
    double eps;
    double weight_decay;
    bool bias_correction;

    /* First moment estimates */
    hala_array_t** exp_avg;
    /* Second moment estimates */
    hala_array_t** exp_avg_sq;

    int32_t num_buffers;
    int64_t step_count;
} hala_lamb_optimizer_t;

HALA_EXPORT hala_lamb_optimizer_t* hala_lamb_create(
    hala_tensor_t** params,
    int32_t num_params,
    double lr,
    double beta1,
    double beta2,
    double eps,
    double weight_decay,
    bool bias_correction
);

HALA_EXPORT hala_status_t hala_lamb_step(hala_lamb_optimizer_t* optim);
HALA_EXPORT void hala_lamb_zero_grad(hala_lamb_optimizer_t* optim);
HALA_EXPORT void hala_lamb_destroy(hala_lamb_optimizer_t* optim);

/* ================================================================== */
/*  Learning Rate Schedulers                                           */
/* ================================================================== */

typedef enum {
    HALA_SCHEDULER_STEP = 0,
    HALA_SCHEDULER_MULTISTEP,
    HALA_SCHEDULER_EXPONENTIAL,
    HALA_SCHEDULER_COSINE_ANNEALING,
    HALA_SCHEDULER_REDUCE_ON_PLATEAU,
    HALA_SCHEDULER_CYCLIC,
    HALA_SCHEDULER_ONE_CYCLE,
    HALA_SCHEDULER_WARMUP_COSINE
} hala_scheduler_type_t;

/* Base scheduler structure */
typedef struct {
    hala_scheduler_type_t type;
    void* optimizer;        /* Pointer to optimizer (any type) */
    hala_optim_type_t optim_type;

    double base_lr;
    double current_lr;
    int64_t last_epoch;

    /* Type-specific parameters */
    union {
        struct {
            int32_t step_size;
            double gamma;
        } step;

        struct {
            int32_t* milestones;
            int32_t num_milestones;
            double gamma;
        } multistep;

        struct {
            double gamma;
        } exponential;

        struct {
            int32_t T_max;
            double eta_min;
        } cosine;

        struct {
            double factor;
            int32_t patience;
            double threshold;
            int32_t cooldown;
            double min_lr;
            int32_t num_bad_epochs;
            int32_t cooldown_counter;
            double best_metric;
        } plateau;

        struct {
            double base_lr;
            double max_lr;
            int32_t step_size_up;
            int32_t step_size_down;
            double gamma;
        } cyclic;

        struct {
            int32_t total_steps;
            double max_lr;
            double pct_start;
            double div_factor;
            double final_div_factor;
        } one_cycle;

        struct {
            int32_t warmup_steps;
            int32_t total_steps;
            double min_lr;
        } warmup_cosine;
    } params;
} hala_lr_scheduler_t;

/* ── Step LR ───────────────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_step_lr_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    int32_t step_size,
    double gamma
);

/* ── MultiStep LR ──────────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_multistep_lr_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    const int32_t* milestones,
    int32_t num_milestones,
    double gamma
);

/* ── Exponential LR ────────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_exponential_lr_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    double gamma
);

/* ── Cosine Annealing ──────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_cosine_annealing_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    int32_t T_max,
    double eta_min
);

/* ── Reduce on Plateau ─────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_reduce_on_plateau_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    double factor,
    int32_t patience,
    double threshold,
    int32_t cooldown,
    double min_lr
);

/* ── Cyclic LR ─────────────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_cyclic_lr_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    double base_lr,
    double max_lr,
    int32_t step_size_up,
    int32_t step_size_down,
    double gamma
);

/* ── One Cycle LR ──────────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_one_cycle_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    double max_lr,
    int32_t total_steps,
    double pct_start,
    double div_factor,
    double final_div_factor
);

/* ── Warmup Cosine ─────────────────────────────────────────────── */

HALA_EXPORT hala_lr_scheduler_t* hala_scheduler_warmup_cosine_create(
    void* optimizer,
    hala_optim_type_t optim_type,
    int32_t warmup_steps,
    int32_t total_steps,
    double min_lr
);

/* ── Scheduler Operations ──────────────────────────────────────── */

HALA_EXPORT hala_status_t hala_scheduler_step(hala_lr_scheduler_t* scheduler);
HALA_EXPORT hala_status_t hala_scheduler_step_with_metric(
    hala_lr_scheduler_t* scheduler,
    double metric
);
HALA_EXPORT double hala_scheduler_get_lr(const hala_lr_scheduler_t* scheduler);
HALA_EXPORT void hala_scheduler_destroy(hala_lr_scheduler_t* scheduler);

/* ================================================================== */
/*  Gradient Clipping                                                  */
/* ================================================================== */

HALA_EXPORT hala_status_t hala_clip_grad_norm(
    hala_tensor_t** params,
    int32_t num_params,
    double max_norm,
    double norm_type,
    double* total_norm_out
);

HALA_EXPORT hala_status_t hala_clip_grad_value(
    hala_tensor_t** params,
    int32_t num_params,
    double clip_value
);

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

/* Get all parameters from a list of layers */
HALA_EXPORT hala_status_t hala_get_parameters(
    void** layers,
    int32_t num_layers,
    hala_tensor_t*** params_out,
    int32_t* num_params_out
);

/* Zero gradients for a list of parameters */
HALA_EXPORT void hala_zero_grad(
    hala_tensor_t** params,
    int32_t num_params
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_OPTIMIZERS_H */
