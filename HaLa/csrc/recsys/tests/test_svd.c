/**
 * test_svd.c - Test SVD Matrix Factorization
 */
#include "../hala_recsys.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>

#define ASSERT_NEAR(a, b, tol) \
    assert(fabs((a) - (b)) < (tol))

void test_svd_basic() {
    printf("Test: SVD Basic Functionality\n");

    // Create small rating matrix
    int64_t shape[] = {4, 5};
    hala_array_t* ratings = hala_array_create(shape, 2, HALA_DTYPE_FLOAT64);
    double* data = (double*)ratings->data;

    double rating_data[4][5] = {
        {5.0, 3.0, 0.0, 1.0, 0.0},
        {4.0, 0.0, 0.0, 1.0, 2.0},
        {1.0, 1.0, 0.0, 5.0, 0.0},
        {0.0, 0.0, 4.0, 4.0, 0.0}
    };

    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 5; j++) {
            data[i * 5 + j] = rating_data[i][j];
        }
    }

    // Train model
    hala_svd_t* model = hala_svd_fit(ratings, 5, 0.01, 0.02, 50);
    assert(model != NULL);
    assert(model->n_factors == 5);

    // Test prediction
    double pred = hala_svd_predict_rating(model, 0, 0);
    assert(pred > 0.0 && pred < 6.0);

    // Test recommendation
    hala_array_t* recs = hala_svd_recommend(model, 0, 3);
    assert(recs != NULL);
    assert(recs->shape[0] == 3);

    // Cleanup
    hala_array_destroy(ratings);
    hala_array_destroy(recs);
    hala_svd_destroy(model);

    printf("  PASSED\n");
}

void test_svd_convergence() {
    printf("Test: SVD Convergence\n");

    int64_t shape[] = {5, 6};
    hala_array_t* ratings = hala_array_create(shape, 2, HALA_DTYPE_FLOAT64);
    double* data = (double*)ratings->data;

    // Create ratings with pattern
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 6; j++) {
            if ((i + j) % 2 == 0) {
                data[i * 6 + j] = 3.0 + (i % 3);
            } else {
                data[i * 6 + j] = 0.0;
            }
        }
    }

    // Train with more iterations
    hala_svd_t* model = hala_svd_fit(ratings, 10, 0.01, 0.01, 200);

    // Check predictions are reasonable
    double total_error = 0.0;
    int count = 0;
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 6; j++) {
            if (data[i * 6 + j] > 0.0) {
                double pred = hala_svd_predict_rating(model, i, j);
                double error = fabs(data[i * 6 + j] - pred);
                total_error += error;
                count++;
            }
        }
    }
    double mae = total_error / count;
    printf("  MAE: %.4f\n", mae);
    assert(mae < 1.0);  // Should converge reasonably

    hala_array_destroy(ratings);
    hala_svd_destroy(model);

    printf("  PASSED\n");
}

void test_svd_global_mean() {
    printf("Test: SVD Global Mean\n");

    int64_t shape[] = {3, 4};
    hala_array_t* ratings = hala_array_create(shape, 2, HALA_DTYPE_FLOAT64);
    double* data = (double*)ratings->data;

    double rating_data[3][4] = {
        {4.0, 5.0, 0.0, 3.0},
        {0.0, 4.0, 5.0, 0.0},
        {3.0, 0.0, 4.0, 5.0}
    };

    double sum = 0.0;
    int count = 0;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            data[i * 4 + j] = rating_data[i][j];
            if (rating_data[i][j] > 0.0) {
                sum += rating_data[i][j];
                count++;
            }
        }
    }
    double expected_mean = sum / count;

    hala_svd_t* model = hala_svd_fit(ratings, 3, 0.01, 0.02, 50);

    printf("  Expected mean: %.3f\n", expected_mean);
    printf("  Model mean: %.3f\n", model->global_mean);
    ASSERT_NEAR(model->global_mean, expected_mean, 0.01);

    hala_array_destroy(ratings);
    hala_svd_destroy(model);

    printf("  PASSED\n");
}

int main() {
    printf("=== SVD Matrix Factorization Tests ===\n\n");

    test_svd_basic();
    test_svd_convergence();
    test_svd_global_mean();

    printf("\n=== All tests passed ===\n");
    return 0;
}
