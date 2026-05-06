#include "automl.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// ============================================================================
// AutoML System Implementation
// ============================================================================

hala_automl_t* hala_automl_create(const hala_automl_config_t* config) {
    if (!config) return NULL;

    hala_automl_t* automl = (hala_automl_t*)malloc(sizeof(hala_automl_t));
    if (!automl) return NULL;

    memcpy(&automl->config, config, sizeof(hala_automl_config_t));

    // Create search space
    automl->search_space = hala_create_default_search_space(config->task_type);
    if (!automl->search_space) {
        free(automl);
        return NULL;
    }

    // Create meta-learning database
    automl->meta_db = hala_meta_learning_db_create();

    // Create cache
    automl->cache = hala_pipeline_cache_create(1024 * 1024 * 1024); // 1GB cache

    // Create monitor
    automl->monitor = hala_pipeline_monitor_create();

    automl->result = NULL;
    automl->is_fitted = 0;

    return automl;
}

int hala_automl_fit(
    hala_automl_t* automl,
    const hala_dataset_t* train_data,
    const hala_dataset_t* val_data
) {
    if (!automl || !train_data) return -1;

    // Analyze dataset characteristics
    hala_dataset_characteristics_t characteristics;
    if (hala_analyze_dataset(train_data, &characteristics) != 0) {
        return -1;
    }

    // Recommend algorithms based on dataset
    hala_model_type_t* recommended_models = NULL;
    double* confidence_scores = NULL;
    size_t n_models = 0;

    if (hala_recommend_algorithms(&characteristics, &recommended_models,
                                   &confidence_scores, &n_models) != 0) {
        return -1;
    }

    // Use meta-learning to warm start
    hala_meta_features_t meta_features;
    if (hala_extract_meta_features(train_data, &meta_features) == 0) {
        hala_model_config_t* recommended_configs = NULL;
        size_t n_configs = 0;
        hala_meta_learning_recommend(automl->meta_db, train_data,
                                     &recommended_configs, &n_configs);
        // Use recommended configs as starting point
        free(recommended_configs);
    }

    // Allocate result structure
    automl->result = (hala_automl_result_t*)malloc(sizeof(hala_automl_result_t));
    if (!automl->result) {
        free(recommended_models);
        free(confidence_scores);
        return -1;
    }

    automl->result->n_pipelines = 0;
    automl->result->all_pipelines = NULL;
    automl->result->scores = NULL;
    automl->result->best_pipeline = NULL;
    automl->result->total_trials = 0;
    automl->result->total_time = 0.0;

    // Perform pipeline search
    clock_t start_time = clock();

    if (hala_pipeline_search(train_data, automl->search_space,
                            &automl->config, automl->result) != 0) {
        free(recommended_models);
        free(confidence_scores);
        return -1;
    }

    clock_t end_time = clock();
    automl->result->total_time = (double)(end_time - start_time) / CLOCKS_PER_SEC;

    // Update meta-learning database
    if (automl->result->best_pipeline) {
        hala_meta_learning_entry_t entry;
        entry.meta_features = meta_features;
        entry.best_score = automl->result->best_pipeline->score;
        hala_meta_learning_db_add(automl->meta_db, &entry);
    }

    automl->is_fitted = 1;

    free(recommended_models);
    free(confidence_scores);

    return 0;
}

int hala_automl_predict(
    const hala_automl_t* automl,
    const double** X,
    size_t n_samples,
    double* predictions
) {
    if (!automl || !automl->is_fitted || !automl->result ||
        !automl->result->best_pipeline) {
        return -1;
    }

    return hala_pipeline_predict(automl->result->best_pipeline,
                                 X, n_samples, predictions);
}

int hala_automl_predict_proba(
    const hala_automl_t* automl,
    const double** X,
    size_t n_samples,
    double** probabilities
) {
    if (!automl || !automl->is_fitted || !automl->result ||
        !automl->result->best_pipeline) {
        return -1;
    }

    // Implementation depends on model type
    // For now, return error if not classification
    if (automl->config.task_type != HALA_TASK_CLASSIFICATION) {
        return -1;
    }

    // TODO: Implement probability prediction
    return 0;
}

const hala_pipeline_t* hala_automl_best_pipeline(
    const hala_automl_t* automl
) {
    if (!automl || !automl->result) return NULL;
    return automl->result->best_pipeline;
}

int hala_automl_get_all_pipelines(
    const hala_automl_t* automl,
    hala_pipeline_t*** pipelines,
    double** scores,
    size_t* n_pipelines
) {
    if (!automl || !automl->result || !pipelines || !scores || !n_pipelines) {
        return -1;
    }

    *pipelines = automl->result->all_pipelines;
    *scores = automl->result->scores;
    *n_pipelines = automl->result->n_pipelines;

    return 0;
}

int hala_automl_leaderboard(
    const hala_automl_t* automl,
    hala_pipeline_t*** pipelines,
    double** scores,
    size_t* n_pipelines
) {
    if (!automl || !automl->result) return -1;

    // Sort pipelines by score
    size_t n = automl->result->n_pipelines;

    // Create sorted indices
    int* indices = (int*)malloc(n * sizeof(int));
    if (!indices) return -1;

    for (size_t i = 0; i < n; i++) {
        indices[i] = i;
    }

    // Simple bubble sort (for demonstration)
    for (size_t i = 0; i < n - 1; i++) {
        for (size_t j = 0; j < n - i - 1; j++) {
            if (automl->result->scores[indices[j]] <
                automl->result->scores[indices[j + 1]]) {
                int temp = indices[j];
                indices[j] = indices[j + 1];
                indices[j + 1] = temp;
            }
        }
    }

    // Allocate sorted arrays
    *pipelines = (hala_pipeline_t**)malloc(n * sizeof(hala_pipeline_t*));
    *scores = (double*)malloc(n * sizeof(double));

    if (!*pipelines || !*scores) {
        free(indices);
        return -1;
    }

    for (size_t i = 0; i < n; i++) {
        (*pipelines)[i] = automl->result->all_pipelines[indices[i]];
        (*scores)[i] = automl->result->scores[indices[i]];
    }

    *n_pipelines = n;
    free(indices);

    return 0;
}

int hala_automl_save(
    const hala_automl_t* automl,
    const char* filename
) {
    if (!automl || !filename) return -1;

    FILE* fp = fopen(filename, "wb");
    if (!fp) return -1;

    // Write configuration
    fwrite(&automl->config, sizeof(hala_automl_config_t), 1, fp);

    // Write fitted flag
    fwrite(&automl->is_fitted, sizeof(int), 1, fp);

    // Write best pipeline if available
    if (automl->result && automl->result->best_pipeline) {
        int has_pipeline = 1;
        fwrite(&has_pipeline, sizeof(int), 1, fp);
        hala_pipeline_save(automl->result->best_pipeline, filename);
    } else {
        int has_pipeline = 0;
        fwrite(&has_pipeline, sizeof(int), 1, fp);
    }

    fclose(fp);
    return 0;
}

hala_automl_t* hala_automl_load(const char* filename) {
    if (!filename) return NULL;

    FILE* fp = fopen(filename, "rb");
    if (!fp) return NULL;

    hala_automl_t* automl = (hala_automl_t*)malloc(sizeof(hala_automl_t));
    if (!automl) {
        fclose(fp);
        return NULL;
    }

    // Read configuration
    if (fread(&automl->config, sizeof(hala_automl_config_t), 1, fp) != 1) {
        free(automl);
        fclose(fp);
        return NULL;
    }

    // Read fitted flag
    fread(&automl->is_fitted, sizeof(int), 1, fp);

    // Read pipeline if available
    int has_pipeline;
    fread(&has_pipeline, sizeof(int), 1, fp);

    if (has_pipeline) {
        automl->result = (hala_automl_result_t*)malloc(sizeof(hala_automl_result_t));
        if (automl->result) {
            automl->result->best_pipeline = hala_pipeline_load(filename);
        }
    } else {
        automl->result = NULL;
    }

    // Recreate other components
    automl->search_space = hala_create_default_search_space(automl->config.task_type);
    automl->meta_db = hala_meta_learning_db_create();
    automl->cache = hala_pipeline_cache_create(1024 * 1024 * 1024);
    automl->monitor = hala_pipeline_monitor_create();

    fclose(fp);
    return automl;
}

void hala_automl_destroy(hala_automl_t* automl) {
    if (!automl) return;

    if (automl->search_space) {
        hala_pipeline_search_space_destroy(automl->search_space);
    }

    if (automl->meta_db) {
        hala_meta_learning_db_destroy(automl->meta_db);
    }

    if (automl->cache) {
        hala_pipeline_cache_destroy(automl->cache);
    }

    if (automl->monitor) {
        hala_pipeline_monitor_destroy(automl->monitor);
    }

    if (automl->result) {
        if (automl->result->best_pipeline) {
            hala_pipeline_destroy(automl->result->best_pipeline);
        }
        if (automl->result->all_pipelines) {
            for (size_t i = 0; i < automl->result->n_pipelines; i++) {
                if (automl->result->all_pipelines[i]) {
                    hala_pipeline_destroy(automl->result->all_pipelines[i]);
                }
            }
            free(automl->result->all_pipelines);
        }
        if (automl->result->scores) {
            free(automl->result->scores);
        }
        free(automl->result);
    }

    free(automl);
}

// ============================================================================
// Quick Start Functions
// ============================================================================

int hala_auto_classify(
    const hala_dataset_t* train_data,
    const hala_dataset_t* test_data,
    double max_time_seconds,
    double** predictions,
    double* accuracy
) {
    if (!train_data || !test_data || !predictions || !accuracy) {
        return -1;
    }

    // Create default classification config
    hala_automl_config_t config = hala_automl_config_default(HALA_TASK_CLASSIFICATION);
    config.max_time_seconds = max_time_seconds;

    // Create AutoML system
    hala_automl_t* automl = hala_automl_create(&config);
    if (!automl) return -1;

    // Fit
    if (hala_automl_fit(automl, train_data, NULL) != 0) {
        hala_automl_destroy(automl);
        return -1;
    }

    // Predict
    *predictions = (double*)malloc(test_data->n_samples * sizeof(double));
    if (!*predictions) {
        hala_automl_destroy(automl);
        return -1;
    }

    if (hala_automl_predict(automl, (const double**)test_data->data,
                           test_data->n_samples, *predictions) != 0) {
        free(*predictions);
        hala_automl_destroy(automl);
        return -1;
    }

    // Calculate accuracy
    size_t correct = 0;
    for (size_t i = 0; i < test_data->n_samples; i++) {
        if (fabs((*predictions)[i] - test_data->target[i]) < 1e-6) {
            correct++;
        }
    }
    *accuracy = (double)correct / test_data->n_samples;

    hala_automl_destroy(automl);
    return 0;
}

int hala_auto_regress(
    const hala_dataset_t* train_data,
    const hala_dataset_t* test_data,
    double max_time_seconds,
    double** predictions,
    double* rmse
) {
    if (!train_data || !test_data || !predictions || !rmse) {
        return -1;
    }

    // Create default regression config
    hala_automl_config_t config = hala_automl_config_default(HALA_TASK_REGRESSION);
    config.max_time_seconds = max_time_seconds;

    // Create AutoML system
    hala_automl_t* automl = hala_automl_create(&config);
    if (!automl) return -1;

    // Fit
    if (hala_automl_fit(automl, train_data, NULL) != 0) {
        hala_automl_destroy(automl);
        return -1;
    }

    // Predict
    *predictions = (double*)malloc(test_data->n_samples * sizeof(double));
    if (!*predictions) {
        hala_automl_destroy(automl);
        return -1;
    }

    if (hala_automl_predict(automl, (const double**)test_data->data,
                           test_data->n_samples, *predictions) != 0) {
        free(*predictions);
        hala_automl_destroy(automl);
        return -1;
    }

    // Calculate RMSE
    double sum_squared_error = 0.0;
    for (size_t i = 0; i < test_data->n_samples; i++) {
        double error = (*predictions)[i] - test_data->target[i];
        sum_squared_error += error * error;
    }
    *rmse = sqrt(sum_squared_error / test_data->n_samples);

    hala_automl_destroy(automl);
    return 0;
}

// ============================================================================
// Configuration Helpers
// ============================================================================

hala_automl_config_t hala_automl_config_default(hala_task_type_t task_type) {
    hala_automl_config_t config;
    config.task_type = task_type;
    config.search_strategy = HALA_SEARCH_BAYESIAN;
    config.max_trials = 100;
    config.max_time_seconds = 3600.0;  // 1 hour
    config.n_folds = 5;
    config.enable_feature_engineering = 1;
    config.enable_ensemble = 1;
    config.enable_early_stopping = 1;
    config.early_stopping_rounds = 10;
    config.metric = hala_select_metric(task_type);
    return config;
}

hala_automl_config_t hala_automl_config_fast(hala_task_type_t task_type) {
    hala_automl_config_t config = hala_automl_config_default(task_type);
    config.search_strategy = HALA_SEARCH_RANDOM;
    config.max_trials = 20;
    config.max_time_seconds = 300.0;  // 5 minutes
    config.n_folds = 3;
    config.enable_feature_engineering = 0;
    config.enable_ensemble = 0;
    return config;
}

hala_automl_config_t hala_automl_config_accurate(hala_task_type_t task_type) {
    hala_automl_config_t config = hala_automl_config_default(task_type);
    config.search_strategy = HALA_SEARCH_BOHB;
    config.max_trials = 500;
    config.max_time_seconds = 7200.0;  // 2 hours
    config.n_folds = 10;
    config.enable_feature_engineering = 1;
    config.enable_ensemble = 1;
    return config;
}

hala_automl_config_t hala_automl_config_balanced(hala_task_type_t task_type) {
    return hala_automl_config_default(task_type);
}

// ============================================================================
// Dataset Utilities
// ============================================================================

hala_dataset_t* hala_dataset_create(
    double** data,
    double* target,
    size_t n_samples,
    size_t n_features
) {
    if (!data || !target) return NULL;

    hala_dataset_t* dataset = (hala_dataset_t*)malloc(sizeof(hala_dataset_t));
    if (!dataset) return NULL;

    dataset->data = data;
    dataset->target = target;
    dataset->n_samples = n_samples;
    dataset->n_features = n_features;
    dataset->features = NULL;
    dataset->task_type = HALA_TASK_CLASSIFICATION;

    return dataset;
}

void hala_dataset_destroy(hala_dataset_t* dataset) {
    if (!dataset) return;

    if (dataset->features) {
        for (size_t i = 0; i < dataset->n_features; i++) {
            if (dataset->features[i].name) {
                free(dataset->features[i].name);
            }
        }
        free(dataset->features);
    }

    free(dataset);
}

// ============================================================================
// Version and Info
// ============================================================================

const char* hala_automl_version(void) {
    return "1.0.0";
}

const char* hala_automl_build_info(void) {
    return "HaLa AutoML v1.0.0 - Built with C99";
}

const char* hala_select_metric(hala_task_type_t task_type) {
    switch (task_type) {
        case HALA_TASK_CLASSIFICATION:
            return "accuracy";
        case HALA_TASK_REGRESSION:
            return "rmse";
        case HALA_TASK_CLUSTERING:
            return "silhouette";
        case HALA_TASK_RANKING:
            return "ndcg";
        case HALA_TASK_TIME_SERIES:
            return "mape";
        case HALA_TASK_ANOMALY_DETECTION:
            return "auc";
        default:
            return "accuracy";
    }
}
