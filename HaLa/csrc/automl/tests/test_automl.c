#include "automl.h"
#include "feature_engineering.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>

// Test utilities
#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "FAIL: %s\n", message); \
            return -1; \
        } \
    } while(0)

#define TEST_PASS(name) \
    printf("PASS: %s\n", name)

// Generate simple test dataset
hala_dataset_t* create_test_dataset(size_t n_samples, size_t n_features) {
    hala_dataset_t* dataset = (hala_dataset_t*)malloc(sizeof(hala_dataset_t));
    dataset->n_samples = n_samples;
    dataset->n_features = n_features;
    dataset->data = (double**)malloc(n_samples * sizeof(double*));
    dataset->target = (double*)malloc(n_samples * sizeof(double));

    for (size_t i = 0; i < n_samples; i++) {
        dataset->data[i] = (double*)malloc(n_features * sizeof(double));
        for (size_t j = 0; j < n_features; j++) {
            dataset->data[i][j] = (double)(i + j);
        }
        dataset->target[i] = (double)(i % 2);
    }

    return dataset;
}

void destroy_test_dataset(hala_dataset_t* dataset) {
    if (!dataset) return;
    for (size_t i = 0; i < dataset->n_samples; i++) {
        free(dataset->data[i]);
    }
    free(dataset->data);
    free(dataset->target);
    free(dataset);
}

// Test 1: AutoML creation and destruction
int test_automl_create_destroy() {
    hala_automl_config_t config = hala_automl_config_default(HALA_TASK_CLASSIFICATION);
    hala_automl_t* automl = hala_automl_create(&config);

    TEST_ASSERT(automl != NULL, "AutoML creation failed");
    TEST_ASSERT(automl->search_space != NULL, "Search space not initialized");
    TEST_ASSERT(automl->is_fitted == 0, "AutoML should not be fitted initially");

    hala_automl_destroy(automl);
    TEST_PASS("test_automl_create_destroy");
    return 0;
}

// Test 2: Dataset creation and destruction
int test_dataset_create_destroy() {
    hala_dataset_t* dataset = create_test_dataset(100, 10);

    TEST_ASSERT(dataset != NULL, "Dataset creation failed");
    TEST_ASSERT(dataset->n_samples == 100, "Incorrect number of samples");
    TEST_ASSERT(dataset->n_features == 10, "Incorrect number of features");
    TEST_ASSERT(dataset->data != NULL, "Data not allocated");
    TEST_ASSERT(dataset->target != NULL, "Target not allocated");

    destroy_test_dataset(dataset);
    TEST_PASS("test_dataset_create_destroy");
    return 0;
}

// Test 3: Feature selector creation
int test_feature_selector() {
    hala_feature_selector_t* selector =
        hala_feature_selector_create(HALA_FEATURE_SELECT_FILTER, 5);

    TEST_ASSERT(selector != NULL, "Feature selector creation failed");
    TEST_ASSERT(selector->method == HALA_FEATURE_SELECT_FILTER, "Incorrect method");
    TEST_ASSERT(selector->n_features_to_select == 5, "Incorrect n_features");

    hala_feature_selector_destroy(selector);
    TEST_PASS("test_feature_selector");
    return 0;
}

// Test 4: Feature selector fit and transform
int test_feature_selector_fit_transform() {
    hala_dataset_t* dataset = create_test_dataset(100, 10);
    hala_feature_selector_t* selector =
        hala_feature_selector_create(HALA_FEATURE_SELECT_FILTER, 5);

    int status = hala_feature_selector_fit(selector, dataset);
    TEST_ASSERT(status == 0, "Feature selector fit failed");
    TEST_ASSERT(selector->scores != NULL, "Scores not computed");
    TEST_ASSERT(selector->selected_indices != NULL, "Indices not selected");

    hala_dataset_t output;
    status = hala_feature_selector_transform(selector, dataset, &output);
    TEST_ASSERT(status == 0, "Feature selector transform failed");
    TEST_ASSERT(output.n_features == 5, "Incorrect output features");
    TEST_ASSERT(output.n_samples == dataset->n_samples, "Incorrect output samples");

    // Cleanup
    for (size_t i = 0; i < output.n_samples; i++) {
        free(output.data[i]);
    }
    free(output.data);
    free(output.target);

    hala_feature_selector_destroy(selector);
    destroy_test_dataset(dataset);
    TEST_PASS("test_feature_selector_fit_transform");
    return 0;
}

// Test 5: Scaler creation and fit
int test_scaler() {
    hala_dataset_t* dataset = create_test_dataset(100, 5);
    hala_scaler_t* scaler = hala_scaler_create(HALA_TRANSFORM_STANDARDIZE);

    TEST_ASSERT(scaler != NULL, "Scaler creation failed");

    int status = hala_scaler_fit(scaler, dataset);
    TEST_ASSERT(status == 0, "Scaler fit failed");
    TEST_ASSERT(scaler->means != NULL, "Means not computed");
    TEST_ASSERT(scaler->stds != NULL, "Stds not computed");

    hala_scaler_destroy(scaler);
    destroy_test_dataset(dataset);
    TEST_PASS("test_scaler");
    return 0;
}

// Test 6: Scaler transform
int test_scaler_transform() {
    hala_dataset_t* dataset = create_test_dataset(100, 5);
    hala_scaler_t* scaler = hala_scaler_create(HALA_TRANSFORM_STANDARDIZE);

    hala_scaler_fit(scaler, dataset);

    hala_dataset_t output;
    int status = hala_scaler_transform(scaler, dataset, &output);
    TEST_ASSERT(status == 0, "Scaler transform failed");
    TEST_ASSERT(output.n_samples == dataset->n_samples, "Incorrect output samples");
    TEST_ASSERT(output.n_features == dataset->n_features, "Incorrect output features");

    // Check that mean is approximately 0 for first feature
    double mean = 0.0;
    for (size_t i = 0; i < output.n_samples; i++) {
        mean += output.data[i][0];
    }
    mean /= output.n_samples;
    TEST_ASSERT(fabs(mean) < 1e-10, "Mean not close to 0 after standardization");

    // Cleanup
    for (size_t i = 0; i < output.n_samples; i++) {
        free(output.data[i]);
    }
    free(output.data);
    free(output.target);

    hala_scaler_destroy(scaler);
    destroy_test_dataset(dataset);
    TEST_PASS("test_scaler_transform");
    return 0;
}

// Test 7: Polynomial features
int test_polynomial_features() {
    hala_dataset_t* dataset = create_test_dataset(50, 3);
    hala_poly_features_t* poly = hala_poly_features_create(2, 1);

    TEST_ASSERT(poly != NULL, "Polynomial features creation failed");

    hala_dataset_t output;
    int status = hala_poly_features_fit_transform(poly, dataset, &output);
    TEST_ASSERT(status == 0, "Polynomial features transform failed");
    TEST_ASSERT(output.n_samples == dataset->n_samples, "Incorrect output samples");
    TEST_ASSERT(output.n_features > dataset->n_features, "Features not expanded");

    // Cleanup
    for (size_t i = 0; i < output.n_samples; i++) {
        free(output.data[i]);
    }
    free(output.data);
    free(output.target);

    hala_poly_features_destroy(poly);
    destroy_test_dataset(dataset);
    TEST_PASS("test_polynomial_features");
    return 0;
}

// Test 8: Configuration presets
int test_config_presets() {
    hala_automl_config_t fast = hala_automl_config_fast(HALA_TASK_CLASSIFICATION);
    TEST_ASSERT(fast.max_trials == 20, "Fast config incorrect trials");
    TEST_ASSERT(fast.max_time_seconds == 300.0, "Fast config incorrect time");

    hala_automl_config_t default_cfg = hala_automl_config_default(HALA_TASK_CLASSIFICATION);
    TEST_ASSERT(default_cfg.max_trials == 100, "Default config incorrect trials");
    TEST_ASSERT(default_cfg.max_time_seconds == 3600.0, "Default config incorrect time");

    hala_automl_config_t accurate = hala_automl_config_accurate(HALA_TASK_CLASSIFICATION);
    TEST_ASSERT(accurate.max_trials == 500, "Accurate config incorrect trials");
    TEST_ASSERT(accurate.max_time_seconds == 7200.0, "Accurate config incorrect time");

    TEST_PASS("test_config_presets");
    return 0;
}

// Test 9: AutoML version info
int test_version_info() {
    const char* version = hala_automl_version();
    TEST_ASSERT(version != NULL, "Version string is NULL");

    const char* build_info = hala_automl_build_info();
    TEST_ASSERT(build_info != NULL, "Build info is NULL");

    TEST_PASS("test_version_info");
    return 0;
}

// Test 10: Encoder creation
int test_encoder() {
    hala_encoder_t* encoder = hala_encoder_create(HALA_ENCODE_ONE_HOT);

    TEST_ASSERT(encoder != NULL, "Encoder creation failed");
    TEST_ASSERT(encoder->method == HALA_ENCODE_ONE_HOT, "Incorrect encoding method");

    hala_encoder_destroy(encoder);
    TEST_PASS("test_encoder");
    return 0;
}

// Main test runner
int main() {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║              HaLa AutoML - Test Suite                     ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    printf("\n");

    int failed = 0;

    // Run tests
    if (test_automl_create_destroy() != 0) failed++;
    if (test_dataset_create_destroy() != 0) failed++;
    if (test_feature_selector() != 0) failed++;
    if (test_feature_selector_fit_transform() != 0) failed++;
    if (test_scaler() != 0) failed++;
    if (test_scaler_transform() != 0) failed++;
    if (test_polynomial_features() != 0) failed++;
    if (test_config_presets() != 0) failed++;
    if (test_version_info() != 0) failed++;
    if (test_encoder() != 0) failed++;

    printf("\n");
    printf("════════════════════════════════════════════════════════════\n");
    if (failed == 0) {
        printf("✓ All tests passed!\n");
    } else {
        printf("✗ %d test(s) failed\n", failed);
    }
    printf("════════════════════════════════════════════════════════════\n");
    printf("\n");

    return failed;
}
