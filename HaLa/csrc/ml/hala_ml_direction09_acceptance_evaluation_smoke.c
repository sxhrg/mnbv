#include "../include/hala.h"
#include "hala_ml.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef HALA_REPO_ROOT
#define HALA_REPO_ROOT "."
#endif

#define HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET \
    HALA_REPO_ROOT "/rsrc/hala-ml/regression_reports/acceptance_evaluation.json"

static int approx_eq(double left, double right, double tolerance)
{
    return fabs(left - right) <= tolerance;
}

static int file_contains_text(const char* path, const char* needle)
{
    FILE* file = NULL;
    char* buffer = NULL;
    long length = 0;
    size_t read_count = 0;
    int ok = 0;

    if (!path || !needle) return 0;

    file = fopen(path, "rb");
    if (!file) return 0;
    if (fseek(file, 0, SEEK_END) != 0) goto cleanup;
    length = ftell(file);
    if (length < 0) goto cleanup;
    if (fseek(file, 0, SEEK_SET) != 0) goto cleanup;

    buffer = (char*)malloc((size_t)length + 1u);
    if (!buffer) goto cleanup;
    read_count = fread(buffer, 1u, (size_t)length, file);
    buffer[read_count] = '\0';
    ok = strstr(buffer, needle) != NULL;

cleanup:
    if (buffer) free(buffer);
    if (file) fclose(file);
    return ok;
}

static int acceptance_evaluations_equal(
    const hala_ml_autodiff_acceptance_evaluation_t* left,
    const hala_ml_autodiff_acceptance_evaluation_t* right)
{
    if (!left || !right) return 0;
    if (left->schema_version != right->schema_version ||
        strcmp(left->version_tag, right->version_tag) != 0 ||
        strcmp(left->asset_path, right->asset_path) != 0 ||
        !approx_eq(left->formal_object_coverage_ratio, right->formal_object_coverage_ratio, 1.0e-12) ||
        !approx_eq(left->required_workflow_coverage_ratio, right->required_workflow_coverage_ratio, 1.0e-12) ||
        !approx_eq(left->max_relative_error, right->max_relative_error, 1.0e-18) ||
        !approx_eq(left->max_absolute_error, right->max_absolute_error, 1.0e-18) ||
        !approx_eq(left->normalized_throughput_to_frozen_baseline,
                   right->normalized_throughput_to_frozen_baseline,
                   1.0e-12) ||
        left->evaluated_sample_count != right->evaluated_sample_count ||
        left->failing_gate_count != right->failing_gate_count ||
        left->diagnostic_count != right->diagnostic_count ||
        left->functional_completeness_passed != right->functional_completeness_passed ||
        left->numerical_stability_passed != right->numerical_stability_passed ||
        left->performance_ceiling_passed != right->performance_ceiling_passed ||
        left->passed != right->passed ||
        left->status != right->status) {
        return 0;
    }

    for (int32_t i = 0; i < left->failing_gate_count; i++) {
        if (strcmp(left->failing_gate_ids[i], right->failing_gate_ids[i]) != 0) {
            return 0;
        }
    }
    for (int32_t i = 0; i < left->diagnostic_count; i++) {
        if (strcmp(left->diagnostics[i], right->diagnostics[i]) != 0) {
            return 0;
        }
    }
    return 1;
}

int main(void)
{
    static const char* const expected_diagnostics[] = {
        "HALA_ML_AUTODIFF_EXPERIMENT_SAMPLE",
        "HALA_ML_AUTODIFF_INGRESS_SAMPLE",
        "HALA_ML_AUTODIFF_PUBLIC_SAMPLE",
        "HALA_ML_AUTODIFF_RESEARCH_SAMPLE",
        "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
        "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
        "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
        "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
        "HALA_ML_AUTODIFF_ACCEPTANCE_GATE_PASSED",
        "HALA_ML_AUTODIFF_ACCEPTANCE_SUITE_PASSED",
    };
    hala_ml_autodiff_acceptance_evaluation_t evaluation = {0};
    hala_ml_autodiff_hardware_promotion_evaluation_t hardware_evaluation = {0};
    hala_ml_autodiff_workspace_entry_t workspace_entry = {0};
    const hala_ml_autodiff_acceptance_evaluation_t* view = NULL;
    hala_status_t status = HALA_OK;
    int exit_code = 0;

    hala_init();

    status = hala_ml_autodiff_current_acceptance_evaluation_build(&evaluation);
    if (status != HALA_OK || evaluation.status != HALA_OK) {
        fprintf(stderr, "failed to build canonical acceptance evaluation: %d / %d\n",
                (int)status, (int)evaluation.status);
        exit_code = 1;
        goto cleanup;
    }

    view = hala_ml_autodiff_acceptance_evaluation_get();
    if (!view || view->status != HALA_OK) {
        fprintf(stderr, "getter did not expose a valid canonical acceptance evaluation\n");
        exit_code = 2;
        goto cleanup;
    }

    if (!acceptance_evaluations_equal(&evaluation, view)) {
        fprintf(stderr, "acceptance evaluation getter/build parity drifted\n");
        exit_code = 3;
        goto cleanup;
    }

    if (evaluation.schema_version != HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION ||
        strcmp(evaluation.version_tag, "hala.ml.autodiff.foundation.v1") != 0 ||
        strcmp(evaluation.asset_path, "regression_reports/acceptance_evaluation.json") != 0 ||
        !approx_eq(evaluation.formal_object_coverage_ratio, 1.0, 1.0e-12) ||
        !approx_eq(evaluation.required_workflow_coverage_ratio, 1.0, 1.0e-12) ||
        !approx_eq(evaluation.max_relative_error, 3.92785907131e-10, 1.0e-18) ||
        !approx_eq(evaluation.max_absolute_error, 8.73612293617e-12, 1.0e-18) ||
        !approx_eq(evaluation.normalized_throughput_to_frozen_baseline, 1.0, 1.0e-12) ||
        evaluation.evaluated_sample_count != 4 ||
        evaluation.failing_gate_count != 0 ||
        evaluation.diagnostic_count != 10 ||
        !evaluation.functional_completeness_passed ||
        !evaluation.numerical_stability_passed ||
        !evaluation.performance_ceiling_passed ||
        !evaluation.passed) {
        fprintf(stderr,
                "canonical acceptance metrics drifted from Direction 09 freeze:"
                " schema=%d version=%s asset=%s formal=%.12f workflow=%.12f"
                " max_rel=%.17g max_abs=%.17g throughput=%.12f"
                " samples=%d failing=%d diagnostics=%d gates=%d/%d/%d passed=%d status=%d\n",
                evaluation.schema_version,
                evaluation.version_tag,
                evaluation.asset_path,
                evaluation.formal_object_coverage_ratio,
                evaluation.required_workflow_coverage_ratio,
                evaluation.max_relative_error,
                evaluation.max_absolute_error,
                evaluation.normalized_throughput_to_frozen_baseline,
                evaluation.evaluated_sample_count,
                evaluation.failing_gate_count,
                evaluation.diagnostic_count,
                evaluation.functional_completeness_passed,
                evaluation.numerical_stability_passed,
                evaluation.performance_ceiling_passed,
                evaluation.passed,
                (int)evaluation.status);
        exit_code = 4;
        goto cleanup;
    }

    for (int32_t i = 0; i < evaluation.diagnostic_count; i++) {
        if (strcmp(evaluation.diagnostics[i], expected_diagnostics[i]) != 0) {
            fprintf(stderr, "acceptance diagnostics drift detected at index %d\n", (int)i);
            exit_code = 5;
            goto cleanup;
        }
    }

    if (!file_contains_text(
            HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET,
            "\"version_tag\": \"hala.ml.autodiff.foundation.v1\"") ||
        !file_contains_text(
            HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET,
            "\"asset_path\": \"regression_reports/acceptance_evaluation.json\"") ||
        !file_contains_text(
            HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET,
            "\"evaluated_sample_count\": 4") ||
        !file_contains_text(
            HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET,
            "\"functional_completeness_passed\": true") ||
        !file_contains_text(
            HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET,
            "\"numerical_stability_passed\": true") ||
        !file_contains_text(
            HALA_DIRECTION09_ACCEPTANCE_EVALUATION_ASSET,
            "\"performance_ceiling_passed\": true")) {
        fprintf(stderr, "acceptance evaluation asset metadata drifted from the native contract\n");
        exit_code = 6;
        goto cleanup;
    }

    status = hala_ml_autodiff_hardware_promotion_evaluation_build(&hardware_evaluation);
    if (status != HALA_OK || hardware_evaluation.status != HALA_OK) {
        fprintf(stderr, "failed to build hardware promotion evaluation: %d / %d\n",
                (int)status, (int)hardware_evaluation.status);
        exit_code = 7;
        goto cleanup;
    }

    if (!acceptance_evaluations_equal(&evaluation, &hardware_evaluation.acceptance_evaluation)) {
        fprintf(stderr, "hardware promotion embedded acceptance evaluation drifted\n");
        exit_code = 8;
        goto cleanup;
    }

    status = hala_ml_autodiff_workspace_entry_build(NULL, &workspace_entry);
    if (status != HALA_OK || workspace_entry.status != HALA_OK) {
        fprintf(stderr, "failed to build workspace entry: %d / %d\n",
                (int)status, (int)workspace_entry.status);
        exit_code = 9;
        goto cleanup;
    }

    if (!acceptance_evaluations_equal(&evaluation, &workspace_entry.acceptance_evaluation)) {
        fprintf(stderr, "workspace entry embedded acceptance evaluation drifted\n");
        exit_code = 10;
        goto cleanup;
    }

cleanup:
    hala_ml_autodiff_workspace_entry_destroy(&workspace_entry);
    hala_shutdown();
    return exit_code;
}
