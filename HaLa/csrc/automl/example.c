#include "automl.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// Generate synthetic dataset for demonstration
hala_dataset_t* generate_synthetic_data(size_t n_samples, size_t n_features, int classification) {
    hala_dataset_t* dataset = (hala_dataset_t*)malloc(sizeof(hala_dataset_t));
    if (!dataset) return NULL;

    dataset->n_samples = n_samples;
    dataset->n_features = n_features;
    dataset->task_type = classification ? HALA_TASK_CLASSIFICATION : HALA_TASK_REGRESSION;

    // Allocate data
    dataset->data = (double**)malloc(n_samples * sizeof(double*));
    dataset->target = (double*)malloc(n_samples * sizeof(double));

    if (!dataset->data || !dataset->target) {
        free(dataset);
        return NULL;
    }

    srand(time(NULL));

    for (size_t i = 0; i < n_samples; i++) {
        dataset->data[i] = (double*)malloc(n_features * sizeof(double));
        if (!dataset->data[i]) {
            for (size_t j = 0; j < i; j++) free(dataset->data[j]);
            free(dataset->data);
            free(dataset->target);
            free(dataset);
            return NULL;
        }

        // Generate random features
        for (size_t j = 0; j < n_features; j++) {
            dataset->data[i][j] = ((double)rand() / RAND_MAX) * 10.0 - 5.0;
        }

        // Generate target
        if (classification) {
            // Binary classification based on first two features
            dataset->target[i] = (dataset->data[i][0] + dataset->data[i][1] > 0) ? 1.0 : 0.0;
        } else {
            // Regression: linear combination with noise
            dataset->target[i] = 0.0;
            for (size_t j = 0; j < n_features; j++) {
                dataset->target[i] += dataset->data[i][j] * (j + 1);
            }
            dataset->target[i] += ((double)rand() / RAND_MAX) * 2.0 - 1.0; // Add noise
        }
    }

    return dataset;
}

void example_classification() {
    printf("=== Classification Example ===\n\n");

    // Generate synthetic classification data
    printf("Generating synthetic classification dataset...\n");
    hala_dataset_t* train_data = generate_synthetic_data(1000, 10, 1);
    hala_dataset_t* test_data = generate_synthetic_data(200, 10, 1);

    if (!train_data || !test_data) {
        printf("Failed to generate data\n");
        return;
    }

    printf("Train samples: %zu, Features: %zu\n", train_data->n_samples, train_data->n_features);
    printf("Test samples: %zu\n\n", test_data->n_samples);

    // Create AutoML configuration
    printf("Creating AutoML configuration...\n");
    hala_automl_config_t config = hala_automl_config_fast(HALA_TASK_CLASSIFICATION);
    config.max_time_seconds = 60.0;  // 1 minute
    config.max_trials = 10;

    // Create AutoML system
    printf("Creating AutoML system...\n");
    hala_automl_t* automl = hala_automl_create(&config);
    if (!automl) {
        printf("Failed to create AutoML system\n");
        hala_dataset_destroy(train_data);
        hala_dataset_destroy(test_data);
        return;
    }

    // Fit AutoML
    printf("Fitting AutoML (this may take a minute)...\n");
    clock_t start = clock();
    int status = hala_automl_fit(automl, train_data, NULL);
    clock_t end = clock();
    double elapsed = (double)(end - start) / CLOCKS_PER_SEC;

    if (status != 0) {
        printf("AutoML fit failed\n");
        hala_automl_destroy(automl);
        hala_dataset_destroy(train_data);
        hala_dataset_destroy(test_data);
        return;
    }

    printf("Training completed in %.2f seconds\n\n", elapsed);

    // Get best pipeline
    const hala_pipeline_t* best_pipeline = hala_automl_best_pipeline(automl);
    if (best_pipeline) {
        printf("Best pipeline score: %.4f\n", best_pipeline->score);
        printf("Training time: %.2f seconds\n", best_pipeline->training_time);
        printf("Memory usage: %zu bytes\n\n", best_pipeline->memory_usage);
    }

    // Make predictions
    printf("Making predictions on test set...\n");
    double* predictions = (double*)malloc(test_data->n_samples * sizeof(double));
    if (predictions) {
        status = hala_automl_predict(automl, (const double**)test_data->data,
                                     test_data->n_samples, predictions);

        if (status == 0) {
            // Calculate accuracy
            size_t correct = 0;
            for (size_t i = 0; i < test_data->n_samples; i++) {
                if ((predictions[i] > 0.5 && test_data->target[i] > 0.5) ||
                    (predictions[i] <= 0.5 && test_data->target[i] <= 0.5)) {
                    correct++;
                }
            }
            double accuracy = (double)correct / test_data->n_samples;
            printf("Test accuracy: %.4f (%zu/%zu correct)\n\n",
                   accuracy, correct, test_data->n_samples);
        }

        free(predictions);
    }

    // Get leaderboard
    printf("Top models:\n");
    hala_pipeline_t** pipelines;
    double* scores;
    size_t n_pipelines;
    if (hala_automl_leaderboard(automl, &pipelines, &scores, &n_pipelines) == 0) {
        for (size_t i = 0; i < (n_pipelines < 5 ? n_pipelines : 5); i++) {
            printf("%zu. Score: %.4f\n", i + 1, scores[i]);
        }
        free(pipelines);
        free(scores);
    }

    // Cleanup
    hala_automl_destroy(automl);
    hala_dataset_destroy(train_data);
    hala_dataset_destroy(test_data);

    printf("\nClassification example completed!\n\n");
}

void example_regression() {
    printf("=== Regression Example ===\n\n");

    // Generate synthetic regression data
    printf("Generating synthetic regression dataset...\n");
    hala_dataset_t* train_data = generate_synthetic_data(1000, 5, 0);
    hala_dataset_t* test_data = generate_synthetic_data(200, 5, 0);

    if (!train_data || !test_data) {
        printf("Failed to generate data\n");
        return;
    }

    printf("Train samples: %zu, Features: %zu\n", train_data->n_samples, train_data->n_features);
    printf("Test samples: %zu\n\n", test_data->n_samples);

    // Use quick start function
    printf("Running AutoML regression...\n");
    double* predictions;
    double rmse;

    clock_t start = clock();
    int status = hala_auto_regress(train_data, test_data, 60.0, &predictions, &rmse);
    clock_t end = clock();
    double elapsed = (double)(end - start) / CLOCKS_PER_SEC;

    if (status == 0) {
        printf("Training completed in %.2f seconds\n", elapsed);
        printf("Test RMSE: %.4f\n\n", rmse);

        // Show some predictions
        printf("Sample predictions (first 10):\n");
        printf("%-15s %-15s %-15s\n", "Predicted", "Actual", "Error");
        printf("-----------------------------------------------\n");
        for (size_t i = 0; i < (test_data->n_samples < 10 ? test_data->n_samples : 10); i++) {
            double error = predictions[i] - test_data->target[i];
            printf("%-15.4f %-15.4f %-15.4f\n",
                   predictions[i], test_data->target[i], error);
        }

        free(predictions);
    } else {
        printf("AutoML regression failed\n");
    }

    // Cleanup
    hala_dataset_destroy(train_data);
    hala_dataset_destroy(test_data);

    printf("\nRegression example completed!\n\n");
}

void example_feature_engineering() {
    printf("=== Feature Engineering Example ===\n\n");

    // Generate data
    printf("Generating dataset...\n");
    hala_dataset_t* dataset = generate_synthetic_data(500, 20, 1);
    if (!dataset) {
        printf("Failed to generate data\n");
        return;
    }

    printf("Original features: %zu\n\n", dataset->n_features);

    // Feature selection
    printf("Performing feature selection...\n");
    hala_feature_selector_t* selector =
        hala_feature_selector_create(HALA_FEATURE_SELECT_FILTER, 10);

    if (selector && hala_feature_selector_fit(selector, dataset) == 0) {
        printf("Selected top 10 features\n");
        printf("Feature scores:\n");
        for (size_t i = 0; i < 10; i++) {
            printf("  Feature %d: %.4f\n",
                   selector->selected_indices[i],
                   selector->scores[selector->selected_indices[i]]);
        }
        printf("\n");

        hala_dataset_t selected_data;
        if (hala_feature_selector_transform(selector, dataset, &selected_data) == 0) {
            printf("Transformed dataset features: %zu\n\n", selected_data.n_features);

            // Feature scaling
            printf("Applying standardization...\n");
            hala_scaler_t* scaler = hala_scaler_create(HALA_TRANSFORM_STANDARDIZE);
            if (scaler && hala_scaler_fit(scaler, &selected_data) == 0) {
                hala_dataset_t scaled_data;
                if (hala_scaler_transform(scaler, &selected_data, &scaled_data) == 0) {
                    printf("Data standardized (mean=0, std=1)\n");
                    printf("Sample statistics for first feature:\n");

                    double mean = 0.0, std = 0.0;
                    for (size_t i = 0; i < scaled_data.n_samples; i++) {
                        mean += scaled_data.data[i][0];
                    }
                    mean /= scaled_data.n_samples;

                    for (size_t i = 0; i < scaled_data.n_samples; i++) {
                        double diff = scaled_data.data[i][0] - mean;
                        std += diff * diff;
                    }
                    std = sqrt(std / scaled_data.n_samples);

                    printf("  Mean: %.6f\n", mean);
                    printf("  Std: %.6f\n\n", std);

                    // Polynomial features
                    printf("Creating polynomial features (degree 2)...\n");
                    hala_poly_features_t* poly = hala_poly_features_create(2, 1);
                    if (poly) {
                        hala_dataset_t poly_data;
                        if (hala_poly_features_fit_transform(poly, &scaled_data, &poly_data) == 0) {
                            printf("Polynomial features created\n");
                            printf("Original features: %zu\n", scaled_data.n_features);
                            printf("Polynomial features: %zu\n", poly_data.n_features);

                            // Cleanup poly data
                            for (size_t i = 0; i < poly_data.n_samples; i++) {
                                free(poly_data.data[i]);
                            }
                            free(poly_data.data);
                            free(poly_data.target);
                        }
                        hala_poly_features_destroy(poly);
                    }

                    // Cleanup scaled data
                    for (size_t i = 0; i < scaled_data.n_samples; i++) {
                        free(scaled_data.data[i]);
                    }
                    free(scaled_data.data);
                    free(scaled_data.target);
                }
                hala_scaler_destroy(scaler);
            }

            // Cleanup selected data
            for (size_t i = 0; i < selected_data.n_samples; i++) {
                free(selected_data.data[i]);
            }
            free(selected_data.data);
            free(selected_data.target);
        }

        hala_feature_selector_destroy(selector);
    }

    // Cleanup
    hala_dataset_destroy(dataset);

    printf("\nFeature engineering example completed!\n\n");
}

int main(int argc, char** argv) {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║          HaLa AutoML - Comprehensive Examples             ║\n");
    printf("║                      Version 1.0.0                         ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    printf("\n");

    // Run examples
    example_classification();
    printf("────────────────────────────────────────────────────────────\n\n");

    example_regression();
    printf("────────────────────────────────────────────────────────────\n\n");

    example_feature_engineering();
    printf("────────────────────────────────────────────────────────────\n\n");

    printf("All examples completed successfully!\n");
    printf("AutoML version: %s\n", hala_automl_version());
    printf("Build info: %s\n\n", hala_automl_build_info());

    return 0;
}
