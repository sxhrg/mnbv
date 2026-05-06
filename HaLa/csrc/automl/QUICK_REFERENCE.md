# HaLa AutoML - Quick Reference

## Quick Start

### One-Line Classification
```c
#include "automl.h"

double* predictions;
double accuracy;
hala_auto_classify(train_data, test_data, 300.0, &predictions, &accuracy);
printf("Accuracy: %.4f\n", accuracy);
```

### One-Line Regression
```c
#include "automl.h"

double* predictions;
double rmse;
hala_auto_regress(train_data, test_data, 300.0, &predictions, &rmse);
printf("RMSE: %.4f\n", rmse);
```

## Configuration Presets

```c
// Fast (5 minutes, 20 trials)
hala_automl_config_t config = hala_automl_config_fast(HALA_TASK_CLASSIFICATION);

// Default (1 hour, 100 trials)
hala_automl_config_t config = hala_automl_config_default(HALA_TASK_CLASSIFICATION);

// Accurate (2 hours, 500 trials)
hala_automl_config_t config = hala_automl_config_accurate(HALA_TASK_CLASSIFICATION);
```

## Feature Engineering

### Feature Selection
```c
// Create selector
hala_feature_selector_t* selector = 
    hala_feature_selector_create(HALA_FEATURE_SELECT_FILTER, 10);

// Fit and transform
hala_feature_selector_fit(selector, dataset);
hala_feature_selector_transform(selector, input, output);

// Cleanup
hala_feature_selector_destroy(selector);
```

### Feature Scaling
```c
// Standardization (z-score)
hala_scaler_t* scaler = hala_scaler_create(HALA_TRANSFORM_STANDARDIZE);
hala_scaler_fit(scaler, dataset);
hala_scaler_transform(scaler, input, output);
hala_scaler_destroy(scaler);

// Normalization (min-max)
hala_scaler_t* scaler = hala_scaler_create(HALA_TRANSFORM_NORMALIZE);
```

### Polynomial Features
```c
hala_poly_features_t* poly = hala_poly_features_create(2, 1);
hala_poly_features_fit_transform(poly, input, output);
hala_poly_features_destroy(poly);
```

## Full AutoML Workflow

```c
// 1. Create configuration
hala_automl_config_t config = hala_automl_config_default(HALA_TASK_CLASSIFICATION);
config.max_time_seconds = 3600.0;
config.enable_feature_engineering = 1;
config.enable_ensemble = 1;

// 2. Create AutoML system
hala_automl_t* automl = hala_automl_create(&config);

// 3. Fit on data
hala_automl_fit(automl, train_data, val_data);

// 4. Get best pipeline
const hala_pipeline_t* best = hala_automl_best_pipeline(automl);
printf("Best score: %.4f\n", best->score);

// 5. Make predictions
double* predictions = malloc(test_data->n_samples * sizeof(double));
hala_automl_predict(automl, test_data->data, test_data->n_samples, predictions);

// 6. Get feature importance
double* importances;
char** feature_names;
size_t n_features;
hala_automl_feature_importance(automl, &importances, &feature_names, &n_features);

// 7. Save model
hala_automl_save(automl, "model.automl");

// 8. Cleanup
free(predictions);
hala_automl_destroy(automl);
```

## Dataset Management

```c
// Create dataset
hala_dataset_t* dataset = hala_dataset_create(data, target, n_samples, n_features);

// Load from file
hala_dataset_t* dataset = hala_dataset_load("data.csv", "csv");

// Split dataset
hala_dataset_t* train_data;
hala_dataset_t* test_data;
hala_dataset_split(dataset, 0.8, &train_data, &test_data, 42);

// Destroy dataset
hala_dataset_destroy(dataset);
```

## Task Types

```c
HALA_TASK_CLASSIFICATION      // Binary/multi-class classification
HALA_TASK_REGRESSION          // Regression
HALA_TASK_CLUSTERING          // Clustering
HALA_TASK_RANKING             // Learning to rank
HALA_TASK_TIME_SERIES         // Time series forecasting
HALA_TASK_ANOMALY_DETECTION   // Anomaly detection
```

## Search Strategies

```c
HALA_SEARCH_GRID              // Grid search
HALA_SEARCH_RANDOM            // Random search
HALA_SEARCH_BAYESIAN          // Bayesian optimization
HALA_SEARCH_EVOLUTIONARY      // Evolutionary algorithms
HALA_SEARCH_HYPERBAND         // Hyperband
HALA_SEARCH_BOHB              // BOHB (Bayesian + Hyperband)
```

## Model Types

```c
// Classification & Regression
HALA_MODEL_LINEAR_REGRESSION
HALA_MODEL_LOGISTIC_REGRESSION
HALA_MODEL_DECISION_TREE
HALA_MODEL_RANDOM_FOREST
HALA_MODEL_GRADIENT_BOOSTING
HALA_MODEL_SVM
HALA_MODEL_KNN
HALA_MODEL_NAIVE_BAYES
HALA_MODEL_NEURAL_NETWORK
HALA_MODEL_XGB
HALA_MODEL_LIGHTGBM
HALA_MODEL_CATBOOST
```

## Ensemble Methods

```c
HALA_ENSEMBLE_VOTING          // Voting ensemble
HALA_ENSEMBLE_BAGGING         // Bagging
HALA_ENSEMBLE_BOOSTING        // Boosting
HALA_ENSEMBLE_STACKING        // Stacking
HALA_ENSEMBLE_BLENDING        // Blending
```

## Feature Selection Methods

```c
HALA_FEATURE_SELECT_FILTER    // Filter methods
HALA_FEATURE_SELECT_WRAPPER   // Wrapper methods
HALA_FEATURE_SELECT_EMBEDDED  // Embedded methods
HALA_FEATURE_SELECT_HYBRID    // Hybrid approach
```

## Transformation Types

```c
HALA_TRANSFORM_NORMALIZE      // Min-max normalization
HALA_TRANSFORM_STANDARDIZE    // Z-score standardization
HALA_TRANSFORM_LOG            // Log transformation
HALA_TRANSFORM_SQRT           // Square root transformation
HALA_TRANSFORM_BOX_COX        // Box-Cox transformation
HALA_TRANSFORM_YEO_JOHNSON    // Yeo-Johnson transformation
HALA_TRANSFORM_QUANTILE       // Quantile transformation
HALA_TRANSFORM_POWER          // Power transformation
```

## Encoding Methods

```c
HALA_ENCODE_ONE_HOT           // One-hot encoding
HALA_ENCODE_LABEL             // Label encoding
HALA_ENCODE_ORDINAL           // Ordinal encoding
HALA_ENCODE_TARGET            // Target encoding
HALA_ENCODE_FREQUENCY         // Frequency encoding
HALA_ENCODE_BINARY            // Binary encoding
HALA_ENCODE_HASH              // Hash encoding
```

## Common Metrics

### Classification
- `"accuracy"` - Classification accuracy
- `"precision"` - Precision score
- `"recall"` - Recall score
- `"f1"` - F1 score
- `"auc"` - AUC-ROC score

### Regression
- `"mse"` - Mean Squared Error
- `"rmse"` - Root Mean Squared Error
- `"mae"` - Mean Absolute Error
- `"r2"` - R² score
- `"mape"` - Mean Absolute Percentage Error

## Error Handling

All functions return `int` status codes:
- `0` - Success
- `-1` - Error

Always check return values:
```c
if (hala_automl_fit(automl, train_data, val_data) != 0) {
    fprintf(stderr, "AutoML fit failed\n");
    return -1;
}
```

## Memory Management

Always destroy objects when done:
```c
hala_automl_destroy(automl);
hala_dataset_destroy(dataset);
hala_feature_selector_destroy(selector);
hala_scaler_destroy(scaler);
hala_encoder_destroy(encoder);
```

## Building

```bash
mkdir build && cd build
cmake ..
make
```

Link with:
```cmake
target_link_libraries(your_target hala_automl)
```

## Version Info

```c
const char* version = hala_automl_version();
const char* build_info = hala_automl_build_info();
```

## Files

- `automl.h` - Main AutoML interface
- `automl_types.h` - Type definitions
- `feature_engineering.h` - Feature engineering
- `model_selection.h` - Model selection
- `ensemble_learning.h` - Ensemble methods
- `pipeline_optimization.h` - Pipeline optimization
- `automl_applications.h` - Domain applications

## Examples

See `example.c` for comprehensive examples including:
- Classification
- Regression
- Feature engineering
- Custom configurations

## Documentation

- `README.md` - Full documentation
- `IMPLEMENTATION_SUMMARY.md` - Implementation details
- `QUICK_REFERENCE.md` - This file
