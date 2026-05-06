#ifndef HALA_FEATURE_ENGINEERING_H
#define HALA_FEATURE_ENGINEERING_H

#include "automl_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Feature Selection
// ============================================================================

// Filter-based feature selection
typedef struct {
    hala_feature_select_method_t method;
    size_t n_features_to_select;
    double threshold;
    double* scores;                  // Feature importance scores
    int* selected_indices;
} hala_feature_selector_t;

// Create feature selector
hala_feature_selector_t* hala_feature_selector_create(
    hala_feature_select_method_t method,
    size_t n_features_to_select
);

// Fit selector on data
int hala_feature_selector_fit(
    hala_feature_selector_t* selector,
    const hala_dataset_t* dataset
);

// Transform data using selected features
int hala_feature_selector_transform(
    const hala_feature_selector_t* selector,
    const hala_dataset_t* input,
    hala_dataset_t* output
);

// Correlation-based selection
int hala_feature_select_correlation(
    const hala_dataset_t* dataset,
    double threshold,
    int** selected_indices,
    size_t* n_selected
);

// Chi-square test for categorical features
int hala_feature_select_chi_square(
    const hala_dataset_t* dataset,
    size_t k,
    int** selected_indices,
    double** scores
);

// Mutual information
int hala_feature_select_mutual_info(
    const hala_dataset_t* dataset,
    size_t k,
    int** selected_indices,
    double** scores
);

// Recursive Feature Elimination (RFE)
int hala_feature_select_rfe(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    size_t n_features_to_select,
    int** selected_indices
);

// Forward feature selection
int hala_feature_select_forward(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    size_t max_features,
    int** selected_indices,
    size_t* n_selected
);

// Backward feature elimination
int hala_feature_select_backward(
    const hala_dataset_t* dataset,
    hala_model_type_t model_type,
    size_t min_features,
    int** selected_indices,
    size_t* n_selected
);

// L1-based feature selection
int hala_feature_select_l1(
    const hala_dataset_t* dataset,
    double alpha,
    int** selected_indices,
    size_t* n_selected
);

// Tree-based feature importance
int hala_feature_select_tree_importance(
    const hala_dataset_t* dataset,
    size_t n_features_to_select,
    int** selected_indices,
    double** importances
);

// Destroy selector
void hala_feature_selector_destroy(hala_feature_selector_t* selector);

// ============================================================================
// Feature Construction
// ============================================================================

// Polynomial features
typedef struct {
    int degree;
    int include_bias;
    int interaction_only;
    size_t n_output_features;
} hala_poly_features_t;

hala_poly_features_t* hala_poly_features_create(int degree, int include_bias);

int hala_poly_features_fit_transform(
    hala_poly_features_t* poly,
    const hala_dataset_t* input,
    hala_dataset_t* output
);

void hala_poly_features_destroy(hala_poly_features_t* poly);

// Feature interactions
int hala_feature_interactions_create(
    const hala_dataset_t* dataset,
    int max_degree,
    hala_dataset_t* output
);

// Arithmetic combinations
int hala_feature_arithmetic_combinations(
    const hala_dataset_t* dataset,
    const char* operations,  // "+", "-", "*", "/"
    hala_dataset_t* output
);

// Aggregation features (for grouped data)
int hala_feature_aggregations(
    const hala_dataset_t* dataset,
    const int* group_indices,
    size_t n_groups,
    hala_dataset_t* output
);

// ============================================================================
// Feature Transformation
// ============================================================================

// Scaler
typedef struct {
    hala_transform_type_t type;
    double* means;
    double* stds;
    double* mins;
    double* maxs;
    double* lambdas;                 // For Box-Cox/Yeo-Johnson
    size_t n_features;
} hala_scaler_t;

hala_scaler_t* hala_scaler_create(hala_transform_type_t type);

int hala_scaler_fit(
    hala_scaler_t* scaler,
    const hala_dataset_t* dataset
);

int hala_scaler_transform(
    const hala_scaler_t* scaler,
    const hala_dataset_t* input,
    hala_dataset_t* output
);

int hala_scaler_inverse_transform(
    const hala_scaler_t* scaler,
    const hala_dataset_t* input,
    hala_dataset_t* output
);

void hala_scaler_destroy(hala_scaler_t* scaler);

// Power transformation
int hala_power_transform(
    const double* data,
    size_t n,
    double lambda,
    double* output
);

// Box-Cox transformation
int hala_box_cox_transform(
    const double* data,
    size_t n,
    double* lambda,
    double* output
);

// Yeo-Johnson transformation
int hala_yeo_johnson_transform(
    const double* data,
    size_t n,
    double* lambda,
    double* output
);

// Quantile transformation
int hala_quantile_transform(
    const hala_dataset_t* dataset,
    size_t n_quantiles,
    hala_dataset_t* output
);

// ============================================================================
// Feature Encoding
// ============================================================================

// Encoder
typedef struct {
    hala_encode_method_t method;
    char*** categories;              // Categories for each feature
    size_t* n_categories;
    double** target_means;           // For target encoding
    size_t n_features;
} hala_encoder_t;

hala_encoder_t* hala_encoder_create(hala_encode_method_t method);

int hala_encoder_fit(
    hala_encoder_t* encoder,
    const hala_dataset_t* dataset
);

int hala_encoder_transform(
    const hala_encoder_t* encoder,
    const hala_dataset_t* input,
    hala_dataset_t* output
);

void hala_encoder_destroy(hala_encoder_t* encoder);

// One-hot encoding
int hala_encode_one_hot(
    const hala_dataset_t* dataset,
    const int* categorical_indices,
    size_t n_categorical,
    hala_dataset_t* output
);

// Label encoding
int hala_encode_label(
    const double* data,
    size_t n,
    double* output,
    char*** categories,
    size_t* n_categories
);

// Target encoding
int hala_encode_target(
    const double* categorical_data,
    const double* target,
    size_t n,
    double smoothing,
    double* output
);

// Frequency encoding
int hala_encode_frequency(
    const double* data,
    size_t n,
    double* output
);

// Binary encoding
int hala_encode_binary(
    const double* data,
    size_t n,
    size_t n_categories,
    double** output,
    size_t* n_output_features
);

// Hash encoding
int hala_encode_hash(
    const char** data,
    size_t n,
    size_t n_components,
    double** output
);

// ============================================================================
// Feature Interaction Detection
// ============================================================================

// Detect pairwise interactions
int hala_detect_interactions(
    const hala_dataset_t* dataset,
    double threshold,
    int*** interaction_pairs,
    size_t* n_pairs
);

// Create interaction features
int hala_create_interaction_features(
    const hala_dataset_t* dataset,
    const int** interaction_pairs,
    size_t n_pairs,
    hala_dataset_t* output
);

// ============================================================================
// Automated Feature Engineering
// ============================================================================

typedef struct {
    int enable_polynomial;
    int polynomial_degree;
    int enable_interactions;
    int max_interaction_degree;
    int enable_aggregations;
    int enable_transformations;
    hala_transform_type_t* transformations;
    size_t n_transformations;
} hala_feature_engineering_config_t;

// Automated feature engineering
int hala_auto_feature_engineering(
    const hala_dataset_t* dataset,
    const hala_feature_engineering_config_t* config,
    hala_dataset_t* output,
    char*** feature_names,
    size_t* n_output_features
);

#ifdef __cplusplus
}
#endif

#endif // HALA_FEATURE_ENGINEERING_H
