/**
 * hala_recsys.c - Recommendation System Implementation
 */
#include "hala_recsys.h"
#include "../include/hala_array.h"
#include "../include/hala_ops.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

/* ================================================================== */
/*  UTILITY FUNCTIONS                                                  */
/* ================================================================== */

static double cosine_similarity(const double* a, const double* b, int32_t n) {
    double dot = 0.0, norm_a = 0.0, norm_b = 0.0;
    for (int32_t i = 0; i < n; i++) {
        dot += a[i] * b[i];
        norm_a += a[i] * a[i];
        norm_b += b[i] * b[i];
    }
    return dot / (sqrt(norm_a) * sqrt(norm_b) + 1e-10);
}

static double pearson_correlation(const double* a, const double* b, int32_t n) {
    double mean_a = 0.0, mean_b = 0.0;
    for (int32_t i = 0; i < n; i++) {
        mean_a += a[i];
        mean_b += b[i];
    }
    mean_a /= n;
    mean_b /= n;

    double num = 0.0, denom_a = 0.0, denom_b = 0.0;
    for (int32_t i = 0; i < n; i++) {
        double da = a[i] - mean_a;
        double db = b[i] - mean_b;
        num += da * db;
        denom_a += da * da;
        denom_b += db * db;
    }
    return num / (sqrt(denom_a) * sqrt(denom_b) + 1e-10);
}

static double jaccard_similarity(const double* a, const double* b, int32_t n) {
    int32_t intersection = 0, union_count = 0;
    for (int32_t i = 0; i < n; i++) {
        bool a_present = a[i] > 0.0;
        bool b_present = b[i] > 0.0;
        if (a_present && b_present) intersection++;
        if (a_present || b_present) union_count++;
    }
    return (double)intersection / (union_count + 1e-10);
}

/* ================================================================== */
/*  1. COLLABORATIVE FILTERING IMPLEMENTATION                          */
/* ================================================================== */

/* ── User-Based Collaborative Filtering ─────────────────────────── */

hala_user_cf_t* hala_user_cf_fit(
    const hala_array_t* ratings,
    int32_t k_neighbors,
    const char* similarity_metric
) {
    hala_user_cf_t* model = (hala_user_cf_t*)malloc(sizeof(hala_user_cf_t));
    if (!model) return NULL;

    model->n_users = ratings->shape[0];
    model->n_items = ratings->shape[1];
    model->k_neighbors = k_neighbors;

    // Copy ratings
    model->ratings = hala_array_copy(ratings);

    // Compute user similarity matrix
    int64_t sim_shape[] = {model->n_users, model->n_users};
    model->user_similarity = hala_array_create(sim_shape, 2, HALA_DTYPE_FLOAT64);

    double* sim_data = (double*)model->user_similarity->data;
    double* rating_data = (double*)ratings->data;

    for (int32_t i = 0; i < model->n_users; i++) {
        for (int32_t j = i; j < model->n_users; j++) {
            double sim = 0.0;
            if (strcmp(similarity_metric, "cosine") == 0) {
                sim = cosine_similarity(
                    &rating_data[i * model->n_items],
                    &rating_data[j * model->n_items],
                    model->n_items
                );
            } else if (strcmp(similarity_metric, "pearson") == 0) {
                sim = pearson_correlation(
                    &rating_data[i * model->n_items],
                    &rating_data[j * model->n_items],
                    model->n_items
                );
            } else if (strcmp(similarity_metric, "jaccard") == 0) {
                sim = jaccard_similarity(
                    &rating_data[i * model->n_items],
                    &rating_data[j * model->n_items],
                    model->n_items
                );
            }
            sim_data[i * model->n_users + j] = sim;
            sim_data[j * model->n_users + i] = sim;
        }
    }

    return model;
}

hala_array_t* hala_user_cf_predict(
    const hala_user_cf_t* model,
    int32_t user_id,
    int32_t top_k
) {
    double* sim_data = (double*)model->user_similarity->data;
    double* rating_data = (double*)model->ratings->data;

    // Find k nearest neighbors
    typedef struct { int32_t idx; double sim; } neighbor_t;
    neighbor_t* neighbors = (neighbor_t*)malloc(model->n_users * sizeof(neighbor_t));

    for (int32_t i = 0; i < model->n_users; i++) {
        neighbors[i].idx = i;
        neighbors[i].sim = sim_data[user_id * model->n_users + i];
    }

    // Sort by similarity (simple selection sort for k neighbors)
    for (int32_t i = 0; i < model->k_neighbors && i < model->n_users; i++) {
        for (int32_t j = i + 1; j < model->n_users; j++) {
            if (neighbors[j].sim > neighbors[i].sim) {
                neighbor_t temp = neighbors[i];
                neighbors[i] = neighbors[j];
                neighbors[j] = temp;
            }
        }
    }

    // Predict ratings for all items
    double* predictions = (double*)malloc(model->n_items * sizeof(double));
    for (int32_t item = 0; item < model->n_items; item++) {
        double weighted_sum = 0.0, sim_sum = 0.0;
        for (int32_t k = 0; k < model->k_neighbors && k < model->n_users; k++) {
            int32_t neighbor_idx = neighbors[k].idx;
            double rating = rating_data[neighbor_idx * model->n_items + item];
            if (rating > 0.0) {
                weighted_sum += neighbors[k].sim * rating;
                sim_sum += fabs(neighbors[k].sim);
            }
        }
        predictions[item] = (sim_sum > 0.0) ? (weighted_sum / sim_sum) : 0.0;
    }

    // Get top-k items
    typedef struct { int32_t idx; double score; } item_score_t;
    item_score_t* items = (item_score_t*)malloc(model->n_items * sizeof(item_score_t));
    for (int32_t i = 0; i < model->n_items; i++) {
        items[i].idx = i;
        items[i].score = predictions[i];
    }

    // Sort and get top-k
    for (int32_t i = 0; i < top_k && i < model->n_items; i++) {
        for (int32_t j = i + 1; j < model->n_items; j++) {
            if (items[j].score > items[i].score) {
                item_score_t temp = items[i];
                items[i] = items[j];
                items[j] = temp;
            }
        }
    }

    int64_t result_shape[] = {top_k};
    hala_array_t* result = hala_array_create(result_shape, 1, HALA_DTYPE_INT32);
    int32_t* result_data = (int32_t*)result->data;
    for (int32_t i = 0; i < top_k; i++) {
        result_data[i] = items[i].idx;
    }

    free(neighbors);
    free(predictions);
    free(items);
    return result;
}

void hala_user_cf_destroy(hala_user_cf_t* model) {
    if (model) {
        hala_array_destroy(model->user_similarity);
        hala_array_destroy(model->ratings);
        free(model);
    }
}

/* ── Item-Based Collaborative Filtering ─────────────────────────── */

hala_item_cf_t* hala_item_cf_fit(
    const hala_array_t* ratings,
    int32_t k_neighbors,
    const char* similarity_metric
) {
    hala_item_cf_t* model = (hala_item_cf_t*)malloc(sizeof(hala_item_cf_t));
    if (!model) return NULL;

    model->n_users = ratings->shape[0];
    model->n_items = ratings->shape[1];
    model->k_neighbors = k_neighbors;
    model->ratings = hala_array_copy(ratings);

    // Compute item similarity matrix
    int64_t sim_shape[] = {model->n_items, model->n_items};
    model->item_similarity = hala_array_create(sim_shape, 2, HALA_DTYPE_FLOAT64);

    double* sim_data = (double*)model->item_similarity->data;
    double* rating_data = (double*)ratings->data;

    // Transpose ratings for item-based computation
    double* item_vectors = (double*)malloc(model->n_items * model->n_users * sizeof(double));
    for (int32_t i = 0; i < model->n_items; i++) {
        for (int32_t u = 0; u < model->n_users; u++) {
            item_vectors[i * model->n_users + u] = rating_data[u * model->n_items + i];
        }
    }

    for (int32_t i = 0; i < model->n_items; i++) {
        for (int32_t j = i; j < model->n_items; j++) {
            double sim = 0.0;
            if (strcmp(similarity_metric, "cosine") == 0) {
                sim = cosine_similarity(
                    &item_vectors[i * model->n_users],
                    &item_vectors[j * model->n_users],
                    model->n_users
                );
            } else if (strcmp(similarity_metric, "pearson") == 0) {
                sim = pearson_correlation(
                    &item_vectors[i * model->n_users],
                    &item_vectors[j * model->n_users],
                    model->n_users
                );
            }
            sim_data[i * model->n_items + j] = sim;
            sim_data[j * model->n_items + i] = sim;
        }
    }

    free(item_vectors);
    return model;
}

hala_array_t* hala_item_cf_predict(
    const hala_item_cf_t* model,
    int32_t user_id,
    int32_t top_k
) {
    double* sim_data = (double*)model->item_similarity->data;
    double* rating_data = (double*)model->ratings->data;
    double* user_ratings = &rating_data[user_id * model->n_items];

    double* predictions = (double*)malloc(model->n_items * sizeof(double));

    for (int32_t item = 0; item < model->n_items; item++) {
        if (user_ratings[item] > 0.0) {
            predictions[item] = -1.0;  // Already rated
            continue;
        }

        double weighted_sum = 0.0, sim_sum = 0.0;
        for (int32_t other = 0; other < model->n_items; other++) {
            if (user_ratings[other] > 0.0) {
                double sim = sim_data[item * model->n_items + other];
                weighted_sum += sim * user_ratings[other];
                sim_sum += fabs(sim);
            }
        }
        predictions[item] = (sim_sum > 0.0) ? (weighted_sum / sim_sum) : 0.0;
    }

    typedef struct { int32_t idx; double score; } item_score_t;
    item_score_t* items = (item_score_t*)malloc(model->n_items * sizeof(item_score_t));
    for (int32_t i = 0; i < model->n_items; i++) {
        items[i].idx = i;
        items[i].score = predictions[i];
    }

    for (int32_t i = 0; i < top_k && i < model->n_items; i++) {
        for (int32_t j = i + 1; j < model->n_items; j++) {
            if (items[j].score > items[i].score) {
                item_score_t temp = items[i];
                items[i] = items[j];
                items[j] = temp;
            }
        }
    }

    int64_t result_shape[] = {top_k};
    hala_array_t* result = hala_array_create(result_shape, 1, HALA_DTYPE_INT32);
    int32_t* result_data = (int32_t*)result->data;
    for (int32_t i = 0; i < top_k; i++) {
        result_data[i] = items[i].idx;
    }

    free(predictions);
    free(items);
    return result;
}

void hala_item_cf_destroy(hala_item_cf_t* model) {
    if (model) {
        hala_array_destroy(model->item_similarity);
        hala_array_destroy(model->ratings);
        free(model);
    }
}

/* ── Matrix Factorization (SVD) ────────────────────────────────── */

hala_svd_t* hala_svd_fit(
    const hala_array_t* ratings,
    int32_t n_factors,
    double lr,
    double reg,
    int32_t max_iter
) {
    hala_svd_t* model = (hala_svd_t*)malloc(sizeof(hala_svd_t));
    if (!model) return NULL;

    int32_t n_users = ratings->shape[0];
    int32_t n_items = ratings->shape[1];
    model->n_factors = n_factors;

    // Initialize factor matrices
    int64_t user_shape[] = {n_users, n_factors};
    int64_t item_shape[] = {n_items, n_factors};
    int64_t bias_shape[] = {n_users};
    int64_t item_bias_shape[] = {n_items};

    model->user_factors = hala_array_create(user_shape, 2, HALA_DTYPE_FLOAT64);
    model->item_factors = hala_array_create(item_shape, 2, HALA_DTYPE_FLOAT64);
    model->user_bias = hala_array_create(bias_shape, 1, HALA_DTYPE_FLOAT64);
    model->item_bias = hala_array_create(item_bias_shape, 1, HALA_DTYPE_FLOAT64);

    // Random initialization
    double* uf = (double*)model->user_factors->data;
    double* if_data = (double*)model->item_factors->data;
    for (int32_t i = 0; i < n_users * n_factors; i++) {
        uf[i] = ((double)rand() / RAND_MAX) * 0.1;
    }
    for (int32_t i = 0; i < n_items * n_factors; i++) {
        if_data[i] = ((double)rand() / RAND_MAX) * 0.1;
    }

    // Compute global mean
    double* rating_data = (double*)ratings->data;
    double sum = 0.0;
    int32_t count = 0;
    for (int32_t i = 0; i < n_users * n_items; i++) {
        if (rating_data[i] > 0.0) {
            sum += rating_data[i];
            count++;
        }
    }
    model->global_mean = (count > 0) ? (sum / count) : 0.0;

    double* ub = (double*)model->user_bias->data;
    double* ib = (double*)model->item_bias->data;
    memset(ub, 0, n_users * sizeof(double));
    memset(ib, 0, n_items * sizeof(double));

    // SGD training
    for (int32_t iter = 0; iter < max_iter; iter++) {
        double total_error = 0.0;
        int32_t n_samples = 0;

        for (int32_t u = 0; u < n_users; u++) {
            for (int32_t i = 0; i < n_items; i++) {
                double rating = rating_data[u * n_items + i];
                if (rating <= 0.0) continue;

                // Predict
                double pred = model->global_mean + ub[u] + ib[i];
                for (int32_t f = 0; f < n_factors; f++) {
                    pred += uf[u * n_factors + f] * if_data[i * n_factors + f];
                }

                double error = rating - pred;
                total_error += error * error;
                n_samples++;

                // Update biases
                ub[u] += lr * (error - reg * ub[u]);
                ib[i] += lr * (error - reg * ib[i]);

                // Update factors
                for (int32_t f = 0; f < n_factors; f++) {
                    double uf_old = uf[u * n_factors + f];
                    double if_old = if_data[i * n_factors + f];
                    uf[u * n_factors + f] += lr * (error * if_old - reg * uf_old);
                    if_data[i * n_factors + f] += lr * (error * uf_old - reg * if_old);
                }
            }
        }

        if (iter % 10 == 0) {
            double rmse = sqrt(total_error / n_samples);
            if (rmse < 1e-4) break;
        }
    }

    return model;
}

double hala_svd_predict_rating(
    const hala_svd_t* model,
    int32_t user_id,
    int32_t item_id
) {
    double* uf = (double*)model->user_factors->data;
    double* if_data = (double*)model->item_factors->data;
    double* ub = (double*)model->user_bias->data;
    double* ib = (double*)model->item_bias->data;

    double pred = model->global_mean + ub[user_id] + ib[item_id];
    for (int32_t f = 0; f < model->n_factors; f++) {
        pred += uf[user_id * model->n_factors + f] * if_data[item_id * model->n_factors + f];
    }
    return pred;
}

hala_array_t* hala_svd_recommend(
    const hala_svd_t* model,
    int32_t user_id,
    int32_t top_k
) {
    int32_t n_items = model->item_factors->shape[0];
    typedef struct { int32_t idx; double score; } item_score_t;
    item_score_t* items = (item_score_t*)malloc(n_items * sizeof(item_score_t));

    for (int32_t i = 0; i < n_items; i++) {
        items[i].idx = i;
        items[i].score = hala_svd_predict_rating(model, user_id, i);
    }

    for (int32_t i = 0; i < top_k && i < n_items; i++) {
        for (int32_t j = i + 1; j < n_items; j++) {
            if (items[j].score > items[i].score) {
                item_score_t temp = items[i];
                items[i] = items[j];
                items[j] = temp;
            }
        }
    }

    int64_t result_shape[] = {top_k};
    hala_array_t* result = hala_array_create(result_shape, 1, HALA_DTYPE_INT32);
    int32_t* result_data = (int32_t*)result->data;
    for (int32_t i = 0; i < top_k; i++) {
        result_data[i] = items[i].idx;
    }

    free(items);
    return result;
}

void hala_svd_destroy(hala_svd_t* model) {
    if (model) {
        hala_array_destroy(model->user_factors);
        hala_array_destroy(model->item_factors);
        hala_array_destroy(model->user_bias);
        hala_array_destroy(model->item_bias);
        free(model);
    }
}

/* ── Alternating Least Squares (ALS) ───────────────────────────── */

hala_als_t* hala_als_fit(
    const hala_array_t* ratings,
    int32_t n_factors,
    double reg_lambda,
    int32_t max_iter,
    bool implicit
) {
    hala_als_t* model = (hala_als_t*)malloc(sizeof(hala_als_t));
    if (!model) return NULL;

    int32_t n_users = ratings->shape[0];
    int32_t n_items = ratings->shape[1];
    model->n_factors = n_factors;
    model->reg_lambda = reg_lambda;
    model->implicit = implicit;

    int64_t user_shape[] = {n_users, n_factors};
    int64_t item_shape[] = {n_items, n_factors};
    model->user_factors = hala_array_create(user_shape, 2, HALA_DTYPE_FLOAT64);
    model->item_factors = hala_array_create(item_shape, 2, HALA_DTYPE_FLOAT64);

    double* uf = (double*)model->user_factors->data;
    double* if_data = (double*)model->item_factors->data;

    // Random initialization
    for (int32_t i = 0; i < n_users * n_factors; i++) {
        uf[i] = ((double)rand() / RAND_MAX) * 0.1;
    }
    for (int32_t i = 0; i < n_items * n_factors; i++) {
        if_data[i] = ((double)rand() / RAND_MAX) * 0.1;
    }

    double* rating_data = (double*)ratings->data;

    // ALS iterations
    for (int32_t iter = 0; iter < max_iter; iter++) {
        // Fix item factors, solve for user factors
        for (int32_t u = 0; u < n_users; u++) {
            double A[n_factors * n_factors];
            double b[n_factors];
            memset(A, 0, sizeof(A));
            memset(b, 0, sizeof(b));

            for (int32_t i = 0; i < n_items; i++) {
                double r = rating_data[u * n_items + i];
                if (r <= 0.0 && !implicit) continue;

                double confidence = implicit ? (1.0 + 40.0 * r) : 1.0;
                double* item_vec = &if_data[i * n_factors];

                for (int32_t f1 = 0; f1 < n_factors; f1++) {
                    for (int32_t f2 = 0; f2 < n_factors; f2++) {
                        A[f1 * n_factors + f2] += confidence * item_vec[f1] * item_vec[f2];
                    }
                    b[f1] += confidence * (implicit ? (r > 0 ? 1.0 : 0.0) : r) * item_vec[f1];
                }
            }

            // Add regularization
            for (int32_t f = 0; f < n_factors; f++) {
                A[f * n_factors + f] += reg_lambda;
            }

            // Solve linear system (simple Gaussian elimination)
            for (int32_t k = 0; k < n_factors; k++) {
                double pivot = A[k * n_factors + k];
                for (int32_t j = k; j < n_factors; j++) {
                    A[k * n_factors + j] /= pivot;
                }
                b[k] /= pivot;

                for (int32_t i = k + 1; i < n_factors; i++) {
                    double factor = A[i * n_factors + k];
                    for (int32_t j = k; j < n_factors; j++) {
                        A[i * n_factors + j] -= factor * A[k * n_factors + j];
                    }
                    b[i] -= factor * b[k];
                }
            }

            // Back substitution
            for (int32_t k = n_factors - 1; k >= 0; k--) {
                uf[u * n_factors + k] = b[k];
                for (int32_t j = k + 1; j < n_factors; j++) {
                    uf[u * n_factors + k] -= A[k * n_factors + j] * uf[u * n_factors + j];
                }
            }
        }

        // Fix user factors, solve for item factors (similar process)
        for (int32_t i = 0; i < n_items; i++) {
            double A[n_factors * n_factors];
            double b[n_factors];
            memset(A, 0, sizeof(A));
            memset(b, 0, sizeof(b));

            for (int32_t u = 0; u < n_users; u++) {
                double r = rating_data[u * n_items + i];
                if (r <= 0.0 && !implicit) continue;

                double confidence = implicit ? (1.0 + 40.0 * r) : 1.0;
                double* user_vec = &uf[u * n_factors];

                for (int32_t f1 = 0; f1 < n_factors; f1++) {
                    for (int32_t f2 = 0; f2 < n_factors; f2++) {
                        A[f1 * n_factors + f2] += confidence * user_vec[f1] * user_vec[f2];
                    }
                    b[f1] += confidence * (implicit ? (r > 0 ? 1.0 : 0.0) : r) * user_vec[f1];
                }
            }

            for (int32_t f = 0; f < n_factors; f++) {
                A[f * n_factors + f] += reg_lambda;
            }

            // Solve and back substitute (same as above)
            for (int32_t k = 0; k < n_factors; k++) {
                double pivot = A[k * n_factors + k];
                if (fabs(pivot) < 1e-10) continue;
                for (int32_t j = k; j < n_factors; j++) {
                    A[k * n_factors + j] /= pivot;
                }
                b[k] /= pivot;

                for (int32_t ii = k + 1; ii < n_factors; ii++) {
                    double factor = A[ii * n_factors + k];
                    for (int32_t j = k; j < n_factors; j++) {
                        A[ii * n_factors + j] -= factor * A[k * n_factors + j];
                    }
                    b[ii] -= factor * b[k];
                }
            }

            for (int32_t k = n_factors - 1; k >= 0; k--) {
                if_data[i * n_factors + k] = b[k];
                for (int32_t j = k + 1; j < n_factors; j++) {
                    if_data[i * n_factors + k] -= A[k * n_factors + j] * if_data[i * n_factors + j];
                }
            }
        }
    }

    return model;
}

hala_array_t* hala_als_recommend(
    const hala_als_t* model,
    int32_t user_id,
    int32_t top_k
) {
    int32_t n_items = model->item_factors->shape[0];
    double* uf = (double*)model->user_factors->data;
    double* if_data = (double*)model->item_factors->data;

    typedef struct { int32_t idx; double score; } item_score_t;
    item_score_t* items = (item_score_t*)malloc(n_items * sizeof(item_score_t));

    for (int32_t i = 0; i < n_items; i++) {
        double score = 0.0;
        for (int32_t f = 0; f < model->n_factors; f++) {
            score += uf[user_id * model->n_factors + f] * if_data[i * model->n_factors + f];
        }
        items[i].idx = i;
        items[i].score = score;
    }

    for (int32_t i = 0; i < top_k && i < n_items; i++) {
        for (int32_t j = i + 1; j < n_items; j++) {
            if (items[j].score > items[i].score) {
                item_score_t temp = items[i];
                items[i] = items[j];
                items[j] = temp;
            }
        }
    }

    int64_t result_shape[] = {top_k};
    hala_array_t* result = hala_array_create(result_shape, 1, HALA_DTYPE_INT32);
    int32_t* result_data = (int32_t*)result->data;
    for (int32_t i = 0; i < top_k; i++) {
        result_data[i] = items[i].idx;
    }

    free(items);
    return result;
}

void hala_als_destroy(hala_als_t* model) {
    if (model) {
        hala_array_destroy(model->user_factors);
        hala_array_destroy(model->item_factors);
        free(model);
    }
}

/* ================================================================== */
/*  EVALUATION METRICS IMPLEMENTATION                                  */
/* ================================================================== */

double hala_recsys_rmse(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth
) {
    int32_t n = predictions->shape[0];
    double* pred = (double*)predictions->data;
    double* truth = (double*)ground_truth->data;

    double sum_sq_error = 0.0;
    for (int32_t i = 0; i < n; i++) {
        double error = pred[i] - truth[i];
        sum_sq_error += error * error;
    }
    return sqrt(sum_sq_error / n);
}

double hala_recsys_mae(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth
) {
    int32_t n = predictions->shape[0];
    double* pred = (double*)predictions->data;
    double* truth = (double*)ground_truth->data;

    double sum_abs_error = 0.0;
    for (int32_t i = 0; i < n; i++) {
        sum_abs_error += fabs(pred[i] - truth[i]);
    }
    return sum_abs_error / n;
}

double hala_recsys_auc(
    const hala_array_t* scores,
    const hala_array_t* labels
) {
    int32_t n = scores->shape[0];
    double* score_data = (double*)scores->data;
    int32_t* label_data = (int32_t*)labels->data;

    typedef struct { double score; int32_t label; } pair_t;
    pair_t* pairs = (pair_t*)malloc(n * sizeof(pair_t));
    for (int32_t i = 0; i < n; i++) {
        pairs[i].score = score_data[i];
        pairs[i].label = label_data[i];
    }

    // Sort by score descending
    for (int32_t i = 0; i < n - 1; i++) {
        for (int32_t j = i + 1; j < n; j++) {
            if (pairs[j].score > pairs[i].score) {
                pair_t temp = pairs[i];
                pairs[i] = pairs[j];
                pairs[j] = temp;
            }
        }
    }

    int32_t n_pos = 0, n_neg = 0;
    for (int32_t i = 0; i < n; i++) {
        if (label_data[i] == 1) n_pos++;
        else n_neg++;
    }

    double auc = 0.0;
    int32_t pos_count = 0;
    for (int32_t i = 0; i < n; i++) {
        if (pairs[i].label == 1) {
            pos_count++;
        } else {
            auc += pos_count;
        }
    }

    free(pairs);
    return (n_pos > 0 && n_neg > 0) ? (auc / (n_pos * n_neg)) : 0.0;
}

double hala_recsys_ndcg_at_k(
    const hala_array_t* ranked_list,
    const hala_array_t* relevance,
    int32_t k
) {
    int32_t* ranked = (int32_t*)ranked_list->data;
    double* rel = (double*)relevance->data;

    double dcg = 0.0;
    for (int32_t i = 0; i < k && i < ranked_list->shape[0]; i++) {
        int32_t item_id = ranked[i];
        double gain = rel[item_id];
        dcg += gain / log2(i + 2.0);
    }

    // Compute ideal DCG
    int32_t n_items = relevance->shape[0];
    double* sorted_rel = (double*)malloc(n_items * sizeof(double));
    memcpy(sorted_rel, rel, n_items * sizeof(double));

    for (int32_t i = 0; i < n_items - 1; i++) {
        for (int32_t j = i + 1; j < n_items; j++) {
            if (sorted_rel[j] > sorted_rel[i]) {
                double temp = sorted_rel[i];
                sorted_rel[i] = sorted_rel[j];
                sorted_rel[j] = temp;
            }
        }
    }

    double idcg = 0.0;
    for (int32_t i = 0; i < k && i < n_items; i++) {
        idcg += sorted_rel[i] / log2(i + 2.0);
    }

    free(sorted_rel);
    return (idcg > 0.0) ? (dcg / idcg) : 0.0;
}

double hala_recsys_precision_at_k(
    const hala_array_t* recommendations,
    const hala_array_t* ground_truth,
    int32_t k
) {
    int32_t* rec = (int32_t*)recommendations->data;
    int32_t* truth = (int32_t*)ground_truth->data;
    int32_t n_truth = ground_truth->shape[0];

    int32_t hits = 0;
    for (int32_t i = 0; i < k && i < recommendations->shape[0]; i++) {
        for (int32_t j = 0; j < n_truth; j++) {
            if (rec[i] == truth[j]) {
                hits++;
                break;
            }
        }
    }
    return (double)hits / k;
}

double hala_recsys_recall_at_k(
    const hala_array_t* recommendations,
    const hala_array_t* ground_truth,
    int32_t k
) {
    int32_t* rec = (int32_t*)recommendations->data;
    int32_t* truth = (int32_t*)ground_truth->data;
    int32_t n_truth = ground_truth->shape[0];

    if (n_truth == 0) return 0.0;

    int32_t hits = 0;
    for (int32_t i = 0; i < k && i < recommendations->shape[0]; i++) {
        for (int32_t j = 0; j < n_truth; j++) {
            if (rec[i] == truth[j]) {
                hits++;
                break;
            }
        }
    }
    return (double)hits / n_truth;
}

hala_recsys_metrics_t hala_recsys_evaluate(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth,
    int32_t k
) {
    hala_recsys_metrics_t metrics;
    metrics.rmse = hala_recsys_rmse(predictions, ground_truth);
    metrics.mae = hala_recsys_mae(predictions, ground_truth);
    metrics.precision_at_k = hala_recsys_precision_at_k(predictions, ground_truth, k);
    metrics.recall_at_k = hala_recsys_recall_at_k(predictions, ground_truth, k);

    double p = metrics.precision_at_k;
    double r = metrics.recall_at_k;
    metrics.f1_at_k = (p + r > 0.0) ? (2 * p * r / (p + r)) : 0.0;

    return metrics;
}

// __CONTINUE_HERE__






