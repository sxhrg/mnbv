/**
 * test_metrics.c - Test Recommendation Evaluation Metrics
 */
#include "../hala_recsys.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>

#define ASSERT_NEAR(a, b, tol) \
    assert(fabs((a) - (b)) < (tol))

void test_rmse() {
    printf("Test: RMSE\n");

    int64_t shape[] = {5};
    hala_array_t* predictions = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);
    hala_array_t* ground_truth = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);

    double* pred = (double*)predictions->data;
    double* truth = (double*)ground_truth->data;

    pred[0] = 3.0; truth[0] = 3.0;
    pred[1] = 4.0; truth[1] = 5.0;
    pred[2] = 2.0; truth[2] = 1.0;
    pred[3] = 5.0; truth[3] = 5.0;
    pred[4] = 3.5; truth[4] = 4.0;

    double rmse = hala_recsys_rmse(predictions, ground_truth);

    // Manual calculation: sqrt((0 + 1 + 1 + 0 + 0.25) / 5) = sqrt(0.45) ≈ 0.671
    double expected = sqrt(2.25 / 5.0);
    printf("  RMSE: %.4f (expected: %.4f)\n", rmse, expected);
    ASSERT_NEAR(rmse, expected, 0.01);

    hala_array_destroy(predictions);
    hala_array_destroy(ground_truth);

    printf("  PASSED\n");
}

void test_mae() {
    printf("Test: MAE\n");

    int64_t shape[] = {4};
    hala_array_t* predictions = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);
    hala_array_t* ground_truth = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);

    double* pred = (double*)predictions->data;
    double* truth = (double*)ground_truth->data;

    pred[0] = 3.0; truth[0] = 4.0;
    pred[1] = 5.0; truth[1] = 5.0;
    pred[2] = 2.0; truth[2] = 3.0;
    pred[3] = 4.5; truth[3] = 4.0;

    double mae = hala_recsys_mae(predictions, ground_truth);

    // Manual: (1 + 0 + 1 + 0.5) / 4 = 0.625
    double expected = 2.5 / 4.0;
    printf("  MAE: %.4f (expected: %.4f)\n", mae, expected);
    ASSERT_NEAR(mae, expected, 0.01);

    hala_array_destroy(predictions);
    hala_array_destroy(ground_truth);

    printf("  PASSED\n");
}

void test_precision_recall() {
    printf("Test: Precision and Recall @K\n");

    // Recommendations: [1, 3, 5, 7, 9]
    int64_t rec_shape[] = {5};
    hala_array_t* recommendations = hala_array_create(rec_shape, 1, HALA_DTYPE_INT32);
    int32_t* rec = (int32_t*)recommendations->data;
    rec[0] = 1; rec[1] = 3; rec[2] = 5; rec[3] = 7; rec[4] = 9;

    // Ground truth: [1, 2, 5, 8]
    int64_t truth_shape[] = {4};
    hala_array_t* ground_truth = hala_array_create(truth_shape, 1, HALA_DTYPE_INT32);
    int32_t* truth = (int32_t*)ground_truth->data;
    truth[0] = 1; truth[1] = 2; truth[2] = 5; truth[3] = 8;

    // Precision@3: 2 hits out of 3 = 2/3
    double precision = hala_recsys_precision_at_k(recommendations, ground_truth, 3);
    printf("  Precision@3: %.4f (expected: 0.6667)\n", precision);
    ASSERT_NEAR(precision, 2.0/3.0, 0.01);

    // Recall@5: 2 hits out of 4 ground truth = 2/4 = 0.5
    double recall = hala_recsys_recall_at_k(recommendations, ground_truth, 5);
    printf("  Recall@5: %.4f (expected: 0.5000)\n", recall);
    ASSERT_NEAR(recall, 0.5, 0.01);

    hala_array_destroy(recommendations);
    hala_array_destroy(ground_truth);

    printf("  PASSED\n");
}

void test_ndcg() {
    printf("Test: NDCG@K\n");

    // Ranked list: [0, 1, 2, 3, 4]
    int64_t ranked_shape[] = {5};
    hala_array_t* ranked_list = hala_array_create(ranked_shape, 1, HALA_DTYPE_INT32);
    int32_t* ranked = (int32_t*)ranked_list->data;
    for (int i = 0; i < 5; i++) ranked[i] = i;

    // Relevance scores
    int64_t rel_shape[] = {5};
    hala_array_t* relevance = hala_array_create(rel_shape, 1, HALA_DTYPE_FLOAT64);
    double* rel = (double*)relevance->data;
    rel[0] = 3.0; rel[1] = 2.0; rel[2] = 3.0; rel[3] = 0.0; rel[4] = 1.0;

    double ndcg = hala_recsys_ndcg_at_k(ranked_list, relevance, 3);
    printf("  NDCG@3: %.4f\n", ndcg);
    assert(ndcg >= 0.0 && ndcg <= 1.0);

    hala_array_destroy(ranked_list);
    hala_array_destroy(relevance);

    printf("  PASSED\n");
}

void test_auc() {
    printf("Test: AUC\n");

    int64_t shape[] = {6};
    hala_array_t* scores = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);
    hala_array_t* labels = hala_array_create(shape, 1, HALA_DTYPE_INT32);

    double* score_data = (double*)scores->data;
    int32_t* label_data = (int32_t*)labels->data;

    // Perfect ranking
    score_data[0] = 0.9; label_data[0] = 1;
    score_data[1] = 0.8; label_data[1] = 1;
    score_data[2] = 0.7; label_data[2] = 1;
    score_data[3] = 0.4; label_data[3] = 0;
    score_data[4] = 0.3; label_data[4] = 0;
    score_data[5] = 0.2; label_data[5] = 0;

    double auc = hala_recsys_auc(scores, labels);
    printf("  AUC: %.4f (expected: 1.0000)\n", auc);
    ASSERT_NEAR(auc, 1.0, 0.01);

    hala_array_destroy(scores);
    hala_array_destroy(labels);

    printf("  PASSED\n");
}

void test_comprehensive_metrics() {
    printf("Test: Comprehensive Metrics\n");

    int64_t shape[] = {5};
    hala_array_t* predictions = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);
    hala_array_t* ground_truth = hala_array_create(shape, 1, HALA_DTYPE_FLOAT64);

    double* pred = (double*)predictions->data;
    double* truth = (double*)ground_truth->data;

    pred[0] = 4.2; truth[0] = 4.0;
    pred[1] = 3.8; truth[1] = 4.0;
    pred[2] = 2.9; truth[2] = 3.0;
    pred[3] = 5.1; truth[3] = 5.0;
    pred[4] = 3.5; truth[4] = 3.0;

    hala_recsys_metrics_t metrics = hala_recsys_evaluate(predictions, ground_truth, 3);

    printf("  RMSE: %.4f\n", metrics.rmse);
    printf("  MAE: %.4f\n", metrics.mae);
    printf("  Precision@3: %.4f\n", metrics.precision_at_k);
    printf("  Recall@3: %.4f\n", metrics.recall_at_k);
    printf("  F1@3: %.4f\n", metrics.f1_at_k);

    assert(metrics.rmse > 0.0);
    assert(metrics.mae > 0.0);

    hala_array_destroy(predictions);
    hala_array_destroy(ground_truth);

    printf("  PASSED\n");
}

int main() {
    printf("=== Recommendation Metrics Tests ===\n\n");

    test_rmse();
    test_mae();
    test_precision_recall();
    test_ndcg();
    test_auc();
    test_comprehensive_metrics();

    printf("\n=== All tests passed ===\n");
    return 0;
}
