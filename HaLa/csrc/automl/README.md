# HaLa AutoML Module

Comprehensive Automated Machine Learning (AutoML) system for the HaLa project.

## Overview

The HaLa AutoML module provides a complete end-to-end automated machine learning pipeline that handles:

- **Feature Engineering**: Automated feature selection, construction, transformation, encoding, and interaction detection
- **Model Selection**: Algorithm recommendation, hyperparameter optimization, meta-learning, and transfer learning
- **Ensemble Learning**: Voting, bagging, boosting, stacking, and blending with automatic ensemble construction
- **Pipeline Optimization**: End-to-end pipeline search, pruning, caching, and incremental learning
- **Domain Applications**: Specialized AutoML for tabular, time series, text, image, and multi-modal data

## Features

### Feature Engineering Automation

#### Feature Selection
- **Filter Methods**: Correlation, chi-square, mutual information
- **Wrapper Methods**: Recursive Feature Elimination (RFE), forward/backward selection
- **Embedded Methods**: L1 regularization, tree-based importance
- **Hybrid Approaches**: Combining multiple selection strategies

#### Feature Construction
- Polynomial features with configurable degree
- Feature interactions (pairwise and higher-order)
- Arithmetic combinations (+, -, *, /)
- Aggregation features for grouped data

#### Feature Transformation
- Normalization (min-max scaling)
- Standardization (z-score)
- Log, square root, power transformations
- Box-Cox and Yeo-Johnson transformations
- Quantile transformation

#### Feature Encoding
- One-hot encoding
- Label encoding
- Ordinal encoding
- Target encoding
- Frequency encoding
- Binary encoding
- Hash encoding

### Model Selection

#### Algorithm Recommendation
- Dataset characteristic analysis
- Automatic algorithm recommendation based on data properties
- Suitability scoring for different model types

#### Hyperparameter Optimization
- Grid search
- Random search
- Bayesian optimization
- Hyperband
- BOHB (Bayesian Optimization + Hyperband)

#### Meta-Learning
- Meta-feature extraction
- Meta-learning database for knowledge transfer
- Model configuration recommendation based on similar datasets

#### Transfer Learning
- Task similarity measurement
- Source task selection
- Multiple transfer strategies (fine-tuning, feature extraction, multi-task, domain adaptation)

### Ensemble Learning

#### Ensemble Methods
- **Voting**: Hard, soft, and weighted voting
- **Bagging**: Bootstrap aggregating with out-of-bag scoring
- **Boosting**: AdaBoost, Gradient Boosting, XGBoost, LightGBM, CatBoost
- **Stacking**: Multi-level stacking with cross-validation
- **Blending**: Holdout-based ensemble

#### Automated Ensemble Construction
- Greedy ensemble selection
- Diversity-based selection
- Ensemble pruning and reduction
- Model fusion strategies

### Pipeline Optimization

#### End-to-End Pipeline Search
- Configurable search spaces
- Multiple search strategies
- Evolutionary pipeline optimization
- Multi-objective optimization

#### Pipeline Management
- Pipeline validation and compatibility checking
- Memory and time estimation
- Pipeline simplification and pruning
- Incremental pipeline for streaming data

#### Pipeline Caching
- Intermediate result caching
- LRU eviction policy
- Memory-aware caching

### Applications

#### Tabular Data AutoML
- Automatic type detection
- Missing value handling
- Outlier detection and handling
- Class imbalance handling
- Feature importance analysis

#### Time Series AutoML
- Forecasting (ARIMA, SARIMA, Prophet, LSTM, Transformer)
- Anomaly detection
- Time series decomposition
- Seasonality and trend detection

#### Text AutoML
- Text preprocessing (tokenization, stemming, lemmatization)
- Multiple vectorization methods (BoW, TF-IDF, Word2Vec, BERT)
- Classification, sentiment analysis, NER
- Feature importance for text

#### Image AutoML
- Image classification
- Object detection
- Semantic segmentation
- Transfer learning with pre-trained models
- Data augmentation

#### Multi-Modal AutoML
- Fusion of multiple data modalities
- Cross-modal attention
- Early, late, and hybrid fusion strategies

## Usage

### Quick Start

```c
#include "automl.h"

// Classification example
int main() {
    // Load data
    hala_dataset_t* train_data = hala_dataset_load("train.csv", "csv");
    hala_dataset_t* test_data = hala_dataset_load("test.csv", "csv");
    
    // One-line AutoML
    double* predictions;
    double accuracy;
    hala_auto_classify(train_data, test_data, 300.0, &predictions, &accuracy);
    
    printf("Accuracy: %.4f\n", accuracy);
    
    free(predictions);
    hala_dataset_destroy(train_data);
    hala_dataset_destroy(test_data);
    return 0;
}
```

### Advanced Usage

```c
#include "automl.h"

int main() {
    // Create custom configuration
    hala_automl_config_t config = hala_automl_config_default(HALA_TASK_CLASSIFICATION);
    config.search_strategy = HALA_SEARCH_BAYESIAN;
    config.max_trials = 100;
    config.max_time_seconds = 3600.0;
    config.enable_feature_engineering = 1;
    config.enable_ensemble = 1;
    
    // Create AutoML system
    hala_automl_t* automl = hala_automl_create(&config);
    
    // Load data
    hala_dataset_t* train_data = hala_dataset_load("train.csv", "csv");
    hala_dataset_t* val_data = hala_dataset_load("val.csv", "csv");
    
    // Fit AutoML
    hala_automl_fit(automl, train_data, val_data);
    
    // Get best pipeline
    const hala_pipeline_t* best_pipeline = hala_automl_best_pipeline(automl);
    
    // Get leaderboard
    hala_pipeline_t** pipelines;
    double* scores;
    size_t n_pipelines;
    hala_automl_leaderboard(automl, &pipelines, &scores, &n_pipelines);
    
    printf("Top 5 models:\n");
    for (size_t i = 0; i < (n_pipelines < 5 ? n_pipelines : 5); i++) {
        printf("%zu. Score: %.4f\n", i + 1, scores[i]);
    }
    
    // Make predictions
    double* predictions = malloc(val_data->n_samples * sizeof(double));
    hala_automl_predict(automl, (const double**)val_data->data,
                       val_data->n_samples, predictions);
    
    // Get feature importance
    double* importances;
    char** feature_names;
    size_t n_features;
    hala_automl_feature_importance(automl, &importances, &feature_names, &n_features);
    
    printf("\nTop 10 important features:\n");
    for (size_t i = 0; i < (n_features < 10 ? n_features : 10); i++) {
        printf("%s: %.4f\n", feature_names[i], importances[i]);
    }
    
    // Save model
    hala_automl_save(automl, "best_model.automl");
    
    // Generate report
    hala_automl_generate_report(automl, "report.html", "html");
    
    // Cleanup
    free(predictions);
    free(importances);
    hala_automl_destroy(automl);
    hala_dataset_destroy(train_data);
    hala_dataset_destroy(val_data);
    
    return 0;
}
```

### Feature Engineering Example

```c
#include "feature_engineering.h"

int main() {
    hala_dataset_t* dataset = hala_dataset_load("data.csv", "csv");
    
    // Feature selection
    hala_feature_selector_t* selector = 
        hala_feature_selector_create(HALA_FEATURE_SELECT_FILTER, 10);
    hala_feature_selector_fit(selector, dataset);
    
    hala_dataset_t selected_data;
    hala_feature_selector_transform(selector, dataset, &selected_data);
    
    // Feature transformation
    hala_scaler_t* scaler = hala_scaler_create(HALA_TRANSFORM_STANDARDIZE);
    hala_scaler_fit(scaler, &selected_data);
    
    hala_dataset_t scaled_data;
    hala_scaler_transform(scaler, &selected_data, &scaled_data);
    
    // Polynomial features
    hala_poly_features_t* poly = hala_poly_features_create(2, 1);
    hala_dataset_t poly_data;
    hala_poly_features_fit_transform(poly, &scaled_data, &poly_data);
    
    // Cleanup
    hala_feature_selector_destroy(selector);
    hala_scaler_destroy(scaler);
    hala_poly_features_destroy(poly);
    hala_dataset_destroy(dataset);
    
    return 0;
}
```

### Time Series AutoML Example

```c
#include "automl_applications.h"

int main() {
    // Configure time series AutoML
    hala_timeseries_automl_config_t config = {
        .task_type = HALA_TS_FORECASTING,
        .forecast_horizon = 24,
        .lookback_window = 168,
        .auto_detect_seasonality = 1,
        .enable_ensemble = 1,
        .max_time_seconds = 1800.0,
        .metric = "mape"
    };
    
    // Create time series AutoML
    hala_timeseries_automl_t* automl = hala_timeseries_automl_create(&config);
    
    // Load time series data
    hala_timeseries_t* train_data = load_timeseries("train.csv");
    
    // Fit
    hala_timeseries_automl_fit(automl, train_data, NULL);
    
    // Forecast
    double* forecasts = malloc(24 * sizeof(double));
    double* lower = malloc(24 * sizeof(double));
    double* upper = malloc(24 * sizeof(double));
    
    hala_timeseries_automl_forecast(automl, 24, forecasts, lower, upper);
    
    // Print forecasts with confidence intervals
    for (size_t i = 0; i < 24; i++) {
        printf("Step %zu: %.2f [%.2f, %.2f]\n", 
               i + 1, forecasts[i], lower[i], upper[i]);
    }
    
    // Cleanup
    free(forecasts);
    free(lower);
    free(upper);
    hala_timeseries_automl_destroy(automl);
    
    return 0;
}
```

## Configuration Options

### AutoML Configuration

```c
typedef struct {
    hala_task_type_t task_type;           // CLASSIFICATION, REGRESSION, etc.
    hala_search_strategy_t search_strategy; // GRID, RANDOM, BAYESIAN, etc.
    size_t max_trials;                    // Maximum number of trials
    double max_time_seconds;              // Maximum time budget
    size_t n_folds;                       // Cross-validation folds
    int enable_feature_engineering;       // Enable automated feature engineering
    int enable_ensemble;                  // Enable ensemble methods
    int enable_early_stopping;            // Enable early stopping
    double early_stopping_rounds;         // Early stopping patience
    char* metric;                         // Optimization metric
} hala_automl_config_t;
```

### Preset Configurations

- `hala_automl_config_fast()`: Quick results (5 minutes, 20 trials)
- `hala_automl_config_default()`: Balanced (1 hour, 100 trials)
- `hala_automl_config_accurate()`: Best results (2 hours, 500 trials)

## Supported Models

### Classification
- Logistic Regression
- Decision Tree
- Random Forest
- Gradient Boosting
- XGBoost, LightGBM, CatBoost
- SVM
- K-Nearest Neighbors
- Naive Bayes
- Neural Networks

### Regression
- Linear Regression
- Ridge, Lasso, ElasticNet
- Decision Tree
- Random Forest
- Gradient Boosting
- XGBoost, LightGBM, CatBoost
- SVM
- K-Nearest Neighbors

### Time Series
- ARIMA, SARIMA
- Exponential Smoothing (ETS)
- Prophet
- LSTM, GRU
- Transformer
- N-BEATS
- DeepAR

## Performance Optimization

### Caching
- Intermediate results are cached to avoid redundant computation
- LRU eviction policy for memory management
- Configurable cache size

### Parallel Execution
- Distributed AutoML support
- Multi-GPU training
- Parallel pipeline evaluation

### Early Stopping
- Automatic early stopping based on validation performance
- Configurable patience parameter

## API Reference

See individual header files for detailed API documentation:
- `automl.h` - Main AutoML interface
- `feature_engineering.h` - Feature engineering functions
- `model_selection.h` - Model selection and hyperparameter optimization
- `ensemble_learning.h` - Ensemble methods
- `pipeline_optimization.h` - Pipeline construction and optimization
- `automl_applications.h` - Domain-specific AutoML applications

## Building

```bash
mkdir build
cd build
cmake ..
make
```

### Build Options

- `BUILD_AUTOML_EXAMPLES=ON` - Build example programs
- `BUILD_AUTOML_TESTS=ON` - Build test suite

## Integration

To use AutoML in your HaLa project:

```cmake
target_link_libraries(your_target hala_automl)
```

## License

Part of the HaLa project.

## Version

Current version: 1.0.0
