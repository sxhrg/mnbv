#ifndef HALA_ENSEMBLE_LEARNING_H
#define HALA_ENSEMBLE_LEARNING_H

#include "automl_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Ensemble Base Structures
// ============================================================================

// Base learner in ensemble
typedef struct {
    hala_model_type_t model_type;
    hala_model_config_t* config;
    void* trained_model;
    double weight;
    double oob_score;                // Out-of-bag score
} hala_base_learner_t;

// Ensemble model
typedef struct {
    hala_ensemble_method_t method;
    hala_base_learner_t* learners;
    size_t n_learners;
    double* weights;
    void* meta_model;                // For stacking
} hala_ensemble_model_t;

// ============================================================================
// Voting Ensemble
// ============================================================================

// Voting types
typedef enum {
    HALA_VOTING_HARD,                // Majority voting
    HALA_VOTING_SOFT,                // Weighted average of probabilities
    HALA_VOTING_WEIGHTED             // Weighted voting
} hala_voting_type_t;

// Create voting ensemble
hala_ensemble_model_t* hala_voting_ensemble_create(
    const hala_model_type_t* model_types,
    size_t n_models,
    hala_voting_type_t voting_type
);

// Fit voting ensemble
int hala_voting_ensemble_fit(
    hala_ensemble_model_t* ensemble,
    const hala_dataset_t* dataset
);

// Predict with voting ensemble
int hala_voting_ensemble_predict(
    const hala_ensemble_model_t* ensemble,
    const double** X,
    size_t n_samples,
    double* predictions
);

// ============================================================================
// Bagging
// ============================================================================

// Bagging configuration
typedef struct {
    hala_model_type_t base_model;
    size_t n_estimators;
    double max_samples;              // Fraction of samples to draw
    double max_features;             // Fraction of features to draw
    int bootstrap;                   // Bootstrap sampling
    int bootstrap_features;
    int oob_score;                   // Compute out-of-bag score
    unsigned int random_state;
} hala_bagging_config_t;

// Create bagging ensemble
hala_ensemble_model_t* hala_bagging_create(
    const hala_bagging_config_t* config
);

// Fit bagging ensemble
int hala_bagging_fit(
    hala_ensemble_model_t* ensemble,
    const hala_dataset_t* dataset
);

// Predict with bagging
int hala_bagging_predict(
    const hala_ensemble_model_t* ensemble,
    const double** X,
    size_t n_samples,
    double* predictions
);

// Get out-of-bag score
double hala_bagging_oob_score(const hala_ensemble_model_t* ensemble);

// ============================================================================
// Boosting
// ============================================================================

// Boosting types
typedef enum {
    HALA_BOOSTING_ADABOOST,
    HALA_BOOSTING_GRADIENT,
    HALA_BOOSTING_XGBOOST,
    HALA_BOOSTING_LIGHTGBM,
    HALA_BOOSTING_CATBOOST
} hala_boosting_type_t;

// Boosting configuration
typedef struct {
    hala_boosting_type_t type;
    hala_model_type_t base_model;
    size_t n_estimators;
    double learning_rate;
    double subsample;
    int max_depth;
    double min_samples_split;
    double min_samples_leaf;
    double reg_alpha;                // L1 regularization
    double reg_lambda;               // L2 regularization
    int early_stopping_rounds;
    unsigned int random_state;
} hala_boosting_config_t;

// Create boosting ensemble
hala_ensemble_model_t* hala_boosting_create(
    const hala_boosting_config_t* config
);

// Fit boosting ensemble
int hala_boosting_fit(
    hala_ensemble_model_t* ensemble,
    const hala_dataset_t* train_data,
    const hala_dataset_t* val_data
);

// Predict with boosting
int hala_boosting_predict(
    const hala_ensemble_model_t* ensemble,
    const double** X,
    size_t n_samples,
    double* predictions
);

// Get feature importance from boosting
int hala_boosting_feature_importance(
    const hala_ensemble_model_t* ensemble,
    double** importances
);

// ============================================================================
// Stacking
// ============================================================================

// Stacking configuration
typedef struct {
    hala_model_type_t* base_models;
    size_t n_base_models;
    hala_model_type_t meta_model;
    int use_probabilities;           // Use predicted probabilities as features
    int use_original_features;       // Include original features
    size_t cv_folds;                 // For generating meta-features
} hala_stacking_config_t;

// Create stacking ensemble
hala_ensemble_model_t* hala_stacking_create(
    const hala_stacking_config_t* config
);

// Fit stacking ensemble
int hala_stacking_fit(
    hala_ensemble_model_t* ensemble,
    const hala_dataset_t* dataset
);

// Predict with stacking
int hala_stacking_predict(
    const hala_ensemble_model_t* ensemble,
    const double** X,
    size_t n_samples,
    double* predictions
);

// Generate meta-features for stacking
int hala_stacking_generate_meta_features(
    const hala_base_learner_t* base_learners,
    size_t n_learners,
    const hala_dataset_t* dataset,
    size_t cv_folds,
    double*** meta_features,
    size_t* n_meta_features
);

// ============================================================================
// Blending
// ============================================================================

// Blending configuration
typedef struct {
    hala_model_type_t* base_models;
    size_t n_base_models;
    hala_model_type_t meta_model;
    double holdout_fraction;         // Fraction for meta-model training
} hala_blending_config_t;

// Create blending ensemble
hala_ensemble_model_t* hala_blending_create(
    const hala_blending_config_t* config
);

// Fit blending ensemble
int hala_blending_fit(
    hala_ensemble_model_t* ensemble,
    const hala_dataset_t* dataset
);

// Predict with blending
int hala_blending_predict(
    const hala_ensemble_model_t* ensemble,
    const double** X,
    size_t n_samples,
    double* predictions
);

// ============================================================================
// Automated Ensemble Construction
// ============================================================================

// Ensemble selection configuration
typedef struct {
    size_t max_models;
    double diversity_threshold;
    int use_pruning;
    const char* selection_metric;
} hala_ensemble_selection_config_t;

// Automatically select best ensemble from model pool
int hala_auto_ensemble_select(
    const hala_model_config_t* model_pool,
    size_t pool_size,
    const hala_dataset_t* dataset,
    const hala_ensemble_selection_config_t* config,
    hala_ensemble_model_t** best_ensemble
);

// Greedy ensemble selection
int hala_greedy_ensemble_select(
    const hala_base_learner_t* candidates,
    size_t n_candidates,
    const hala_dataset_t* val_data,
    size_t max_models,
    int** selected_indices,
    double** weights,
    size_t* n_selected
);

// Diversity-based ensemble selection
int hala_diversity_ensemble_select(
    const hala_base_learner_t* candidates,
    size_t n_candidates,
    double diversity_threshold,
    int** selected_indices,
    size_t* n_selected
);

// ============================================================================
// Model Fusion Strategies
// ============================================================================

// Fusion methods
typedef enum {
    HALA_FUSION_AVERAGE,             // Simple average
    HALA_FUSION_WEIGHTED_AVERAGE,    // Weighted average
    HALA_FUSION_RANK_AVERAGE,        // Rank averaging
    HALA_FUSION_GEOMETRIC_MEAN,      // Geometric mean
    HALA_FUSION_HARMONIC_MEAN,       // Harmonic mean
    HALA_FUSION_MEDIAN,              // Median
    HALA_FUSION_TRIMMED_MEAN,        // Trimmed mean
    HALA_FUSION_LEARNED              // Learn fusion weights
} hala_fusion_method_t;

// Fuse predictions from multiple models
int hala_fuse_predictions(
    const double** predictions,
    size_t n_models,
    size_t n_samples,
    hala_fusion_method_t method,
    const double* weights,
    double* fused_predictions
);

// Learn optimal fusion weights
int hala_learn_fusion_weights(
    const double** predictions,
    size_t n_models,
    const double* true_labels,
    size_t n_samples,
    double** weights
);

// Rank-based fusion
int hala_rank_fusion(
    const double** predictions,
    size_t n_models,
    size_t n_samples,
    double* fused_predictions
);

// ============================================================================
// Ensemble Diversity Measures
// ============================================================================

// Calculate pairwise diversity
double hala_pairwise_diversity(
    const double* pred1,
    const double* pred2,
    size_t n_samples,
    const char* metric  // "disagreement", "q_statistic", "correlation"
);

// Calculate ensemble diversity
double hala_ensemble_diversity(
    const double** predictions,
    size_t n_models,
    size_t n_samples,
    const char* metric
);

// Q-statistic for diversity
double hala_q_statistic(
    const double* pred1,
    const double* pred2,
    const double* true_labels,
    size_t n_samples
);

// Correlation coefficient for diversity
double hala_correlation_diversity(
    const double* pred1,
    const double* pred2,
    size_t n_samples
);

// Disagreement measure
double hala_disagreement_measure(
    const double* pred1,
    const double* pred2,
    size_t n_samples
);

// ============================================================================
// Ensemble Pruning
// ============================================================================

// Pruning strategies
typedef enum {
    HALA_PRUNE_RANKING,              // Remove worst performers
    HALA_PRUNE_CLUSTERING,           // Remove redundant models
    HALA_PRUNE_OPTIMIZATION,         // Optimize subset selection
    HALA_PRUNE_MARGIN                // Margin-based pruning
} hala_pruning_strategy_t;

// Prune ensemble to reduce size
int hala_prune_ensemble(
    hala_ensemble_model_t* ensemble,
    const hala_dataset_t* val_data,
    hala_pruning_strategy_t strategy,
    size_t target_size
);

// Reduce ensemble by removing redundant models
int hala_reduce_ensemble(
    hala_ensemble_model_t* ensemble,
    double diversity_threshold,
    double performance_threshold
);

// ============================================================================
// Ensemble Utilities
// ============================================================================

// Clone ensemble
hala_ensemble_model_t* hala_ensemble_clone(
    const hala_ensemble_model_t* ensemble
);

// Save ensemble to file
int hala_ensemble_save(
    const hala_ensemble_model_t* ensemble,
    const char* filename
);

// Load ensemble from file
hala_ensemble_model_t* hala_ensemble_load(const char* filename);

// Destroy ensemble
void hala_ensemble_destroy(hala_ensemble_model_t* ensemble);

#ifdef __cplusplus
}
#endif

#endif // HALA_ENSEMBLE_LEARNING_H
