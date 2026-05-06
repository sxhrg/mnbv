/**
 * hala_training.h - Training Utilities for HaLa
 *
 * High-level training loop utilities:
 *   - Training loop with validation
 *   - Early stopping
 *   - Checkpointing
 *   - Metrics tracking
 *   - Mixed precision training
 *   - Gradient accumulation
 *   - Distributed training support
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_TRAINING_H
#define HALA_TRAINING_H

#include "hala_nn_layers.h"
#include "hala_optimizers.h"
#include "hala_loss_functions.h"
#include "../autograd/hala_autograd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Training Configuration                                             */
/* ================================================================== */

typedef struct {
    int32_t epochs;
    int32_t batch_size;
    int32_t accumulation_steps;     /* Gradient accumulation */
    bool shuffle;
    int32_t num_workers;
    bool pin_memory;

    /* Mixed precision */
    bool use_amp;                   /* Automatic Mixed Precision */
    float loss_scale;
    float loss_scale_growth_factor;
    int32_t loss_scale_growth_interval;

    /* Gradient clipping */
    bool clip_grad;
    double max_grad_norm;

    /* Validation */
    int32_t val_interval;           /* Validate every N epochs */
    int32_t val_batch_size;

    /* Checkpointing */
    bool save_checkpoints;
    const char* checkpoint_dir;
    int32_t checkpoint_interval;    /* Save every N epochs */
    bool save_best_only;

    /* Early stopping */
    bool use_early_stopping;
    int32_t patience;
    double min_delta;
    const char* monitor_metric;     /* "loss" or "accuracy" */

    /* Logging */
    int32_t log_interval;           /* Log every N batches */
    bool verbose;

    /* Random seed */
    uint64_t seed;
} hala_train_config_t;

HALA_EXPORT hala_train_config_t hala_train_config_default(void);

/* ================================================================== */
/*  Training Metrics                                                   */
/* ================================================================== */

typedef struct {
    double* train_losses;
    double* val_losses;
    double* train_metrics;          /* e.g., accuracy */
    double* val_metrics;
    int32_t num_epochs;
    int32_t current_epoch;

    /* Best model tracking */
    double best_val_loss;
    double best_val_metric;
    int32_t best_epoch;

    /* Timing */
    double* epoch_times;
    double total_time;
} hala_training_history_t;

HALA_EXPORT hala_training_history_t* hala_training_history_create(int32_t num_epochs);
HALA_EXPORT void hala_training_history_destroy(hala_training_history_t* history);
HALA_EXPORT void hala_training_history_print(const hala_training_history_t* history);
HALA_EXPORT hala_status_t hala_training_history_save(
    const hala_training_history_t* history,
    const char* filepath
);

/* ================================================================== */
/*  Data Loader                                                        */
/* ================================================================== */

typedef struct {
    hala_tensor_t** data;           /* Array of data tensors */
    hala_tensor_t** labels;         /* Array of label tensors */
    int32_t num_samples;
    int32_t batch_size;
    int32_t num_batches;
    bool shuffle;
    int32_t* indices;               /* Shuffled indices */
    int32_t current_batch;
    uint64_t seed;
} hala_data_loader_t;

HALA_EXPORT hala_data_loader_t* hala_data_loader_create(
    hala_tensor_t** data,
    hala_tensor_t** labels,
    int32_t num_samples,
    int32_t batch_size,
    bool shuffle,
    uint64_t seed
);

HALA_EXPORT bool hala_data_loader_has_next(const hala_data_loader_t* loader);

HALA_EXPORT hala_status_t hala_data_loader_next(
    hala_data_loader_t* loader,
    hala_tensor_t** batch_data,
    hala_tensor_t** batch_labels
);

HALA_EXPORT void hala_data_loader_reset(hala_data_loader_t* loader);
HALA_EXPORT void hala_data_loader_destroy(hala_data_loader_t* loader);

/* ================================================================== */
/*  Training Loop                                                      */
/* ================================================================== */

typedef struct {
    void* model;                    /* Model pointer (any architecture) */
    void* optimizer;                /* Optimizer pointer */
    hala_optim_type_t optim_type;
    hala_lr_scheduler_t* scheduler;

    hala_data_loader_t* train_loader;
    hala_data_loader_t* val_loader;

    /* Loss function callback */
    hala_tensor_t* (*loss_fn)(hala_tensor_t* pred, hala_tensor_t* target, void* ctx);
    void* loss_ctx;

    /* Metric function callback (e.g., accuracy) */
    double (*metric_fn)(hala_tensor_t* pred, hala_tensor_t* target, void* ctx);
    void* metric_ctx;

    hala_train_config_t config;
    hala_training_history_t* history;

    /* Early stopping state */
    int32_t patience_counter;
    double best_metric;

    /* Mixed precision state */
    float current_loss_scale;
    int32_t loss_scale_counter;
} hala_trainer_t;

HALA_EXPORT hala_trainer_t* hala_trainer_create(
    void* model,
    void* optimizer,
    hala_optim_type_t optim_type,
    hala_lr_scheduler_t* scheduler,
    hala_data_loader_t* train_loader,
    hala_data_loader_t* val_loader,
    hala_tensor_t* (*loss_fn)(hala_tensor_t*, hala_tensor_t*, void*),
    void* loss_ctx,
    double (*metric_fn)(hala_tensor_t*, hala_tensor_t*, void*),
    void* metric_ctx,
    const hala_train_config_t* config
);

/**
 * Run training loop
 */
HALA_EXPORT hala_status_t hala_trainer_fit(hala_trainer_t* trainer);

/**
 * Train for one epoch
 */
HALA_EXPORT hala_status_t hala_trainer_train_epoch(
    hala_trainer_t* trainer,
    double* avg_loss_out,
    double* avg_metric_out
);

/**
 * Validate on validation set
 */
HALA_EXPORT hala_status_t hala_trainer_validate(
    hala_trainer_t* trainer,
    double* avg_loss_out,
    double* avg_metric_out
);

/**
 * Save checkpoint
 */
HALA_EXPORT hala_status_t hala_trainer_save_checkpoint(
    const hala_trainer_t* trainer,
    const char* filepath,
    int32_t epoch
);

/**
 * Load checkpoint
 */
HALA_EXPORT hala_status_t hala_trainer_load_checkpoint(
    hala_trainer_t* trainer,
    const char* filepath
);

HALA_EXPORT void hala_trainer_destroy(hala_trainer_t* trainer);

/* ================================================================== */
/*  Mixed Precision Training                                           */
/* ================================================================== */

typedef struct {
    float loss_scale;
    float growth_factor;
    int32_t growth_interval;
    int32_t growth_counter;
    bool enabled;
} hala_grad_scaler_t;

HALA_EXPORT hala_grad_scaler_t* hala_grad_scaler_create(
    float init_scale,
    float growth_factor,
    int32_t growth_interval
);

HALA_EXPORT hala_tensor_t* hala_grad_scaler_scale(
    hala_grad_scaler_t* scaler,
    hala_tensor_t* loss
);

HALA_EXPORT hala_status_t hala_grad_scaler_unscale(
    hala_grad_scaler_t* scaler,
    void* optimizer,
    hala_optim_type_t optim_type
);

HALA_EXPORT hala_status_t hala_grad_scaler_step(
    hala_grad_scaler_t* scaler,
    void* optimizer,
    hala_optim_type_t optim_type
);

HALA_EXPORT void hala_grad_scaler_update(hala_grad_scaler_t* scaler);
HALA_EXPORT void hala_grad_scaler_destroy(hala_grad_scaler_t* scaler);

/* ================================================================== */
/*  Model Evaluation                                                   */
/* ================================================================== */

typedef struct {
    double loss;
    double accuracy;
    double precision;
    double recall;
    double f1_score;

    /* Confusion matrix for classification */
    int64_t* confusion_matrix;
    int32_t num_classes;

    /* Per-class metrics */
    double* per_class_precision;
    double* per_class_recall;
    double* per_class_f1;
} hala_eval_result_t;

HALA_EXPORT hala_eval_result_t* hala_evaluate_model(
    void* model,
    hala_data_loader_t* test_loader,
    hala_tensor_t* (*loss_fn)(hala_tensor_t*, hala_tensor_t*, void*),
    void* loss_ctx,
    int32_t num_classes
);

HALA_EXPORT void hala_eval_result_print(const hala_eval_result_t* result);
HALA_EXPORT void hala_eval_result_destroy(hala_eval_result_t* result);

/* ================================================================== */
/*  Callbacks                                                          */
/* ================================================================== */

typedef enum {
    HALA_CALLBACK_ON_EPOCH_BEGIN = 0,
    HALA_CALLBACK_ON_EPOCH_END,
    HALA_CALLBACK_ON_BATCH_BEGIN,
    HALA_CALLBACK_ON_BATCH_END,
    HALA_CALLBACK_ON_TRAIN_BEGIN,
    HALA_CALLBACK_ON_TRAIN_END
} hala_callback_event_t;

typedef struct {
    void (*on_epoch_begin)(int32_t epoch, void* user_data);
    void (*on_epoch_end)(int32_t epoch, double loss, double metric, void* user_data);
    void (*on_batch_begin)(int32_t batch, void* user_data);
    void (*on_batch_end)(int32_t batch, double loss, void* user_data);
    void (*on_train_begin)(void* user_data);
    void (*on_train_end)(void* user_data);
    void* user_data;
} hala_callback_t;

HALA_EXPORT void hala_trainer_add_callback(
    hala_trainer_t* trainer,
    const hala_callback_t* callback
);

/* ================================================================== */
/*  Distributed Training (Multi-GPU)                                   */
/* ================================================================== */

typedef enum {
    HALA_DIST_BACKEND_NCCL = 0,
    HALA_DIST_BACKEND_GLOO,
    HALA_DIST_BACKEND_MPI
} hala_dist_backend_t;

typedef struct {
    hala_dist_backend_t backend;
    int32_t world_size;
    int32_t rank;
    int32_t local_rank;
    bool initialized;
} hala_dist_context_t;

HALA_EXPORT hala_status_t hala_dist_init(
    hala_dist_backend_t backend,
    const char* master_addr,
    int32_t master_port,
    int32_t world_size,
    int32_t rank
);

HALA_EXPORT hala_status_t hala_dist_all_reduce(
    hala_tensor_t* tensor,
    const char* op  /* "sum", "mean", "max", "min" */
);

HALA_EXPORT hala_status_t hala_dist_broadcast(
    hala_tensor_t* tensor,
    int32_t src_rank
);

HALA_EXPORT void hala_dist_finalize(void);

HALA_EXPORT hala_dist_context_t* hala_dist_get_context(void);

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

/**
 * Set random seed for reproducibility
 */
HALA_EXPORT void hala_set_seed(uint64_t seed);

/**
 * Compute accuracy for classification
 */
HALA_EXPORT double hala_compute_accuracy(
    hala_tensor_t* predictions,
    hala_tensor_t* targets
);

/**
 * Compute top-k accuracy
 */
HALA_EXPORT double hala_compute_topk_accuracy(
    hala_tensor_t* predictions,
    hala_tensor_t* targets,
    int32_t k
);

/**
 * Print model summary
 */
HALA_EXPORT void hala_print_model_summary(
    void* model,
    const int64_t* input_shape,
    int32_t input_ndim
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_TRAINING_H */
