#include "feature_engineering.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

// ============================================================================
// Feature Selection Implementation
// ============================================================================

hala_feature_selector_t* hala_feature_selector_create(
    hala_feature_select_method_t method,
    size_t n_features_to_select
) {
    hala_feature_selector_t* selector =
        (hala_feature_selector_t*)malloc(sizeof(hala_feature_selector_t));

    if (!selector) return NULL;

    selector->method = method;
    selector->n_features_to_select = n_features_to_select;
    selector->threshold = 0.0;
    selector->scores = NULL;
    selector->selected_indices = NULL;

    return selector;
}

int hala_feature_selector_fit(
    hala_feature_selector_t* selector,
    const hala_dataset_t* dataset
) {
    if (!selector || !dataset) return -1;

    size_t n_features = dataset->n_features;

    // Allocate scores array
    selector->scores = (double*)malloc(n_features * sizeof(double));
    if (!selector->scores) return -1;

    // Calculate feature scores based on method
    switch (selector->method) {
        case HALA_FEATURE_SELECT_FILTER:
            // Correlation-based scoring
            for (size_t i = 0; i < n_features; i++) {
                double correlation = 0.0;
                double mean_x = 0.0, mean_y = 0.0;

                // Calculate means
                for (size_t j = 0; j < dataset->n_samples; j++) {
                    mean_x += dataset->data[j][i];
                    mean_y += dataset->target[j];
                }
                mean_x /= dataset->n_samples;
                mean_y /= dataset->n_samples;

                // Calculate correlation
                double num = 0.0, den_x = 0.0, den_y = 0.0;
                for (size_t j = 0; j < dataset->n_samples; j++) {
                    double dx = dataset->data[j][i] - mean_x;
                    double dy = dataset->target[j] - mean_y;
                    num += dx * dy;
                    den_x += dx * dx;
                    den_y += dy * dy;
                }

                if (den_x > 0 && den_y > 0) {
                    correlation = fabs(num / sqrt(den_x * den_y));
                }

                selector->scores[i] = correlation;
            }
            break;

        case HALA_FEATURE_SELECT_WRAPPER:
            // Use RFE
            return hala_feature_select_rfe(dataset, HALA_MODEL_RANDOM_FOREST,
                                          selector->n_features_to_select,
                                          &selector->selected_indices);

        case HALA_FEATURE_SELECT_EMBEDDED:
            // Use L1-based selection
            return hala_feature_select_l1(dataset, 0.01,
                                         &selector->selected_indices,
                                         &selector->n_features_to_select);

        default:
            return -1;
    }

    // Select top k features
    selector->selected_indices = (int*)malloc(selector->n_features_to_select * sizeof(int));
    if (!selector->selected_indices) return -1;

    // Simple selection: sort by score and take top k
    for (size_t i = 0; i < selector->n_features_to_select; i++) {
        double max_score = -1.0;
        int max_idx = -1;

        for (size_t j = 0; j < n_features; j++) {
            // Check if already selected
            int already_selected = 0;
            for (size_t k = 0; k < i; k++) {
                if (selector->selected_indices[k] == (int)j) {
                    already_selected = 1;
                    break;
                }
            }

            if (!already_selected && selector->scores[j] > max_score) {
                max_score = selector->scores[j];
                max_idx = j;
            }
        }

        if (max_idx >= 0) {
            selector->selected_indices[i] = max_idx;
        }
    }

    return 0;
}

int hala_feature_selector_transform(
    const hala_feature_selector_t* selector,
    const hala_dataset_t* input,
    hala_dataset_t* output
) {
    if (!selector || !input || !output || !selector->selected_indices) {
        return -1;
    }

    // Allocate output data
    output->n_samples = input->n_samples;
    output->n_features = selector->n_features_to_select;
    output->data = (double**)malloc(output->n_samples * sizeof(double*));

    if (!output->data) return -1;

    for (size_t i = 0; i < output->n_samples; i++) {
        output->data[i] = (double*)malloc(output->n_features * sizeof(double));
        if (!output->data[i]) return -1;

        for (size_t j = 0; j < output->n_features; j++) {
            output->data[i][j] = input->data[i][selector->selected_indices[j]];
        }
    }

    // Copy target
    output->target = (double*)malloc(output->n_samples * sizeof(double));
    if (!output->target) return -1;
    memcpy(output->target, input->target, output->n_samples * sizeof(double));

    return 0;
}

int hala_feature_select_correlation(
    const hala_dataset_t* dataset,
    double threshold,
    int** selected_indices,
    size_t* n_selected
) {
    if (!dataset || !selected_indices || !n_selected) return -1;

    size_t n_features = dataset->n_features;
    int* temp_indices = (int*)malloc(n_features * sizeof(int));
    if (!temp_indices) return -1;

    *n_selected = 0;

    for (size_t i = 0; i < n_features; i++) {
        double correlation = 0.0;
        double mean_x = 0.0, mean_y = 0.0;

        // Calculate correlation with target
        for (size_t j = 0; j < dataset->n_samples; j++) {
            mean_x += dataset->data[j][i];
            mean_y += dataset->target[j];
        }
        mean_x /= dataset->n_samples;
        mean_y /= dataset->n_samples;

        double num = 0.0, den_x = 0.0, den_y = 0.0;
        for (size_t j = 0; j < dataset->n_samples; j++) {
            double dx = dataset->data[j][i] - mean_x;
            double dy = dataset->target[j] - mean_y;
            num += dx * dy;
            den_x += dx * dx;
            den_y += dy * dy;
        }

        if (den_x > 0 && den_y > 0) {
            correlation = fabs(num / sqrt(den_x * den_y));
        }

        if (correlation >= threshold) {
            temp_indices[*n_selected] = i;
            (*n_selected)++;
        }
    }

    *selected_indices = (int*)malloc(*n_selected * sizeof(int));
    if (!*selected_indices) {
        free(temp_indices);
        return -1;
    }

    memcpy(*selected_indices, temp_indices, *n_selected * sizeof(int));
    free(temp_indices);

    return 0;
}

void hala_feature_selector_destroy(hala_feature_selector_t* selector) {
    if (!selector) return;

    if (selector->scores) free(selector->scores);
    if (selector->selected_indices) free(selector->selected_indices);
    free(selector);
}

// ============================================================================
// Feature Construction Implementation
// ============================================================================

hala_poly_features_t* hala_poly_features_create(int degree, int include_bias) {
    hala_poly_features_t* poly =
        (hala_poly_features_t*)malloc(sizeof(hala_poly_features_t));

    if (!poly) return NULL;

    poly->degree = degree;
    poly->include_bias = include_bias;
    poly->interaction_only = 0;
    poly->n_output_features = 0;

    return poly;
}

int hala_poly_features_fit_transform(
    hala_poly_features_t* poly,
    const hala_dataset_t* input,
    hala_dataset_t* output
) {
    if (!poly || !input || !output) return -1;

    size_t n_features = input->n_features;
    size_t degree = poly->degree;

    // Calculate number of output features
    // For degree 2: n + n*(n+1)/2 (original + pairwise interactions)
    size_t n_output = n_features;
    if (degree >= 2) {
        n_output += (n_features * (n_features + 1)) / 2;
    }
    if (poly->include_bias) {
        n_output += 1;
    }

    poly->n_output_features = n_output;

    // Allocate output
    output->n_samples = input->n_samples;
    output->n_features = n_output;
    output->data = (double**)malloc(output->n_samples * sizeof(double*));

    if (!output->data) return -1;

    for (size_t i = 0; i < output->n_samples; i++) {
        output->data[i] = (double*)malloc(n_output * sizeof(double));
        if (!output->data[i]) return -1;

        size_t out_idx = 0;

        // Bias term
        if (poly->include_bias) {
            output->data[i][out_idx++] = 1.0;
        }

        // Original features
        for (size_t j = 0; j < n_features; j++) {
            output->data[i][out_idx++] = input->data[i][j];
        }

        // Polynomial features (degree 2)
        if (degree >= 2) {
            for (size_t j = 0; j < n_features; j++) {
                for (size_t k = j; k < n_features; k++) {
                    output->data[i][out_idx++] =
                        input->data[i][j] * input->data[i][k];
                }
            }
        }
    }

    // Copy target
    output->target = (double*)malloc(output->n_samples * sizeof(double));
    if (!output->target) return -1;
    memcpy(output->target, input->target, output->n_samples * sizeof(double));

    return 0;
}

void hala_poly_features_destroy(hala_poly_features_t* poly) {
    if (poly) free(poly);
}

// ============================================================================
// Feature Transformation Implementation
// ============================================================================

hala_scaler_t* hala_scaler_create(hala_transform_type_t type) {
    hala_scaler_t* scaler = (hala_scaler_t*)malloc(sizeof(hala_scaler_t));
    if (!scaler) return NULL;

    scaler->type = type;
    scaler->means = NULL;
    scaler->stds = NULL;
    scaler->mins = NULL;
    scaler->maxs = NULL;
    scaler->lambdas = NULL;
    scaler->n_features = 0;

    return scaler;
}

int hala_scaler_fit(
    hala_scaler_t* scaler,
    const hala_dataset_t* dataset
) {
    if (!scaler || !dataset) return -1;

    scaler->n_features = dataset->n_features;

    switch (scaler->type) {
        case HALA_TRANSFORM_STANDARDIZE:
            // Calculate mean and std for each feature
            scaler->means = (double*)calloc(scaler->n_features, sizeof(double));
            scaler->stds = (double*)calloc(scaler->n_features, sizeof(double));

            if (!scaler->means || !scaler->stds) return -1;

            // Calculate means
            for (size_t i = 0; i < dataset->n_samples; i++) {
                for (size_t j = 0; j < scaler->n_features; j++) {
                    scaler->means[j] += dataset->data[i][j];
                }
            }
            for (size_t j = 0; j < scaler->n_features; j++) {
                scaler->means[j] /= dataset->n_samples;
            }

            // Calculate standard deviations
            for (size_t i = 0; i < dataset->n_samples; i++) {
                for (size_t j = 0; j < scaler->n_features; j++) {
                    double diff = dataset->data[i][j] - scaler->means[j];
                    scaler->stds[j] += diff * diff;
                }
            }
            for (size_t j = 0; j < scaler->n_features; j++) {
                scaler->stds[j] = sqrt(scaler->stds[j] / dataset->n_samples);
                if (scaler->stds[j] < 1e-10) scaler->stds[j] = 1.0;
            }
            break;

        case HALA_TRANSFORM_NORMALIZE:
            // Calculate min and max for each feature
            scaler->mins = (double*)malloc(scaler->n_features * sizeof(double));
            scaler->maxs = (double*)malloc(scaler->n_features * sizeof(double));

            if (!scaler->mins || !scaler->maxs) return -1;

            // Initialize with first sample
            for (size_t j = 0; j < scaler->n_features; j++) {
                scaler->mins[j] = dataset->data[0][j];
                scaler->maxs[j] = dataset->data[0][j];
            }

            // Find min and max
            for (size_t i = 1; i < dataset->n_samples; i++) {
                for (size_t j = 0; j < scaler->n_features; j++) {
                    if (dataset->data[i][j] < scaler->mins[j]) {
                        scaler->mins[j] = dataset->data[i][j];
                    }
                    if (dataset->data[i][j] > scaler->maxs[j]) {
                        scaler->maxs[j] = dataset->data[i][j];
                    }
                }
            }
            break;

        default:
            return -1;
    }

    return 0;
}

int hala_scaler_transform(
    const hala_scaler_t* scaler,
    const hala_dataset_t* input,
    hala_dataset_t* output
) {
    if (!scaler || !input || !output) return -1;

    // Allocate output
    output->n_samples = input->n_samples;
    output->n_features = input->n_features;
    output->data = (double**)malloc(output->n_samples * sizeof(double*));

    if (!output->data) return -1;

    for (size_t i = 0; i < output->n_samples; i++) {
        output->data[i] = (double*)malloc(output->n_features * sizeof(double));
        if (!output->data[i]) return -1;

        for (size_t j = 0; j < output->n_features; j++) {
            switch (scaler->type) {
                case HALA_TRANSFORM_STANDARDIZE:
                    output->data[i][j] =
                        (input->data[i][j] - scaler->means[j]) / scaler->stds[j];
                    break;

                case HALA_TRANSFORM_NORMALIZE:
                    if (scaler->maxs[j] > scaler->mins[j]) {
                        output->data[i][j] =
                            (input->data[i][j] - scaler->mins[j]) /
                            (scaler->maxs[j] - scaler->mins[j]);
                    } else {
                        output->data[i][j] = 0.0;
                    }
                    break;

                case HALA_TRANSFORM_LOG:
                    output->data[i][j] = log(fabs(input->data[i][j]) + 1e-10);
                    break;

                case HALA_TRANSFORM_SQRT:
                    output->data[i][j] = sqrt(fabs(input->data[i][j]));
                    break;

                default:
                    output->data[i][j] = input->data[i][j];
            }
        }
    }

    // Copy target
    output->target = (double*)malloc(output->n_samples * sizeof(double));
    if (!output->target) return -1;
    memcpy(output->target, input->target, output->n_samples * sizeof(double));

    return 0;
}

void hala_scaler_destroy(hala_scaler_t* scaler) {
    if (!scaler) return;

    if (scaler->means) free(scaler->means);
    if (scaler->stds) free(scaler->stds);
    if (scaler->mins) free(scaler->mins);
    if (scaler->maxs) free(scaler->maxs);
    if (scaler->lambdas) free(scaler->lambdas);
    free(scaler);
}

// ============================================================================
// Feature Encoding Implementation
// ============================================================================

hala_encoder_t* hala_encoder_create(hala_encode_method_t method) {
    hala_encoder_t* encoder = (hala_encoder_t*)malloc(sizeof(hala_encoder_t));
    if (!encoder) return NULL;

    encoder->method = method;
    encoder->categories = NULL;
    encoder->n_categories = NULL;
    encoder->target_means = NULL;
    encoder->n_features = 0;

    return encoder;
}

int hala_encoder_fit(
    hala_encoder_t* encoder,
    const hala_dataset_t* dataset
) {
    if (!encoder || !dataset) return -1;

    encoder->n_features = dataset->n_features;

    // For simplicity, assume all features are categorical
    encoder->n_categories = (size_t*)calloc(encoder->n_features, sizeof(size_t));
    if (!encoder->n_categories) return -1;

    // Count unique values per feature (simplified)
    for (size_t j = 0; j < encoder->n_features; j++) {
        // In real implementation, would count unique values
        encoder->n_categories[j] = 10;  // Placeholder
    }

    return 0;
}

int hala_encoder_transform(
    const hala_encoder_t* encoder,
    const hala_dataset_t* input,
    hala_dataset_t* output
) {
    if (!encoder || !input || !output) return -1;

    // For one-hot encoding, output features = sum of all categories
    size_t total_features = 0;
    for (size_t i = 0; i < encoder->n_features; i++) {
        total_features += encoder->n_categories[i];
    }

    output->n_samples = input->n_samples;
    output->n_features = total_features;
    output->data = (double**)malloc(output->n_samples * sizeof(double*));

    if (!output->data) return -1;

    for (size_t i = 0; i < output->n_samples; i++) {
        output->data[i] = (double*)calloc(total_features, sizeof(double));
        if (!output->data[i]) return -1;

        // Simplified encoding
        size_t out_idx = 0;
        for (size_t j = 0; j < encoder->n_features; j++) {
            int category = (int)input->data[i][j] % encoder->n_categories[j];
            output->data[i][out_idx + category] = 1.0;
            out_idx += encoder->n_categories[j];
        }
    }

    // Copy target
    output->target = (double*)malloc(output->n_samples * sizeof(double));
    if (!output->target) return -1;
    memcpy(output->target, input->target, output->n_samples * sizeof(double));

    return 0;
}

void hala_encoder_destroy(hala_encoder_t* encoder) {
    if (!encoder) return;

    if (encoder->n_categories) free(encoder->n_categories);
    if (encoder->categories) {
        for (size_t i = 0; i < encoder->n_features; i++) {
            if (encoder->categories[i]) {
                for (size_t j = 0; j < encoder->n_categories[i]; j++) {
                    if (encoder->categories[i][j]) free(encoder->categories[i][j]);
                }
                free(encoder->categories[i]);
            }
        }
        free(encoder->categories);
    }
    if (encoder->target_means) {
        for (size_t i = 0; i < encoder->n_features; i++) {
            if (encoder->target_means[i]) free(encoder->target_means[i]);
        }
        free(encoder->target_means);
    }
    free(encoder);
}

// Stub implementations for remaining functions
int hala_feature_select_chi_square(const hala_dataset_t* dataset, size_t k,
    int** selected_indices, double** scores) { return -1; }

int hala_feature_select_mutual_info(const hala_dataset_t* dataset, size_t k,
    int** selected_indices, double** scores) { return -1; }

int hala_feature_select_rfe(const hala_dataset_t* dataset,
    hala_model_type_t model_type, size_t n_features_to_select,
    int** selected_indices) { return -1; }

int hala_feature_select_forward(const hala_dataset_t* dataset,
    hala_model_type_t model_type, size_t max_features,
    int** selected_indices, size_t* n_selected) { return -1; }

int hala_feature_select_backward(const hala_dataset_t* dataset,
    hala_model_type_t model_type, size_t min_features,
    int** selected_indices, size_t* n_selected) { return -1; }

int hala_feature_select_l1(const hala_dataset_t* dataset, double alpha,
    int** selected_indices, size_t* n_selected) { return -1; }

int hala_feature_select_tree_importance(const hala_dataset_t* dataset,
    size_t n_features_to_select, int** selected_indices,
    double** importances) { return -1; }
