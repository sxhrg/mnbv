/**
 * ensemble_core.h - Core Ensemble Learning Framework for HaLa
 *
 * Comprehensive ensemble methods including:
 * - Bagging (Bootstrap Aggregating)
 * - Boosting (AdaBoost, Gradient Boosting, XGBoost)
 * - Stacking (Stacked Generalization)
 * - Voting (Hard/Soft Voting)
 * - Blending
 *
 * Deep Learning Ensemble:
 * - Model Averaging (Simple/Weighted)
 * - Snapshot Ensemble
 * - Multi-Model Fusion
 * - Knowledge Distillation Ensemble
 * - Neural Network Ensemble
 *
 * Prediction Fusion:
 * - Probability Averaging
 * - Rank Fusion
 * - Learned Fusion Weights
 * - Dynamic Fusion
 * - Conditional Fusion
 *
 * Diversity Strategies:
 * - Different Architectures
 * - Different Initializations
 * - Different Training Data
 * - Different Hyperparameters
 * - Different Loss Functions
 */

#ifndef HALA_ENSEMBLE_CORE_H
#define HALA_ENSEMBLE_CORE_H

#include "../ml/hala_ml.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Base Ensemble Types                                               */
/* ================================================================== */

typedef enum {
    ENSEMBLE_BAGGING,
    ENSEMBLE_BOOSTING,
    ENSEMBLE_STACKING,
    ENSEMBLE_VOTING,
    ENSEMBLE_BLENDING,
    ENSEMBLE_SNAPSHOT,
    ENSEMBLE_NEURAL
} hala_ensemble_type_t;

typedef enum {
    VOTING_HARD,      // Majority voting
    VOTING_SOFT,      // Probability averaging
    VOTING_WEIGHTED   // Weighted voting
} hala_voting_type_t;

typedef enum {
    FUSION_AVERAGE,      // Simple average
    FUSION_WEIGHTED,     // Weighted average
    FUSION_RANK,         // Rank-based fusion
    FUSION_LEARNED,      // Learned weights
    FUSION_DYNAMIC,      // Dynamic fusion
    FUSION_CONDITIONAL   // Conditional fusion
} hala_fusion_type_t;

/* ================================================================== */
/*  Base Model Interface                                              */
/* ================================================================== */

typedef struct hala_base_model_t hala_base_model_t;

typedef hala_array_t* (*hala_model_predict_fn)(const hala_base_model_t*, const hala_array_t*);
typedef hala_array_t* (*hala_model_predict_proba_fn)(const hala_base_model_t*, const hala_array_t*);
typedef void (*hala_model_fit_fn)(hala_base_model_t*, const hala_array_t*, const hala_array_t*);
typedef void (*hala_model_destroy_fn)(hala_base_model_t*);

struct hala_base_model_t {
    void* model_data;                           // Actual model implementation
    hala_model_predict_fn predict;
    hala_model_predict_proba_fn predict_proba;
    hala_model_fit_fn fit;
    hala_model_destroy_fn destroy;
    char model_name[64];
    int32_t n_features;
    int32_t n_classes;
    double weight;                              // Model weight in ensemble
};

HALA_EXPORT hala_base_model_t* hala_base_model_create(
    void* model_data,
    hala_model_predict_fn predict,
    hala_model_predict_proba_fn predict_proba,
    hala_model_fit_fn fit,
    hala_model_destroy_fn destroy,
    const char* name
);

HALA_EXPORT void hala_base_model_destroy(hala_base_model_t* model);

/* ================================================================== */
/*  1. Bagging Ensemble                                               */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    int32_t n_features;
    int32_t n_classes;
    double bootstrap_ratio;                     // Bootstrap sample ratio
    bool feature_sampling;                      // Random feature sampling
    int32_t max_features;                       // Max features per model
    uint64_t seed;
    hala_voting_type_t voting_type;
} hala_bagging_t;

HALA_EXPORT hala_bagging_t* hala_bagging_create(
    int32_t n_models,
    double bootstrap_ratio,
    bool feature_sampling,
    int32_t max_features,
    hala_voting_type_t voting_type,
    uint64_t seed
);

HALA_EXPORT void hala_bagging_add_model(
    hala_bagging_t* bagging,
    hala_base_model_t* model
);

HALA_EXPORT void hala_bagging_fit(
    hala_bagging_t* bagging,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_bagging_predict(
    const hala_bagging_t* bagging,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_bagging_predict_proba(
    const hala_bagging_t* bagging,
    const hala_array_t* X
);

HALA_EXPORT double hala_bagging_oob_score(
    const hala_bagging_t* bagging,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT void hala_bagging_destroy(hala_bagging_t* bagging);

/* ================================================================== */
/*  2. AdaBoost                                                       */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    double* model_weights;                      // Alpha weights
    int32_t n_models;
    int32_t n_features;
    int32_t n_classes;
    double learning_rate;
    uint64_t seed;
} hala_adaboost_t;

HALA_EXPORT hala_adaboost_t* hala_adaboost_create(
    int32_t n_models,
    double learning_rate,
    uint64_t seed
);

HALA_EXPORT void hala_adaboost_add_model(
    hala_adaboost_t* adaboost,
    hala_base_model_t* model
);

HALA_EXPORT void hala_adaboost_fit(
    hala_adaboost_t* adaboost,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_adaboost_predict(
    const hala_adaboost_t* adaboost,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_adaboost_predict_proba(
    const hala_adaboost_t* adaboost,
    const hala_array_t* X
);

HALA_EXPORT void hala_adaboost_destroy(hala_adaboost_t* adaboost);

/* ================================================================== */
/*  3. Stacking Ensemble                                              */
/* ================================================================== */

typedef struct {
    hala_base_model_t** base_models;            // Level 0 models
    int32_t n_base_models;
    hala_base_model_t* meta_model;              // Level 1 meta-learner
    int32_t n_features;
    int32_t n_classes;
    int32_t n_folds;                            // Cross-validation folds
    bool use_probas;                            // Use probabilities as meta-features
    uint64_t seed;
} hala_stacking_t;

HALA_EXPORT hala_stacking_t* hala_stacking_create(
    int32_t n_folds,
    bool use_probas,
    uint64_t seed
);

HALA_EXPORT void hala_stacking_add_base_model(
    hala_stacking_t* stacking,
    hala_base_model_t* model
);

HALA_EXPORT void hala_stacking_set_meta_model(
    hala_stacking_t* stacking,
    hala_base_model_t* model
);

HALA_EXPORT void hala_stacking_fit(
    hala_stacking_t* stacking,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_stacking_predict(
    const hala_stacking_t* stacking,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_stacking_predict_proba(
    const hala_stacking_t* stacking,
    const hala_array_t* X
);

HALA_EXPORT void hala_stacking_destroy(hala_stacking_t* stacking);

/* ================================================================== */
/*  4. Voting Ensemble                                                */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    int32_t n_features;
    int32_t n_classes;
    hala_voting_type_t voting_type;
    double* model_weights;                      // For weighted voting
} hala_voting_t;

HALA_EXPORT hala_voting_t* hala_voting_create(
    hala_voting_type_t voting_type
);

HALA_EXPORT void hala_voting_add_model(
    hala_voting_t* voting,
    hala_base_model_t* model,
    double weight
);

HALA_EXPORT void hala_voting_fit(
    hala_voting_t* voting,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_voting_predict(
    const hala_voting_t* voting,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_voting_predict_proba(
    const hala_voting_t* voting,
    const hala_array_t* X
);

HALA_EXPORT void hala_voting_destroy(hala_voting_t* voting);

/* ================================================================== */
/*  5. Blending Ensemble                                              */
/* ================================================================== */

typedef struct {
    hala_base_model_t** base_models;
    int32_t n_base_models;
    hala_base_model_t* blender;                 // Blending model
    int32_t n_features;
    int32_t n_classes;
    double holdout_ratio;                       // Holdout set ratio
    uint64_t seed;
} hala_blending_t;

HALA_EXPORT hala_blending_t* hala_blending_create(
    double holdout_ratio,
    uint64_t seed
);

HALA_EXPORT void hala_blending_add_base_model(
    hala_blending_t* blending,
    hala_base_model_t* model
);

HALA_EXPORT void hala_blending_set_blender(
    hala_blending_t* blending,
    hala_base_model_t* model
);

HALA_EXPORT void hala_blending_fit(
    hala_blending_t* blending,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_blending_predict(
    const hala_blending_t* blending,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_blending_predict_proba(
    const hala_blending_t* blending,
    const hala_array_t* X
);

HALA_EXPORT void hala_blending_destroy(hala_blending_t* blending);

/* ================================================================== */
/*  Deep Learning Ensemble                                            */
/* ================================================================== */

typedef struct {
    hala_base_model_t** models;
    int32_t n_models;
    int32_t n_features;
    int32_t n_classes;
    hala_fusion_type_t fusion_type;
    double* fusion_weights;                     // Learned fusion weights
    double temperature;                         // Temperature for softmax
} hala_dl_ensemble_t;

HALA_EXPORT hala_dl_ensemble_t* hala_dl_ensemble_create(
    hala_fusion_type_t fusion_type,
    double temperature
);

HALA_EXPORT void hala_dl_ensemble_add_model(
    hala_dl_ensemble_t* ensemble,
    hala_base_model_t* model
);

HALA_EXPORT void hala_dl_ensemble_fit(
    hala_dl_ensemble_t* ensemble,
    const hala_array_t* X,
    const hala_array_t* y
);

HALA_EXPORT hala_array_t* hala_dl_ensemble_predict(
    const hala_dl_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_dl_ensemble_predict_proba(
    const hala_dl_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT void hala_dl_ensemble_destroy(hala_dl_ensemble_t* ensemble);

/* ================================================================== */
/*  Snapshot Ensemble                                                 */
/* ================================================================== */

typedef struct {
    hala_base_model_t** snapshots;
    int32_t n_snapshots;
    int32_t n_features;
    int32_t n_classes;
    int32_t* snapshot_epochs;                   // Epoch at each snapshot
    double* snapshot_weights;
} hala_snapshot_ensemble_t;

HALA_EXPORT hala_snapshot_ensemble_t* hala_snapshot_ensemble_create(
    int32_t n_snapshots
);

HALA_EXPORT void hala_snapshot_ensemble_add_snapshot(
    hala_snapshot_ensemble_t* ensemble,
    hala_base_model_t* model,
    int32_t epoch
);

HALA_EXPORT hala_array_t* hala_snapshot_ensemble_predict(
    const hala_snapshot_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_snapshot_ensemble_predict_proba(
    const hala_snapshot_ensemble_t* ensemble,
    const hala_array_t* X
);

HALA_EXPORT void hala_snapshot_ensemble_destroy(hala_snapshot_ensemble_t* ensemble);

/* ================================================================== */
/*  Prediction Fusion Utilities                                       */
/* ================================================================== */

// Simple average fusion
HALA_EXPORT hala_array_t* hala_fusion_average(
    hala_array_t** predictions,
    int32_t n_predictions
);

// Weighted average fusion
HALA_EXPORT hala_array_t* hala_fusion_weighted_average(
    hala_array_t** predictions,
    const double* weights,
    int32_t n_predictions
);

// Rank-based fusion
HALA_EXPORT hala_array_t* hala_fusion_rank(
    hala_array_t** predictions,
    int32_t n_predictions
);

// Learn optimal fusion weights
HALA_EXPORT double* hala_fusion_learn_weights(
    hala_array_t** predictions,
    const hala_array_t* y_true,
    int32_t n_predictions
);

// Dynamic fusion based on input
HALA_EXPORT hala_array_t* hala_fusion_dynamic(
    hala_array_t** predictions,
    const hala_array_t* X,
    int32_t n_predictions
);

// Conditional fusion
HALA_EXPORT hala_array_t* hala_fusion_conditional(
    hala_array_t** predictions,
    const hala_array_t* conditions,
    int32_t n_predictions
);

/* ================================================================== */
/*  Diversity Metrics                                                 */
/* ================================================================== */

// Q-statistic diversity
HALA_EXPORT double hala_diversity_q_statistic(
    const hala_array_t* pred1,
    const hala_array_t* pred2,
    const hala_array_t* y_true
);

// Correlation coefficient
HALA_EXPORT double hala_diversity_correlation(
    const hala_array_t* pred1,
    const hala_array_t* pred2
);

// Disagreement measure
HALA_EXPORT double hala_diversity_disagreement(
    const hala_array_t* pred1,
    const hala_array_t* pred2
);

// Double fault measure
HALA_EXPORT double hala_diversity_double_fault(
    const hala_array_t* pred1,
    const hala_array_t* pred2,
    const hala_array_t* y_true
);

// Kohavi-Wolpert variance
HALA_EXPORT double hala_diversity_kw_variance(
    hala_array_t** predictions,
    int32_t n_predictions,
    const hala_array_t* y_true
);

/* ================================================================== */
/*  Ensemble Utilities                                                */
/* ================================================================== */

// Calculate ensemble diversity
HALA_EXPORT double hala_ensemble_diversity(
    hala_array_t** predictions,
    int32_t n_predictions,
    const hala_array_t* y_true
);

// Prune ensemble members
HALA_EXPORT int32_t* hala_ensemble_prune(
    hala_array_t** predictions,
    const hala_array_t* y_true,
    int32_t n_predictions,
    int32_t target_size,
    int32_t* out_size
);

// Select diverse subset
HALA_EXPORT int32_t* hala_ensemble_select_diverse(
    hala_array_t** predictions,
    int32_t n_predictions,
    int32_t target_size,
    int32_t* out_size
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ENSEMBLE_CORE_H */
