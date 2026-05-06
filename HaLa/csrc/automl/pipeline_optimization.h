#ifndef HALA_PIPELINE_OPTIMIZATION_H
#define HALA_PIPELINE_OPTIMIZATION_H

#include "automl_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Pipeline Construction
// ============================================================================

// Create empty pipeline
hala_pipeline_t* hala_pipeline_create(void);

// Add step to pipeline
int hala_pipeline_add_step(
    hala_pipeline_t* pipeline,
    hala_pipeline_step_t* step
);

// Remove step from pipeline
int hala_pipeline_remove_step(
    hala_pipeline_t* pipeline,
    size_t step_index
);

// Insert step at position
int hala_pipeline_insert_step(
    hala_pipeline_t* pipeline,
    size_t position,
    hala_pipeline_step_t* step
);

// Clone pipeline
hala_pipeline_t* hala_pipeline_clone(const hala_pipeline_t* pipeline);

// ============================================================================
// Pipeline Execution
// ============================================================================

// Fit pipeline on training data
int hala_pipeline_fit(
    hala_pipeline_t* pipeline,
    const hala_dataset_t* train_data
);

// Transform data through pipeline
int hala_pipeline_transform(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* input,
    hala_dataset_t* output
);

// Fit and transform in one step
int hala_pipeline_fit_transform(
    hala_pipeline_t* pipeline,
    const hala_dataset_t* train_data,
    hala_dataset_t* output
);

// Predict using pipeline
int hala_pipeline_predict(
    const hala_pipeline_t* pipeline,
    const double** X,
    size_t n_samples,
    double* predictions
);

// ============================================================================
// End-to-End Pipeline Search
// ============================================================================

// Pipeline search space
typedef struct {
    // Feature selection options
    hala_feature_select_method_t* feature_select_methods;
    size_t n_feature_select_methods;
    size_t* n_features_options;
    size_t n_feature_options;

    // Transformation options
    hala_transform_type_t* transform_types;
    size_t n_transform_types;

    // Encoding options
    hala_encode_method_t* encode_methods;
    size_t n_encode_methods;

    // Model options
    hala_model_type_t* model_types;
    size_t n_model_types;
    hala_hyperparameter_space_t** model_hp_spaces;

    // Ensemble options
    int enable_ensemble;
    hala_ensemble_method_t* ensemble_methods;
    size_t n_ensemble_methods;
} hala_pipeline_search_space_t;

// Create default search space
hala_pipeline_search_space_t* hala_create_default_search_space(
    hala_task_type_t task_type
);

// Sample pipeline from search space
int hala_sample_pipeline(
    const hala_pipeline_search_space_t* space,
    hala_search_strategy_t strategy,
    hala_pipeline_t** pipeline
);

// Search for best pipeline
int hala_pipeline_search(
    const hala_dataset_t* dataset,
    const hala_pipeline_search_space_t* space,
    const hala_automl_config_t* config,
    hala_automl_result_t* result
);

// Evolutionary pipeline search
int hala_evolutionary_pipeline_search(
    const hala_dataset_t* dataset,
    const hala_pipeline_search_space_t* space,
    size_t population_size,
    size_t n_generations,
    double mutation_rate,
    double crossover_rate,
    hala_pipeline_t** best_pipeline,
    double* best_score
);

// ============================================================================
// Pipeline Pruning
// ============================================================================

// Identify redundant steps in pipeline
int hala_identify_redundant_steps(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset,
    int** redundant_indices,
    size_t* n_redundant
);

// Remove redundant steps
int hala_prune_pipeline(
    hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset,
    double performance_threshold
);

// Simplify pipeline while maintaining performance
int hala_simplify_pipeline(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset,
    double max_performance_loss,
    hala_pipeline_t** simplified_pipeline
);

// Analyze step importance
int hala_analyze_step_importance(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset,
    double** importance_scores
);

// ============================================================================
// Pipeline Caching
// ============================================================================

// Cache entry for intermediate results
typedef struct {
    char* step_id;
    void* cached_data;
    size_t data_size;
    uint64_t timestamp;
    uint64_t access_count;
} hala_cache_entry_t;

// Pipeline cache
typedef struct {
    hala_cache_entry_t* entries;
    size_t n_entries;
    size_t capacity;
    size_t max_memory_bytes;
    size_t current_memory_bytes;
} hala_pipeline_cache_t;

// Create pipeline cache
hala_pipeline_cache_t* hala_pipeline_cache_create(
    size_t max_memory_bytes
);

// Cache intermediate result
int hala_pipeline_cache_put(
    hala_pipeline_cache_t* cache,
    const char* step_id,
    const void* data,
    size_t data_size
);

// Retrieve cached result
int hala_pipeline_cache_get(
    hala_pipeline_cache_t* cache,
    const char* step_id,
    void** data,
    size_t* data_size
);

// Check if result is cached
int hala_pipeline_cache_contains(
    const hala_pipeline_cache_t* cache,
    const char* step_id
);

// Clear cache
void hala_pipeline_cache_clear(hala_pipeline_cache_t* cache);

// Evict least recently used entries
int hala_pipeline_cache_evict_lru(
    hala_pipeline_cache_t* cache,
    size_t n_entries
);

// Destroy cache
void hala_pipeline_cache_destroy(hala_pipeline_cache_t* cache);

// Execute pipeline with caching
int hala_pipeline_execute_cached(
    hala_pipeline_t* pipeline,
    const hala_dataset_t* input,
    hala_pipeline_cache_t* cache,
    hala_dataset_t* output
);

// ============================================================================
// Incremental Pipeline
// ============================================================================

// Incremental pipeline for streaming data
typedef struct {
    hala_pipeline_t* base_pipeline;
    void** step_states;              // State for each step
    size_t batch_size;
    size_t samples_processed;
    int is_fitted;
} hala_incremental_pipeline_t;

// Create incremental pipeline
hala_incremental_pipeline_t* hala_incremental_pipeline_create(
    const hala_pipeline_t* base_pipeline,
    size_t batch_size
);

// Partial fit on batch of data
int hala_incremental_pipeline_partial_fit(
    hala_incremental_pipeline_t* pipeline,
    const hala_dataset_t* batch_data
);

// Transform batch
int hala_incremental_pipeline_transform_batch(
    const hala_incremental_pipeline_t* pipeline,
    const hala_dataset_t* batch_input,
    hala_dataset_t* batch_output
);

// Predict on batch
int hala_incremental_pipeline_predict_batch(
    const hala_incremental_pipeline_t* pipeline,
    const double** X,
    size_t n_samples,
    double* predictions
);

// Update pipeline with new data
int hala_incremental_pipeline_update(
    hala_incremental_pipeline_t* pipeline,
    const hala_dataset_t* new_data
);

// Reset pipeline state
void hala_incremental_pipeline_reset(
    hala_incremental_pipeline_t* pipeline
);

// Destroy incremental pipeline
void hala_incremental_pipeline_destroy(
    hala_incremental_pipeline_t* pipeline
);

// ============================================================================
// Pipeline Composition
// ============================================================================

// Compose multiple pipelines
int hala_compose_pipelines(
    const hala_pipeline_t** pipelines,
    size_t n_pipelines,
    hala_pipeline_t** composed_pipeline
);

// Create parallel pipeline branches
typedef struct {
    hala_pipeline_t** branches;
    size_t n_branches;
    hala_fusion_method_t fusion_method;
} hala_parallel_pipeline_t;

hala_parallel_pipeline_t* hala_parallel_pipeline_create(
    const hala_pipeline_t** branches,
    size_t n_branches,
    hala_fusion_method_t fusion_method
);

int hala_parallel_pipeline_fit(
    hala_parallel_pipeline_t* pipeline,
    const hala_dataset_t* train_data
);

int hala_parallel_pipeline_predict(
    const hala_parallel_pipeline_t* pipeline,
    const double** X,
    size_t n_samples,
    double* predictions
);

void hala_parallel_pipeline_destroy(hala_parallel_pipeline_t* pipeline);

// ============================================================================
// Pipeline Validation
// ============================================================================

// Validate pipeline structure
int hala_validate_pipeline(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset,
    char** error_message
);

// Check pipeline compatibility with dataset
int hala_check_pipeline_compatibility(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset
);

// Estimate pipeline memory usage
size_t hala_estimate_pipeline_memory(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset
);

// Estimate pipeline execution time
double hala_estimate_pipeline_time(
    const hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset
);

// ============================================================================
// Pipeline Optimization
// ============================================================================

// Optimize pipeline hyperparameters
int hala_optimize_pipeline_hyperparameters(
    hala_pipeline_t* pipeline,
    const hala_dataset_t* dataset,
    hala_search_strategy_t strategy,
    size_t max_trials,
    double* best_score
);

// Optimize pipeline structure
int hala_optimize_pipeline_structure(
    const hala_pipeline_t* initial_pipeline,
    const hala_dataset_t* dataset,
    size_t max_iterations,
    hala_pipeline_t** optimized_pipeline,
    double* best_score
);

// Multi-objective pipeline optimization
typedef struct {
    const char** objectives;         // e.g., "accuracy", "speed", "memory"
    double* weights;
    size_t n_objectives;
} hala_multi_objective_config_t;

int hala_multi_objective_pipeline_optimization(
    const hala_dataset_t* dataset,
    const hala_pipeline_search_space_t* space,
    const hala_multi_objective_config_t* config,
    size_t max_trials,
    hala_pipeline_t*** pareto_pipelines,
    size_t* n_pareto
);

// ============================================================================
// Pipeline Serialization
// ============================================================================

// Save pipeline to file
int hala_pipeline_save(
    const hala_pipeline_t* pipeline,
    const char* filename
);

// Load pipeline from file
hala_pipeline_t* hala_pipeline_load(const char* filename);

// Export pipeline to ONNX
int hala_pipeline_export_onnx(
    const hala_pipeline_t* pipeline,
    const char* filename
);

// Export pipeline to PMML
int hala_pipeline_export_pmml(
    const hala_pipeline_t* pipeline,
    const char* filename
);

// Generate pipeline code
int hala_pipeline_generate_code(
    const hala_pipeline_t* pipeline,
    const char* language,            // "python", "c", "java"
    const char* output_file
);

// ============================================================================
// Pipeline Monitoring
// ============================================================================

// Pipeline performance metrics
typedef struct {
    double accuracy;
    double latency_ms;
    size_t memory_bytes;
    double throughput;               // Samples per second
    size_t n_predictions;
} hala_pipeline_metrics_t;

// Monitor pipeline performance
typedef struct {
    hala_pipeline_metrics_t* metrics_history;
    size_t n_records;
    size_t capacity;
    uint64_t start_time;
} hala_pipeline_monitor_t;

hala_pipeline_monitor_t* hala_pipeline_monitor_create(void);

int hala_pipeline_monitor_record(
    hala_pipeline_monitor_t* monitor,
    const hala_pipeline_metrics_t* metrics
);

int hala_pipeline_monitor_report(
    const hala_pipeline_monitor_t* monitor,
    const char* output_file
);

void hala_pipeline_monitor_destroy(hala_pipeline_monitor_t* monitor);

// ============================================================================
// Pipeline Utilities
// ============================================================================

// Get pipeline description
char* hala_pipeline_describe(const hala_pipeline_t* pipeline);

// Visualize pipeline
int hala_pipeline_visualize(
    const hala_pipeline_t* pipeline,
    const char* output_file,
    const char* format                // "dot", "png", "svg"
);

// Compare pipelines
int hala_compare_pipelines(
    const hala_pipeline_t** pipelines,
    size_t n_pipelines,
    const hala_dataset_t* dataset,
    const char** metrics,
    size_t n_metrics,
    double*** comparison_matrix
);

// Destroy pipeline
void hala_pipeline_destroy(hala_pipeline_t* pipeline);

// Destroy search space
void hala_pipeline_search_space_destroy(
    hala_pipeline_search_space_t* space
);

#ifdef __cplusplus
}
#endif

#endif // HALA_PIPELINE_OPTIMIZATION_H
