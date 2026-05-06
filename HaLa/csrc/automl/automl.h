#ifndef HALA_AUTOML_H
#define HALA_AUTOML_H

#include "automl_types.h"
#include "feature_engineering.h"
#include "model_selection.h"
#include "ensemble_learning.h"
#include "pipeline_optimization.h"
#include "automl_applications.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Main AutoML Interface
// ============================================================================

// AutoML system
typedef struct {
    hala_automl_config_t config;
    hala_pipeline_search_space_t* search_space;
    hala_meta_learning_db_t* meta_db;
    hala_pipeline_cache_t* cache;
    hala_pipeline_monitor_t* monitor;
    hala_automl_result_t* result;
    int is_fitted;
} hala_automl_t;

// Create AutoML system
hala_automl_t* hala_automl_create(const hala_automl_config_t* config);

// Fit AutoML on dataset
int hala_automl_fit(
    hala_automl_t* automl,
    const hala_dataset_t* train_data,
    const hala_dataset_t* val_data
);

// Predict using best pipeline
int hala_automl_predict(
    const hala_automl_t* automl,
    const double** X,
    size_t n_samples,
    double* predictions
);

// Predict probabilities (for classification)
int hala_automl_predict_proba(
    const hala_automl_t* automl,
    const double** X,
    size_t n_samples,
    double** probabilities
);

// Get best pipeline
const hala_pipeline_t* hala_automl_best_pipeline(
    const hala_automl_t* automl
);

// Get all evaluated pipelines
int hala_automl_get_all_pipelines(
    const hala_automl_t* automl,
    hala_pipeline_t*** pipelines,
    double** scores,
    size_t* n_pipelines
);

// Get leaderboard
int hala_automl_leaderboard(
    const hala_automl_t* automl,
    hala_pipeline_t*** pipelines,
    double** scores,
    size_t* n_pipelines
);

// Refit on full dataset
int hala_automl_refit(
    hala_automl_t* automl,
    const hala_dataset_t* full_data
);

// Save AutoML system
int hala_automl_save(
    const hala_automl_t* automl,
    const char* filename
);

// Load AutoML system
hala_automl_t* hala_automl_load(const char* filename);

// Destroy AutoML system
void hala_automl_destroy(hala_automl_t* automl);

// ============================================================================
// Quick Start Functions
// ============================================================================

// One-line AutoML for classification
int hala_auto_classify(
    const hala_dataset_t* train_data,
    const hala_dataset_t* test_data,
    double max_time_seconds,
    double** predictions,
    double* accuracy
);

// One-line AutoML for regression
int hala_auto_regress(
    const hala_dataset_t* train_data,
    const hala_dataset_t* test_data,
    double max_time_seconds,
    double** predictions,
    double* rmse
);

// One-line AutoML with custom config
int hala_auto_ml(
    const hala_dataset_t* train_data,
    const hala_dataset_t* test_data,
    const hala_automl_config_t* config,
    hala_automl_result_t* result
);

// ============================================================================
// Advanced Features
// ============================================================================

// Warm start from previous run
int hala_automl_warm_start(
    hala_automl_t* automl,
    const hala_automl_result_t* previous_result
);

// Continue training
int hala_automl_continue(
    hala_automl_t* automl,
    size_t additional_trials,
    double additional_time_seconds
);

// Update with new data (online learning)
int hala_automl_update(
    hala_automl_t* automl,
    const hala_dataset_t* new_data
);

// Explain predictions
typedef struct {
    double* feature_contributions;
    char** feature_names;
    size_t n_features;
    double base_value;
} hala_explanation_t;

int hala_automl_explain(
    const hala_automl_t* automl,
    const double* sample,
    hala_explanation_t* explanation
);

// Get feature importance
int hala_automl_feature_importance(
    const hala_automl_t* automl,
    double** importances,
    char*** feature_names,
    size_t* n_features
);

// ============================================================================
// Distributed AutoML
// ============================================================================

// Distributed AutoML configuration
typedef struct {
    size_t n_workers;
    const char* scheduler_address;
    int use_gpu;
    size_t gpu_ids[16];
    size_t n_gpus;
} hala_distributed_config_t;

// Create distributed AutoML
hala_automl_t* hala_automl_create_distributed(
    const hala_automl_config_t* config,
    const hala_distributed_config_t* dist_config
);

// Fit with distributed computing
int hala_automl_fit_distributed(
    hala_automl_t* automl,
    const hala_dataset_t* train_data,
    const hala_dataset_t* val_data
);

// ============================================================================
// AutoML Callbacks
// ============================================================================

// Callback types
typedef enum {
    HALA_CALLBACK_TRIAL_START,
    HALA_CALLBACK_TRIAL_END,
    HALA_CALLBACK_EPOCH_START,
    HALA_CALLBACK_EPOCH_END,
    HALA_CALLBACK_SEARCH_START,
    HALA_CALLBACK_SEARCH_END
} hala_callback_event_t;

// Callback function signature
typedef void (*hala_callback_fn)(
    hala_callback_event_t event,
    void* user_data,
    const void* event_data
);

// Register callback
int hala_automl_register_callback(
    hala_automl_t* automl,
    hala_callback_event_t event,
    hala_callback_fn callback,
    void* user_data
);

// ============================================================================
// AutoML Reporting
// ============================================================================

// Generate comprehensive report
int hala_automl_generate_report(
    const hala_automl_t* automl,
    const char* output_file,
    const char* format                // "html", "pdf", "markdown"
);

// Get search history
typedef struct {
    size_t trial_id;
    hala_pipeline_t* pipeline;
    double score;
    double training_time;
    size_t memory_usage;
    char* status;                    // "completed", "failed", "pruned"
} hala_trial_record_t;

int hala_automl_get_search_history(
    const hala_automl_t* automl,
    hala_trial_record_t** records,
    size_t* n_records
);

// Visualize search progress
int hala_automl_plot_search_progress(
    const hala_automl_t* automl,
    const char* output_file
);

// ============================================================================
// Configuration Helpers
// ============================================================================

// Create default configuration
hala_automl_config_t hala_automl_config_default(
    hala_task_type_t task_type
);

// Create fast configuration (quick results)
hala_automl_config_t hala_automl_config_fast(
    hala_task_type_t task_type
);

// Create accurate configuration (best results)
hala_automl_config_t hala_automl_config_accurate(
    hala_task_type_t task_type
);

// Create balanced configuration
hala_automl_config_t hala_automl_config_balanced(
    hala_task_type_t task_type
);

// Validate configuration
int hala_automl_config_validate(
    const hala_automl_config_t* config,
    char** error_message
);

// ============================================================================
// Dataset Utilities
// ============================================================================

// Create dataset from arrays
hala_dataset_t* hala_dataset_create(
    double** data,
    double* target,
    size_t n_samples,
    size_t n_features
);

// Load dataset from file
hala_dataset_t* hala_dataset_load(
    const char* filename,
    const char* format               // "csv", "parquet", "hdf5"
);

// Save dataset to file
int hala_dataset_save(
    const hala_dataset_t* dataset,
    const char* filename,
    const char* format
);

// Split dataset
int hala_dataset_split(
    const hala_dataset_t* dataset,
    double train_ratio,
    hala_dataset_t** train_data,
    hala_dataset_t** test_data,
    unsigned int random_state
);

// Stratified split
int hala_dataset_split_stratified(
    const hala_dataset_t* dataset,
    double train_ratio,
    hala_dataset_t** train_data,
    hala_dataset_t** test_data,
    unsigned int random_state
);

// Clone dataset
hala_dataset_t* hala_dataset_clone(const hala_dataset_t* dataset);

// Destroy dataset
void hala_dataset_destroy(hala_dataset_t* dataset);

// ============================================================================
// Version and Info
// ============================================================================

// Get AutoML version
const char* hala_automl_version(void);

// Get build information
const char* hala_automl_build_info(void);

// Get supported models
int hala_automl_supported_models(
    hala_task_type_t task_type,
    hala_model_type_t** models,
    size_t* n_models
);

// Get supported metrics
int hala_automl_supported_metrics(
    hala_task_type_t task_type,
    char*** metrics,
    size_t* n_metrics
);

// Check feature availability
int hala_automl_has_feature(const char* feature_name);

#ifdef __cplusplus
}
#endif

#endif // HALA_AUTOML_H
