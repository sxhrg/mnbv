#ifndef HALA_AUTOML_TYPES_H
#define HALA_AUTOML_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Feature types
typedef enum {
    HALA_FEATURE_NUMERIC,
    HALA_FEATURE_CATEGORICAL,
    HALA_FEATURE_ORDINAL,
    HALA_FEATURE_TEXT,
    HALA_FEATURE_DATETIME,
    HALA_FEATURE_BINARY
} hala_feature_type_t;

// Feature selection methods
typedef enum {
    HALA_FEATURE_SELECT_FILTER,      // Filter methods (correlation, chi-square, etc.)
    HALA_FEATURE_SELECT_WRAPPER,     // Wrapper methods (RFE, forward/backward selection)
    HALA_FEATURE_SELECT_EMBEDDED,    // Embedded methods (L1, tree-based)
    HALA_FEATURE_SELECT_HYBRID       // Hybrid approach
} hala_feature_select_method_t;

// Feature transformation types
typedef enum {
    HALA_TRANSFORM_NORMALIZE,        // Min-max normalization
    HALA_TRANSFORM_STANDARDIZE,      // Z-score standardization
    HALA_TRANSFORM_LOG,              // Log transformation
    HALA_TRANSFORM_SQRT,             // Square root transformation
    HALA_TRANSFORM_BOX_COX,          // Box-Cox transformation
    HALA_TRANSFORM_YEO_JOHNSON,      // Yeo-Johnson transformation
    HALA_TRANSFORM_QUANTILE,         // Quantile transformation
    HALA_TRANSFORM_POWER             // Power transformation
} hala_transform_type_t;

// Encoding methods
typedef enum {
    HALA_ENCODE_ONE_HOT,             // One-hot encoding
    HALA_ENCODE_LABEL,               // Label encoding
    HALA_ENCODE_ORDINAL,             // Ordinal encoding
    HALA_ENCODE_TARGET,              // Target encoding
    HALA_ENCODE_FREQUENCY,           // Frequency encoding
    HALA_ENCODE_BINARY,              // Binary encoding
    HALA_ENCODE_HASH                 // Hash encoding
} hala_encode_method_t;

// Model types
typedef enum {
    HALA_MODEL_LINEAR_REGRESSION,
    HALA_MODEL_LOGISTIC_REGRESSION,
    HALA_MODEL_DECISION_TREE,
    HALA_MODEL_RANDOM_FOREST,
    HALA_MODEL_GRADIENT_BOOSTING,
    HALA_MODEL_SVM,
    HALA_MODEL_KNN,
    HALA_MODEL_NAIVE_BAYES,
    HALA_MODEL_NEURAL_NETWORK,
    HALA_MODEL_XGB,
    HALA_MODEL_LIGHTGBM,
    HALA_MODEL_CATBOOST
} hala_model_type_t;

// Ensemble methods
typedef enum {
    HALA_ENSEMBLE_VOTING,            // Voting ensemble
    HALA_ENSEMBLE_BAGGING,           // Bagging
    HALA_ENSEMBLE_BOOSTING,          // Boosting
    HALA_ENSEMBLE_STACKING,          // Stacking
    HALA_ENSEMBLE_BLENDING           // Blending
} hala_ensemble_method_t;

// Search strategies
typedef enum {
    HALA_SEARCH_GRID,                // Grid search
    HALA_SEARCH_RANDOM,              // Random search
    HALA_SEARCH_BAYESIAN,            // Bayesian optimization
    HALA_SEARCH_EVOLUTIONARY,        // Evolutionary algorithms
    HALA_SEARCH_HYPERBAND,           // Hyperband
    HALA_SEARCH_BOHB                 // BOHB (Bayesian + Hyperband)
} hala_search_strategy_t;

// Task types
typedef enum {
    HALA_TASK_CLASSIFICATION,
    HALA_TASK_REGRESSION,
    HALA_TASK_CLUSTERING,
    HALA_TASK_RANKING,
    HALA_TASK_TIME_SERIES,
    HALA_TASK_ANOMALY_DETECTION
} hala_task_type_t;

// Feature metadata
typedef struct {
    char* name;
    hala_feature_type_t type;
    size_t cardinality;              // For categorical features
    double min_value;
    double max_value;
    double mean;
    double std_dev;
    size_t missing_count;
    int is_target;
} hala_feature_meta_t;

// Dataset structure
typedef struct {
    double** data;                   // Feature matrix
    double* target;                  // Target variable
    size_t n_samples;
    size_t n_features;
    hala_feature_meta_t* features;
    hala_task_type_t task_type;
} hala_dataset_t;

// Hyperparameter
typedef struct {
    char* name;
    enum {
        HALA_PARAM_INT,
        HALA_PARAM_FLOAT,
        HALA_PARAM_CATEGORICAL,
        HALA_PARAM_BOOL
    } type;
    union {
        struct { int min; int max; int log_scale; } int_range;
        struct { double min; double max; int log_scale; } float_range;
        struct { char** values; size_t n_values; } categorical;
    } range;
} hala_hyperparameter_t;

// Model configuration
typedef struct {
    hala_model_type_t model_type;
    hala_hyperparameter_t* hyperparameters;
    size_t n_hyperparameters;
    double* param_values;
} hala_model_config_t;

// Pipeline step
typedef struct hala_pipeline_step {
    enum {
        HALA_STEP_FEATURE_SELECT,
        HALA_STEP_FEATURE_TRANSFORM,
        HALA_STEP_FEATURE_ENCODE,
        HALA_STEP_MODEL
    } type;
    void* config;
    struct hala_pipeline_step* next;
} hala_pipeline_step_t;

// Pipeline
typedef struct {
    hala_pipeline_step_t* steps;
    size_t n_steps;
    double score;
    double training_time;
    size_t memory_usage;
} hala_pipeline_t;

// AutoML configuration
typedef struct {
    hala_task_type_t task_type;
    hala_search_strategy_t search_strategy;
    size_t max_trials;
    double max_time_seconds;
    size_t n_folds;                  // For cross-validation
    int enable_feature_engineering;
    int enable_ensemble;
    int enable_early_stopping;
    double early_stopping_rounds;
    char* metric;                    // Optimization metric
} hala_automl_config_t;

// Search result
typedef struct {
    hala_pipeline_t* best_pipeline;
    hala_pipeline_t** all_pipelines;
    size_t n_pipelines;
    double* scores;
    double total_time;
    size_t total_trials;
} hala_automl_result_t;

#ifdef __cplusplus
}
#endif

#endif // HALA_AUTOML_TYPES_H
