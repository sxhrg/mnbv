/**
 * dl_ensemble.h - Deep Learning Ensemble Methods
 *
 * Specialized ensemble techniques for neural networks:
 * - Model Averaging (Simple/Weighted)
 * - Snapshot Ensemble with Cyclic Learning Rate
 * - Multi-Model Fusion
 * - Knowledge Distillation Ensemble
 * - Neural Network Ensemble with Diversity
 */

#ifndef HALA_DL_ENSEMBLE_H
#define HALA_DL_ENSEMBLE_H

#include "ensemble_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Neural Network Model Averaging                                    */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    double* weights;                            // Model weights
    bool use_swa;                               // Stochastic Weight Averaging
    double swa_start;                           // SWA start ratio
    double swa_lr;                              // SWA learning rate
} hala_nn_averaging_t;

HALA_EXPORT hala_nn_averaging_t* hala_nn_averaging_create(
    int32_t n_models,
    bool use_swa,
    double swa_start,
    double swa_lr
);

HALA_EXPORT void hala_nn_averaging_add_model(
    hala_nn_averaging_t* avg,
    hala_base_model_t* model,
    double weight
);

HALA_EXPORT hala_array_t* hala_nn_averaging_predict(
    const hala_nn_averaging_t* avg,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_nn_averaging_predict_proba(
    const hala_nn_averaging_t* avg,
    const hala_array_t* X
);

HALA_EXPORT void hala_nn_averaging_destroy(hala_nn_averaging_t* avg);

/* ================================================================== */
/*  Snapshot Ensemble with Cyclic Learning Rate                       */
/* ================================================================== */

typedef struct {
    hala_base_model_t** snapshots;
    int32_t n_snapshots;
    int32_t* snapshot_epochs;
    double* snapshot_lrs;                       // Learning rates at snapshots
    double base_lr;
    double max_lr;
    int32_t cycle_length;                       // Epochs per cycle
    int32_t n_cycles;
} hala_cyclic_snapshot_t;

HALA_EXPORT hala_cyclic_snapshot_t* hala_cyclic_snapshot_create(
    int32_t n_cycles,
    int32_t cycle_length,
    double base_lr,
    double max_lr
);

HALA_EXPORT void hala_cyclic_snapshot_add_snapshot(
    hala_cyclic_snapshot_t* snapshot,
    hala_base_model_t* model,
    int32_t epoch,
    double lr
);

HALA_EXPORT double hala_cyclic_snapshot_get_lr(
    const hala_cyclic_snapshot_t* snapshot,
    int32_t epoch
);

HALA_EXPORT hala_array_t* hala_cyclic_snapshot_predict(
    const hala_cyclic_snapshot_t* snapshot,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_cyclic_snapshot_predict_proba(
    const hala_cyclic_snapshot_t* snapshot,
    const hala_array_t* X
);

HALA_EXPORT void hala_cyclic_snapshot_destroy(hala_cyclic_snapshot_t* snapshot);

/* ================================================================== */
/*  Knowledge Distillation Ensemble                                   */
/* ================================================================== */

typedef struct {
    hala_base_model_t** teacher_models;         // Teacher ensemble
    int32_t n_teachers;
    hala_base_model_t* student_model;           // Distilled student
    double temperature;                         // Distillation temperature
    double alpha;                               // Distillation loss weight
    int32_t n_features;
    int32_t n_classes;
} hala_distillation_ensemble_t;

HALA_EXPORT hala_distillation_ensemble_t* hala_distillation_ensemble_create(
    double temperature,
    double alpha
);

HALA_EXPORT void hala_distillation_ensemble_add_teacher(
    hala_distillation_ensemble_t* distill,
    hala_base_model_t* teacher
);

HALA_EXPORT void hala_distillation_ensemble_set_student(
    hala_distillation_ensemble_t* distill,
    hala_base_model_t* student
);

HALA_EXPORT void hala_distillation_ensemble_train(
    hala_distillation_ensemble_t* distill,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_epochs
);

HALA_EXPORT hala_array_t* hala_distillation_ensemble_predict(
    const hala_distillation_ensemble_t* distill,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_distillation_ensemble_predict_proba(
    const hala_distillation_ensemble_t* distill,
    const hala_array_t* X
);

HALA_EXPORT void hala_distillation_ensemble_destroy(hala_distillation_ensemble_t* distill);

/* ================================================================== */
/*  Multi-Model Fusion with Attention                                 */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    double** attention_weights;                 // [n_samples, n_models]
    int32_t n_samples;
    bool learn_attention;                       // Learn attention weights
} hala_attention_fusion_t;

HALA_EXPORT hala_attention_fusion_t* hala_attention_fusion_create(
    int32_t n_models,
    bool learn_attention
);

HALA_EXPORT void hala_attention_fusion_add_model(
    hala_attention_fusion_t* fusion,
    hala_base_model_t* model
);

HALA_EXPORT void hala_attention_fusion_fit(
    hala_attention_fusion_t* fusion,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_attention_fusion_predict(
    const hala_attention_fusion_t* fusion,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_attention_fusion_predict_proba(
    const hala_attention_fusion_t* fusion,
    const hala_array_t* X
);

HALA_EXPORT void hala_attention_fusion_destroy(hala_attention_fusion_t* fusion);

/* ================================================================== */
/*  Diverse Neural Network Ensemble                                   */
/* ================================================================== */

typedef enum {
    DIVERSITY_ARCHITECTURE,                     // Different architectures
    DIVERSITY_INITIALIZATION,                   // Different initializations
    DIVERSITY_DROPOUT,                          // Different dropout rates
    DIVERSITY_REGULARIZATION,                   // Different regularization
    DIVERSITY_LOSS                              // Different loss functions
} hala_diversity_strategy_t;

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    hala_diversity_strategy_t* strategies;      // Diversity strategy per model
    double diversity_penalty;                   // Penalty for low diversity
    double min_diversity;                       // Minimum required diversity
} hala_diverse_nn_ensemble_t;

HALA_EXPORT hala_diverse_nn_ensemble_t* hala_diverse_nn_ensemble_create(
    int32_t n_models,
    double diversity_penalty,
    double min_diversity
);

HALA_EXPORT void hala_diverse_nn_ensemble_add_model(
    hala_diverse_nn_ensemble_t* ensemble,
    hala_base_model_t* model,
    hala_diversity_strategy_t strategy
);

HALA_EXPORT void hala_diverse_nn_ensemble_fit(
    hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT double hala_diverse_nn_ensemble_measure_diversity(
    const hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_diverse_nn_ensemble_predict(
    const hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_diverse_nn_ensemble_predict_proba(
    const hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT void hala_diverse_nn_ensemble_destroy(hala_diverse_nn_ensemble_t* ensemble);

/* ================================================================== */
/*  Boostrap Aggregating for Neural Networks                          */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    double bootstrap_ratio;
    bool feature_bagging;
    int32_t max_features;
    uint64_t seed;
} hala_nn_bagging_t;

HALA_EXPORT hala_nn_bagging_t* hala_nn_bagging_create(
    int32_t n_models,
    double bootstrap_ratio,
    bool feature_bagging,
    int32_t max_features,
    uint64_t seed
);

HALA_EXPORT void hala_nn_bagging_add_model(
    hala_nn_bagging_t* bagging,
    hala_base_model_t* model
);

HALA_EXPORT void hala_nn_bagging_fit(
    hala_nn_bagging_t* bagging,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_nn_bagging_predict(
    const hala_nn_bagging_t* bagging,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_nn_bagging_predict_proba(
    const hala_nn_bagging_t* bagging,
    const hala_array_t* X
);

HALA_EXPORT void hala_nn_bagging_destroy(hala_nn_bagging_t* bagging);

/* ================================================================== */
/*  Utility Functions                                                 */
/* ================================================================== */

// Temperature scaling for calibration
HALA_EXPORT hala_array_t* hala_temperature_scale(
    const hala_array_t* logits,
    double temperature
);

// Mixup augmentation for ensemble training
HALA_EXPORT void hala_mixup_augment(
    hala_array_t* X,
    hala_array_t* y,
    double alpha,
    uint64_t seed
);

// Calculate ensemble uncertainty
HALA_EXPORT hala_array_t* hala_ensemble_uncertainty(
    hala_array_t** predictions,
    int32_t n_predictions
);

// Calibrate ensemble predictions
HALA_EXPORT hala_array_t* hala_ensemble_calibrate(
    const hala_array_t* predictions,
    const hala_array_t* y_true
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DL_ENSEMBLE_H */
