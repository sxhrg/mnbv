/**
 * example_matrix_factorization.c - SVD Matrix Factorization Example
 */
#include "../hala_recsys.h"
#include <stdio.h>
#include <stdlib.h>

int main() {
    printf("=== Matrix Factorization (SVD) Example ===\n\n");

    // Create sample rating matrix
    int64_t shape[] = {6, 8};
    hala_array_t* ratings = hala_array_create(shape, 2, HALA_DTYPE_FLOAT64);
    double* data = (double*)ratings->data;

    // MovieLens-style ratings
    double rating_data[6][8] = {
        {5.0, 4.0, 0.0, 0.0, 1.0, 0.0, 0.0, 2.0},
        {4.0, 0.0, 0.0, 3.0, 1.0, 0.0, 0.0, 0.0},
        {0.0, 0.0, 5.0, 4.0, 0.0, 0.0, 0.0, 0.0},
        {0.0, 3.0, 4.0, 0.0, 0.0, 0.0, 0.0, 0.0},
        {0.0, 0.0, 0.0, 0.0, 4.0, 5.0, 4.0, 0.0},
        {0.0, 0.0, 0.0, 0.0, 3.0, 4.0, 5.0, 0.0}
    };

    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 8; j++) {
            data[i * 8 + j] = rating_data[i][j];
        }
    }

    printf("Original Rating Matrix (6 users x 8 items):\n");
    for (int i = 0; i < 6; i++) {
        printf("User %d: ", i);
        for (int j = 0; j < 8; j++) {
            if (data[i * 8 + j] > 0) {
                printf("%.1f ", data[i * 8 + j]);
            } else {
                printf("  - ");
            }
        }
        printf("\n");
    }
    printf("\n");

    // Train SVD model
    printf("Training SVD model...\n");
    printf("  Factors: 10\n");
    printf("  Learning rate: 0.01\n");
    printf("  Regularization: 0.02\n");
    printf("  Max iterations: 100\n\n");

    hala_svd_t* model = hala_svd_fit(ratings, 10, 0.01, 0.02, 100);

    printf("Global mean rating: %.3f\n\n", model->global_mean);

    // Predict ratings for all user-item pairs
    printf("Predicted Ratings:\n");
    for (int u = 0; u < 6; u++) {
        printf("User %d: ", u);
        for (int i = 0; i < 8; i++) {
            double pred = hala_svd_predict_rating(model, u, i);
            printf("%.2f ", pred);
        }
        printf("\n");
    }
    printf("\n");

    // Get recommendations for each user
    printf("Top-3 Recommendations:\n");
    for (int u = 0; u < 6; u++) {
        hala_array_t* recs = hala_svd_recommend(model, u, 3);
        int32_t* rec_data = (int32_t*)recs->data;

        printf("User %d: ", u);
        for (int i = 0; i < 3; i++) {
            printf("Item %d (%.2f) ",
                   rec_data[i],
                   hala_svd_predict_rating(model, u, rec_data[i]));
        }
        printf("\n");

        hala_array_destroy(recs);
    }

    // Compute RMSE on known ratings
    printf("\nEvaluating on known ratings...\n");
    double total_error = 0.0;
    int count = 0;
    for (int u = 0; u < 6; u++) {
        for (int i = 0; i < 8; i++) {
            if (data[u * 8 + i] > 0) {
                double pred = hala_svd_predict_rating(model, u, i);
                double error = data[u * 8 + i] - pred;
                total_error += error * error;
                count++;
            }
        }
    }
    double rmse = sqrt(total_error / count);
    printf("RMSE: %.4f\n", rmse);

    // Cleanup
    hala_array_destroy(ratings);
    hala_svd_destroy(model);

    printf("\n=== Example completed successfully ===\n");
    return 0;
}
