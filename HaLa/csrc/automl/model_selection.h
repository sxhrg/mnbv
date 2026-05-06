#ifndef HALA_MODEL_SELECTION_H
#define HALA_MODEL_SELECTION_H

#include "automl_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Algorithm Recommendation
// ============================================================================

// Dataset characteristics for recommendation
typedef struct {
    size_t n_samples;
    size_t n_features;
    double sparsity;
    int has_categorical;
    int has_missing;
    int is_imbalanced;
    double imbalance_ratio;
    hala_task_type_t task_type;
} hala_dataset_characteristics_t;

// Analyze dataset characteristics
int hala_analyze_dataset(
    const hala_dataset_t* dataset,
    hala_dataset_characteristics_t* characteristics
);

// Recommend algorithms based on dataset
int hala_recommend_algorithms(
    const hala_dataset_characteristics_t* characteristics,
    hala_model_type_t** recommended_models,
    double** confidence_scores,
    size_t* n_models
);

// Get algorithm suitability score
double hala_algorithm_suitability_score(
    hala_model_type_t model_type,
    const hala_dataset_characteristics_t* characteristics
);

// ============================================================================
// Model Ranking
// ============================================================================

// Model performance metrics
typedef struct {
    hala_model_type_t model_type;
    double accuracy;
    double precision;
    double recall;
    double f1_score;
    double auc_roc;
    double mse;
    double mae;
    double r2_score;
    double training_time;
    double inference_time;
    size_t memory_usage;
} hala_model_metrics_t;

// Rank models by multiple criteria
int hala_rank_models(
    const hala_model_metrics_t* metrics,
    size_t n_models,
    const char** criteria,
    const double* weights,
    size_t n_criteria,
    int** ranked_indices,
    double** scores
);

// Pareto frontier for multi-objective optimization
int hala_pareto_frontier(
    const hala_model_metrics_t* metrics,
    size_t n_models,
    const char** objectives,
    size_t n_objectives,
    int** pareto_indices,
    size_t* n_pareto
);

// ============================================================================
// Meta-Learning
// ============================================================================

// Meta-features for meta-learning
typedef struct {
    // Statistical meta-features
    double mean_mean;
    double mean_std;
    double mean_skewness;
    double mean_kurtosis;

    // Information-theoretic meta-features
    double class_entropy;
    double mean_mutual_information;

    // Model-based meta-features
    double decision_tree_depth;
    double decision_tree_leaves;
    double linear_model_r2;

    // Landmarking meta-features
    double naive_bayes_accuracy;
    double decision_stump_accuracy;
    double linear_discriminant_accuracy;
} hala_meta_features_t;

// Extract meta-features from dataset
int hala_extract_meta_features(
    const hala_dataset_t* dataset,
    hala_meta_features_t* meta_features
);

// Meta-learning database entry
typedef struct {
    hala_meta_features_t meta_features;
    hala_model_type_t best_model;
    hala_model_config_t best_config;
    double best_score;
} hala_meta_learning_entry_t;

// Meta-learning database
typedef struct {
    hala_meta_learning_entry_t* entries;
    size_t n_entries;
    size_t capacity;
} hala_meta_learning_db_t;

// Create meta-learning database
hala_meta_learning_db_t* hala_meta_learning_db_create(void);

// Add entry to database
int hala_meta_learning_db_add(
    hala_meta_learning_db_t* db,
    const hala_meta_learning_entry_t* entry
);

// Query database for similar datasets
int hala_meta_learning_db_query(
    const hala_meta_learning_db_t* db,
    const hala_meta_features_t* query_features,
    size_t k,
    hala_meta_learning_entry_t** similar_entries,
    double** similarity_scores
);

// Recommend model configuration using meta-learning
int hala_meta_learning_recommend(
    const hala_meta_learning_db_t* db,
    const hala_dataset_t* dataset,
    hala_model_config_t** recommended_configs,
    size_t* n_configs
);

// Save/load meta-learning database
int hala_meta_learning_db_save(
    const hala_meta_learning_db_t* db,
    const char* filename
);

int hala_meta_learning_db_load(
    hala_meta_learning_db_t* db,
    const char* filename
);

void hala_meta_learning_db_destroy(hala_meta_learning_db_t* db);

// ============================================================================
// Transfer Learning
// ============================================================================

// Source task information
typedef struct {
    hala_dataset_t* dataset;
    hala_model_config_t* model_config;
    void* trained_model;
    double performance;
} hala_source_task_t;

// Transfer learning strategy
typedef enum {
    HALA_TRANSFER_FINE_TUNE,         // Fine-tune pre-trained model
    HALA_TRANSFER_FEATURE_EXTRACT,   // Use as feature extractor
    HALA_TRANSFER_MULTI_TASK,        // Multi-task learning
    HALA_TRANSFER_DOMAIN_ADAPT       // Domain adaptation
} hala_transfer_strategy_t;

// Measure task similarity
double hala_task_similarity(
    const hala_dataset_t* source_dataset,
    const hala_dataset_t* target_dataset
);

// Select source tasks for transfer learning
int hala_select_source_tasks(
    const hala_source_task_t* source_tasks,
    size_t n_source_tasks,
    const hala_dataset_t* target_dataset,
    size_t k,
    int** selected_indices,
    double** similarity_scores
);

// Transfer learning model selection
int hala_transfer_learning_select(
    const hala_source_task_t* source_tasks,
    size_t n_source_tasks,
    const hala_dataset_t* target_dataset,
    hala_transfer_strategy_t strategy,
    hala_model_config_t** recommended_config
);

// ============================================================================
// Hyperparameter Optimization
// ============================================================================

// Hyperparameter space
typedef struct {
    hala_hyperparameter_t* parameters;
    size_t n_parameters;
} hala_hyperparameter_space_t;

// Create default hyperparameter space for model
hala_hyperparameter_space_t* hala_create_default_hp_space(
    hala_model_type_t model_type
);

// Sample from hyperparameter space
int hala_sample_hyperparameters(
    const hala_hyperparameter_space_t* space,
    hala_search_strategy_t strategy,
    size_t n_samples,
    double** sampled_values
);

// Grid search
int hala_grid_search(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    const hala_hyperparameter_space_t* space,
    size_t n_folds,
    hala_model_config_t** best_config,
    double* best_score
);

// Random search
int hala_random_search(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    const hala_hyperparameter_space_t* space,
    size_t n_iter,
    size_t n_folds,
    hala_model_config_t** best_config,
    double* best_score
);

// Bayesian optimization
typedef struct hala_bayesian_optimizer hala_bayesian_optimizer_t;

hala_bayesian_optimizer_t* hala_bayesian_optimizer_create(
    const hala_hyperparameter_space_t* space,
    const char* acquisition_function  // "ei", "ucb", "poi"
);

int hala_bayesian_optimizer_suggest(
    hala_bayesian_optimizer_t* optimizer,
    double** suggested_params
);

int hala_bayesian_optimizer_update(
    hala_bayesian_optimizer_t* optimizer,
    const double* params,
    double score
);

void hala_bayesian_optimizer_destroy(hala_bayesian_optimizer_t* optimizer);

// Hyperband
int hala_hyperband_search(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    const hala_hyperparameter_space_t* space,
    size_t max_iter,
    double eta,
    hala_model_config_t** best_config,
    double* best_score
);

// BOHB (Bayesian Optimization + Hyperband)
int hala_bohb_search(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    const hala_hyperparameter_space_t* space,
    size_t max_iter,
    double eta,
    hala_model_config_t** best_config,
    double* best_score
);

// ============================================================================
// Cross-Validation
// ============================================================================

// Cross-validation strategies
typedef enum {
    HALA_CV_KFOLD,
    HALA_CV_STRATIFIED_KFOLD,
    HALA_CV_LEAVE_ONE_OUT,
    HALA_CV_TIME_SERIES_SPLIT,
    HALA_CV_GROUP_KFOLD
} hala_cv_strategy_t;

// Cross-validation result
typedef struct {
    double* fold_scores;
    size_t n_folds;
    double mean_score;
    double std_score;
    double* fold_times;
    double total_time;
} hala_cv_result_t;

// Perform cross-validation
int hala_cross_validate(
    const hala_dataset_t* dataset,
    const hala_model_config_t* config,
    hala_cv_strategy_t cv_strategy,
    size_t n_folds,
    const char* metric,
    hala_cv_result_t* result
);

// Nested cross-validation for unbiased evaluation
int hala_nested_cross_validate(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    const hala_hyperparameter_space_t* space,
    size_t outer_folds,
    size_t inner_folds,
    hala_cv_result_t* result
);

void hala_cv_result_destroy(hala_cv_result_t* result);

// ============================================================================
// Model Evaluation
// ============================================================================

// Evaluate model on test set
int hala_evaluate_model(
    const void* model,
    const hala_dataset_t* test_data,
    const char** metrics,
    size_t n_metrics,
    double** scores
);

// Learning curve
int hala_learning_curve(
    const hala_dataset_t* dataset,
    const hala_model_config_t* config,
    const double* train_sizes,
    size_t n_sizes,
    size_t n_folds,
    double** train_scores,
    double** val_scores
);

// Validation curve
int hala_validation_curve(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    const char* param_name,
    const double* param_range,
    size_t n_values,
    size_t n_folds,
    double** train_scores,
    double** val_scores
);

#ifdef __cplusplus
}
#endif

#endif // HALA_MODEL_SELECTION_H
