#include "../include/hala.h"
#include "hala_ml.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef HALA_REPO_ROOT
#define HALA_REPO_ROOT "."
#endif

#define HALA_DIRECTION09_HARDWARE_PROMOTION_ASSET \
    HALA_REPO_ROOT "/rsrc/hala-ml/performance_profiles/hardware_promotion_evaluation.json"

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

int main(void)
{
    static const char* const expected_lanes[] = {
        "avx2_feature_processing_and_tree_batch_path",
        "avx512_tensor_operator_and_small_batch_training_path",
        "cuda_training_and_inference_batch_path",
    };
    hala_ml_autodiff_hardware_promotion_evaluation_t evaluation = {0};
    hala_ml_autodiff_acceptance_evaluation_t current_acceptance = {0};
    const hala_ml_autodiff_hardware_promotion_evaluation_t* view = NULL;
    hala_status_t status = HALA_OK;
    int exit_code = 0;

    hala_init();

    status = hala_ml_autodiff_hardware_promotion_evaluation_build(&evaluation);
    if (status != HALA_OK || evaluation.status != HALA_OK) {
        fprintf(stderr, "failed to build hardware promotion evaluation: %d / %d\n",
                (int)status, (int)evaluation.status);
        exit_code = 1;
        goto cleanup;
    }

    view = hala_ml_autodiff_hardware_promotion_evaluation_get();
    if (!view || view->status != HALA_OK) {
        fprintf(stderr, "getter did not expose a valid hardware promotion evaluation\n");
        exit_code = 2;
        goto cleanup;
    }

    if (strcmp(evaluation.packet, "P1-ML-AUTODIFF-FOUNDATION-001") != 0 ||
        evaluation.stage != HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN ||
        strcmp(evaluation.version_tag, "hala.ml.autodiff.foundation.v1") != 0 ||
        strcmp(evaluation.asset_path, "performance_profiles/hardware_promotion_evaluation.json") != 0) {
        fprintf(stderr, "packet, stage, version tag, or asset path drifted from the frozen contract\n");
        exit_code = 3;
        goto cleanup;
    }

    if (strcmp(view->packet, evaluation.packet) != 0 ||
        strcmp(view->version_tag, evaluation.version_tag) != 0 ||
        strcmp(view->asset_path, evaluation.asset_path) != 0) {
        fprintf(stderr, "getter/build hardware promotion contract mismatch\n");
        exit_code = 4;
        goto cleanup;
    }

    if (strcmp(evaluation.promotion_rule,
               "promote_only_when_user_visible_training_or_inference_experience_improves") != 0) {
        fprintf(stderr, "hardware promotion rule drifted from the native contract\n");
        exit_code = 5;
        goto cleanup;
    }

    if (evaluation.hardware_evaluation_lane_count != 3 ||
        evaluation.lane_promotion_count != 3) {
        fprintf(stderr, "unexpected hardware lane or promotion counts: %d / %d\n",
                evaluation.hardware_evaluation_lane_count,
                evaluation.lane_promotion_count);
        exit_code = 6;
        goto cleanup;
    }

    for (int32_t i = 0; i < evaluation.hardware_evaluation_lane_count; i++) {
        const hala_ml_autodiff_hardware_lane_promotion_t* promotion = &evaluation.lane_promotions[i];

        if (strcmp(evaluation.hardware_evaluation_lanes[i], expected_lanes[i]) != 0 ||
            strcmp(promotion->lane_id, expected_lanes[i]) != 0 ||
            promotion->current_stage != HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN ||
            promotion->target_stage != HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE ||
            strcmp(promotion->default_status, "validation_only") != 0) {
            fprintf(stderr, "hardware lane promotion drift detected at index %d\n", (int)i);
            exit_code = 7;
            goto cleanup;
        }
    }

    if (!evaluation.external_bridge_plan ||
        evaluation.external_bridge_plan->replacement_stage != HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY) {
        fprintf(stderr, "external bridge replacement stage drifted\n");
        exit_code = 8;
        goto cleanup;
    }

    status = hala_ml_autodiff_current_acceptance_evaluation_build(&current_acceptance);
    if (status != HALA_OK || current_acceptance.status != HALA_OK) {
        fprintf(stderr, "failed to build current acceptance evaluation: %d / %d\n",
                (int)status, (int)current_acceptance.status);
        exit_code = 9;
        goto cleanup;
    }

    if (evaluation.acceptance_evaluation.passed != current_acceptance.passed ||
        evaluation.acceptance_evaluation.evaluated_sample_count != current_acceptance.evaluated_sample_count ||
        strcmp(evaluation.acceptance_evaluation.version_tag, current_acceptance.version_tag) != 0 ||
        strcmp(evaluation.acceptance_evaluation.asset_path, current_acceptance.asset_path) != 0 ||
        !approx_eq(evaluation.acceptance_evaluation.formal_object_coverage_ratio,
                   current_acceptance.formal_object_coverage_ratio,
                   1.0e-12) ||
        !approx_eq(evaluation.acceptance_evaluation.required_workflow_coverage_ratio,
                   current_acceptance.required_workflow_coverage_ratio,
                   1.0e-12) ||
        !approx_eq(evaluation.acceptance_evaluation.max_relative_error,
                   current_acceptance.max_relative_error,
                   1.0e-18) ||
        !approx_eq(evaluation.acceptance_evaluation.max_absolute_error,
                   current_acceptance.max_absolute_error,
                   1.0e-18)) {
        fprintf(stderr, "hardware promotion evaluation is not linked to the current acceptance evaluation\n");
        exit_code = 10;
        goto cleanup;
    }

    if (!file_contains_text(
            HALA_DIRECTION09_HARDWARE_PROMOTION_ASSET,
            "\"asset_path\": \"performance_profiles/hardware_promotion_evaluation.json\"") ||
        !file_contains_text(
            HALA_DIRECTION09_HARDWARE_PROMOTION_ASSET,
            "\"packet\": \"P1-ML-AUTODIFF-FOUNDATION-001\"") ||
        !file_contains_text(
            HALA_DIRECTION09_HARDWARE_PROMOTION_ASSET,
            "\"version_tag\": \"hala.ml.autodiff.foundation.v1\"")) {
        fprintf(stderr, "hardware promotion asset path, packet, or version tag is out of sync with the frozen JSON asset\n");
        exit_code = 11;
        goto cleanup;
    }

cleanup:
    hala_shutdown();
    return exit_code;
}
