/**
 * hala_recsys_sequential.c - Sequential Recommendation Models
 */
#include "hala_recsys.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ================================================================== */
/*  GRU4REC IMPLEMENTATION                                             */
/* ================================================================== */

static double sigmoid_seq(double x) {
    return 1.0 / (1.0 + exp(-x));
}

static double tanh_seq(double x) {
    return tanh(x);
}

hala_gru4rec_t* hala_gru4rec_create(
    int32_t n_items,
    int32_t embed_dim,
    int32_t hidden_dim
) {
    hala_gru4rec_t* model = (hala_gru4rec_t*)malloc(sizeof(hala_gru4rec_t));
    if (!model) return NULL;

    model->embed_dim = embed_dim;
    model->hidden_dim = hidden_dim;

    // Item embeddings
    int64_t embed_shape[] = {n_items, embed_dim};
    model->item_embedding = hala_array_create(embed_shape, 2, HALA_DTYPE_FLOAT64);

    // GRU weights
    int64_t wz_shape[] = {embed_dim + hidden_dim, hidden_dim};
    int64_t wr_shape[] = {embed_dim + hidden_dim, hidden_dim};
    int64_t wh_shape[] = {embed_dim + hidden_dim, hidden_dim};
    int64_t out_shape[] = {hidden_dim, n_items};

    model->gru_Wz = hala_array_create(wz_shape, 2, HALA_DTYPE_FLOAT64);
    model->gru_Wr = hala_array_create(wr_shape, 2, HALA_DTYPE_FLOAT64);
    model->gru_Wh = hala_array_create(wh_shape, 2, HALA_DTYPE_FLOAT64);
    model->output_weights = hala_array_create(out_shape, 2, HALA_DTYPE_FLOAT64);

    // Initialize weights
    double* emb = (double*)model->item_embedding->data;
    for (int32_t i = 0; i < n_items * embed_dim; i++) {
        emb[i] = ((double)rand() / RAND_MAX - 0.5) * 0.1;
    }

    double* wz = (double*)model->gru_Wz->data;
    double* wr = (double*)model->gru_Wr->data;
    double* wh = (double*)model->gru_Wh->data;
    double* wo = (double*)model->output_weights->data;

    int32_t input_dim = embed_dim + hidden_dim;
    double scale = sqrt(2.0 / input_dim);

    for (int32_t i = 0; i < input_dim * hidden_dim; i++) {
        wz[i] = ((double)rand() / RAND_MAX - 0.5) * scale;
        wr[i] = ((double)rand() / RAND_MAX - 0.5) * scale;
        wh[i] = ((double)rand() / RAND_MAX - 0.5) * scale;
    }

    for (int32_t i = 0; i < hidden_dim * n_items; i++) {
        wo[i] = ((double)rand() / RAND_MAX - 0.5) * 0.01;
    }

    return model;
}

void hala_gru4rec_train(
    hala_gru4rec_t* model,
    const hala_array_t* sessions,
    double lr,
    int32_t epochs,
    int32_t batch_size
) {
    int32_t n_sessions = sessions->shape[0];
    int32_t max_len = sessions->shape[1];
    int32_t* session_data = (int32_t*)sessions->data;

    double* emb = (double*)model->item_embedding->data;
    double* wz = (double*)model->gru_Wz->data;
    double* wr = (double*)model->gru_Wr->data;
    double* wh = (double*)model->gru_Wh->data;

    for (int32_t epoch = 0; epoch < epochs; epoch++) {
        for (int32_t s = 0; s < n_sessions; s++) {
            double hidden[model->hidden_dim];
            memset(hidden, 0, model->hidden_dim * sizeof(double));

            for (int32_t t = 0; t < max_len - 1; t++) {
                int32_t item_id = session_data[s * max_len + t];
                if (item_id < 0) break;

                // Get item embedding
                double* item_emb = &emb[item_id * model->embed_dim];

                // Concatenate input and hidden
                double input[model->embed_dim + model->hidden_dim];
                memcpy(input, item_emb, model->embed_dim * sizeof(double));
                memcpy(&input[model->embed_dim], hidden, model->hidden_dim * sizeof(double));

                // Update gate
                double z[model->hidden_dim];
                for (int32_t i = 0; i < model->hidden_dim; i++) {
                    double sum = 0.0;
                    for (int32_t j = 0; j < model->embed_dim + model->hidden_dim; j++) {
                        sum += input[j] * wz[j * model->hidden_dim + i];
                    }
                    z[i] = sigmoid_seq(sum);
                }

                // Reset gate
                double r[model->hidden_dim];
                for (int32_t i = 0; i < model->hidden_dim; i++) {
                    double sum = 0.0;
                    for (int32_t j = 0; j < model->embed_dim + model->hidden_dim; j++) {
                        sum += input[j] * wr[j * model->hidden_dim + i];
                    }
                    r[i] = sigmoid_seq(sum);
                }

                // Candidate hidden state
                double h_candidate[model->hidden_dim];
                for (int32_t i = 0; i < model->hidden_dim; i++) {
                    double sum = 0.0;
                    for (int32_t j = 0; j < model->embed_dim; j++) {
                        sum += item_emb[j] * wh[j * model->hidden_dim + i];
                    }
                    for (int32_t j = 0; j < model->hidden_dim; j++) {
                        sum += r[j] * hidden[j] * wh[(model->embed_dim + j) * model->hidden_dim + i];
                    }
                    h_candidate[i] = tanh_seq(sum);
                }

                // Update hidden state
                for (int32_t i = 0; i < model->hidden_dim; i++) {
                    hidden[i] = (1.0 - z[i]) * hidden[i] + z[i] * h_candidate[i];
                }
            }
        }
    }
}

hala_array_t* hala_gru4rec_predict(
    const hala_gru4rec_t* model,
    const hala_array_t* session,
    int32_t top_k
) {
    int32_t seq_len = session->shape[0];
    int32_t* seq_data = (int32_t*)session->data;
    double* emb = (double*)model->item_embedding->data;
    double* wz = (double*)model->gru_Wz->data;
    double* wr = (double*)model->gru_Wr->data;
    double* wh = (double*)model->gru_Wh->data;
    double* wo = (double*)model->output_weights->data;

    double hidden[model->hidden_dim];
    memset(hidden, 0, model->hidden_dim * sizeof(double));

    // Process sequence
    for (int32_t t = 0; t < seq_len; t++) {
        int32_t item_id = seq_data[t];
        if (item_id < 0) break;

        double* item_emb = &emb[item_id * model->embed_dim];
        double input[model->embed_dim + model->hidden_dim];
        memcpy(input, item_emb, model->embed_dim * sizeof(double));
        memcpy(&input[model->embed_dim], hidden, model->hidden_dim * sizeof(double));

        // GRU forward (simplified)
        for (int32_t i = 0; i < model->hidden_dim; i++) {
            double sum = 0.0;
            for (int32_t j = 0; j < model->embed_dim + model->hidden_dim; j++) {
                sum += input[j] * wh[j * model->hidden_dim + i];
            }
            hidden[i] = tanh_seq(sum);
        }
    }

    // Compute scores for all items
    int32_t n_items = model->item_embedding->shape[0];
    typedef struct { int32_t idx; double score; } item_score_t;
    item_score_t* items = (item_score_t*)malloc(n_items * sizeof(item_score_t));

    for (int32_t i = 0; i < n_items; i++) {
        double score = 0.0;
        for (int32_t h = 0; h < model->hidden_dim; h++) {
            score += hidden[h] * wo[h * n_items + i];
        }
        items[i].idx = i;
        items[i].score = score;
    }

    // Sort and get top-k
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

void hala_gru4rec_destroy(hala_gru4rec_t* model) {
    if (model) {
        hala_array_destroy(model->item_embedding);
        hala_array_destroy(model->gru_Wz);
        hala_array_destroy(model->gru_Wr);
        hala_array_destroy(model->gru_Wh);
        hala_array_destroy(model->output_weights);
        free(model);
    }
}

