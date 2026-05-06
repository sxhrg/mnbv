/**
 * example_collaborative_filtering.c - User-based CF Example
 */
#include "../hala_recsys.h"
#include <stdio.h>
#include <stdlib.h>

int main() {
    printf("=== User-Based Collaborative Filtering Example ===\n\n");

    // Create sample rating matrix (5 users x 6 items)
    int64_t shape[] = {5, 6};
    hala_array_t* ratings = hala_array_create(shape, 2, HALA_DTYPE_FLOAT64);
    double* data = (double*)ratings->data;

    // Sample ratings (0 means not rated)
    double rating_data[5][6] = {
        {5.0, 3.0, 0.0, 1.0, 0.0, 4.0},
        {4.0, 0.0, 0.0, 1.0, 2.0, 0.0},
        {1.0, 1.0, 0.0, 5.0, 0.0, 0.0},
        {0.0, 0.0, 4.0, 4.0, 0.0, 3.0},
        {0.0, 3.0, 5.0, 4.0, 0.0, 0.0}
    };

    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 6; j++) {
            data[i * 6 + j] = rating_data[i][j];
        }
    }

    printf("Rating Matrix:\n");
    for (int i = 0; i < 5; i++) {
        printf("User %d: ", i);
        for (int j = 0; j < 6; j++) {
            printf("%.1f ", data[i * 6 + j]);
        }
        printf("\n");
    }
    printf("\n");

    // Train user-based CF model
    printf("Training User-Based CF with cosine similarity...\n");
    hala_user_cf_t* model = hala_user_cf_fit(ratings, 3, "cosine");

    // Make recommendations for user 0
    printf("\nRecommendations for User 0 (top 3):\n");
    hala_array_t* recommendations = hala_user_cf_predict(model, 0, 3);
    int32_t* rec_data = (int32_t*)recommendations->data;

    for (int i = 0; i < 3; i++) {
        printf("  Item %d\n", rec_data[i]);
    }

    // Display user similarity matrix
    printf("\nUser Similarity Matrix:\n");
    double* sim = (double*)model->user_similarity->data;
    for (int i = 0; i < 5; i++) {
        printf("User %d: ", i);
        for (int j = 0; j < 5; j++) {
            printf("%.3f ", sim[i * 5 + j]);
        }
        printf("\n");
    }

    // Cleanup
    hala_array_destroy(ratings);
    hala_array_destroy(recommendations);
    hala_user_cf_destroy(model);

    printf("\n=== Example completed successfully ===\n");
    return 0;
}
