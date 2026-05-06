/**
 * ensemble_core.c - Core Ensemble Learning Implementation
 */

#include "ensemble_core.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

/* ================================================================== */
/*  Base Model Implementation                                         */
/* ================================================================== */

hala_base_model_t* hala_base_model_create(
    void* model_data,
    hala_model_predict_fn predict,
    hala_model_predict_proba_fn predict_proba,
    hala_model_fit_fn fit,
    hala_model_destroy_fn destroy,
    const char* name
) {
    hala_base_model_t* model = (hala_base_model_t*)malloc(sizeof(hala_base_model_t));
    if (!model) return NULL;

    model->model_data = model_data;
    model->predict = predict;
    model->predict_proba = predict_proba;
    model->fit = fit;
    model->destroy = destroy;
    model->weight = 1.0;
    model->n_features = 0;
    model->n_classes = 0;

    if (name) {
        strncpy(model->model_name, name, 63);
        model->model_name[63] = '\0';
    } else {
        strcpy(model->model_name, "unnamed");
    }

    return model;
}

void hala_base_model_destroy(hala_base_model_t* model) {
    if (!model) return;
    if (model->destroy && model->model_data) {
        model->destroy(model);
    }
    free(model);
}

/* ================================================================== */
/*  Bagging Implementation                                            */
/* ================================================================== */

hala_bagging_t* hala_bagging_create(
    int32_t n_models,
    double bootstrap_ratio,
    bool feature_sampling,
    int32_t max_features,
    hala_voting_type_t voting_type,
    uint64_t seed
) {
    hala_bagging_t* bagging = (hala_bagging_t*)malloc(sizeof(hala_bagging_t));
    if (!bagging) return NULL;

    bagging->models = (hala_base_model_t**)calloc(n_models, sizeof(hala_base_model_t*));
    if (!bagging->models) {
        free(bagging);
        return NULL;
    }

    bagging->n_models = n_models;
    bagging->n_features = 0;
    bagging->n_classes = 0;
    bagging->bootstrap_ratio = bootstrap_ratio;
    bagging->feature_sampling = feature_sampling;
    bagging->max_features = max_features;
    bagging->voting_type = voting_type;
    bagging->seed = seed;

    return bagging;
}

void hala_bagging_add_model(hala_bagging_t* bagging, hala_base_model_t* model) {
    if (!bagging || !model) return;

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (!bagging->models[i]) {
            bagging->models[i] = model;
            break;
        }
    }
}

static void bootstrap_sample(
    const hala_array_t* X,
    const hala_array_t* y,
    hala_array_t** X_boot,
    hala_array_t** y_boot,
    double ratio,
    uint64_t* seed
) {
    int32_t n_samples = X->shape[0];
    int32_t n_boot = (int32_t)(n_samples * ratio);
    int32_t n_features = X->shape[1];

    *X_boot = hala_array_create(2, (int32_t[]){n_boot, n_features});
    *y_boot = hala_array_create(1, (int32_t[]){n_boot});

    // Simple LCG random number generator
    for (int32_t i = 0; i < n_boot; i++) {
        *seed = (*seed * 1103515245 + 12345) & 0x7fffffff;
        int32_t idx = (*seed) % n_samples;

        // Copy sample
        for (int32_t j = 0; j < n_features; j++) {
            (*X_boot)->data[i * n_features + j] = X->data[idx * n_features + j];
        }
        (*y_boot)->data[i] = y->data[idx];
    }
}

void hala_bagging_fit(
    hala_bagging_t* bagging,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!bagging || !X || !y) return;

    bagging->n_features = X->shape[1];
    uint64_t seed = bagging->seed;

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (!bagging->models[i]) continue;

        // Bootstrap sample
        hala_array_t* X_boot = NULL;
        hala_array_t* y_boot = NULL;
        bootstrap_sample(X, y, &X_boot, &y_boot, bagging->bootstrap_ratio, &seed);

        // Train model
        if (bagging->models[i]->fit) {
            bagging->models[i]->fit(bagging->models[i], X_boot, y_boot);
        }

        hala_array_destroy(X_boot);
        hala_array_destroy(y_boot);
    }
}

hala_array_t* hala_bagging_predict(
    const hala_bagging_t* bagging,
    const hala_array_t* X
) {
    if (!bagging || !X) return NULL;

    int32_t n_samples = X->shape[0];
    hala_array_t* result = hala_array_create(1, (int32_t[]){n_samples});

    if (bagging->voting_type == VOTING_HARD) {
        // Hard voting
        double* votes = (double*)calloc(n_samples * 100, sizeof(double)); // Assume max 100 classes

        for (int32_t i = 0; i < bagging->n_models; i++) {
            if (!bagging->models[i] || !bagging->models[i]->predict) continue;

            hala_array_t* pred = bagging->models[i]->predict(bagging->models[i], X);
            if (!pred) continue;

            for (int32_t j = 0; j < n_samples; j++) {
                int32_t class_idx = (int32_t)pred->data[j];
                votes[j * 100 + class_idx] += 1.0;
            }

            hala_array_destroy(pred);
        }

        // Get majority vote
        for (int32_t i = 0; i < n_samples; i++) {
            int32_t max_class = 0;
            double max_votes = votes[i * 100];
            for (int32_t c = 1; c < 100; c++) {
                if (votes[i * 100 + c] > max_votes) {
                    max_votes = votes[i * 100 + c];
                    max_class = c;
                }
            }
            result->data[i] = (double)max_class;
        }

        free(votes);
    } else {
        // Soft voting - use predict_proba
        hala_array_t* proba = hala_bagging_predict_proba(bagging, X);
        if (proba) {
            int32_t n_classes = proba->shape[1];
            for (int32_t i = 0; i < n_samples; i++) {
                int32_t max_class = 0;
                double max_prob = proba->data[i * n_classes];
                for (int32_t c = 1; c < n_classes; c++) {
                    if (proba->data[i * n_classes + c] > max_prob) {
                        max_prob = proba->data[i * n_classes + c];
                        max_class = c;
                    }
                }
                result->data[i] = (double)max_class;
            }
            hala_array_destroy(proba);
        }
    }

    return result;
}

hala_array_t* hala_bagging_predict_proba(
    const hala_bagging_t* bagging,
    const hala_array_t* X
) {
    if (!bagging || !X) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t n_classes = bagging->n_classes > 0 ? bagging->n_classes : 2;

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    int32_t valid_models = 0;

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (!bagging->models[i] || !bagging->models[i]->predict_proba) continue;

        hala_array_t* proba = bagging->models[i]->predict_proba(bagging->models[i], X);
        if (!proba) continue;

        // Accumulate probabilities
        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j];
        }

        valid_models++;
        hala_array_destroy(proba);
    }

    // Average probabilities
    if (valid_models > 0) {
        for (int32_t i = 0; i < n_samples * n_classes; i++) {
            result->data[i] /= valid_models;
        }
    }

    return result;
}

double hala_bagging_oob_score(
    const hala_bagging_t* bagging,
    const hala_array_t* X,
    const hala_array_t* y
) {
    // Out-of-bag score calculation
    // Simplified implementation
    if (!bagging || !X || !y) return 0.0;

    hala_array_t* pred = hala_bagging_predict(bagging, X);
    if (!pred) return 0.0;

    int32_t n_samples = X->shape[0];
    int32_t correct = 0;

    for (int32_t i = 0; i < n_samples; i++) {
        if (fabs(pred->data[i] - y->data[i]) < 1e-6) {
            correct++;
        }
    }

    hala_array_destroy(pred);
    return (double)correct / n_samples;
}

void hala_bagging_destroy(hala_bagging_t* bagging) {
    if (!bagging) return;

    if (bagging->models) {
        for (int32_t i = 0; i < bagging->n_models; i++) {
            if (bagging->models[i]) {
                hala_base_model_destroy(bagging->models[i]);
            }
        }
        free(bagging->models);
    }

    free(bagging);
}

/* ================================================================== */
/*  AdaBoost Implementation                                           */
/* ================================================================== */

hala_adaboost_t* hala_adaboost_create(
    int32_t n_models,
    double learning_rate,
    uint64_t seed
) {
    hala_adaboost_t* adaboost = (hala_adaboost_t*)malloc(sizeof(hala_adaboost_t));
    if (!adaboost) return NULL;

    adaboost->models = (hala_base_model_t**)calloc(n_models, sizeof(hala_base_model_t*));
    adaboost->model_weights = (double*)calloc(n_models, sizeof(double));

    if (!adaboost->models || !adaboost->model_weights) {
        free(adaboost->models);
        free(adaboost->model_weights);
        free(adaboost);
        return NULL;
    }

    adaboost->n_models = n_models;
    adaboost->n_features = 0;
    adaboost->n_classes = 0;
    adaboost->learning_rate = learning_rate;
    adaboost->seed = seed;

    return adaboost;
}

void hala_adaboost_add_model(hala_adaboost_t* adaboost, hala_base_model_t* model) {
    if (!adaboost || !model) return;

    for (int32_t i = 0; i < adaboost->n_models; i++) {
        if (!adaboost->models[i]) {
            adaboost->models[i] = model;
            break;
        }
    }
}

void hala_adaboost_fit(
    hala_adaboost_t* adaboost,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!adaboost || !X || !y) return;

    int32_t n_samples = X->shape[0];
    adaboost->n_features = X->shape[1];

    // Initialize sample weights
    double* weights = (double*)malloc(n_samples * sizeof(double));
    for (int32_t i = 0; i < n_samples; i++) {
        weights[i] = 1.0 / n_samples;
    }

    for (int32_t m = 0; m < adaboost->n_models; m++) {
        if (!adaboost->models[m]) continue;

        // Train weak learner with weighted samples
        // (Simplified: actual implementation would use weights)
        if (adaboost->models[m]->fit) {
            adaboost->models[m]->fit(adaboost->models[m], X, y);
        }

        // Get predictions
        hala_array_t* pred = NULL;
        if (adaboost->models[m]->predict) {
            pred = adaboost->models[m]->predict(adaboost->models[m], X);
        }

        if (!pred) continue;

        // Calculate weighted error
        double error = 0.0;
        for (int32_t i = 0; i < n_samples; i++) {
            if (fabs(pred->data[i] - y->data[i]) > 1e-6) {
                error += weights[i];
            }
        }

        // Avoid division by zero
        if (error < 1e-10) error = 1e-10;
        if (error > 1.0 - 1e-10) error = 1.0 - 1e-10;

        // Calculate model weight (alpha)
        double alpha = 0.5 * log((1.0 - error) / error);
        adaboost->model_weights[m] = alpha * adaboost->learning_rate;

        // Update sample weights
        double sum_weights = 0.0;
        for (int32_t i = 0; i < n_samples; i++) {
            if (fabs(pred->data[i] - y->data[i]) > 1e-6) {
                weights[i] *= exp(alpha);
            } else {
                weights[i] *= exp(-alpha);
            }
            sum_weights += weights[i];
        }

        // Normalize weights
        for (int32_t i = 0; i < n_samples; i++) {
            weights[i] /= sum_weights;
        }

        hala_array_destroy(pred);
    }

    free(weights);
}

hala_array_t* hala_adaboost_predict(
    const hala_adaboost_t* adaboost,
    const hala_array_t* X
) {
    if (!adaboost || !X) return NULL;

    int32_t n_samples = X->shape[0];
    hala_array_t* result = hala_array_create(1, (int32_t[]){n_samples});

    // Weighted voting
    double* votes = (double*)calloc(n_samples * 100, sizeof(double));

    for (int32_t i = 0; i < adaboost->n_models; i++) {
        if (!adaboost->models[i] || !adaboost->models[i]->predict) continue;

        hala_array_t* pred = adaboost->models[i]->predict(adaboost->models[i], X);
        if (!pred) continue;

        for (int32_t j = 0; j < n_samples; j++) {
            int32_t class_idx = (int32_t)pred->data[j];
            votes[j * 100 + class_idx] += adaboost->model_weights[i];
        }

        hala_array_destroy(pred);
    }

    // Get class with highest weighted vote
    for (int32_t i = 0; i < n_samples; i++) {
        int32_t max_class = 0;
        double max_vote = votes[i * 100];
        for (int32_t c = 1; c < 100; c++) {
            if (votes[i * 100 + c] > max_vote) {
                max_vote = votes[i * 100 + c];
                max_class = c;
            }
        }
        result->data[i] = (double)max_class;
    }

    free(votes);
    return result;
}

hala_array_t* hala_adaboost_predict_proba(
    const hala_adaboost_t* adaboost,
    const hala_array_t* X
) {
    if (!adaboost || !X) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t n_classes = adaboost->n_classes > 0 ? adaboost->n_classes : 2;

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    // Weighted probability accumulation
    for (int32_t i = 0; i < adaboost->n_models; i++) {
        if (!adaboost->models[i] || !adaboost->models[i]->predict_proba) continue;

        hala_array_t* proba = adaboost->models[i]->predict_proba(adaboost->models[i], X);
        if (!proba) continue;

        for (int32_t j = 0; j < n_samples; j++) {
            for (int32_t c = 0; c < n_classes; c++) {
                result->data[j * n_classes + c] +=
                    proba->data[j * n_classes + c] * adaboost->model_weights[i];
            }
        }

        hala_array_destroy(proba);
    }

    // Normalize to probabilities
    for (int32_t i = 0; i < n_samples; i++) {
        double sum = 0.0;
        for (int32_t c = 0; c < n_classes; c++) {
            sum += result->data[i * n_classes + c];
        }
        if (sum > 1e-10) {
            for (int32_t c = 0; c < n_classes; c++) {
                result->data[i * n_classes + c] /= sum;
            }
        }
    }

    return result;
}

void hala_adaboost_destroy(hala_adaboost_t* adaboost) {
    if (!adaboost) return;

    if (adaboost->models) {
        for (int32_t i = 0; i < adaboost->n_models; i++) {
            if (adaboost->models[i]) {
                hala_base_model_destroy(adaboost->models[i]);
            }
        }
        free(adaboost->models);
    }

    free(adaboost->model_weights);
    free(adaboost);
}

/* ================================================================== */
/*  Stacking Implementation                                           */
/* ================================================================== */

hala_stacking_t* hala_stacking_create(
    int32_t n_folds,
    bool use_probas,
    uint64_t seed
) {
    hala_stacking_t* stacking = (hala_stacking_t*)malloc(sizeof(hala_stacking_t));
    if (!stacking) return NULL;

    stacking->base_models = NULL;
    stacking->n_base_models = 0;
    stacking->meta_model = NULL;
    stacking->n_features = 0;
    stacking->n_classes = 0;
    stacking->n_folds = n_folds;
    stacking->use_probas = use_probas;
    stacking->seed = seed;

    return stacking;
}

void hala_stacking_add_base_model(hala_stacking_t* stacking, hala_base_model_t* model) {
    if (!stacking || !model) return;

    stacking->n_base_models++;
    stacking->base_models = (hala_base_model_t**)realloc(
        stacking->base_models,
        stacking->n_base_models * sizeof(hala_base_model_t*)
    );
    stacking->base_models[stacking->n_base_models - 1] = model;
}

void hala_stacking_set_meta_model(hala_stacking_t* stacking, hala_base_model_t* model) {
    if (!stacking) return;
    stacking->meta_model = model;
}

void hala_stacking_fit(
    hala_stacking_t* stacking,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!stacking || !X || !y || !stacking->meta_model) return;

    int32_t n_samples = X->shape[0];
    stacking->n_features = X->shape[1];

    // Generate meta-features using cross-validation
    int32_t meta_features_dim = stacking->use_probas ?
        stacking->n_base_models * stacking->n_classes : stacking->n_base_models;

    hala_array_t* meta_X = hala_array_create(2, (int32_t[]){n_samples, meta_features_dim});
    memset(meta_X->data, 0, n_samples * meta_features_dim * sizeof(double));

    // Simplified: train base models on full data and generate predictions
    for (int32_t i = 0; i < stacking->n_base_models; i++) {
        if (!stacking->base_models[i]) continue;

        // Train base model
        if (stacking->base_models[i]->fit) {
            stacking->base_models[i]->fit(stacking->base_models[i], X, y);
        }

        // Generate meta-features
        if (stacking->use_probas && stacking->base_models[i]->predict_proba) {
            hala_array_t* proba = stacking->base_models[i]->predict_proba(stacking->base_models[i], X);
            if (proba) {
                for (int32_t j = 0; j < n_samples; j++) {
                    for (int32_t c = 0; c < stacking->n_classes; c++) {
                        meta_X->data[j * meta_features_dim + i * stacking->n_classes + c] =
                            proba->data[j * stacking->n_classes + c];
                    }
                }
                hala_array_destroy(proba);
            }
        } else if (stacking->base_models[i]->predict) {
            hala_array_t* pred = stacking->base_models[i]->predict(stacking->base_models[i], X);
            if (pred) {
                for (int32_t j = 0; j < n_samples; j++) {
                    meta_X->data[j * meta_features_dim + i] = pred->data[j];
                }
                hala_array_destroy(pred);
            }
        }
    }

    // Train meta-model
    if (stacking->meta_model->fit) {
        stacking->meta_model->fit(stacking->meta_model, meta_X, y);
    }

    hala_array_destroy(meta_X);
}

hala_array_t* hala_stacking_predict(
    const hala_stacking_t* stacking,
    const hala_array_t* X
) {
    if (!stacking || !X || !stacking->meta_model) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t meta_features_dim = stacking->use_probas ?
        stacking->n_base_models * stacking->n_classes : stacking->n_base_models;

    // Generate meta-features
    hala_array_t* meta_X = hala_array_create(2, (int32_t[]){n_samples, meta_features_dim});
    memset(meta_X->data, 0, n_samples * meta_features_dim * sizeof(double));

    for (int32_t i = 0; i < stacking->n_base_models; i++) {
        if (!stacking->base_models[i]) continue;

        if (stacking->use_probas && stacking->base_models[i]->predict_proba) {
            hala_array_t* proba = stacking->base_models[i]->predict_proba(stacking->base_models[i], X);
            if (proba) {
                for (int32_t j = 0; j < n_samples; j++) {
                    for (int32_t c = 0; c < stacking->n_classes; c++) {
                        meta_X->data[j * meta_features_dim + i * stacking->n_classes + c] =
                            proba->data[j * stacking->n_classes + c];
                    }
                }
                hala_array_destroy(proba);
            }
        } else if (stacking->base_models[i]->predict) {
            hala_array_t* pred = stacking->base_models[i]->predict(stacking->base_models[i], X);
            if (pred) {
                for (int32_t j = 0; j < n_samples; j++) {
                    meta_X->data[j * meta_features_dim + i] = pred->data[j];
                }
                hala_array_destroy(pred);
            }
        }
    }

    // Meta-model prediction
    hala_array_t* result = NULL;
    if (stacking->meta_model->predict) {
        result = stacking->meta_model->predict(stacking->meta_model, meta_X);
    }

    hala_array_destroy(meta_X);
    return result;
}

hala_array_t* hala_stacking_predict_proba(
    const hala_stacking_t* stacking,
    const hala_array_t* X
) {
    if (!stacking || !X || !stacking->meta_model) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t meta_features_dim = stacking->use_probas ?
        stacking->n_base_models * stacking->n_classes : stacking->n_base_models;

    // Generate meta-features
    hala_array_t* meta_X = hala_array_create(2, (int32_t[]){n_samples, meta_features_dim});
    memset(meta_X->data, 0, n_samples * meta_features_dim * sizeof(double));

    for (int32_t i = 0; i < stacking->n_base_models; i++) {
        if (!stacking->base_models[i]) continue;

        if (stacking->use_probas && stacking->base_models[i]->predict_proba) {
            hala_array_t* proba = stacking->base_models[i]->predict_proba(stacking->base_models[i], X);
            if (proba) {
                for (int32_t j = 0; j < n_samples; j++) {
                    for (int32_t c = 0; c < stacking->n_classes; c++) {
                        meta_X->data[j * meta_features_dim + i * stacking->n_classes + c] =
                            proba->data[j * stacking->n_classes + c];
                    }
                }
                hala_array_destroy(proba);
            }
        } else if (stacking->base_models[i]->predict) {
            hala_array_t* pred = stacking->base_models[i]->predict(stacking->base_models[i], X);
            if (pred) {
                for (int32_t j = 0; j < n_samples; j++) {
                    meta_X->data[j * meta_features_dim + i] = pred->data[j];
                }
                hala_array_destroy(pred);
            }
        }
    }

    // Meta-model probability prediction
    hala_array_t* result = NULL;
    if (stacking->meta_model->predict_proba) {
        result = stacking->meta_model->predict_proba(stacking->meta_model, meta_X);
    }

    hala_array_destroy(meta_X);
    return result;
}

void hala_stacking_destroy(hala_stacking_t* stacking) {
    if (!stacking) return;

    if (stacking->base_models) {
        for (int32_t i = 0; i < stacking->n_base_models; i++) {
            if (stacking->base_models[i]) {
                hala_base_model_destroy(stacking->base_models[i]);
            }
        }
        free(stacking->base_models);
    }

    if (stacking->meta_model) {
        hala_base_model_destroy(stacking->meta_model);
    }

    free(stacking);
}

/* ================================================================== */
/*  Voting Implementation                                             */
/* ================================================================== */

hala_voting_t* hala_voting_create(hala_voting_type_t voting_type) {
    hala_voting_t* voting = (hala_voting_t*)malloc(sizeof(hala_voting_t));
    if (!voting) return NULL;

    voting->models = NULL;
    voting->n_models = 0;
    voting->n_features = 0;
    voting->n_classes = 0;
    voting->voting_type = voting_type;
    voting->model_weights = NULL;

    return voting;
}

void hala_voting_add_model(hala_voting_t* voting, hala_base_model_t* model, double weight) {
    if (!voting || !model) return;

    voting->n_models++;
    voting->models = (hala_base_model_t**)realloc(
        voting->models,
        voting->n_models * sizeof(hala_base_model_t*)
    );
    voting->model_weights = (double*)realloc(
        voting->model_weights,
        voting->n_models * sizeof(double)
    );

    voting->models[voting->n_models - 1] = model;
    voting->model_weights[voting->n_models - 1] = weight;
}

void hala_voting_fit(hala_voting_t* voting, const hala_array_t* X, const hala_array_t* y) {
    if (!voting || !X || !y) return;

    voting->n_features = X->shape[1];

    for (int32_t i = 0; i < voting->n_models; i++) {
        if (voting->models[i] && voting->models[i]->fit) {
            voting->models[i]->fit(voting->models[i], X, y);
        }
    }
}

hala_array_t* hala_voting_predict(const hala_voting_t* voting, const hala_array_t* X) {
    if (!voting || !X) return NULL;

    int32_t n_samples = X->shape[0];
    hala_array_t* result = hala_array_create(1, (int32_t[]){n_samples});

    if (voting->voting_type == VOTING_HARD) {
        double* votes = (double*)calloc(n_samples * 100, sizeof(double));

        for (int32_t i = 0; i < voting->n_models; i++) {
            if (!voting->models[i] || !voting->models[i]->predict) continue;

            hala_array_t* pred = voting->models[i]->predict(voting->models[i], X);
            if (!pred) continue;

            double weight = voting->model_weights ? voting->model_weights[i] : 1.0;

            for (int32_t j = 0; j < n_samples; j++) {
                int32_t class_idx = (int32_t)pred->data[j];
                votes[j * 100 + class_idx] += weight;
            }

            hala_array_destroy(pred);
        }

        for (int32_t i = 0; i < n_samples; i++) {
            int32_t max_class = 0;
            double max_votes = votes[i * 100];
            for (int32_t c = 1; c < 100; c++) {
                if (votes[i * 100 + c] > max_votes) {
                    max_votes = votes[i * 100 + c];
                    max_class = c;
                }
            }
            result->data[i] = (double)max_class;
        }

        free(votes);
    } else {
        hala_array_t* proba = hala_voting_predict_proba(voting, X);
        if (proba) {
            int32_t n_classes = proba->shape[1];
            for (int32_t i = 0; i < n_samples; i++) {
                int32_t max_class = 0;
                double max_prob = proba->data[i * n_classes];
                for (int32_t c = 1; c < n_classes; c++) {
                    if (proba->data[i * n_classes + c] > max_prob) {
                        max_prob = proba->data[i * n_classes + c];
                        max_class = c;
                    }
                }
                result->data[i] = (double)max_class;
            }
            hala_array_destroy(proba);
        }
    }

    return result;
}

hala_array_t* hala_voting_predict_proba(const hala_voting_t* voting, const hala_array_t* X) {
    if (!voting || !X) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t n_classes = voting->n_classes > 0 ? voting->n_classes : 2;

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    double total_weight = 0.0;

    for (int32_t i = 0; i < voting->n_models; i++) {
        if (!voting->models[i] || !voting->models[i]->predict_proba) continue;

        hala_array_t* proba = voting->models[i]->predict_proba(voting->models[i], X);
        if (!proba) continue;

        double weight = voting->model_weights ? voting->model_weights[i] : 1.0;
        total_weight += weight;

        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j] * weight;
        }

        hala_array_destroy(proba);
    }

    if (total_weight > 1e-10) {
        for (int32_t i = 0; i < n_samples * n_classes; i++) {
            result->data[i] /= total_weight;
        }
    }

    return result;
}

void hala_voting_destroy(hala_voting_t* voting) {
    if (!voting) return;

    if (voting->models) {
        for (int32_t i = 0; i < voting->n_models; i++) {
            if (voting->models[i]) {
                hala_base_model_destroy(voting->models[i]);
            }
        }
        free(voting->models);
    }

    free(voting->model_weights);
    free(voting);
}

/* ================================================================== */
/*  Blending Implementation                                           */
/* ================================================================== */

hala_blending_t* hala_blending_create(double holdout_ratio, uint64_t seed) {
    hala_blending_t* blending = (hala_blending_t*)malloc(sizeof(hala_blending_t));
    if (!blending) return NULL;

    blending->base_models = NULL;
    blending->n_base_models = 0;
    blending->blender = NULL;
    blending->n_features = 0;
    blending->n_classes = 0;
    blending->holdout_ratio = holdout_ratio;
    blending->seed = seed;

    return blending;
}

void hala_blending_add_base_model(hala_blending_t* blending, hala_base_model_t* model) {
    if (!blending || !model) return;

    blending->n_base_models++;
    blending->base_models = (hala_base_model_t**)realloc(
        blending->base_models,
        blending->n_base_models * sizeof(hala_base_model_t*)
    );
    blending->base_models[blending->n_base_models - 1] = model;
}

void hala_blending_set_blender(hala_blending_t* blending, hala_base_model_t* model) {
    if (!blending) return;
    blending->blender = model;
}

void hala_blending_fit(
    hala_blending_t* blending,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!blending || !X || !y || !blending->blender) return;

    int32_t n_samples = X->shape[0];
    blending->n_features = X->shape[1];

    // Split data into train and holdout
    int32_t n_train = (int32_t)(n_samples * (1.0 - blending->holdout_ratio));
    int32_t n_holdout = n_samples - n_train;

    // Simplified: use first n_train samples for training, rest for blending
    hala_array_t* X_train = hala_array_create(2, (int32_t[]){n_train, X->shape[1]});
    hala_array_t* y_train = hala_array_create(1, (int32_t[]){n_train});
    hala_array_t* X_holdout = hala_array_create(2, (int32_t[]){n_holdout, X->shape[1]});
    hala_array_t* y_holdout = hala_array_create(1, (int32_t[]){n_holdout});

    memcpy(X_train->data, X->data, n_train * X->shape[1] * sizeof(double));
    memcpy(y_train->data, y->data, n_train * sizeof(double));
    memcpy(X_holdout->data, X->data + n_train * X->shape[1], n_holdout * X->shape[1] * sizeof(double));
    memcpy(y_holdout->data, y->data + n_train, n_holdout * sizeof(double));

    // Train base models on training set
    for (int32_t i = 0; i < blending->n_base_models; i++) {
        if (blending->base_models[i] && blending->base_models[i]->fit) {
            blending->base_models[i]->fit(blending->base_models[i], X_train, y_train);
        }
    }

    // Generate predictions on holdout set
    hala_array_t* blend_X = hala_array_create(2, (int32_t[]){n_holdout, blending->n_base_models});

    for (int32_t i = 0; i < blending->n_base_models; i++) {
        if (!blending->base_models[i] || !blending->base_models[i]->predict) continue;

        hala_array_t* pred = blending->base_models[i]->predict(blending->base_models[i], X_holdout);
        if (pred) {
            for (int32_t j = 0; j < n_holdout; j++) {
                blend_X->data[j * blending->n_base_models + i] = pred->data[j];
            }
            hala_array_destroy(pred);
        }
    }

    // Train blender on holdout predictions
    if (blending->blender->fit) {
        blending->blender->fit(blending->blender, blend_X, y_holdout);
    }

    hala_array_destroy(X_train);
    hala_array_destroy(y_train);
    hala_array_destroy(X_holdout);
    hala_array_destroy(y_holdout);
    hala_array_destroy(blend_X);
}

hala_array_t* hala_blending_predict(
    const hala_blending_t* blending,
    const hala_array_t* X
) {
    if (!blending || !X || !blending->blender) return NULL;

    int32_t n_samples = X->shape[0];

    // Generate base model predictions
    hala_array_t* blend_X = hala_array_create(2, (int32_t[]){n_samples, blending->n_base_models});

    for (int32_t i = 0; i < blending->n_base_models; i++) {
        if (!blending->base_models[i] || !blending->base_models[i]->predict) continue;

        hala_array_t* pred = blending->base_models[i]->predict(blending->base_models[i], X);
        if (pred) {
            for (int32_t j = 0; j < n_samples; j++) {
                blend_X->data[j * blending->n_base_models + i] = pred->data[j];
            }
            hala_array_destroy(pred);
        }
    }

    // Blender prediction
    hala_array_t* result = NULL;
    if (blending->blender->predict) {
        result = blending->blender->predict(blending->blender, blend_X);
    }

    hala_array_destroy(blend_X);
    return result;
}

hala_array_t* hala_blending_predict_proba(
    const hala_blending_t* blending,
    const hala_array_t* X
) {
    if (!blending || !X || !blending->blender) return NULL;

    int32_t n_samples = X->shape[0];

    // Generate base model predictions
    hala_array_t* blend_X = hala_array_create(2, (int32_t[]){n_samples, blending->n_base_models});

    for (int32_t i = 0; i < blending->n_base_models; i++) {
        if (!blending->base_models[i] || !blending->base_models[i]->predict) continue;

        hala_array_t* pred = blending->base_models[i]->predict(blending->base_models[i], X);
        if (pred) {
            for (int32_t j = 0; j < n_samples; j++) {
                blend_X->data[j * blending->n_base_models + i] = pred->data[j];
            }
            hala_array_destroy(pred);
        }
    }

    // Blender probability prediction
    hala_array_t* result = NULL;
    if (blending->blender->predict_proba) {
        result = blending->blender->predict_proba(blending->blender, blend_X);
    }

    hala_array_destroy(blend_X);
    return result;
}

void hala_blending_destroy(hala_blending_t* blending) {
    if (!blending) return;

    if (blending->base_models) {
        for (int32_t i = 0; i < blending->n_base_models; i++) {
            if (blending->base_models[i]) {
                hala_base_model_destroy(blending->base_models[i]);
            }
        }
        free(blending->base_models);
    }

    if (blending->blender) {
        hala_base_model_destroy(blending->blender);
    }

    free(blending);
}

/* ================================================================== */
/*  Deep Learning Ensemble Implementation                             */
/* ================================================================== */

hala_dl_ensemble_t* hala_dl_ensemble_create(
    hala_fusion_type_t fusion_type,
    double temperature
) {
    hala_dl_ensemble_t* ensemble = (hala_dl_ensemble_t*)malloc(sizeof(hala_dl_ensemble_t));
    if (!ensemble) return NULL;

    ensemble->models = NULL;
    ensemble->n_models = 0;
    ensemble->n_features = 0;
    ensemble->n_classes = 0;
    ensemble->fusion_type = fusion_type;
    ensemble->fusion_weights = NULL;
    ensemble->temperature = temperature;

    return ensemble;
}

void hala_dl_ensemble_add_model(hala_dl_ensemble_t* ensemble, hala_base_model_t* model) {
    if (!ensemble || !model) return;

    ensemble->n_models++;
    ensemble->models = (hala_base_model_t**)realloc(
        ensemble->models,
        ensemble->n_models * sizeof(hala_base_model_t*)
    );
    ensemble->models[ensemble->n_models - 1] = model;
}

void hala_dl_ensemble_fit(
    hala_dl_ensemble_t* ensemble,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!ensemble || !X || !y) return;

    ensemble->n_features = X->shape[1];

    // Train all models
    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (ensemble->models[i] && ensemble->models[i]->fit) {
            ensemble->models[i]->fit(ensemble->models[i], X, y);
        }
    }

    // Learn fusion weights if needed
    if (ensemble->fusion_type == FUSION_LEARNED) {
        hala_array_t** predictions = (hala_array_t**)malloc(ensemble->n_models * sizeof(hala_array_t*));

        for (int32_t i = 0; i < ensemble->n_models; i++) {
            if (ensemble->models[i] && ensemble->models[i]->predict) {
                predictions[i] = ensemble->models[i]->predict(ensemble->models[i], X);
            } else {
                predictions[i] = NULL;
            }
        }

        ensemble->fusion_weights = hala_fusion_learn_weights(predictions, y, ensemble->n_models);

        for (int32_t i = 0; i < ensemble->n_models; i++) {
            if (predictions[i]) hala_array_destroy(predictions[i]);
        }
        free(predictions);
    }
}

hala_array_t* hala_dl_ensemble_predict(
    const hala_dl_ensemble_t* ensemble,
    const hala_array_t* X
) {
    if (!ensemble || !X) return NULL;

    hala_array_t** predictions = (hala_array_t**)malloc(ensemble->n_models * sizeof(hala_array_t*));

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (ensemble->models[i] && ensemble->models[i]->predict) {
            predictions[i] = ensemble->models[i]->predict(ensemble->models[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    hala_array_t* result = NULL;

    switch (ensemble->fusion_type) {
        case FUSION_AVERAGE:
            result = hala_fusion_average(predictions, ensemble->n_models);
            break;
        case FUSION_WEIGHTED:
        case FUSION_LEARNED:
            result = hala_fusion_weighted_average(predictions, ensemble->fusion_weights, ensemble->n_models);
            break;
        case FUSION_RANK:
            result = hala_fusion_rank(predictions, ensemble->n_models);
            break;
        default:
            result = hala_fusion_average(predictions, ensemble->n_models);
            break;
    }

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_dl_ensemble_predict_proba(
    const hala_dl_ensemble_t* ensemble,
    const hala_array_t* X
) {
    if (!ensemble || !X) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t n_classes = ensemble->n_classes > 0 ? ensemble->n_classes : 2;

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    double total_weight = 0.0;

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (!ensemble->models[i] || !ensemble->models[i]->predict_proba) continue;

        hala_array_t* proba = ensemble->models[i]->predict_proba(ensemble->models[i], X);
        if (!proba) continue;

        double weight = (ensemble->fusion_weights && ensemble->fusion_type == FUSION_LEARNED) ?
            ensemble->fusion_weights[i] : 1.0;
        total_weight += weight;

        // Apply temperature scaling
        for (int32_t j = 0; j < n_samples; j++) {
            double sum = 0.0;
            for (int32_t c = 0; c < n_classes; c++) {
                double val = exp(proba->data[j * n_classes + c] / ensemble->temperature);
                result->data[j * n_classes + c] += val * weight;
                sum += val;
            }
        }

        hala_array_destroy(proba);
    }

    // Normalize
    if (total_weight > 1e-10) {
        for (int32_t i = 0; i < n_samples; i++) {
            double sum = 0.0;
            for (int32_t c = 0; c < n_classes; c++) {
                sum += result->data[i * n_classes + c];
            }
            if (sum > 1e-10) {
                for (int32_t c = 0; c < n_classes; c++) {
                    result->data[i * n_classes + c] /= sum;
                }
            }
        }
    }

    return result;
}

void hala_dl_ensemble_destroy(hala_dl_ensemble_t* ensemble) {
    if (!ensemble) return;

    if (ensemble->models) {
        for (int32_t i = 0; i < ensemble->n_models; i++) {
            if (ensemble->models[i]) {
                hala_base_model_destroy(ensemble->models[i]);
            }
        }
        free(ensemble->models);
    }

    free(ensemble->fusion_weights);
    free(ensemble);
}

/* ================================================================== */
/*  Snapshot Ensemble Implementation                                  */
/* ================================================================== */

hala_snapshot_ensemble_t* hala_snapshot_ensemble_create(int32_t n_snapshots) {
    hala_snapshot_ensemble_t* ensemble = (hala_snapshot_ensemble_t*)malloc(sizeof(hala_snapshot_ensemble_t));
    if (!ensemble) return NULL;

    ensemble->snapshots = (hala_base_model_t**)calloc(n_snapshots, sizeof(hala_base_model_t*));
    ensemble->snapshot_epochs = (int32_t*)calloc(n_snapshots, sizeof(int32_t));
    ensemble->snapshot_weights = (double*)malloc(n_snapshots * sizeof(double));

    if (!ensemble->snapshots || !ensemble->snapshot_epochs || !ensemble->snapshot_weights) {
        free(ensemble->snapshots);
        free(ensemble->snapshot_epochs);
        free(ensemble->snapshot_weights);
        free(ensemble);
        return NULL;
    }

    ensemble->n_snapshots = n_snapshots;
    ensemble->n_features = 0;
    ensemble->n_classes = 0;

    // Equal weights by default
    for (int32_t i = 0; i < n_snapshots; i++) {
        ensemble->snapshot_weights[i] = 1.0 / n_snapshots;
    }

    return ensemble;
}

void hala_snapshot_ensemble_add_snapshot(
    hala_snapshot_ensemble_t* ensemble,
    hala_base_model_t* model,
    int32_t epoch
) {
    if (!ensemble || !model) return;

    for (int32_t i = 0; i < ensemble->n_snapshots; i++) {
        if (!ensemble->snapshots[i]) {
            ensemble->snapshots[i] = model;
            ensemble->snapshot_epochs[i] = epoch;
            break;
        }
    }
}

hala_array_t* hala_snapshot_ensemble_predict(
    const hala_snapshot_ensemble_t* ensemble,
    const hala_array_t* X
) {
    if (!ensemble || !X) return NULL;

    hala_array_t** predictions = (hala_array_t**)malloc(ensemble->n_snapshots * sizeof(hala_array_t*));

    for (int32_t i = 0; i < ensemble->n_snapshots; i++) {
        if (ensemble->snapshots[i] && ensemble->snapshots[i]->predict) {
            predictions[i] = ensemble->snapshots[i]->predict(ensemble->snapshots[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    hala_array_t* result = hala_fusion_weighted_average(
        predictions,
        ensemble->snapshot_weights,
        ensemble->n_snapshots
    );

    for (int32_t i = 0; i < ensemble->n_snapshots; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_snapshot_ensemble_predict_proba(
    const hala_snapshot_ensemble_t* ensemble,
    const hala_array_t* X
) {
    if (!ensemble || !X) return NULL;

    int32_t n_samples = X->shape[0];
    int32_t n_classes = ensemble->n_classes > 0 ? ensemble->n_classes : 2;

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    for (int32_t i = 0; i < ensemble->n_snapshots; i++) {
        if (!ensemble->snapshots[i] || !ensemble->snapshots[i]->predict_proba) continue;

        hala_array_t* proba = ensemble->snapshots[i]->predict_proba(ensemble->snapshots[i], X);
        if (!proba) continue;

        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j] * ensemble->snapshot_weights[i];
        }

        hala_array_destroy(proba);
    }

    return result;
}

void hala_snapshot_ensemble_destroy(hala_snapshot_ensemble_t* ensemble) {
    if (!ensemble) return;

    if (ensemble->snapshots) {
        for (int32_t i = 0; i < ensemble->n_snapshots; i++) {
            if (ensemble->snapshots[i]) {
                hala_base_model_destroy(ensemble->snapshots[i]);
            }
        }
        free(ensemble->snapshots);
    }

    free(ensemble->snapshot_epochs);
    free(ensemble->snapshot_weights);
    free(ensemble);
}

/* ================================================================== */
/*  Prediction Fusion Utilities                                       */
/* ================================================================== */

hala_array_t* hala_fusion_average(hala_array_t** predictions, int32_t n_predictions) {
    if (!predictions || n_predictions == 0) return NULL;

    // Find first valid prediction to get dimensions
    hala_array_t* first = NULL;
    for (int32_t i = 0; i < n_predictions; i++) {
        if (predictions[i]) {
            first = predictions[i];
            break;
        }
    }

    if (!first) return NULL;

    hala_array_t* result = hala_array_create(first->ndim, first->shape);
    memset(result->data, 0, result->size * sizeof(double));

    int32_t valid_count = 0;

    for (int32_t i = 0; i < n_predictions; i++) {
        if (!predictions[i]) continue;

        for (int32_t j = 0; j < result->size; j++) {
            result->data[j] += predictions[i]->data[j];
        }
        valid_count++;
    }

    if (valid_count > 0) {
        for (int32_t i = 0; i < result->size; i++) {
            result->data[i] /= valid_count;
        }
    }

    return result;
}

hala_array_t* hala_fusion_weighted_average(
    hala_array_t** predictions,
    const double* weights,
    int32_t n_predictions
) {
    if (!predictions || n_predictions == 0) return NULL;

    hala_array_t* first = NULL;
    for (int32_t i = 0; i < n_predictions; i++) {
        if (predictions[i]) {
            first = predictions[i];
            break;
        }
    }

    if (!first) return NULL;

    hala_array_t* result = hala_array_create(first->ndim, first->shape);
    memset(result->data, 0, result->size * sizeof(double));

    double total_weight = 0.0;

    for (int32_t i = 0; i < n_predictions; i++) {
        if (!predictions[i]) continue;

        double w = weights ? weights[i] : 1.0;
        total_weight += w;

        for (int32_t j = 0; j < result->size; j++) {
            result->data[j] += predictions[i]->data[j] * w;
        }
    }

    if (total_weight > 1e-10) {
        for (int32_t i = 0; i < result->size; i++) {
            result->data[i] /= total_weight;
        }
    }

    return result;
}

hala_array_t* hala_fusion_rank(hala_array_t** predictions, int32_t n_predictions) {
    if (!predictions || n_predictions == 0) return NULL;

    hala_array_t* first = NULL;
    for (int32_t i = 0; i < n_predictions; i++) {
        if (predictions[i]) {
            first = predictions[i];
            break;
        }
    }

    if (!first) return NULL;

    int32_t n_samples = first->shape[0];
    hala_array_t* result = hala_array_create(first->ndim, first->shape);
    memset(result->data, 0, result->size * sizeof(double));

    // Rank-based fusion: convert predictions to ranks and average
    for (int32_t i = 0; i < n_predictions; i++) {
        if (!predictions[i]) continue;

        // Simple ranking: higher value = higher rank
        for (int32_t j = 0; j < n_samples; j++) {
            double rank = 0.0;
            double val = predictions[i]->data[j];

            for (int32_t k = 0; k < n_samples; k++) {
                if (predictions[i]->data[k] < val) rank += 1.0;
            }

            result->data[j] += rank;
        }
    }

    // Average ranks
    for (int32_t i = 0; i < result->size; i++) {
        result->data[i] /= n_predictions;
    }

    return result;
}

double* hala_fusion_learn_weights(
    hala_array_t** predictions,
    const hala_array_t* y_true,
    int32_t n_predictions
) {
    if (!predictions || !y_true || n_predictions == 0) return NULL;

    double* weights = (double*)malloc(n_predictions * sizeof(double));

    // Simple approach: weight by accuracy
    double total_accuracy = 0.0;

    for (int32_t i = 0; i < n_predictions; i++) {
        if (!predictions[i]) {
            weights[i] = 0.0;
            continue;
        }

        int32_t correct = 0;
        int32_t n_samples = predictions[i]->shape[0];

        for (int32_t j = 0; j < n_samples; j++) {
            if (fabs(predictions[i]->data[j] - y_true->data[j]) < 1e-6) {
                correct++;
            }
        }

        double accuracy = (double)correct / n_samples;
        weights[i] = accuracy;
        total_accuracy += accuracy;
    }

    // Normalize weights
    if (total_accuracy > 1e-10) {
        for (int32_t i = 0; i < n_predictions; i++) {
            weights[i] /= total_accuracy;
        }
    } else {
        // Equal weights if all models fail
        for (int32_t i = 0; i < n_predictions; i++) {
            weights[i] = 1.0 / n_predictions;
        }
    }

    return weights;
}

hala_array_t* hala_fusion_dynamic(
    hala_array_t** predictions,
    const hala_array_t* X,
    int32_t n_predictions
) {
    // Dynamic fusion based on input characteristics
    // Simplified: use average fusion
    return hala_fusion_average(predictions, n_predictions);
}

hala_array_t* hala_fusion_conditional(
    hala_array_t** predictions,
    const hala_array_t* conditions,
    int32_t n_predictions
) {
    // Conditional fusion based on conditions
    // Simplified: use average fusion
    return hala_fusion_average(predictions, n_predictions);
}

/* ================================================================== */
/*  Diversity Metrics                                                 */
/* ================================================================== */

double hala_diversity_q_statistic(
    const hala_array_t* pred1,
    const hala_array_t* pred2,
    const hala_array_t* y_true
) {
    if (!pred1 || !pred2 || !y_true) return 0.0;

    int32_t n_samples = pred1->shape[0];
    int32_t n11 = 0, n10 = 0, n01 = 0, n00 = 0;

    for (int32_t i = 0; i < n_samples; i++) {
        bool correct1 = fabs(pred1->data[i] - y_true->data[i]) < 1e-6;
        bool correct2 = fabs(pred2->data[i] - y_true->data[i]) < 1e-6;

        if (correct1 && correct2) n11++;
        else if (correct1 && !correct2) n10++;
        else if (!correct1 && correct2) n01++;
        else n00++;
    }

    double numerator = (double)(n11 * n00 - n01 * n10);
    double denominator = (double)(n11 * n00 + n01 * n10);

    return denominator > 1e-10 ? numerator / denominator : 0.0;
}

double hala_diversity_correlation(
    const hala_array_t* pred1,
    const hala_array_t* pred2
) {
    if (!pred1 || !pred2) return 0.0;

    int32_t n = pred1->shape[0];

    // Calculate means
    double mean1 = 0.0, mean2 = 0.0;
    for (int32_t i = 0; i < n; i++) {
        mean1 += pred1->data[i];
        mean2 += pred2->data[i];
    }
    mean1 /= n;
    mean2 /= n;

    // Calculate correlation
    double cov = 0.0, var1 = 0.0, var2 = 0.0;
    for (int32_t i = 0; i < n; i++) {
        double d1 = pred1->data[i] - mean1;
        double d2 = pred2->data[i] - mean2;
        cov += d1 * d2;
        var1 += d1 * d1;
        var2 += d2 * d2;
    }

    double denom = sqrt(var1 * var2);
    return denom > 1e-10 ? cov / denom : 0.0;
}

double hala_diversity_disagreement(
    const hala_array_t* pred1,
    const hala_array_t* pred2
) {
    if (!pred1 || !pred2) return 0.0;

    int32_t n_samples = pred1->shape[0];
    int32_t disagreements = 0;

    for (int32_t i = 0; i < n_samples; i++) {
        if (fabs(pred1->data[i] - pred2->data[i]) > 1e-6) {
            disagreements++;
        }
    }

    return (double)disagreements / n_samples;
}

double hala_diversity_double_fault(
    const hala_array_t* pred1,
    const hala_array_t* pred2,
    const hala_array_t* y_true
) {
    if (!pred1 || !pred2 || !y_true) return 0.0;

    int32_t n_samples = pred1->shape[0];
    int32_t double_faults = 0;

    for (int32_t i = 0; i < n_samples; i++) {
        bool wrong1 = fabs(pred1->data[i] - y_true->data[i]) > 1e-6;
        bool wrong2 = fabs(pred2->data[i] - y_true->data[i]) > 1e-6;

        if (wrong1 && wrong2) {
            double_faults++;
        }
    }

    return (double)double_faults / n_samples;
}

double hala_diversity_kw_variance(
    hala_array_t** predictions,
    int32_t n_predictions,
    const hala_array_t* y_true
) {
    if (!predictions || !y_true || n_predictions == 0) return 0.0;

    int32_t n_samples = y_true->shape[0];
    double total_variance = 0.0;

    for (int32_t i = 0; i < n_samples; i++) {
        int32_t correct_count = 0;

        for (int32_t j = 0; j < n_predictions; j++) {
            if (!predictions[j]) continue;

            if (fabs(predictions[j]->data[i] - y_true->data[i]) < 1e-6) {
                correct_count++;
            }
        }

        double l = (double)correct_count / n_predictions;
        total_variance += l * (1.0 - l);
    }

    return total_variance / n_samples;
}

/* ================================================================== */
/*  Ensemble Utilities                                                */
/* ================================================================== */

double hala_ensemble_diversity(
    hala_array_t** predictions,
    int32_t n_predictions,
    const hala_array_t* y_true
) {
    if (!predictions || !y_true || n_predictions < 2) return 0.0;

    double total_diversity = 0.0;
    int32_t pairs = 0;

    for (int32_t i = 0; i < n_predictions; i++) {
        for (int32_t j = i + 1; j < n_predictions; j++) {
            if (!predictions[i] || !predictions[j]) continue;

            double q = hala_diversity_q_statistic(predictions[i], predictions[j], y_true);
            total_diversity += (1.0 - q); // Higher diversity = lower Q
            pairs++;
        }
    }

    return pairs > 0 ? total_diversity / pairs : 0.0;
}

int32_t* hala_ensemble_prune(
    hala_array_t** predictions,
    const hala_array_t* y_true,
    int32_t n_predictions,
    int32_t target_size,
    int32_t* out_size
) {
    if (!predictions || !y_true || n_predictions == 0 || target_size <= 0) {
        *out_size = 0;
        return NULL;
    }

    // Calculate accuracy for each model
    double* accuracies = (double*)malloc(n_predictions * sizeof(double));
    int32_t n_samples = y_true->shape[0];

    for (int32_t i = 0; i < n_predictions; i++) {
        if (!predictions[i]) {
            accuracies[i] = 0.0;
            continue;
        }

        int32_t correct = 0;
        for (int32_t j = 0; j < n_samples; j++) {
            if (fabs(predictions[i]->data[j] - y_true->data[j]) < 1e-6) {
                correct++;
            }
        }
        accuracies[i] = (double)correct / n_samples;
    }

    // Select top models by accuracy
    int32_t* indices = (int32_t*)malloc(n_predictions * sizeof(int32_t));
    for (int32_t i = 0; i < n_predictions; i++) {
        indices[i] = i;
    }

    // Simple selection sort to get top models
    for (int32_t i = 0; i < target_size && i < n_predictions; i++) {
        int32_t max_idx = i;
        for (int32_t j = i + 1; j < n_predictions; j++) {
            if (accuracies[j] > accuracies[max_idx]) {
                max_idx = j;
            }
        }

        // Swap
        double temp_acc = accuracies[i];
        accuracies[i] = accuracies[max_idx];
        accuracies[max_idx] = temp_acc;

        int32_t temp_idx = indices[i];
        indices[i] = indices[max_idx];
        indices[max_idx] = temp_idx;
    }

    free(accuracies);

    *out_size = target_size < n_predictions ? target_size : n_predictions;
    return indices;
}

int32_t* hala_ensemble_select_diverse(
    hala_array_t** predictions,
    int32_t n_predictions,
    int32_t target_size,
    int32_t* out_size
) {
    if (!predictions || n_predictions == 0 || target_size <= 0) {
        *out_size = 0;
        return NULL;
    }

    int32_t* selected = (int32_t*)malloc(target_size * sizeof(int32_t));
    bool* used = (bool*)calloc(n_predictions, sizeof(bool));

    // Select first model
    selected[0] = 0;
    used[0] = true;
    int32_t n_selected = 1;

    // Greedily select most diverse models
    while (n_selected < target_size && n_selected < n_predictions) {
        int32_t best_idx = -1;
        double best_diversity = -1.0;

        for (int32_t i = 0; i < n_predictions; i++) {
            if (used[i] || !predictions[i]) continue;

            // Calculate average disagreement with selected models
            double avg_disagreement = 0.0;
            for (int32_t j = 0; j < n_selected; j++) {
                avg_disagreement += hala_diversity_disagreement(
                    predictions[i],
                    predictions[selected[j]]
                );
            }
            avg_disagreement /= n_selected;

            if (avg_disagreement > best_diversity) {
                best_diversity = avg_disagreement;
                best_idx = i;
            }
        }

        if (best_idx >= 0) {
            selected[n_selected] = best_idx;
            used[best_idx] = true;
            n_selected++;
        } else {
            break;
        }
    }

    free(used);
    *out_size = n_selected;
    return selected;
}

