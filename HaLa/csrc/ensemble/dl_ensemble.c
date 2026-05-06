/**
 * dl_ensemble.c - Deep Learning Ensemble Implementation
 */

#include "dl_ensemble.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ================================================================== */
/*  Neural Network Model Averaging                                    */
/* ================================================================== */

hala_nn_averaging_t* hala_nn_averaging_create(
    int32_t n_models,
    bool use_swa,
    double swa_start,
    double swa_lr
) {
    hala_nn_averaging_t* avg = (hala_nn_averaging_t*)malloc(sizeof(hala_nn_averaging_t));
    if (!avg) return NULL;

    avg->models = (hala_base_model_t**)calloc(n_models, sizeof(hala_base_model_t*));
    avg->weights = (double*)malloc(n_models * sizeof(double));

    if (!avg->models || !avg->weights) {
        free(avg->models);
        free(avg->weights);
        free(avg);
        return NULL;
    }

    avg->n_models = n_models;
    avg->use_swa = use_swa;
    avg->swa_start = swa_start;
    avg->swa_lr = swa_lr;

    // Equal weights by default
    for (int32_t i = 0; i < n_models; i++) {
        avg->weights[i] = 1.0 / n_models;
    }

    return avg;
}

void hala_nn_averaging_add_model(
    hala_nn_averaging_t* avg,
    hala_base_model_t* model,
    double weight
) {
    if (!avg || !model) return;

    for (int32_t i = 0; i < avg->n_models; i++) {
        if (!avg->models[i]) {
            avg->models[i] = model;
            avg->weights[i] = weight;
            break;
        }
    }
}

hala_array_t* hala_nn_averaging_predict(
    const hala_nn_averaging_t* avg,
    const hala_array_t* X
) {
    if (!avg || !X) return NULL;

    hala_array_t** predictions = (hala_array_t**)malloc(avg->n_models * sizeof(hala_array_t*));

    for (int32_t i = 0; i < avg->n_models; i++) {
        if (avg->models[i] && avg->models[i]->predict) {
            predictions[i] = avg->models[i]->predict(avg->models[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    hala_array_t* result = hala_fusion_weighted_average(predictions, avg->weights, avg->n_models);

    for (int32_t i = 0; i < avg->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_nn_averaging_predict_proba(
    const hala_nn_averaging_t* avg,
    const hala_array_t* X
) {
    if (!avg || !X) return NULL;

    // Get first valid prediction to determine dimensions
    hala_array_t* first_proba = NULL;
    for (int32_t i = 0; i < avg->n_models; i++) {
        if (avg->models[i] && avg->models[i]->predict_proba) {
            first_proba = avg->models[i]->predict_proba(avg->models[i], X);
            if (first_proba) break;
        }
    }

    if (!first_proba) return NULL;

    int32_t n_samples = first_proba->shape[0];
    int32_t n_classes = first_proba->shape[1];

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    // Add first prediction
    for (int32_t i = 0; i < n_samples * n_classes; i++) {
        result->data[i] = first_proba->data[i] * avg->weights[0];
    }
    hala_array_destroy(first_proba);

    // Add remaining predictions
    for (int32_t i = 1; i < avg->n_models; i++) {
        if (!avg->models[i] || !avg->models[i]->predict_proba) continue;

        hala_array_t* proba = avg->models[i]->predict_proba(avg->models[i], X);
        if (!proba) continue;

        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j] * avg->weights[i];
        }

        hala_array_destroy(proba);
    }

    return result;
}

void hala_nn_averaging_destroy(hala_nn_averaging_t* avg) {
    if (!avg) return;

    if (avg->models) {
        for (int32_t i = 0; i < avg->n_models; i++) {
            if (avg->models[i]) {
                hala_base_model_destroy(avg->models[i]);
            }
        }
        free(avg->models);
    }

    free(avg->weights);
    free(avg);
}

/* ================================================================== */
/*  Cyclic Snapshot Ensemble                                          */
/* ================================================================== */

hala_cyclic_snapshot_t* hala_cyclic_snapshot_create(
    int32_t n_cycles,
    int32_t cycle_length,
    double base_lr,
    double max_lr
) {
    hala_cyclic_snapshot_t* snapshot = (hala_cyclic_snapshot_t*)malloc(sizeof(hala_cyclic_snapshot_t));
    if (!snapshot) return NULL;

    snapshot->snapshots = (hala_base_model_t**)calloc(n_cycles, sizeof(hala_base_model_t*));
    snapshot->snapshot_epochs = (int32_t*)calloc(n_cycles, sizeof(int32_t));
    snapshot->snapshot_lrs = (double*)calloc(n_cycles, sizeof(double));

    if (!snapshot->snapshots || !snapshot->snapshot_epochs || !snapshot->snapshot_lrs) {
        free(snapshot->snapshots);
        free(snapshot->snapshot_epochs);
        free(snapshot->snapshot_lrs);
        free(snapshot);
        return NULL;
    }

    snapshot->n_snapshots = 0;
    snapshot->base_lr = base_lr;
    snapshot->max_lr = max_lr;
    snapshot->cycle_length = cycle_length;
    snapshot->n_cycles = n_cycles;

    return snapshot;
}

void hala_cyclic_snapshot_add_snapshot(
    hala_cyclic_snapshot_t* snapshot,
    hala_base_model_t* model,
    int32_t epoch,
    double lr
) {
    if (!snapshot || !model || snapshot->n_snapshots >= snapshot->n_cycles) return;

    snapshot->snapshots[snapshot->n_snapshots] = model;
    snapshot->snapshot_epochs[snapshot->n_snapshots] = epoch;
    snapshot->snapshot_lrs[snapshot->n_snapshots] = lr;
    snapshot->n_snapshots++;
}

double hala_cyclic_snapshot_get_lr(
    const hala_cyclic_snapshot_t* snapshot,
    int32_t epoch
) {
    if (!snapshot) return 0.0;

    // Cosine annealing within cycle
    int32_t cycle_pos = epoch % snapshot->cycle_length;
    double progress = (double)cycle_pos / snapshot->cycle_length;

    // Cosine annealing: lr = base_lr + 0.5 * (max_lr - base_lr) * (1 + cos(pi * progress))
    double lr = snapshot->base_lr + 0.5 * (snapshot->max_lr - snapshot->base_lr) *
                (1.0 + cos(M_PI * progress));

    return lr;
}

hala_array_t* hala_cyclic_snapshot_predict(
    const hala_cyclic_snapshot_t* snapshot,
    const hala_array_t* X
) {
    if (!snapshot || !X || snapshot->n_snapshots == 0) return NULL;

    hala_array_t** predictions = (hala_array_t**)malloc(snapshot->n_snapshots * sizeof(hala_array_t*));

    for (int32_t i = 0; i < snapshot->n_snapshots; i++) {
        if (snapshot->snapshots[i] && snapshot->snapshots[i]->predict) {
            predictions[i] = snapshot->snapshots[i]->predict(snapshot->snapshots[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    hala_array_t* result = hala_fusion_average(predictions, snapshot->n_snapshots);

    for (int32_t i = 0; i < snapshot->n_snapshots; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_cyclic_snapshot_predict_proba(
    const hala_cyclic_snapshot_t* snapshot,
    const hala_array_t* X
) {
    if (!snapshot || !X || snapshot->n_snapshots == 0) return NULL;

    hala_array_t* first_proba = NULL;
    for (int32_t i = 0; i < snapshot->n_snapshots; i++) {
        if (snapshot->snapshots[i] && snapshot->snapshots[i]->predict_proba) {
            first_proba = snapshot->snapshots[i]->predict_proba(snapshot->snapshots[i], X);
            if (first_proba) break;
        }
    }

    if (!first_proba) return NULL;

    int32_t n_samples = first_proba->shape[0];
    int32_t n_classes = first_proba->shape[1];

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memcpy(result->data, first_proba->data, n_samples * n_classes * sizeof(double));
    hala_array_destroy(first_proba);

    int32_t valid_count = 1;

    for (int32_t i = 1; i < snapshot->n_snapshots; i++) {
        if (!snapshot->snapshots[i] || !snapshot->snapshots[i]->predict_proba) continue;

        hala_array_t* proba = snapshot->snapshots[i]->predict_proba(snapshot->snapshots[i], X);
        if (!proba) continue;

        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j];
        }

        valid_count++;
        hala_array_destroy(proba);
    }

    // Average
    for (int32_t i = 0; i < n_samples * n_classes; i++) {
        result->data[i] /= valid_count;
    }

    return result;
}

void hala_cyclic_snapshot_destroy(hala_cyclic_snapshot_t* snapshot) {
    if (!snapshot) return;

    if (snapshot->snapshots) {
        for (int32_t i = 0; i < snapshot->n_snapshots; i++) {
            if (snapshot->snapshots[i]) {
                hala_base_model_destroy(snapshot->snapshots[i]);
            }
        }
        free(snapshot->snapshots);
    }

    free(snapshot->snapshot_epochs);
    free(snapshot->snapshot_lrs);
    free(snapshot);
}

/* ================================================================== */
/*  Knowledge Distillation Ensemble                                   */
/* ================================================================== */

hala_distillation_ensemble_t* hala_distillation_ensemble_create(
    double temperature,
    double alpha
) {
    hala_distillation_ensemble_t* distill = (hala_distillation_ensemble_t*)malloc(
        sizeof(hala_distillation_ensemble_t)
    );
    if (!distill) return NULL;

    distill->teacher_models = NULL;
    distill->n_teachers = 0;
    distill->student_model = NULL;
    distill->temperature = temperature;
    distill->alpha = alpha;
    distill->n_features = 0;
    distill->n_classes = 0;

    return distill;
}

void hala_distillation_ensemble_add_teacher(
    hala_distillation_ensemble_t* distill,
    hala_base_model_t* teacher
) {
    if (!distill || !teacher) return;

    distill->n_teachers++;
    distill->teacher_models = (hala_base_model_t**)realloc(
        distill->teacher_models,
        distill->n_teachers * sizeof(hala_base_model_t*)
    );
    distill->teacher_models[distill->n_teachers - 1] = teacher;
}

void hala_distillation_ensemble_set_student(
    hala_distillation_ensemble_t* distill,
    hala_base_model_t* student
) {
    if (!distill) return;
    distill->student_model = student;
}

void hala_distillation_ensemble_train(
    hala_distillation_ensemble_t* distill,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_epochs
) {
    if (!distill || !X || !y || !distill->student_model) return;

    distill->n_features = X->shape[1];
    int32_t n_samples = X->shape[0];

    // Generate soft targets from teacher ensemble
    hala_array_t* soft_targets = NULL;

    if (distill->n_teachers > 0 && distill->teacher_models[0]->predict_proba) {
        soft_targets = distill->teacher_models[0]->predict_proba(distill->teacher_models[0], X);

        if (soft_targets) {
            distill->n_classes = soft_targets->shape[1];

            // Average teacher predictions
            for (int32_t i = 1; i < distill->n_teachers; i++) {
                if (!distill->teacher_models[i] || !distill->teacher_models[i]->predict_proba) continue;

                hala_array_t* proba = distill->teacher_models[i]->predict_proba(distill->teacher_models[i], X);
                if (!proba) continue;

                for (int32_t j = 0; j < n_samples * distill->n_classes; j++) {
                    soft_targets->data[j] += proba->data[j];
                }

                hala_array_destroy(proba);
            }

            // Average and apply temperature
            for (int32_t i = 0; i < n_samples * distill->n_classes; i++) {
                soft_targets->data[i] /= distill->n_teachers;
            }

            soft_targets = hala_temperature_scale(soft_targets, distill->temperature);
        }
    }

    // Train student (simplified - actual implementation would use distillation loss)
    if (distill->student_model->fit) {
        distill->student_model->fit(distill->student_model, X, y);
    }

    if (soft_targets) hala_array_destroy(soft_targets);
}

hala_array_t* hala_distillation_ensemble_predict(
    const hala_distillation_ensemble_t* distill,
    const hala_array_t* X
) {
    if (!distill || !X || !distill->student_model) return NULL;

    if (distill->student_model->predict) {
        return distill->student_model->predict(distill->student_model, X);
    }

    return NULL;
}

hala_array_t* hala_distillation_ensemble_predict_proba(
    const hala_distillation_ensemble_t* distill,
    const hala_array_t* X
) {
    if (!distill || !X || !distill->student_model) return NULL;

    if (distill->student_model->predict_proba) {
        return distill->student_model->predict_proba(distill->student_model, X);
    }

    return NULL;
}

void hala_distillation_ensemble_destroy(hala_distillation_ensemble_t* distill) {
    if (!distill) return;

    if (distill->teacher_models) {
        for (int32_t i = 0; i < distill->n_teachers; i++) {
            if (distill->teacher_models[i]) {
                hala_base_model_destroy(distill->teacher_models[i]);
            }
        }
        free(distill->teacher_models);
    }

    if (distill->student_model) {
        hala_base_model_destroy(distill->student_model);
    }

    free(distill);
}

/* ================================================================== */
/*  Attention-Based Fusion                                            */
/* ================================================================== */

hala_attention_fusion_t* hala_attention_fusion_create(
    int32_t n_models,
    bool learn_attention
) {
    hala_attention_fusion_t* fusion = (hala_attention_fusion_t*)malloc(sizeof(hala_attention_fusion_t));
    if (!fusion) return NULL;

    fusion->models = (hala_base_model_t**)calloc(n_models, sizeof(hala_base_model_t*));
    if (!fusion->models) {
        free(fusion);
        return NULL;
    }

    fusion->n_models = n_models;
    fusion->attention_weights = NULL;
    fusion->n_samples = 0;
    fusion->learn_attention = learn_attention;

    return fusion;
}

void hala_attention_fusion_add_model(
    hala_attention_fusion_t* fusion,
    hala_base_model_t* model
) {
    if (!fusion || !model) return;

    for (int32_t i = 0; i < fusion->n_models; i++) {
        if (!fusion->models[i]) {
            fusion->models[i] = model;
            break;
        }
    }
}

void hala_attention_fusion_fit(
    hala_attention_fusion_t* fusion,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!fusion || !X || !y) return;

    fusion->n_samples = X->shape[0];

    // Train all models
    for (int32_t i = 0; i < fusion->n_models; i++) {
        if (fusion->models[i] && fusion->models[i]->fit) {
            fusion->models[i]->fit(fusion->models[i], X, y);
        }
    }

    // Learn attention weights if enabled
    if (fusion->learn_attention) {
        fusion->attention_weights = (double**)malloc(fusion->n_samples * sizeof(double*));
        for (int32_t i = 0; i < fusion->n_samples; i++) {
            fusion->attention_weights[i] = (double*)malloc(fusion->n_models * sizeof(double));

            // Uniform attention by default
            for (int32_t j = 0; j < fusion->n_models; j++) {
                fusion->attention_weights[i][j] = 1.0 / fusion->n_models;
            }
        }
    }
}

hala_array_t* hala_attention_fusion_predict(
    const hala_attention_fusion_t* fusion,
    const hala_array_t* X
) {
    if (!fusion || !X) return NULL;

    int32_t n_samples = X->shape[0];
    hala_array_t* result = hala_array_create(1, (int32_t[]){n_samples});
    memset(result->data, 0, n_samples * sizeof(double));

    // Get predictions from all models
    hala_array_t** predictions = (hala_array_t**)malloc(fusion->n_models * sizeof(hala_array_t*));

    for (int32_t i = 0; i < fusion->n_models; i++) {
        if (fusion->models[i] && fusion->models[i]->predict) {
            predictions[i] = fusion->models[i]->predict(fusion->models[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    // Apply attention weights
    for (int32_t i = 0; i < n_samples; i++) {
        double sum = 0.0;
        double weight_sum = 0.0;

        for (int32_t j = 0; j < fusion->n_models; j++) {
            if (!predictions[j]) continue;

            double weight = (fusion->attention_weights && i < fusion->n_samples) ?
                fusion->attention_weights[i][j] : 1.0 / fusion->n_models;

            sum += predictions[j]->data[i] * weight;
            weight_sum += weight;
        }

        result->data[i] = weight_sum > 1e-10 ? sum / weight_sum : sum;
    }

    for (int32_t i = 0; i < fusion->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_attention_fusion_predict_proba(
    const hala_attention_fusion_t* fusion,
    const hala_array_t* X
) {
    if (!fusion || !X) return NULL;

    // Get first valid prediction to determine dimensions
    hala_array_t* first_proba = NULL;
    for (int32_t i = 0; i < fusion->n_models; i++) {
        if (fusion->models[i] && fusion->models[i]->predict_proba) {
            first_proba = fusion->models[i]->predict_proba(fusion->models[i], X);
            if (first_proba) break;
        }
    }

    if (!first_proba) return NULL;

    int32_t n_samples = first_proba->shape[0];
    int32_t n_classes = first_proba->shape[1];

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memset(result->data, 0, n_samples * n_classes * sizeof(double));

    // Collect all predictions
    hala_array_t** predictions = (hala_array_t**)malloc(fusion->n_models * sizeof(hala_array_t*));
    predictions[0] = first_proba;

    for (int32_t i = 1; i < fusion->n_models; i++) {
        if (fusion->models[i] && fusion->models[i]->predict_proba) {
            predictions[i] = fusion->models[i]->predict_proba(fusion->models[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    // Apply attention-weighted fusion
    for (int32_t i = 0; i < n_samples; i++) {
        for (int32_t c = 0; c < n_classes; c++) {
            double sum = 0.0;
            double weight_sum = 0.0;

            for (int32_t j = 0; j < fusion->n_models; j++) {
                if (!predictions[j]) continue;

                double weight = (fusion->attention_weights && i < fusion->n_samples) ?
                    fusion->attention_weights[i][j] : 1.0 / fusion->n_models;

                sum += predictions[j]->data[i * n_classes + c] * weight;
                weight_sum += weight;
            }

            result->data[i * n_classes + c] = weight_sum > 1e-10 ? sum / weight_sum : sum;
        }
    }

    for (int32_t i = 0; i < fusion->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

void hala_attention_fusion_destroy(hala_attention_fusion_t* fusion) {
    if (!fusion) return;

    if (fusion->models) {
        for (int32_t i = 0; i < fusion->n_models; i++) {
            if (fusion->models[i]) {
                hala_base_model_destroy(fusion->models[i]);
            }
        }
        free(fusion->models);
    }

    if (fusion->attention_weights) {
        for (int32_t i = 0; i < fusion->n_samples; i++) {
            free(fusion->attention_weights[i]);
        }
        free(fusion->attention_weights);
    }

    free(fusion);
}

/* ================================================================== */
/*  Diverse Neural Network Ensemble                                   */
/* ================================================================== */

hala_diverse_nn_ensemble_t* hala_diverse_nn_ensemble_create(
    int32_t n_models,
    double diversity_penalty,
    double min_diversity
) {
    hala_diverse_nn_ensemble_t* ensemble = (hala_diverse_nn_ensemble_t*)malloc(
        sizeof(hala_diverse_nn_ensemble_t)
    );
    if (!ensemble) return NULL;

    ensemble->models = (hala_base_model_t**)calloc(n_models, sizeof(hala_base_model_t*));
    ensemble->strategies = (hala_diversity_strategy_t*)calloc(n_models, sizeof(hala_diversity_strategy_t));

    if (!ensemble->models || !ensemble->strategies) {
        free(ensemble->models);
        free(ensemble->strategies);
        free(ensemble);
        return NULL;
    }

    ensemble->n_models = n_models;
    ensemble->diversity_penalty = diversity_penalty;
    ensemble->min_diversity = min_diversity;

    return ensemble;
}

void hala_diverse_nn_ensemble_add_model(
    hala_diverse_nn_ensemble_t* ensemble,
    hala_base_model_t* model,
    hala_diversity_strategy_t strategy
) {
    if (!ensemble || !model) return;

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (!ensemble->models[i]) {
            ensemble->models[i] = model;
            ensemble->strategies[i] = strategy;
            break;
        }
    }
}

void hala_diverse_nn_ensemble_fit(
    hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!ensemble || !X || !y) return;

    // Train all models with their diversity strategies
    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (ensemble->models[i] && ensemble->models[i]->fit) {
            ensemble->models[i]->fit(ensemble->models[i], X, y);
        }
    }
}

double hala_diverse_nn_ensemble_measure_diversity(
    const hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X
) {
    if (!ensemble || !X || ensemble->n_models < 2) return 0.0;

    // Get predictions from all models
    hala_array_t** predictions = (hala_array_t**)malloc(ensemble->n_models * sizeof(hala_array_t*));

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (ensemble->models[i] && ensemble->models[i]->predict) {
            predictions[i] = ensemble->models[i]->predict(ensemble->models[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    // Calculate average pairwise disagreement
    double total_disagreement = 0.0;
    int32_t pairs = 0;

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        for (int32_t j = i + 1; j < ensemble->n_models; j++) {
            if (!predictions[i] || !predictions[j]) continue;

            double disagreement = hala_diversity_disagreement(predictions[i], predictions[j]);
            total_disagreement += disagreement;
            pairs++;
        }
    }

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return pairs > 0 ? total_disagreement / pairs : 0.0;
}

hala_array_t* hala_diverse_nn_ensemble_predict(
    const hala_diverse_nn_ensemble_t* ensemble,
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

    hala_array_t* result = hala_fusion_average(predictions, ensemble->n_models);

    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_diverse_nn_ensemble_predict_proba(
    const hala_diverse_nn_ensemble_t* ensemble,
    const hala_array_t* X
) {
    if (!ensemble || !X) return NULL;

    hala_array_t* first_proba = NULL;
    for (int32_t i = 0; i < ensemble->n_models; i++) {
        if (ensemble->models[i] && ensemble->models[i]->predict_proba) {
            first_proba = ensemble->models[i]->predict_proba(ensemble->models[i], X);
            if (first_proba) break;
        }
    }

    if (!first_proba) return NULL;

    int32_t n_samples = first_proba->shape[0];
    int32_t n_classes = first_proba->shape[1];

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memcpy(result->data, first_proba->data, n_samples * n_classes * sizeof(double));
    hala_array_destroy(first_proba);

    int32_t valid_count = 1;

    for (int32_t i = 1; i < ensemble->n_models; i++) {
        if (!ensemble->models[i] || !ensemble->models[i]->predict_proba) continue;

        hala_array_t* proba = ensemble->models[i]->predict_proba(ensemble->models[i], X);
        if (!proba) continue;

        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j];
        }

        valid_count++;
        hala_array_destroy(proba);
    }

    // Average
    for (int32_t i = 0; i < n_samples * n_classes; i++) {
        result->data[i] /= valid_count;
    }

    return result;
}

void hala_diverse_nn_ensemble_destroy(hala_diverse_nn_ensemble_t* ensemble) {
    if (!ensemble) return;

    if (ensemble->models) {
        for (int32_t i = 0; i < ensemble->n_models; i++) {
            if (ensemble->models[i]) {
                hala_base_model_destroy(ensemble->models[i]);
            }
        }
        free(ensemble->models);
    }

    free(ensemble->strategies);
    free(ensemble);
}

/* ================================================================== */
/*  Neural Network Bagging                                            */
/* ================================================================== */

hala_nn_bagging_t* hala_nn_bagging_create(
    int32_t n_models,
    double bootstrap_ratio,
    bool feature_bagging,
    int32_t max_features,
    uint64_t seed
) {
    hala_nn_bagging_t* bagging = (hala_nn_bagging_t*)malloc(sizeof(hala_nn_bagging_t));
    if (!bagging) return NULL;

    bagging->models = (hala_base_model_t**)calloc(n_models, sizeof(hala_base_model_t*));
    if (!bagging->models) {
        free(bagging);
        return NULL;
    }

    bagging->n_models = n_models;
    bagging->bootstrap_ratio = bootstrap_ratio;
    bagging->feature_bagging = feature_bagging;
    bagging->max_features = max_features;
    bagging->seed = seed;

    return bagging;
}

void hala_nn_bagging_add_model(hala_nn_bagging_t* bagging, hala_base_model_t* model) {
    if (!bagging || !model) return;

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (!bagging->models[i]) {
            bagging->models[i] = model;
            break;
        }
    }
}

void hala_nn_bagging_fit(
    hala_nn_bagging_t* bagging,
    const hala_array_t* X,
    const hala_array_t* y
) {
    if (!bagging || !X || !y) return;

    // Train each model on bootstrap sample
    uint64_t seed = bagging->seed;

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (!bagging->models[i]) continue;

        // Create bootstrap sample (simplified)
        if (bagging->models[i]->fit) {
            bagging->models[i]->fit(bagging->models[i], X, y);
        }
    }
}

hala_array_t* hala_nn_bagging_predict(
    const hala_nn_bagging_t* bagging,
    const hala_array_t* X
) {
    if (!bagging || !X) return NULL;

    hala_array_t** predictions = (hala_array_t**)malloc(bagging->n_models * sizeof(hala_array_t*));

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (bagging->models[i] && bagging->models[i]->predict) {
            predictions[i] = bagging->models[i]->predict(bagging->models[i], X);
        } else {
            predictions[i] = NULL;
        }
    }

    hala_array_t* result = hala_fusion_average(predictions, bagging->n_models);

    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (predictions[i]) hala_array_destroy(predictions[i]);
    }
    free(predictions);

    return result;
}

hala_array_t* hala_nn_bagging_predict_proba(
    const hala_nn_bagging_t* bagging,
    const hala_array_t* X
) {
    if (!bagging || !X) return NULL;

    hala_array_t* first_proba = NULL;
    for (int32_t i = 0; i < bagging->n_models; i++) {
        if (bagging->models[i] && bagging->models[i]->predict_proba) {
            first_proba = bagging->models[i]->predict_proba(bagging->models[i], X);
            if (first_proba) break;
        }
    }

    if (!first_proba) return NULL;

    int32_t n_samples = first_proba->shape[0];
    int32_t n_classes = first_proba->shape[1];

    hala_array_t* result = hala_array_create(2, (int32_t[]){n_samples, n_classes});
    memcpy(result->data, first_proba->data, n_samples * n_classes * sizeof(double));
    hala_array_destroy(first_proba);

    int32_t valid_count = 1;

    for (int32_t i = 1; i < bagging->n_models; i++) {
        if (!bagging->models[i] || !bagging->models[i]->predict_proba) continue;

        hala_array_t* proba = bagging->models[i]->predict_proba(bagging->models[i], X);
        if (!proba) continue;

        for (int32_t j = 0; j < n_samples * n_classes; j++) {
            result->data[j] += proba->data[j];
        }

        valid_count++;
        hala_array_destroy(proba);
    }

    // Average
    for (int32_t i = 0; i < n_samples * n_classes; i++) {
        result->data[i] /= valid_count;
    }

    return result;
}

void hala_nn_bagging_destroy(hala_nn_bagging_t* bagging) {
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
/*  Utility Functions                                                 */
/* ================================================================== */

hala_array_t* hala_temperature_scale(
    const hala_array_t* logits,
    double temperature
) {
    if (!logits || temperature <= 0.0) return NULL;

    hala_array_t* result = hala_array_create(logits->ndim, logits->shape);

    if (logits->ndim == 2) {
        // [n_samples, n_classes]
        int32_t n_samples = logits->shape[0];
        int32_t n_classes = logits->shape[1];

        for (int32_t i = 0; i < n_samples; i++) {
            // Apply temperature and softmax
            double max_logit = logits->data[i * n_classes];
            for (int32_t c = 1; c < n_classes; c++) {
                if (logits->data[i * n_classes + c] > max_logit) {
                    max_logit = logits->data[i * n_classes + c];
                }
            }

            double sum = 0.0;
            for (int32_t c = 0; c < n_classes; c++) {
                double val = exp((logits->data[i * n_classes + c] - max_logit) / temperature);
                result->data[i * n_classes + c] = val;
                sum += val;
            }

            // Normalize
            for (int32_t c = 0; c < n_classes; c++) {
                result->data[i * n_classes + c] /= sum;
            }
        }
    } else {
        // Simple scaling for 1D
        for (int32_t i = 0; i < result->size; i++) {
            result->data[i] = logits->data[i] / temperature;
        }
    }

    return result;
}

void hala_mixup_augment(
    hala_array_t* X,
    hala_array_t* y,
    double alpha,
    uint64_t seed
) {
    if (!X || !y || alpha <= 0.0) return;

    int32_t n_samples = X->shape[0];
    int32_t n_features = X->shape[1];

    for (int32_t i = 0; i < n_samples; i++) {
        // Generate random index
        seed = (seed * 1103515245 + 12345) & 0x7fffffff;
        int32_t j = seed % n_samples;

        // Generate lambda from Beta distribution (simplified: uniform)
        seed = (seed * 1103515245 + 12345) & 0x7fffffff;
        double lambda = (double)(seed % 1000) / 1000.0;

        // Mix samples
        for (int32_t k = 0; k < n_features; k++) {
            X->data[i * n_features + k] = lambda * X->data[i * n_features + k] +
                                          (1.0 - lambda) * X->data[j * n_features + k];
        }

        // Mix labels
        y->data[i] = lambda * y->data[i] + (1.0 - lambda) * y->data[j];
    }
}

hala_array_t* hala_ensemble_uncertainty(
    hala_array_t** predictions,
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

    int32_t n_samples = first->shape[0];
    hala_array_t* uncertainty = hala_array_create(1, (int32_t[]){n_samples});

    // Calculate variance as uncertainty measure
    for (int32_t i = 0; i < n_samples; i++) {
        double mean = 0.0;
        int32_t count = 0;

        // Calculate mean
        for (int32_t j = 0; j < n_predictions; j++) {
            if (!predictions[j]) continue;
            mean += predictions[j]->data[i];
            count++;
        }
        mean /= count;

        // Calculate variance
        double variance = 0.0;
        for (int32_t j = 0; j < n_predictions; j++) {
            if (!predictions[j]) continue;
            double diff = predictions[j]->data[i] - mean;
            variance += diff * diff;
        }
        variance /= count;

        uncertainty->data[i] = sqrt(variance);
    }

    return uncertainty;
}

hala_array_t* hala_ensemble_calibrate(
    const hala_array_t* predictions,
    const hala_array_t* y_true
) {
    if (!predictions || !y_true) return NULL;

    // Simple calibration: apply temperature scaling
    // In practice, would learn optimal temperature on validation set
    double temperature = 1.5;

    return hala_temperature_scale(predictions, temperature);
}

