/**
 * hala_recsys_deep.c - Deep Learning Recommendation Models
 */
#include "hala_recsys.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ================================================================== */
/*  NEURAL COLLABORATIVE FILTERING (NCF)                              */
/* ================================================================== */

static double sigmoid(double x) {
    return 1.0 / (1.0 + exp(-x));
}

static double relu(double x) {
    return (x > 0.0) ? x : 0.0;
}

hala_ncf_t* hala_ncf_create(
    int32_t n_users,
    int32_t n_items,
    int32_t embed_dim,
    const int32_t* mlp_layers,
    int32_t n_layers
) {
    hala_ncf_t* model = (hala_ncf_t*)malloc(sizeof(hala_ncf_t));
    if (!model) return NULL;

    model->embed_dim = embed_dim;
    model->n_layers = n_layers;

    // Create embeddings
    int64_t user_shape[] = {n_users, embed_dim};
    int64_t item_shape[] = {n_items, embed_dim};
    model->user_embedding = hala_array_create(user_shape, 2, HALA_DTYPE_FLOAT64);
    model->item_embedding = hala_array_create(item_shape, 2, HALA_DTYPE_FLOAT64);

    // Initialize embeddings
    double* ue = (double*)model->user_embedding->data;
    double* ie = (double*)model->item_embedding->data;
    for (int32_t i = 0; i < n_users * embed_dim; i++) {
        ue[i] = ((double)rand() / RAND_MAX - 0.5) * 0.1;
    }
    for (int32_t i = 0; i < n_items * embed_dim; i++) {
        ie[i] = ((double)rand() / RAND_MAX - 0.5) * 0.1;
    }

    // Create MLP layers
    int32_t input_dim = embed_dim * 2;
    for (int32_t i = 0; i < n_layers; i++) {
        int32_t output_dim = (i < n_layers - 1) ? mlp_layers[i] : 1;
        int64_t weight_shape[] = {input_dim, output_dim};
        int64_t bias_shape[] = {output_dim};

        model->mlp_weights[i] = hala_array_create(weight_shape, 2, HALA_DTYPE_FLOAT64);
        model->mlp_bias[i] = hala_array_create(bias_shape, 1, HALA_DTYPE_FLOAT64);

        double* w = (double*)model->mlp_weights[i]->data;
        double scale = sqrt(2.0 / input_dim);
        for (int32_t j = 0; j < input_dim * output_dim; j++) {
            w[j] = ((double)rand() / RAND_MAX - 0.5) * scale;
        }

        input_dim = output_dim;
    }

    return model;
}

void hala_ncf_train(
    hala_ncf_t* model,
    const hala_array_t* train_data,
    double lr,
    int32_t epochs,
    int32_t batch_size
) {
    int32_t n_samples = train_data->shape[0];
    double* data = (double*)train_data->data;
    double* ue = (double*)model->user_embedding->data;
    double* ie = (double*)model->item_embedding->data;

    for (int32_t epoch = 0; epoch < epochs; epoch++) {
        double total_loss = 0.0;

        for (int32_t i = 0; i < n_samples; i++) {
            int32_t user_id = (int32_t)data[i * 3 + 0];
            int32_t item_id = (int32_t)data[i * 3 + 1];
            double rating = data[i * 3 + 2];

            // Forward pass
            double input[model->embed_dim * 2];
            memcpy(input, &ue[user_id * model->embed_dim], model->embed_dim * sizeof(double));
            memcpy(&input[model->embed_dim], &ie[item_id * model->embed_dim], model->embed_dim * sizeof(double));

            double hidden[256];
            double* current_input = input;
            int32_t current_dim = model->embed_dim * 2;

            for (int32_t layer = 0; layer < model->n_layers; layer++) {
                double* w = (double*)model->mlp_weights[layer]->data;
                double* b = (double*)model->mlp_bias[layer]->data;
                int32_t output_dim = model->mlp_weights[layer]->shape[1];

                for (int32_t j = 0; j < output_dim; j++) {
                    double sum = b[j];
                    for (int32_t k = 0; k < current_dim; k++) {
                        sum += current_input[k] * w[k * output_dim + j];
                    }
                    hidden[j] = (layer < model->n_layers - 1) ? relu(sum) : sigmoid(sum);
                }

                current_input = hidden;
                current_dim = output_dim;
            }

            double pred = hidden[0];
            double loss = (pred - rating) * (pred - rating);
            total_loss += loss;

            // Backward pass (simplified SGD)
            double grad = 2.0 * (pred - rating) * pred * (1.0 - pred);

            // Update embeddings (simplified)
            for (int32_t j = 0; j < model->embed_dim; j++) {
                ue[user_id * model->embed_dim + j] -= lr * grad * 0.01;
                ie[item_id * model->embed_dim + j] -= lr * grad * 0.01;
            }
        }

        if (epoch % 10 == 0) {
            double avg_loss = total_loss / n_samples;
            if (avg_loss < 1e-4) break;
        }
    }
}

double hala_ncf_predict(
    const hala_ncf_t* model,
    int32_t user_id,
    int32_t item_id
) {
    double* ue = (double*)model->user_embedding->data;
    double* ie = (double*)model->item_embedding->data;

    double input[model->embed_dim * 2];
    memcpy(input, &ue[user_id * model->embed_dim], model->embed_dim * sizeof(double));
    memcpy(&input[model->embed_dim], &ie[item_id * model->embed_dim], model->embed_dim * sizeof(double));

    double hidden[256];
    double* current_input = input;
    int32_t current_dim = model->embed_dim * 2;

    for (int32_t layer = 0; layer < model->n_layers; layer++) {
        double* w = (double*)model->mlp_weights[layer]->data;
        double* b = (double*)model->mlp_bias[layer]->data;
        int32_t output_dim = model->mlp_weights[layer]->shape[1];

        for (int32_t j = 0; j < output_dim; j++) {
            double sum = b[j];
            for (int32_t k = 0; k < current_dim; k++) {
                sum += current_input[k] * w[k * output_dim + j];
            }
            hidden[j] = (layer < model->n_layers - 1) ? relu(sum) : sigmoid(sum);
        }

        current_input = hidden;
        current_dim = output_dim;
    }

    return hidden[0];
}

void hala_ncf_destroy(hala_ncf_t* model) {
    if (model) {
        hala_array_destroy(model->user_embedding);
        hala_array_destroy(model->item_embedding);
        for (int32_t i = 0; i < model->n_layers; i++) {
            hala_array_destroy(model->mlp_weights[i]);
            hala_array_destroy(model->mlp_bias[i]);
        }
        free(model);
    }
}

// __CONTINUE_HERE__

