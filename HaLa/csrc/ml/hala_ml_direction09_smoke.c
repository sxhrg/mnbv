#include "../include/hala.h"
#include "hala_ml.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int check_fit_report_contract(
    const hala_ml_autodiff_linear_regression_fit_report_t* report,
    const char* parameter_name,
    const char* graph_id,
    int64_t tensor_dim0,
    int64_t tensor_dim1,
    const char* label)
{
    if (!report || !parameter_name || !graph_id) {
        fprintf(stderr, "%s: missing linear fit-report contract inputs\n", label);
        return 0;
    }

    if (report->final_gradient_object.status != HALA_OK ||
        strcmp(report->final_gradient_object.parameter_name, parameter_name) != 0 ||
        report->final_gradient_object.tensor_ndim != 2 ||
        report->final_gradient_object.tensor_shape[0] != tensor_dim0 ||
        report->final_gradient_object.tensor_shape[1] != tensor_dim1 ||
        report->final_gradient_object.l2_norm < 0.0 ||
        report->final_gradient_object.max_abs < 0.0) {
        fprintf(stderr, "%s: linear gradient-object contract drifted\n", label);
        return 0;
    }

    if (strcmp(report->final_backpropagation_trace.graph_id, graph_id) != 0 ||
        report->final_backpropagation_trace.visit_count <= 0 ||
        report->final_backpropagation_trace.max_depth <= 0 ||
        report->final_backpropagation_trace.operation_count <= 0) {
        fprintf(stderr, "%s: linear backpropagation-trace contract drifted\n", label);
        return 0;
    }

    if (report->final_derivative_consistency_report.status != HALA_OK ||
        strcmp(report->final_derivative_consistency_report.graph_id, graph_id) != 0 ||
        report->final_derivative_consistency_report.checked_entries <= 0 ||
        report->final_derivative_consistency_report.failed_entries != 0 ||
        !report->final_derivative_consistency_report.passed ||
        report->final_derivative_consistency_report.max_abs_error >
            report->final_derivative_consistency_report.tolerance_abs ||
        report->final_derivative_consistency_report.max_rel_error >
            report->final_derivative_consistency_report.tolerance_rel) {
        fprintf(stderr, "%s: linear derivative-consistency contract drifted\n", label);
        return 0;
    }

    if (report->final_computation_graph_snapshot.status != HALA_OK ||
        strcmp(report->final_computation_graph_snapshot.graph_id, graph_id) != 0 ||
        report->final_computation_graph_snapshot.node_count <= 0 ||
        report->final_computation_graph_snapshot.edge_count <= 0 ||
        report->final_computation_graph_snapshot.leaf_count <= 0 ||
        report->final_computation_graph_snapshot.max_depth <= 0 ||
        report->final_computation_graph_snapshot.op_histogram[HALA_ML_AUTODIFF_OP_LEAF] <= 0) {
        fprintf(stderr, "%s: linear computation-graph snapshot contract drifted\n", label);
        return 0;
    }

    return 1;
}

static int check_acceptance_evaluation(
    const hala_ml_autodiff_acceptance_evaluation_t* evaluation,
    int32_t expected_sample_count,
    const char* label)
{
    if (!evaluation) {
        fprintf(stderr, "%s: missing acceptance evaluation\n", label);
        return 0;
    }

    if (evaluation->schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        strcmp(evaluation->version_tag, "hala.ml.autodiff.foundation.v1") != 0 ||
        strcmp(evaluation->asset_path, "regression_reports/acceptance_evaluation.json") != 0 ||
        evaluation->evaluated_sample_count != expected_sample_count ||
        evaluation->failing_gate_count != 0 ||
        evaluation->diagnostic_count <= 0 ||
        !evaluation->functional_completeness_passed ||
        !evaluation->numerical_stability_passed ||
        !evaluation->performance_ceiling_passed ||
        !evaluation->passed ||
        evaluation->status != HALA_OK) {
        fprintf(stderr, "%s: acceptance-evaluation contract drifted\n", label);
        return 0;
    }

    return 1;
}

static int check_workspace_entry(
    const hala_ml_autodiff_workspace_entry_t* entry,
    const char* case_id,
    int32_t expected_sample_count,
    const char* label)
{
    if (!entry || !case_id) {
        fprintf(stderr, "%s: missing workspace entry inputs\n", label);
        return 0;
    }

    if (entry->status != HALA_OK ||
        !entry->entry_id ||
        !entry->foundation_packet ||
        !entry->acceptance_case ||
        !entry->acceptance_case->case_id ||
        strcmp(entry->entry_id, "hala.ml.autodiff.workspace_entry") != 0 ||
        strcmp(entry->acceptance_case->case_id, case_id) != 0 ||
        entry->foundation_packet->stage != HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN ||
        entry->sample_count != expected_sample_count ||
        entry->integration_entry_count != 3 ||
        !entry->integration_entries ||
        !entry->integration_entries[0].entry_id ||
        strcmp(entry->integration_entries[0].entry_id, "hala.ml.autodiff.desktop_workspace_entry") != 0 ||
        strcmp(entry->entry_id, entry->integration_entries[0].entry_id) == 0 ||
        entry->documentation_asset_count != 5 ||
        entry->diagnostic_count <= 0) {
        fprintf(stderr, "%s: workspace-entry metadata drifted\n", label);
        return 0;
    }

    for (int32_t i = 0; i < entry->sample_count; i++) {
        const hala_ml_autodiff_acceptance_sample_t* sample = &entry->acceptance_samples[i];
        if (sample->status != HALA_OK ||
            sample->diagnostic_count <= 0 ||
            !sample->derivative_consistency_report.passed) {
            fprintf(stderr, "%s: workspace-entry sample contract drifted at index %d\n", label, i);
            return 0;
        }
    }

    return check_acceptance_evaluation(
        &entry->acceptance_evaluation,
        expected_sample_count,
        label);
}

static int check_fit_result(
    const hala_linear_reg_t* model,
    const hala_ml_autodiff_linear_regression_fit_report_t* report,
    double expected_bias,
    const char* label)
{
    double weight = 0.0;

    if (!model || !model->weights || !report) {
        fprintf(stderr, "%s: missing model or report\n", label);
        return 0;
    }
    if (!check_fit_report_contract(
            report,
            "linear_regression_weight",
            "autodiff_linear_regression_training",
            1,
            1,
            label)) {
        return 0;
    }

    weight = hala_array_get_f64(model->weights, 0);
    if (fabs(weight - 2.0) > 1.0e-2 ||
        fabs(model->bias - expected_bias) > 1.0e-2 ||
        report->status != HALA_OK ||
        !report->final_derivative_consistency_report.passed ||
        report->epochs_completed <= 0 ||
        report->final_loss > 1.0e-4) {
        fprintf(
            stderr,
            "%s: unexpected fit result: weight=%f bias=%f final_loss=%f epochs=%d report_status=%d derivative_ok=%d\n",
            label,
            weight,
            model->bias,
            report->final_loss,
            report->epochs_completed,
            (int)report->status,
            report->final_derivative_consistency_report.passed ? 1 : 0);
        return 0;
    }
    return 1;
}

int main(void)
{
    const double x_data[] = { 0.0, 1.0, 2.0, 3.0 };
    const double y_data[] = { 1.0, 3.0, 5.0, 7.0 };
    const double y_no_intercept_data[] = { 0.0, 2.0, 4.0, 6.0 };
    const int64_t x_shape[2] = { 4, 1 };
    const int64_t y_shape[1] = { 4 };
    hala_array_t* X = NULL;
    hala_array_t* y = NULL;
    hala_array_t* y_no_intercept = NULL;
    hala_linear_reg_t* full_model = NULL;
    hala_linear_reg_t* mini_model_a = NULL;
    hala_linear_reg_t* mini_model_b = NULL;
    hala_linear_reg_t* no_intercept_model = NULL;
    hala_ml_autodiff_acceptance_sample_t acceptance_sample = {0};
    hala_ml_autodiff_acceptance_sample_t invalid_acceptance_sample = {0};
    hala_ml_autodiff_acceptance_evaluation_t built_evaluation = {0};
    hala_ml_autodiff_acceptance_evaluation_t invalid_evaluation = {0};
    hala_ml_autodiff_workspace_entry_t workspace = {0};
    const hala_ml_autodiff_acceptance_evaluation_t* current_evaluation = NULL;
    hala_ml_autodiff_linear_regression_fit_report_t full_report = {0};
    hala_ml_autodiff_linear_regression_fit_report_t mini_report_a = {0};
    hala_ml_autodiff_linear_regression_fit_report_t mini_report_b = {0};
    hala_ml_autodiff_linear_regression_fit_report_t no_intercept_report = {0};
    hala_train_config_t cfg = hala_train_config_default();
    double full_weight = 0.0;
    double mini_weight_a = 0.0;
    double mini_weight_b = 0.0;
    int exit_code = 0;

    hala_init();
    X = hala_array_from_data(x_data, 2, x_shape, HALA_F64);
    y = hala_array_from_data(y_data, 1, y_shape, HALA_F64);
    y_no_intercept = hala_array_from_data(y_no_intercept_data, 1, y_shape, HALA_F64);
    if (!X || !y || !y_no_intercept) {
        fprintf(stderr, "failed to allocate training arrays\n");
        exit_code = 1;
        goto cleanup;
    }

    cfg.learning_rate = 0.05;
    cfg.max_iterations = 4000;
    cfg.tolerance = 1.0e-12;
    cfg.reg_lambda = 0.0;
    cfg.batch_size = 0;

    full_model = hala_ml_autodiff_linear_reg_fit(X, y, &cfg, &full_report);
    if (!check_fit_result(full_model, &full_report, 1.0, "full_batch")) {
        exit_code = 2;
        goto cleanup;
    }

    cfg.batch_size = 3;
    cfg.random_seed = 123456789u;
    mini_model_a = hala_ml_autodiff_linear_reg_fit(X, y, &cfg, &mini_report_a);
    mini_model_b = hala_ml_autodiff_linear_reg_fit(X, y, &cfg, &mini_report_b);
    if (!check_fit_result(mini_model_a, &mini_report_a, 1.0, "mini_batch_a") ||
        !check_fit_result(mini_model_b, &mini_report_b, 1.0, "mini_batch_b")) {
        exit_code = 3;
        goto cleanup;
    }

    full_weight = hala_array_get_f64(full_model->weights, 0);
    mini_weight_a = hala_array_get_f64(mini_model_a->weights, 0);
    mini_weight_b = hala_array_get_f64(mini_model_b->weights, 0);
    if (fabs(mini_weight_a - mini_weight_b) > 1.0e-12 ||
        fabs(mini_model_a->bias - mini_model_b->bias) > 1.0e-12 ||
        fabs(mini_report_a.final_loss - mini_report_b.final_loss) > 1.0e-12) {
        fprintf(stderr, "mini-batch training is not deterministic for a fixed seed\n");
        exit_code = 4;
        goto cleanup;
    }
    if (fabs(full_weight - mini_weight_a) > 2.0e-2 ||
        fabs(full_model->bias - mini_model_a->bias) > 2.0e-2) {
        fprintf(stderr, "mini-batch fit drifted too far from the full-batch baseline\n");
        exit_code = 5;
        goto cleanup;
    }

    cfg.batch_size = 0;
    cfg.random_seed = 42u;
    cfg.fit_intercept = 0;
    no_intercept_model = hala_ml_autodiff_linear_reg_fit(X, y_no_intercept, &cfg, &no_intercept_report);
    if (!check_fit_result(no_intercept_model, &no_intercept_report, 0.0, "no_intercept")) {
        exit_code = 6;
        goto cleanup;
    }
    if (fabs(no_intercept_model->bias) > 1.0e-12) {
        fprintf(stderr, "no-intercept linear regression learned a non-zero bias: %f\n", no_intercept_model->bias);
        exit_code = 7;
        goto cleanup;
    }

    if (hala_ml_autodiff_acceptance_sample_build(
            "autodiff_teaching_sample",
            &acceptance_sample) != HALA_OK ||
        acceptance_sample.status != HALA_OK ||
        hala_ml_autodiff_acceptance_sample_validate(&acceptance_sample) != HALA_OK ||
        strcmp(acceptance_sample.sample_id, "autodiff_teaching_sample") != 0 ||
        !acceptance_sample.public_sample ||
        !acceptance_sample.derivative_consistency_report.passed) {
        fprintf(stderr, "failed to build the native autodiff acceptance sample contract\n");
        exit_code = 8;
        goto cleanup;
    }

    if (hala_ml_autodiff_acceptance_evaluation_build(
            &acceptance_sample,
            1,
            &built_evaluation) != HALA_OK ||
        !check_acceptance_evaluation(&built_evaluation, 1, "built_acceptance_evaluation")) {
        exit_code = 9;
        goto cleanup;
    }

    invalid_acceptance_sample = acceptance_sample;
    invalid_acceptance_sample.computation_graph_snapshot.status = HALA_ERR_STATE;
    if (hala_ml_autodiff_acceptance_sample_validate(&invalid_acceptance_sample) == HALA_OK ||
        hala_ml_autodiff_acceptance_evaluation_build(
            &invalid_acceptance_sample,
            1,
            &invalid_evaluation) == HALA_OK ||
        invalid_evaluation.passed ||
        invalid_evaluation.status == HALA_OK) {
        fprintf(stderr, "invalid frozen-object sample was accepted by native autodiff evaluation\n");
        exit_code = 10;
        goto cleanup;
    }

    current_evaluation = hala_ml_autodiff_acceptance_evaluation_get();
    if (!check_acceptance_evaluation(
            current_evaluation,
            4,
            "current_acceptance_evaluation")) {
        exit_code = 11;
        goto cleanup;
    }

    if (hala_ml_autodiff_workspace_entry_build(
            "autodiff_teaching_sample",
            &workspace) != HALA_OK ||
        !check_workspace_entry(
            &workspace,
            "autodiff_teaching_sample",
            1,
            "workspace_entry")) {
        exit_code = 12;
        goto cleanup;
    }

cleanup:
    hala_ml_autodiff_workspace_entry_destroy(&workspace);
    hala_ml_autodiff_acceptance_sample_destroy(&acceptance_sample);
    hala_ml_autodiff_linear_regression_fit_report_release(&no_intercept_report);
    hala_ml_autodiff_linear_regression_fit_report_release(&mini_report_b);
    hala_ml_autodiff_linear_regression_fit_report_release(&mini_report_a);
    hala_ml_autodiff_linear_regression_fit_report_release(&full_report);
    hala_linear_reg_destroy(no_intercept_model);
    hala_linear_reg_destroy(mini_model_b);
    hala_linear_reg_destroy(mini_model_a);
    hala_linear_reg_destroy(full_model);
    if (y_no_intercept) hala_array_decref(y_no_intercept);
    if (y) hala_array_decref(y);
    if (X) hala_array_decref(X);
    hala_shutdown();
    return exit_code;
}
