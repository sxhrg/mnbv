#include "../include/hala.h"
#include "hala_ml.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    const hala_ml_autodiff_capability_contract_t* capability = NULL;
    const hala_ml_autodiff_shared_foundation_reuse_point_t* reuse_point = NULL;
    const hala_ml_autodiff_relationship_contract_t* relationship = NULL;
    const hala_ml_autodiff_role_contract_t* role = NULL;
    const hala_ml_autodiff_hardware_lane_promotion_t* lane = NULL;
    int exit_code = 0;

    hala_init();

    capability = hala_ml_autodiff_capability_contract_find(
        "workspace_entry");
    reuse_point = hala_ml_autodiff_shared_foundation_reuse_point_find(
        "formal_benchmark_baseline_writeback");
    relationship = hala_ml_autodiff_relationship_contract_find(
        "whole_machine_task_scheduler_binding");
    role = hala_ml_autodiff_role_contract_find("ml_application_researcher");
    lane = hala_ml_autodiff_hardware_lane_promotion_find(
        "cuda_training_and_inference_batch_path");

    if (!reuse_point ||
        strcmp(
            reuse_point->writeback_target,
            "doc02://formal_engineering_assets/tensor_autodiff_benchmark_baselines") != 0) {
        fprintf(stderr, "shared foundation reuse-point native find drifted\n");
        exit_code = 1;
        goto cleanup;
    }

    if (!capability ||
        strcmp(capability->capability_id, "workspace_entry") != 0 ||
        strcmp(
            capability->promotion_rule,
            "workspace_entry_binds_frozen_packet_acceptance_and_routing") != 0) {
        fprintf(stderr, "capability-contract native find drifted\n");
        exit_code = 2;
        goto cleanup;
    }

    if (!relationship ||
        strcmp(relationship->counterpart, "unified_task_scheduler") != 0 ||
        strcmp(relationship->relation_kind, "whole_machine_integration") != 0) {
        fprintf(stderr, "relationship-contract native find drifted\n");
        exit_code = 3;
        goto cleanup;
    }

    if (!role ||
        strcmp(role->display_name, "Machine Learning Application Researcher") != 0 ||
        strcmp(
            role->abstraction_boundary,
            "Works through formal packs templates and workspace routing while low-level execution caches remain encapsulated.") != 0) {
        fprintf(stderr, "role-contract native find drifted\n");
        exit_code = 4;
        goto cleanup;
    }

    if (!lane ||
        lane->target_stage != HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE ||
        strcmp(
            lane->user_visible_metric,
            "training_or_inference_batch_latency_and_throughput_gain") != 0) {
        fprintf(stderr, "hardware-lane native find drifted\n");
        exit_code = 5;
        goto cleanup;
    }

    if (hala_ml_autodiff_capability_contract_find("missing_capability") != NULL ||
        hala_ml_autodiff_shared_foundation_reuse_point_find("missing_reuse_point") != NULL ||
        hala_ml_autodiff_relationship_contract_find("missing_relationship") != NULL ||
        hala_ml_autodiff_role_contract_find("missing_role") != NULL ||
        hala_ml_autodiff_hardware_lane_promotion_find("missing_lane") != NULL) {
        fprintf(stderr, "native find helpers should return NULL for unknown ids\n");
        exit_code = 6;
        goto cleanup;
    }

cleanup:
    hala_shutdown();
    return exit_code;
}
