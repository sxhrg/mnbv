#include "../include/hala.h"
#include "hala_ml.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int check_fit_report_contract(
    const hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* report,
    const char* label)
{
    if (!report) {
        fprintf(stderr, "%s: missing multiclass logistic fit report\n", label);
        return 0;
    }

    if (report->final_gradient_object.status != HALA_OK ||
        strcmp(report->final_gradient_object.parameter_name, "multiclass_logistic_weight") != 0 ||
        report->final_gradient_object.tensor_ndim != 2 ||
        report->final_gradient_object.tensor_shape[0] != 1 ||
        report->final_gradient_object.tensor_shape[1] != 3 ||
        report->final_gradient_object.l2_norm < 0.0 ||
        report->final_gradient_object.max_abs < 0.0) {
        fprintf(stderr, "%s: multiclass logistic gradient-object contract drifted\n", label);
        return 0;
    }

    if (strcmp(report->final_backpropagation_trace.graph_id, "autodiff_multiclass_logistic_training") != 0 ||
        report->final_backpropagation_trace.visit_count <= 0 ||
        report->final_backpropagation_trace.max_depth <= 0 ||
        report->final_backpropagation_trace.operation_count <= 0) {
        fprintf(stderr, "%s: multiclass logistic backpropagation-trace contract drifted\n", label);
        return 0;
    }

    if (report->final_derivative_consistency_report.status != HALA_OK ||
        strcmp(report->final_derivative_consistency_report.graph_id, "autodiff_multiclass_logistic_training") != 0 ||
        report->final_derivative_consistency_report.checked_entries <= 0 ||
        report->final_derivative_consistency_report.failed_entries != 0 ||
        !report->final_derivative_consistency_report.passed ||
        report->final_derivative_consistency_report.max_abs_error >
            report->final_derivative_consistency_report.tolerance_abs ||
        report->final_derivative_consistency_report.max_rel_error >
            report->final_derivative_consistency_report.tolerance_rel) {
        fprintf(stderr, "%s: multiclass logistic derivative-consistency contract drifted\n", label);
        return 0;
    }

    if (report->final_computation_graph_snapshot.status != HALA_OK ||
        strcmp(report->final_computation_graph_snapshot.graph_id, "autodiff_multiclass_logistic_training") != 0 ||
        report->final_computation_graph_snapshot.node_count <= 0 ||
        report->final_computation_graph_snapshot.edge_count <= 0 ||
        report->final_computation_graph_snapshot.leaf_count <= 0 ||
        report->final_computation_graph_snapshot.max_depth <= 0 ||
        report->final_computation_graph_snapshot.op_histogram[HALA_ML_AUTODIFF_OP_LEAF] <= 0) {
        fprintf(stderr, "%s: multiclass logistic computation-graph snapshot contract drifted\n", label);
        return 0;
    }

    return 1;
}

static int check_fit_result(
    const hala_logistic_reg_t* model,
    const hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* report,
    const hala_array_t* X,
    const double* expected_labels,
    int32_t n_classes,
    const char* label)
{
    hala_array_t* predicted = NULL;
    hala_array_t* probabilities = NULL;
    int ok = 1;

    if (!model || !model->weights || !model->bias || !report || !X || !expected_labels) {
        fprintf(stderr, "%s: missing model, report, or inputs\n", label);
        return 0;
    }
    if (!check_fit_report_contract(report, label)) {
        return 0;
    }

    if (model->n_classes != n_classes ||
        report->status != HALA_OK ||
        !report->final_derivative_consistency_report.passed ||
        report->epochs_completed <= 0 ||
        report->final_accuracy < 0.999 ||
        report->final_loss > 2.5e-1) {
        fprintf(
            stderr,
            "%s: unexpected fit result: final_loss=%f final_accuracy=%f epochs=%d report_status=%d derivative_ok=%d n_classes=%d\n",
            label,
            report->final_loss,
            report->final_accuracy,
            report->epochs_completed,
            (int)report->status,
            report->final_derivative_consistency_report.passed ? 1 : 0,
            model->n_classes);
        return 0;
    }

    predicted = hala_logistic_reg_predict(model, X);
    probabilities = hala_logistic_reg_predict_proba(model, X);
    if (!predicted || !probabilities) {
        fprintf(stderr, "%s: failed to compute multiclass predictions\n", label);
        ok = 0;
        goto cleanup;
    }

    for (int64_t i = 0; i < X->shape[0]; i++) {
        double predicted_label = hala_array_get_f64(predicted, i);
        double expected = expected_labels[i];
        double row_sum = 0.0;
        int32_t best_class = 0;
        double best_probability = 0.0;

        if (fabs(predicted_label - expected) > 1.0e-12) {
            fprintf(
                stderr,
                "%s: unexpected predicted label at index %lld: got=%f expected=%f\n",
                label,
                (long long)i,
                predicted_label,
                expected);
            ok = 0;
            goto cleanup;
        }

        for (int32_t c = 0; c < n_classes; c++) {
            double probability = hala_array_get_f64(probabilities, i * n_classes + c);
            row_sum += probability;
            if (c == 0 || probability > best_probability) {
                best_probability = probability;
                best_class = c;
            }
            if (!isfinite(probability) || probability <= 0.0 || probability >= 1.0) {
                fprintf(
                    stderr,
                    "%s: probability is not in the open interval (0, 1) at row %lld class %d: %f\n",
                    label,
                    (long long)i,
                    c,
                    probability);
                ok = 0;
                goto cleanup;
            }
        }

        if (fabs(row_sum - 1.0) > 1.0e-9) {
            fprintf(
                stderr,
                "%s: probability row does not sum to 1 at index %lld: %f\n",
                label,
                (long long)i,
                row_sum);
            ok = 0;
            goto cleanup;
        }
        if (best_class != (int32_t)expected) {
            fprintf(
                stderr,
                "%s: argmax class mismatch at index %lld: got=%d expected=%d\n",
                label,
                (long long)i,
                best_class,
                (int32_t)expected);
            ok = 0;
            goto cleanup;
        }
    }

cleanup:
    if (probabilities) hala_array_decref(probabilities);
    if (predicted) hala_array_decref(predicted);
    return ok;
}

static int has_nonzero_bias(
    const hala_logistic_reg_t* model,
    double tol)
{
    if (!model || !model->bias) return 0;

    for (int64_t i = 0; i < model->bias->size; i++) {
        if (fabs(hala_array_get_f64(model->bias, i)) > tol) return 1;
    }
    return 0;
}

static int bias_is_zero(
    const hala_logistic_reg_t* model,
    double tol)
{
    if (!model || !model->bias) return 0;

    for (int64_t i = 0; i < model->bias->size; i++) {
        if (fabs(hala_array_get_f64(model->bias, i)) > tol) return 0;
    }
    return 1;
}

static int model_close_exact(
    const hala_logistic_reg_t* a,
    const hala_logistic_reg_t* b,
    double tol)
{
    if (!a || !b || !a->weights || !b->weights || !a->bias || !b->bias) return 0;
    if (a->n_classes != b->n_classes ||
        a->weights->size != b->weights->size ||
        a->bias->size != b->bias->size) {
        return 0;
    }

    for (int64_t i = 0; i < a->weights->size; i++) {
        if (fabs(hala_array_get_f64(a->weights, i) - hala_array_get_f64(b->weights, i)) > tol) {
            return 0;
        }
    }
    for (int64_t i = 0; i < a->bias->size; i++) {
        if (fabs(hala_array_get_f64(a->bias, i) - hala_array_get_f64(b->bias, i)) > tol) {
            return 0;
        }
    }
    return 1;
}

int main(void)
{
    const double x_data[] = {
         1.0,
         1.5,
         2.0,
         5.0,
         5.5,
         6.0,
         9.0,
         9.5,
        10.0,
    };
    const double y_data[] = { 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0 };
    const double x_no_intercept_data[] = {
         3.0,  0.0,
         2.5,  0.3,
         0.0,  3.0,
         0.3,  2.5,
        -3.0, -3.0,
        -2.5, -2.7,
    };
    const double y_no_intercept_data[] = { 0.0, 0.0, 1.0, 1.0, 2.0, 2.0 };
    const int64_t x_shape[2] = { 9, 1 };
    const int64_t y_shape[1] = { 9 };
    const int64_t x_no_intercept_shape[2] = { 6, 2 };
    const int64_t y_no_intercept_shape[1] = { 6 };
    hala_array_t* X = NULL;
    hala_array_t* y = NULL;
    hala_array_t* X_no_intercept = NULL;
    hala_array_t* y_no_intercept = NULL;
    hala_logistic_reg_t* full_model = NULL;
    hala_logistic_reg_t* mini_model_a = NULL;
    hala_logistic_reg_t* mini_model_b = NULL;
    hala_logistic_reg_t* no_intercept_model = NULL;
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t full_report = {0};
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t mini_report_a = {0};
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t mini_report_b = {0};
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t no_intercept_report = {0};
    hala_train_config_t cfg = hala_train_config_default();
    int exit_code = 0;

    hala_init();
    X = hala_array_from_data(x_data, 2, x_shape, HALA_F64);
    y = hala_array_from_data(y_data, 1, y_shape, HALA_F64);
    X_no_intercept = hala_array_from_data(x_no_intercept_data, 2, x_no_intercept_shape, HALA_F64);
    y_no_intercept = hala_array_from_data(y_no_intercept_data, 1, y_no_intercept_shape, HALA_F64);
    if (!X || !y || !X_no_intercept || !y_no_intercept) {
        fprintf(stderr, "failed to allocate multiclass logistic training arrays\n");
        exit_code = 1;
        goto cleanup;
    }

    cfg.learning_rate = 0.1;
    cfg.max_iterations = 4000;
    cfg.tolerance = 1.0e-12;
    cfg.reg_lambda = 0.0;
    cfg.batch_size = 0;

    full_model = hala_ml_autodiff_multiclass_logistic_reg_fit(X, y, 3, &cfg, &full_report);
    if (!check_fit_result(full_model, &full_report, X, y_data, 3, "full_batch")) {
        exit_code = 2;
        goto cleanup;
    }

    cfg.batch_size = 4;
    cfg.random_seed = 123456789u;
    mini_model_a = hala_ml_autodiff_multiclass_logistic_reg_fit(X, y, 3, &cfg, &mini_report_a);
    mini_model_b = hala_ml_autodiff_multiclass_logistic_reg_fit(X, y, 3, &cfg, &mini_report_b);
    if (!check_fit_result(mini_model_a, &mini_report_a, X, y_data, 3, "mini_batch_a") ||
        !check_fit_result(mini_model_b, &mini_report_b, X, y_data, 3, "mini_batch_b")) {
        exit_code = 3;
        goto cleanup;
    }

    if (!model_close_exact(mini_model_a, mini_model_b, 1.0e-12) ||
        fabs(mini_report_a.final_loss - mini_report_b.final_loss) > 1.0e-12 ||
        fabs(mini_report_a.final_accuracy - mini_report_b.final_accuracy) > 1.0e-12) {
        fprintf(stderr, "multiclass logistic mini-batch training is not deterministic for a fixed seed\n");
        exit_code = 4;
        goto cleanup;
    }
    if (fabs(full_report.final_loss - mini_report_a.final_loss) > 8.0e-2 ||
        fabs(full_report.final_accuracy - mini_report_a.final_accuracy) > 1.0e-12) {
        fprintf(stderr, "multiclass logistic mini-batch fit drifted too far from the full-batch baseline\n");
        exit_code = 5;
        goto cleanup;
    }
    if (!has_nonzero_bias(full_model, 1.0e-3) ||
        !has_nonzero_bias(mini_model_a, 1.0e-3) ||
        !has_nonzero_bias(mini_model_b, 1.0e-3)) {
        fprintf(stderr, "multiclass logistic bias-sensitive training failed to learn a non-zero bias\n");
        exit_code = 6;
        goto cleanup;
    }

    cfg.learning_rate = 0.1;
    cfg.max_iterations = 4000;
    cfg.tolerance = 1.0e-12;
    cfg.reg_lambda = 0.0;
    cfg.batch_size = 0;
    cfg.random_seed = 42u;
    cfg.fit_intercept = 0;
    no_intercept_model = hala_ml_autodiff_multiclass_logistic_reg_fit(
        X_no_intercept,
        y_no_intercept,
        3,
        &cfg,
        &no_intercept_report);
    if (!check_fit_result(
            no_intercept_model,
            &no_intercept_report,
            X_no_intercept,
            y_no_intercept_data,
            3,
            "no_intercept")) {
        exit_code = 7;
        goto cleanup;
    }
    if (!bias_is_zero(no_intercept_model, 1.0e-12)) {
        fprintf(stderr, "multiclass logistic no-intercept fit learned a non-zero bias\n");
        exit_code = 8;
        goto cleanup;
    }

cleanup:
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(&no_intercept_report);
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(&mini_report_b);
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(&mini_report_a);
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(&full_report);
    hala_logistic_reg_destroy(no_intercept_model);
    hala_logistic_reg_destroy(mini_model_b);
    hala_logistic_reg_destroy(mini_model_a);
    hala_logistic_reg_destroy(full_model);
    if (y_no_intercept) hala_array_decref(y_no_intercept);
    if (X_no_intercept) hala_array_decref(X_no_intercept);
    if (y) hala_array_decref(y);
    if (X) hala_array_decref(X);
    hala_shutdown();
    return exit_code;
}
