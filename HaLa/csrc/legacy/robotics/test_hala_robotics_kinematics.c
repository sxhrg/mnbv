#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_robotics.h"
#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <stdint.h>
#include <math.h>
#include <string.h>

TEST(manifest_default) {
    hala_robotics_kinematics_stage_manifest_t manifest;
    const hala_robotics_kinematics_foundation_packet_t* packet = hala_robotics_kinematics_foundation_packet();
    const hala_robotics_kinematics_acceptance_contract_t* coverage_gate = NULL;
    const hala_robotics_kinematics_template_asset_t* bridge_template = NULL;
    const hala_robotics_kinematics_stage_deliverable_t* diagnostics_deliverable = NULL;
    const hala_robotics_kinematics_external_bridge_t* ros2_bridge = NULL;
    const hala_robotics_kinematics_promotion_rule_t* inverse_rule = NULL;
    const hala_robotics_kinematics_shared_foundation_reuse_point_t* reuse_point = NULL;
    const hala_robotics_kinematics_workspace_entry_route_t* workspace_route = NULL;
    const hala_robotics_kinematics_public_sample_contract_t* public_sample_contract = NULL;
    const hala_robotics_kinematics_formal_object_t* pose_object = NULL;
    const hala_robotics_kinematics_formal_asset_pack_t* cache_pack = NULL;
    const hala_robotics_kinematics_workflow_contract_t* planning_workflow = NULL;
    const hala_robotics_kinematics_acceptance_contract_t* runtime_gate = NULL;
    const hala_robotics_kinematics_acceptance_case_t* sensor_case = NULL;
    const hala_robotics_kinematics_template_asset_t* teaching_template = NULL;
    const hala_robotics_kinematics_stage_deliverable_t* workspace_deliverable = NULL;
    const hala_robotics_kinematics_external_bridge_t* isaac_bridge = NULL;
    const hala_robotics_kinematics_promotion_rule_t* cuda_rule = NULL;
    const hala_robotics_kinematics_shared_foundation_reuse_point_t* tensor_reuse = NULL;
    const hala_robotics_kinematics_workspace_entry_route_t* desktop_route = NULL;
    const hala_robotics_kinematics_public_sample_contract_t* dynamics_contract = NULL;
    const hala_robotics_kinematics_alignment_entry_t* shared_alignment = NULL;
    const hala_robotics_kinematics_alignment_entry_t* reference_alignment = NULL;
    const hala_robotics_kinematics_external_bridge_policy_t* bridge_policy = NULL;
    const hala_robotics_kinematics_public_sample_inventory_t* teaching_inventory = NULL;
    const hala_robotics_kinematics_public_sample_inventory_t* dynamics_inventory = NULL;
    const hala_robotics_kinematics_template_asset_t* dynamics_template = NULL;
    const hala_robotics_kinematics_asset_document_t* planning_template_doc = NULL;
    const char* canonical_dynamics_template_path =
        "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json";
    const char* legacy_dynamics_template_path =
        "rsrc/hala-robotics/templates/robotics_kinematics_planning_control_template.json";
    size_t asset_index = 0u;
    bool legacy_path_present = false;

    hala_robotics_kinematics_manifest_default(&manifest);
    ASSERT_EQ((int)manifest.stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ((int)manifest.object_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC);
    ASSERT_TRUE(!manifest.external_bridge_required);
    ASSERT_TRUE(strcmp(manifest.reference_workflow, "ros2_workflow_reference") == 0);
    ASSERT_TRUE(strcmp(manifest.bridge_scope, "workflow_references_and_thresholds_only") == 0);
    ASSERT_NOT_NULL(packet);
    ASSERT_TRUE(strcmp(packet->packet_id, HALA_ROBOTICS_KINEMATICS_PACKET_ID) == 0);
    ASSERT_TRUE(strcmp(packet->version_semantics, HALA_ROBOTICS_KINEMATICS_VERSION_SEMANTICS) == 0);
    ASSERT_EQ((int)packet->stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(packet->frozen_object_count == 4u);
    ASSERT_TRUE(packet->public_capability_count == 14u);
    ASSERT_TRUE(packet->internal_validation_capability_count == 7u);
    ASSERT_TRUE(packet->formal_object_count == 4u);
    ASSERT_TRUE(packet->formal_asset_pack_count == 3u);
    ASSERT_TRUE(packet->workflow_count == 3u);
    ASSERT_TRUE(packet->acceptance_gate_count == 5u);
    ASSERT_EQ((int)packet->stage_manifest.stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ((int)packet->stage_manifest.inverse_kinematics_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL);
    ASSERT_TRUE(strcmp(packet->stage_manifest.reference_workflow, "ros2_workflow_reference") == 0);
    ASSERT_TRUE(hala_robotics_kinematics_acceptance_case_count() == 3u);
    ASSERT_TRUE(packet->acceptance_case_count == 3u);
    ASSERT_TRUE(packet->template_asset_count == 5u);
    ASSERT_TRUE(packet->stage_deliverable_count == 7u);
    ASSERT_TRUE(packet->external_bridge_count == 3u);
    ASSERT_TRUE(packet->promotion_rule_count == 4u);
    ASSERT_TRUE(packet->capability_contract_count == 25u);
    ASSERT_TRUE(packet->shared_foundation_reuse_point_count == 4u);
    ASSERT_TRUE(packet->public_sample_contract_count == 3u);
    ASSERT_TRUE(packet->public_sample_inventory_count == 3u);
    ASSERT_TRUE(packet->workspace_entry_route_count == 3u);
    ASSERT_TRUE(hala_robotics_kinematics_public_sample_contract_count() == 3u);
    ASSERT_TRUE(hala_robotics_kinematics_public_sample_inventory_count() == 3u);
    ASSERT_TRUE(hala_robotics_kinematics_shared_foundation_alignment_count() == 5u);
    ASSERT_TRUE(hala_robotics_kinematics_reference_alignment_count() == 3u);
    ASSERT_TRUE(packet->shared_foundation_alignment_count == 5u);
    ASSERT_TRUE(packet->reference_alignment_count == 3u);
    ASSERT_TRUE(packet->runtime_alignment_count == 5u);
    ASSERT_TRUE(packet->integration_target_count == 3u);
    ASSERT_TRUE(packet->reference_profile_count == 3u);
    ASSERT_TRUE(packet->foundation_backflow_target_count == 4u);
    ASSERT_TRUE(packet->asset_path_count == 11u);
    ASSERT_TRUE(packet->hardware_evaluation_lane_count == 4u);
    ASSERT_TRUE(strcmp(packet->shared_foundation_alignment[1].value, "runtime.diagnostic_tags") == 0);
    ASSERT_TRUE(strcmp(packet->reference_alignment[0].value, "ROS 2 workflow") == 0);
    ASSERT_TRUE(strcmp(packet->external_bridge_policy.matlab_scope, "capability_threshold_only") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_frozen_object_at(0), "kinematics_object") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_public_capability_at(0), "formal_kinematics_object") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_public_capability_at(12u), "kinematics_workspace_handoffs") == 0);
    ASSERT_TRUE(strcmp(
        hala_robotics_kinematics_internal_validation_capability_at(
            hala_robotics_kinematics_internal_validation_capability_count() - 1u),
        "external_bridge_exit_plan") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_runtime_alignment_at(0), "runtime.error_model") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_integration_target_at(0), "desktop_workspace") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_reference_profile_at(1), "matlab_robotics_system_toolbox_capability_threshold") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_asset_path_at(0), "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_asset_path_at(7), canonical_dynamics_template_path) == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_hardware_evaluation_lane_at(1), "avx2_batch_forward_kinematics") == 0);
    ASSERT_TRUE(strcmp(
        hala_robotics_kinematics_condition_metric_id(),
        HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID) == 0);
    coverage_gate = hala_robotics_kinematics_acceptance_gate_at(0);
    ASSERT_NOT_NULL(coverage_gate);
    ASSERT_TRUE(strcmp(coverage_gate->gate_id, "formal_object_coverage") == 0);
    ASSERT_TRUE(coverage_gate->evidence_asset_count == 4u);
    bridge_template = hala_robotics_kinematics_template_asset_at(4);
    ASSERT_NOT_NULL(bridge_template);
    ASSERT_TRUE(strcmp(bridge_template->template_id, "robotics_kinematics_external_reference_exit") == 0);
    diagnostics_deliverable = hala_robotics_kinematics_stage_deliverable_at(2);
    ASSERT_NOT_NULL(diagnostics_deliverable);
    ASSERT_TRUE(strcmp(diagnostics_deliverable->asset_path, "runtime.error_model") == 0);
    ros2_bridge = hala_robotics_kinematics_external_bridge_at(0);
    ASSERT_NOT_NULL(ros2_bridge);
    ASSERT_TRUE(strcmp(ros2_bridge->bridge_id, "ros2_workflow_reference_bridge") == 0);
    inverse_rule = hala_robotics_kinematics_promotion_rule_at(0);
    ASSERT_NOT_NULL(inverse_rule);
    ASSERT_TRUE(strcmp(inverse_rule->capability_id, "inverse_kinematics") == 0);
    ASSERT_EQ((int)inverse_rule->target_stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH);
    reuse_point = hala_robotics_kinematics_shared_foundation_reuse_point_at(0);
    ASSERT_NOT_NULL(reuse_point);
    ASSERT_TRUE(strcmp(reuse_point->reuse_id, "kinematics_runtime_diagnostic_reuse") == 0);
    ASSERT_TRUE(strcmp(reuse_point->writeback_target, "doc02.runtime.error_model") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_workspace_entry_id(), "workspace_entry.robotics_kinematics_foundation") == 0);
    workspace_route = hala_robotics_kinematics_workspace_entry_route_at(1);
    ASSERT_NOT_NULL(workspace_route);
    ASSERT_TRUE(strcmp(workspace_route->target, "task_scheduler") == 0);
    ASSERT_TRUE(workspace_route->package_kind_count == 3u);
    ASSERT_TRUE(strcmp(workspace_route->required_objects[3], "explain_report") == 0);
    public_sample_contract = hala_robotics_kinematics_public_sample_contract_at(2);
    ASSERT_NOT_NULL(public_sample_contract);
    ASSERT_TRUE(strcmp(public_sample_contract->sample_id, "robotics_kinematics_sensor_case_v1") == 0);
    ASSERT_TRUE(strcmp(public_sample_contract->cache_package_path, "robotics/planning-cache/sensor_mount_rp") == 0);
    ASSERT_TRUE(public_sample_contract->integration_target_count == 3u);
    teaching_inventory = hala_robotics_kinematics_public_sample_inventory_at(0);
    ASSERT_NOT_NULL(teaching_inventory);
    ASSERT_TRUE(strcmp(teaching_inventory->sample_name, "teaching_planar_2r") == 0);
    ASSERT_TRUE(teaching_inventory->ready_for_freeze);
    ASSERT_TRUE(strcmp(teaching_inventory->bridge_scope, "workflow_references_and_thresholds_only") == 0);
    ASSERT_TRUE(strcmp(teaching_inventory->result_package_path, "robotics/task-results/teaching_planar_2r") == 0);
    dynamics_inventory = hala_robotics_kinematics_public_sample_inventory_find("robotics_kinematics_dynamics_case_v1");
    ASSERT_NOT_NULL(dynamics_inventory);
    ASSERT_TRUE(dynamics_inventory->entry_target_count == 3u);
    ASSERT_TRUE(strcmp(dynamics_inventory->scenario_package_path, "robotics/regression-samples/dynamics_replay_3r") == 0);
    shared_alignment = hala_robotics_kinematics_shared_foundation_alignment_at(0);
    ASSERT_NOT_NULL(shared_alignment);
    ASSERT_TRUE(strcmp(shared_alignment->key, "error_model") == 0);
    ASSERT_TRUE(strcmp(shared_alignment->value, "runtime.error_model") == 0);
    reference_alignment = hala_robotics_kinematics_reference_alignment_at(2);
    ASSERT_NOT_NULL(reference_alignment);
    ASSERT_TRUE(strcmp(reference_alignment->key, "result_interpretation") == 0);
    ASSERT_TRUE(strcmp(reference_alignment->value, "Isaac Sim") == 0);
    bridge_policy = hala_robotics_kinematics_external_bridge_policy();
    ASSERT_NOT_NULL(bridge_policy);
    ASSERT_TRUE(strcmp(bridge_policy->ros2_scope, "workflow_reference_only") == 0);
    ASSERT_TRUE(strstr(bridge_policy->replacement_plan, "self-owned implementations") != NULL);
    pose_object = hala_robotics_kinematics_formal_object_find("pose_record");
    ASSERT_NOT_NULL(pose_object);
    ASSERT_TRUE(strcmp(pose_object->asset_path, "planning_and_perception_cache_package/pose_record") == 0);
    cache_pack = hala_robotics_kinematics_formal_asset_pack_find("planning_and_perception_cache_package");
    ASSERT_NOT_NULL(cache_pack);
    ASSERT_TRUE(cache_pack->contained_asset_count == 3u);
    planning_workflow = hala_robotics_kinematics_workflow_contract_find("planning_strategy_and_control_configuration");
    ASSERT_NOT_NULL(planning_workflow);
    ASSERT_TRUE(planning_workflow->output_count == 3u);
    runtime_gate = hala_robotics_kinematics_acceptance_gate_find("runtime_budget");
    ASSERT_NOT_NULL(runtime_gate);
    ASSERT_TRUE(runtime_gate->threshold == 5000.0);
    sensor_case = hala_robotics_kinematics_acceptance_case_find("sensor_mount_rp");
    ASSERT_NOT_NULL(sensor_case);
    ASSERT_TRUE(sensor_case->sample_kind == HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LOADING);
    teaching_template = hala_robotics_kinematics_template_asset_find("robotics_kinematics_teaching");
    ASSERT_NOT_NULL(teaching_template);
    ASSERT_TRUE(strcmp(teaching_template->reference_profile, "ros2_workflow_reference") == 0);
    dynamics_template = hala_robotics_kinematics_template_asset_find("robotics_kinematics_dynamics_replay");
    ASSERT_NOT_NULL(dynamics_template);
    ASSERT_TRUE(strcmp(dynamics_template->asset_path, canonical_dynamics_template_path) == 0);
    workspace_deliverable = hala_robotics_kinematics_stage_deliverable_find("foundation_workspace_entry");
    ASSERT_NOT_NULL(workspace_deliverable);
    ASSERT_TRUE(strcmp(workspace_deliverable->category, "integration") == 0);
    isaac_bridge = hala_robotics_kinematics_external_bridge_find("isaac_sim_result_interpretation_bridge");
    ASSERT_NOT_NULL(isaac_bridge);
    ASSERT_TRUE(strstr(isaac_bridge->scope, "sensor-loading interpretation standards") != NULL);
    cuda_rule = hala_robotics_kinematics_promotion_rule_find("cuda_perception_trajectory_batch");
    ASSERT_NOT_NULL(cuda_rule);
    ASSERT_EQ((int)cuda_rule->target_stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE);
    tensor_reuse = hala_robotics_kinematics_shared_foundation_reuse_point_find("kinematics_tensor_container_reuse");
    ASSERT_NOT_NULL(tensor_reuse);
    ASSERT_TRUE(strcmp(tensor_reuse->foundation_asset, "array.tensor_sparse_container") == 0);
    desktop_route = hala_robotics_kinematics_workspace_entry_route_find("robotics.kinematics.desktop_workspace_entry");
    ASSERT_NOT_NULL(desktop_route);
    ASSERT_TRUE(strcmp(desktop_route->target, "desktop_workspace") == 0);
    dynamics_contract = hala_robotics_kinematics_public_sample_contract_find("robotics_kinematics_dynamics_case_v1");
    ASSERT_NOT_NULL(dynamics_contract);
    ASSERT_TRUE(strcmp(dynamics_contract->scenario_package_path, "robotics/regression-samples/dynamics_replay_3r") == 0);
    planning_template_doc = hala_robotics_kinematics_asset_document_find("template_planning_control");
    ASSERT_NOT_NULL(planning_template_doc);
    ASSERT_TRUE(strcmp(planning_template_doc->asset_path, canonical_dynamics_template_path) == 0);
    for (asset_index = 0u; asset_index < packet->asset_path_count; ++asset_index) {
        if (strcmp(packet->asset_paths[asset_index], legacy_dynamics_template_path) == 0) {
            legacy_path_present = true;
            break;
        }
    }
    ASSERT_FALSE(legacy_path_present);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_foundation_backflow_target_at(2), "doc02.array.tensor_sparse_container") == 0);
    ASSERT_TRUE(hala_robotics_kinematics_foundation_freeze_ready());
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_joint_column_name(HALA_ROBOTICS_KINEMATICS_JOINT_COL_D), "d") == 0);
    ASSERT_TRUE(strcmp(
        hala_robotics_kinematics_joint_column_unit(
            HALA_ROBOTICS_KINEMATICS_JOINT_COL_NOMINAL_VELOCITY,
            HALA_ROBOTICS_KINEMATICS_JOINT_PRISMATIC),
        "m/s") == 0);
    PASS();
}

TEST(capability_contract_boundaries) {
    const hala_robotics_kinematics_foundation_packet_t* packet =
        hala_robotics_kinematics_foundation_packet();
    const hala_robotics_kinematics_capability_contract_t* public_contract =
        hala_robotics_kinematics_capability_contract_find("formal_kinematics_object");
    const hala_robotics_kinematics_capability_contract_t* handoff_contract =
        hala_robotics_kinematics_capability_contract_find("kinematics_workspace_handoffs");
    const hala_robotics_kinematics_capability_contract_t* bridge_contract =
        hala_robotics_kinematics_capability_contract_find("external_bridge_exit_plan");
    const hala_robotics_kinematics_capability_contract_t* inverse_contract =
        hala_robotics_kinematics_capability_contract_find("inverse_kinematics");
    const hala_robotics_kinematics_capability_contract_t* cuda_contract =
        hala_robotics_kinematics_capability_contract_find("cuda_perception_trajectory_batch");

    ASSERT_NOT_NULL(packet);
    ASSERT_TRUE(packet->capability_contract_count == hala_robotics_kinematics_capability_contract_count());
    ASSERT_TRUE(
        packet->capability_contract_count ==
        packet->public_capability_count +
            packet->internal_validation_capability_count +
            packet->promotion_rule_count);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_capability_contract_at(14u)->capability_id,
                       "ros2_workflow_reference") == 0);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_capability_contract_at(21u)->capability_id,
                       "inverse_kinematics") == 0);
    ASSERT_TRUE(hala_robotics_kinematics_capability_contract_at(packet->capability_contract_count) == NULL);
    ASSERT_TRUE(hala_robotics_kinematics_capability_contract_find("missing_capability") == NULL);

    ASSERT_NOT_NULL(public_contract);
    ASSERT_TRUE(strcmp(public_contract->capability_id, hala_robotics_kinematics_public_capability_at(0)) == 0);
    ASSERT_EQ((int)public_contract->commitment_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC);
    ASSERT_EQ((int)public_contract->current_stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(public_contract->public_contract);
    ASSERT_FALSE(public_contract->internal_only);
    ASSERT_FALSE(public_contract->validation_only);
    ASSERT_FALSE(public_contract->has_promotion_target);
    ASSERT_FALSE(public_contract->has_promotion_target_commitment);
    ASSERT_TRUE(strcmp(public_contract->promotion_condition, "") == 0);

    ASSERT_NOT_NULL(handoff_contract);
    ASSERT_EQ((int)handoff_contract->commitment_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC);
    ASSERT_TRUE(handoff_contract->public_contract);

    ASSERT_NOT_NULL(bridge_contract);
    ASSERT_TRUE(strcmp(bridge_contract->capability_id,
                       hala_robotics_kinematics_internal_validation_capability_at(
                           hala_robotics_kinematics_internal_validation_capability_count() - 1u)) == 0);
    ASSERT_EQ((int)bridge_contract->commitment_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION);
    ASSERT_FALSE(bridge_contract->public_contract);
    ASSERT_FALSE(bridge_contract->internal_only);
    ASSERT_TRUE(bridge_contract->validation_only);
    ASSERT_FALSE(bridge_contract->has_promotion_target);

    ASSERT_NOT_NULL(inverse_contract);
    ASSERT_EQ((int)inverse_contract->commitment_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_INTERNAL);
    ASSERT_TRUE(inverse_contract->internal_only);
    ASSERT_FALSE(inverse_contract->validation_only);
    ASSERT_TRUE(inverse_contract->has_promotion_target);
    ASSERT_TRUE(inverse_contract->has_promotion_target_commitment);
    ASSERT_EQ((int)inverse_contract->promotion_target_stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH);
    ASSERT_EQ((int)inverse_contract->promotion_target_commitment, (int)HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC);
    ASSERT_TRUE(strstr(inverse_contract->promotion_condition, "long-term regression") != NULL);

    ASSERT_NOT_NULL(cuda_contract);
    ASSERT_EQ((int)cuda_contract->commitment_level, (int)HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION);
    ASSERT_TRUE(cuda_contract->validation_only);
    ASSERT_TRUE(cuda_contract->has_promotion_target);
    ASSERT_EQ((int)cuda_contract->promotion_target_stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE);
    ASSERT_TRUE(strstr(cuda_contract->promotion_condition, "formal user flows") != NULL);
    PASS();
}

TEST(sample_teaching_acceptance) {
    hala_obj_pool_config_t object_cfg = hala_robotics_kinematics_object_pool_config();
    hala_obj_pool_config_t table_cfg = hala_robotics_kinematics_joint_table_pool_config();
    hala_page_pool_config_t page_cfg = hala_robotics_kinematics_cache_page_pool_config();
    hala_obj_pool_t* object_pool = hala_obj_pool_create(&object_cfg);
    hala_obj_pool_t* table_pool = hala_obj_pool_create(&table_cfg);
    hala_page_pool_t* page_pool = hala_page_pool_create(&page_cfg);
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_acceptance_gate_t gate;
    hala_robotics_kinematics_acceptance_summary_t summary;
    hala_robotics_kinematics_explain_report_t report;
    double condition_estimate = 0.0;
    char buffer[512];

    ASSERT_NOT_NULL(object_pool);
    ASSERT_NOT_NULL(table_pool);
    ASSERT_NOT_NULL(page_pool);

    hala_robotics_kinematics_workspace_default(&workspace);
    workspace.object_pool = object_pool;
    workspace.joint_table_pool = table_pool;
    workspace.cache_page_pool = page_pool;

    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    ASSERT_EQ(hala_robotics_kinematics_object_validate(object_handle), HALA_OK);
    ASSERT_EQ(
        hala_robotics_kinematics_condition_estimate(
            object_handle,
            sample_case.joint_values,
            &condition_estimate),
        HALA_OK);
    ASSERT_NEAR(condition_estimate, 0.19846308774685126, 1e-9);

    hala_robotics_kinematics_acceptance_gate_default(&gate);
    ASSERT_EQ(hala_robotics_kinematics_acceptance_run(object_handle, &sample_case, 1, &gate, &summary), HALA_OK);
    ASSERT_TRUE(summary.passes_functionality);
    ASSERT_TRUE(summary.passes_numerical_stability);
    ASSERT_TRUE(summary.passes_performance);
    ASSERT_NEAR(summary.max_position_error, 0.0, 1e-9);
    ASSERT_TRUE(summary.min_condition_estimate >= sample_case.min_condition_estimate);

    ASSERT_EQ(hala_robotics_kinematics_report_build(object_handle, &gate, &summary, &report), HALA_OK);
    ASSERT_TRUE(report.ready_for_freeze);
    ASSERT_TRUE(report.public_contract_level == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC);
    ASSERT_TRUE(hala_robotics_kinematics_report_format(&report, buffer, sizeof(buffer)) > 0);
    ASSERT_TRUE(strstr(buffer, "ready_for_freeze=true") != NULL);
    ASSERT_TRUE(strstr(buffer, "bridge_scope=workflow_references_and_thresholds_only") != NULL);
    ASSERT_TRUE(strstr(buffer, "replacement_plan=self_hosted_formal_objects_and_samples") != NULL);
    ASSERT_TRUE(strstr(buffer, "exit_condition=no_external_runtime_or_format_dependency") != NULL);

    hala_robotics_kinematics_object_destroy(object_handle);
    hala_page_pool_destroy(page_pool);
    hala_obj_pool_destroy(table_pool);
    hala_obj_pool_destroy(object_pool);
    PASS();
}

TEST(workspace_memory_stats_follow_topic03_contract) {
    hala_obj_pool_config_t object_cfg = hala_robotics_kinematics_object_pool_config();
    hala_obj_pool_config_t table_cfg = hala_robotics_kinematics_joint_table_pool_config();
    hala_page_pool_config_t page_cfg = hala_robotics_kinematics_cache_page_pool_config();
    hala_obj_pool_t* object_pool = hala_obj_pool_create(&object_cfg);
    hala_obj_pool_t* table_pool = hala_obj_pool_create(&table_cfg);
    hala_page_pool_t* page_pool = hala_page_pool_create(&page_cfg);
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_frag_stats_t workspace_stats;
    hala_frag_stats_t object_stats;
    hala_frag_stats_t released_stats;
    char buffer[512];

    ASSERT_NOT_NULL(object_pool);
    ASSERT_NOT_NULL(table_pool);
    ASSERT_NOT_NULL(page_pool);

    hala_robotics_kinematics_workspace_default(&workspace);
    workspace.object_pool = object_pool;
    workspace.joint_table_pool = table_pool;
    workspace.cache_page_pool = page_pool;

    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);

    memset(&workspace_stats, 0, sizeof(workspace_stats));
    memset(&object_stats, 0, sizeof(object_stats));
    memset(&released_stats, 0, sizeof(released_stats));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(
        hala_robotics_kinematics_workspace_capture_memory_stats(&workspace, &workspace_stats),
        HALA_OK);
    ASSERT_EQ(
        hala_robotics_kinematics_object_capture_memory_stats(object_handle, &object_stats),
        HALA_OK);
    ASSERT_EQ((int)workspace_stats.obj_pool_count, 2);
    ASSERT_EQ((int)object_stats.obj_pool_count, 2);
    ASSERT_EQ((int)workspace_stats.obj_pool_active_objects, 2);
    ASSERT_EQ((int)object_stats.obj_pool_active_objects, 2);
    ASSERT_TRUE(workspace_stats.obj_pool_total_objects >= 2u);
    ASSERT_TRUE(workspace_stats.obj_pool_total_bytes > 0u);
    ASSERT_EQ((int)workspace_stats.page_pool_active_pages, 1);
    ASSERT_EQ((int)workspace_stats.page_pool_cached_pages, 0);
    ASSERT_EQ((int)workspace_stats.page_pool_total_pages, 1);
    ASSERT_EQ((int64_t)workspace_stats.page_pool_total_bytes, (int64_t)page_cfg.page_size);
    ASSERT_TRUE(workspace_stats.global_peak_bytes >= workspace_stats.global_bytes_current);
    ASSERT_TRUE(workspace_stats.fragmentation_ratio >= 0.0);
    ASSERT_TRUE(workspace_stats.fragmentation_ratio <= 1.0);
    ASSERT_EQ(
        hala_frag_stats_format(&workspace_stats, buffer, sizeof(buffer)) > 0,
        1);
    ASSERT_TRUE(strstr(buffer, "HaLa Memory Statistics") != NULL);
    ASSERT_TRUE(strstr(buffer, "Object pools") != NULL);

    hala_robotics_kinematics_object_destroy(object_handle);
    object_handle = NULL;

    ASSERT_EQ(
        hala_robotics_kinematics_workspace_capture_memory_stats(&workspace, &released_stats),
        HALA_OK);
    ASSERT_EQ((int)released_stats.obj_pool_active_objects, 0);
    ASSERT_EQ((int)released_stats.page_pool_active_pages, 0);
    ASSERT_EQ((int)released_stats.page_pool_cached_pages, 1);
    ASSERT_EQ((int)released_stats.page_pool_total_pages, 1);
    ASSERT_EQ((int64_t)released_stats.page_pool_total_bytes, (int64_t)page_cfg.page_size);

    hala_page_pool_destroy(page_pool);
    hala_obj_pool_destroy(table_pool);
    hala_obj_pool_destroy(object_pool);
    PASS();
}

TEST(workspace_runtime_flows_through_shared_memory_stats) {
    hala_obj_pool_config_t object_cfg = hala_robotics_kinematics_object_pool_config();
    hala_obj_pool_config_t table_cfg = hala_robotics_kinematics_joint_table_pool_config();
    hala_page_pool_config_t page_cfg = hala_robotics_kinematics_cache_page_pool_config();
    hala_obj_pool_t* object_pool = NULL;
    hala_obj_pool_t* table_pool = NULL;
    hala_page_pool_t* page_pool = NULL;
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    object_pool = hala_obj_pool_create(&object_cfg);
    table_pool = hala_obj_pool_create(&table_cfg);
    page_pool = hala_page_pool_create(&page_cfg);
    ASSERT_NOT_NULL(object_pool);
    ASSERT_NOT_NULL(table_pool);
    ASSERT_NOT_NULL(page_pool);

    hala_robotics_kinematics_workspace_default(&workspace);
    workspace.object_pool = object_pool;
    workspace.joint_table_pool = table_pool;
    workspace.cache_page_pool = page_pool;

    ASSERT_EQ(
        hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case),
        HALA_OK);
    ASSERT_NOT_NULL(object_handle);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_robotics_kinematics_object_destroy(object_handle);
    hala_page_pool_destroy(page_pool);
    hala_obj_pool_destroy(table_pool);
    hala_obj_pool_destroy(object_pool);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes >= during.peak_bytes);
    PASS();
}

TEST(foundation_readiness_and_workspace_entry) {
    hala_robotics_kinematics_foundation_readiness_t readiness;
    hala_robotics_kinematics_foundation_workspace_entry_t workspace_entry;
    const hala_robotics_kinematics_foundation_packet_t* packet =
        hala_robotics_kinematics_foundation_packet();
    const hala_robotics_kinematics_workspace_handoff_t* desktop_handoff = NULL;
    const hala_robotics_kinematics_workspace_handoff_t* scheduler_handoff = NULL;
    const hala_robotics_kinematics_workspace_handoff_t* project_handoff = NULL;
    hala_robotics_kinematics_workspace_handoff_t invalid_handoff;
    char buffer[2048];

    ASSERT_EQ(hala_robotics_kinematics_foundation_readiness_build(&readiness), HALA_OK);
    ASSERT_TRUE(readiness.current_stage == HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(readiness.promotion_target == HALA_ROBOTICS_KINEMATICS_STAGE_FIRST_BATCH);
    ASSERT_NEAR(readiness.frozen_object_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.workflow_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.public_sample_contract_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.public_sample_acceptance_pass_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.workspace_route_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.shared_reuse_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.bridge_exit_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.hardware_lane_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(readiness.promotion_rule_coverage_ratio, 1.0, 1e-12);
    ASSERT_TRUE(readiness.min_condition_estimate >= 0.10);
    ASSERT_TRUE(readiness.min_condition_estimate <= 1.0);
    ASSERT_TRUE(readiness.min_performance_score > 0.0);
    ASSERT_TRUE(readiness.min_performance_score <= 1.0);
    ASSERT_TRUE(readiness.gate_count == 10);
    ASSERT_TRUE(readiness.blocking_item_count == 0);
    ASSERT_TRUE(readiness.promotion_ready);
    ASSERT_TRUE(strcmp(readiness.gate_ids[0], "formal_object_coverage") == 0);
    ASSERT_TRUE(readiness.gate_statuses[0]);
    ASSERT_TRUE(hala_robotics_kinematics_foundation_readiness_format(&readiness, buffer, sizeof(buffer)) > 0);
    ASSERT_TRUE(strstr(buffer, "promotion_target=first_batch") != NULL);
    ASSERT_TRUE(strstr(buffer, "promotion_ready=true") != NULL);

    ASSERT_EQ(hala_robotics_kinematics_foundation_workspace_entry_build(&workspace_entry), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_foundation_workspace_entry_validate(&workspace_entry), HALA_OK);
    ASSERT_TRUE(strcmp(workspace_entry.entry_id, hala_robotics_kinematics_workspace_entry_id()) == 0);
    ASSERT_NOT_NULL(workspace_entry.foundation_packet);
    ASSERT_TRUE(strcmp(workspace_entry.foundation_packet->packet_id, HALA_ROBOTICS_KINEMATICS_PACKET_ID) == 0);
    ASSERT_TRUE(workspace_entry.stage_manifest.stage == HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(workspace_entry.route_contract_count == hala_robotics_kinematics_workspace_entry_route_count());
    ASSERT_TRUE(
        workspace_entry.public_sample_contract_count == hala_robotics_kinematics_public_sample_contract_count());
    ASSERT_TRUE(
        workspace_entry.public_sample_inventory_count == hala_robotics_kinematics_public_sample_inventory_count());
    ASSERT_TRUE(workspace_entry.public_sample_asset_count == 3u);
    ASSERT_TRUE(strcmp(
        workspace_entry.public_sample_assets[0],
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json") == 0);
    ASSERT_TRUE(workspace_entry.public_sample_inventory[0].ready_for_freeze);
    ASSERT_TRUE(strcmp(
        workspace_entry.public_sample_inventory[1].result_package_path,
        "robotics/task-results/dynamics_replay_3r") == 0);
    ASSERT_TRUE(workspace_entry.template_asset_count == 3u);
    ASSERT_TRUE(strcmp(
        workspace_entry.template_assets[1],
        "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json") == 0);
    ASSERT_TRUE(strcmp(
        workspace_entry.template_assets[2],
        "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json") == 0);
    ASSERT_TRUE(strcmp(
        workspace_entry.asset_path,
        "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json") == 0);
    ASSERT_TRUE(workspace_entry.integration_target_count == hala_robotics_kinematics_integration_target_count());
    ASSERT_TRUE(workspace_entry.public_sample_package_count == 3u);
    ASSERT_TRUE(workspace_entry.public_sample_packages[0].ready_for_freeze);
    ASSERT_TRUE(strcmp(
        workspace_entry.public_sample_packages[1].contract->sample_id,
        "robotics_kinematics_dynamics_case_v1") == 0);
    ASSERT_TRUE(strcmp(
        workspace_entry.public_sample_packages[1].cache_package.package_path,
        "robotics/planning-cache/dynamics_replay_3r") == 0);
    ASSERT_TRUE(workspace_entry.readiness.promotion_ready);

    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_count() == 3u);
    desktop_handoff = hala_robotics_kinematics_workspace_handoff_at(0u);
    scheduler_handoff = hala_robotics_kinematics_workspace_handoff_for_target("task_scheduler");
    project_handoff = hala_robotics_kinematics_workspace_handoff_find(
        "robotics.kinematics.project_engineering_space_handoff");
    ASSERT_NOT_NULL(packet);
    ASSERT_NOT_NULL(desktop_handoff);
    ASSERT_NOT_NULL(scheduler_handoff);
    ASSERT_NOT_NULL(project_handoff);
    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_at(99u) == NULL);
    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_find("missing_handoff") == NULL);
    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_for_target("missing_target") == NULL);
    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_ready(desktop_handoff));
    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_ready(scheduler_handoff));
    ASSERT_TRUE(hala_robotics_kinematics_workspace_handoff_ready(project_handoff));
    ASSERT_TRUE(strcmp(desktop_handoff->entry_id, workspace_entry.entry_id) == 0);
    ASSERT_TRUE(strcmp(
        desktop_handoff->route_id,
        "robotics.kinematics.desktop_workspace_entry") == 0);
    ASSERT_TRUE(strcmp(desktop_handoff->target, "desktop_workspace") == 0);
    ASSERT_TRUE(strcmp(desktop_handoff->project_space_family, "hala_robotics") == 0);
    ASSERT_TRUE(strcmp(desktop_handoff->scheduler_lane, "hala.robotics.kinematics.foundation") == 0);
    ASSERT_TRUE(desktop_handoff->stage == HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(desktop_handoff->commitment == HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC);
    ASSERT_TRUE(desktop_handoff->package_kind_count == 3u);
    ASSERT_TRUE(desktop_handoff->required_object_count == packet->frozen_object_count);
    ASSERT_TRUE(desktop_handoff->public_sample_count == packet->public_sample_contract_count);
    ASSERT_TRUE(strcmp(desktop_handoff->package_kinds[1], "planning_and_perception_cache_package") == 0);
    ASSERT_TRUE(strcmp(desktop_handoff->required_objects[3], "explain_report") == 0);
    ASSERT_TRUE(strcmp(desktop_handoff->public_sample_ids[2], "robotics_kinematics_sensor_case_v1") == 0);
    ASSERT_TRUE(desktop_handoff->diagnostic_tag_count >= 6u);
    ASSERT_TRUE(strcmp(desktop_handoff->diagnostic_tags[0], "runtime.error_model") == 0);
    ASSERT_TRUE(strcmp(
        desktop_handoff->diagnostic_tags[5],
        "robotics.kinematics.workspace_entry_ready") == 0);
    invalid_handoff = *desktop_handoff;
    invalid_handoff.target = "missing_target";
    ASSERT_TRUE(!hala_robotics_kinematics_workspace_handoff_ready(&invalid_handoff));

    hala_robotics_kinematics_foundation_workspace_entry_release(&workspace_entry);
    PASS();
}

TEST(foundation_manifest_builds_and_formats) {
    hala_robotics_kinematics_foundation_manifest_t manifest;
    char buffer[2048];

    memset(&manifest, 0, sizeof(manifest));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(hala_robotics_kinematics_foundation_manifest_build(&manifest), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_foundation_manifest_validate(&manifest), HALA_OK);
    ASSERT_TRUE(manifest.abi_version == HALA_ROBOTICS_KINEMATICS_ABI_VERSION);
    ASSERT_TRUE(manifest.foundation_ready);
    ASSERT_TRUE(strcmp(
        manifest.foundation_asset_path,
        "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json") == 0);
    ASSERT_NOT_NULL(manifest.foundation_packet);
    ASSERT_TRUE(strcmp(manifest.foundation_packet->packet_id, HALA_ROBOTICS_KINEMATICS_PACKET_ID) == 0);
    ASSERT_TRUE(strcmp(
        manifest.foundation_packet->version_semantics,
        HALA_ROBOTICS_KINEMATICS_VERSION_SEMANTICS) == 0);
    ASSERT_TRUE(manifest.stage_manifest.stage == HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(manifest.foundation_readiness.promotion_ready);
    ASSERT_TRUE(strcmp(manifest.workspace_entry.entry_id, hala_robotics_kinematics_workspace_entry_id()) == 0);
    ASSERT_TRUE(manifest.workspace_entry.foundation_packet == manifest.foundation_packet);
    ASSERT_TRUE(manifest.route_contract_count == hala_robotics_kinematics_workspace_entry_route_count());
    ASSERT_TRUE(manifest.public_sample_contract_count == hala_robotics_kinematics_public_sample_contract_count());
    ASSERT_TRUE(manifest.public_sample_package_count == hala_robotics_kinematics_public_sample_package_count());
    ASSERT_TRUE(
        manifest.shared_foundation_reuse_point_count ==
        hala_robotics_kinematics_shared_foundation_reuse_point_count());
    ASSERT_TRUE(
        manifest.foundation_backflow_target_count ==
        hala_robotics_kinematics_foundation_backflow_target_count());
    ASSERT_TRUE(
        manifest.shared_foundation_alignment_count ==
        hala_robotics_kinematics_shared_foundation_alignment_count());
    ASSERT_TRUE(
        manifest.reference_alignment_count ==
        hala_robotics_kinematics_reference_alignment_count());
    ASSERT_TRUE(
        manifest.hardware_evaluation_lane_count ==
        hala_robotics_kinematics_hardware_evaluation_lane_count());
    ASSERT_TRUE(strcmp(
        manifest.result_interpretation.condition_metric_id,
        HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID) == 0);
    ASSERT_TRUE(strcmp(
        manifest.workspace_entry.result_interpretation.condition_metric_id,
        manifest.result_interpretation.condition_metric_id) == 0);
    ASSERT_TRUE(manifest.public_sample_packages == manifest.workspace_entry.public_sample_packages);
    ASSERT_TRUE(manifest.route_contracts == manifest.workspace_entry.route_contracts);
    ASSERT_TRUE(hala_robotics_kinematics_foundation_manifest_format(&manifest, buffer, sizeof(buffer)) > 0);
    ASSERT_TRUE(strstr(buffer, HALA_ROBOTICS_KINEMATICS_PACKET_ID) != NULL);
    ASSERT_TRUE(strstr(buffer, "foundation_ready=true") != NULL);
    ASSERT_TRUE(strstr(buffer, "condition_metric_id=reciprocal_nonzero_jacobian_condition") != NULL);
    ASSERT_TRUE(strstr(buffer, "promotion_target=first_batch") != NULL);
    ASSERT_TRUE(strstr(buffer, "public_sample_packages=3") != NULL);

    hala_robotics_kinematics_foundation_manifest_release(&manifest);
    ASSERT_TRUE(manifest.abi_version == 0u);
    ASSERT_TRUE(manifest.foundation_packet == NULL);
    ASSERT_TRUE(manifest.foundation_asset_path == NULL);
    PASS();
}

TEST(foundation_contract_validation_rejects_commitment_drift) {
    hala_robotics_kinematics_foundation_workspace_entry_t workspace_entry;
    hala_robotics_kinematics_foundation_manifest_t manifest;

    memset(&workspace_entry, 0, sizeof(workspace_entry));
    memset(&manifest, 0, sizeof(manifest));

    ASSERT_EQ(hala_robotics_kinematics_foundation_workspace_entry_build(&workspace_entry), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_foundation_workspace_entry_validate(&workspace_entry), HALA_OK);
    workspace_entry.public_sample_packages[0].explain_report.public_template_name[0] = '\0';
    ASSERT_TRUE(hala_robotics_kinematics_foundation_workspace_entry_validate(&workspace_entry) != HALA_OK);
    hala_robotics_kinematics_foundation_workspace_entry_release(&workspace_entry);

    memset(&workspace_entry, 0, sizeof(workspace_entry));
    ASSERT_EQ(hala_robotics_kinematics_foundation_workspace_entry_build(&workspace_entry), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_foundation_workspace_entry_validate(&workspace_entry), HALA_OK);
    workspace_entry.stage_manifest.inverse_kinematics_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC;
    ASSERT_TRUE(hala_robotics_kinematics_foundation_workspace_entry_validate(&workspace_entry) != HALA_OK);
    hala_robotics_kinematics_foundation_workspace_entry_release(&workspace_entry);

    ASSERT_EQ(hala_robotics_kinematics_foundation_manifest_build(&manifest), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_foundation_manifest_validate(&manifest), HALA_OK);
    manifest.stage_manifest.avx2_batch_level = HALA_ROBOTICS_KINEMATICS_CAP_PUBLIC;
    ASSERT_TRUE(hala_robotics_kinematics_foundation_manifest_validate(&manifest) != HALA_OK);
    hala_robotics_kinematics_foundation_manifest_release(&manifest);

    ASSERT_EQ(hala_robotics_kinematics_foundation_manifest_build(&manifest), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_foundation_manifest_validate(&manifest), HALA_OK);
    manifest.result_interpretation.condition_metric_id = "drifted_condition_metric";
    ASSERT_TRUE(hala_robotics_kinematics_foundation_manifest_validate(&manifest) != HALA_OK);
    hala_robotics_kinematics_foundation_manifest_release(&manifest);
    PASS();
}

TEST(asset_document_registry_and_json_loading) {
    const hala_robotics_kinematics_asset_document_t* foundation_doc = NULL;
    const hala_robotics_kinematics_asset_document_t* planning_doc = NULL;
    const hala_robotics_kinematics_asset_document_t* legacy_dynamics_doc = NULL;
    const hala_robotics_kinematics_asset_document_t* workspace_doc = NULL;
    const hala_robotics_kinematics_asset_document_t* hardware_doc = NULL;
    char foundation_json[32768];
    char sample_json[16384];
    char workspace_json[16384];
    char bridge_json[4096];
    char small_buffer[32];

    ASSERT_TRUE(hala_robotics_kinematics_asset_document_count() == 11u);
    foundation_doc = hala_robotics_kinematics_asset_document_at(0u);
    ASSERT_NOT_NULL(foundation_doc);
    ASSERT_TRUE(strcmp(foundation_doc->asset_id, "foundation_packet") == 0);
    ASSERT_TRUE(strcmp(foundation_doc->asset_path, hala_robotics_kinematics_asset_path_at(0u)) == 0);
    planning_doc = hala_robotics_kinematics_asset_document_at(3u);
    ASSERT_NOT_NULL(planning_doc);
    ASSERT_TRUE(strcmp(planning_doc->asset_id, "sample_planning_control") == 0);
    ASSERT_TRUE(strcmp(planning_doc->asset_path, hala_robotics_kinematics_asset_path_at(3u)) == 0);
    workspace_doc = hala_robotics_kinematics_asset_document_find("workspace_entry");
    ASSERT_NOT_NULL(workspace_doc);
    ASSERT_TRUE(strcmp(workspace_doc->asset_path, hala_robotics_kinematics_asset_path_at(1u)) == 0);
    ASSERT_TRUE(hala_robotics_kinematics_asset_document_find("sample_planning_control") == planning_doc);
    legacy_dynamics_doc = hala_robotics_kinematics_asset_document_find("sample_dynamics");
    ASSERT_NOT_NULL(legacy_dynamics_doc);
    ASSERT_TRUE(legacy_dynamics_doc == planning_doc);
    hardware_doc = hala_robotics_kinematics_asset_document_find("hardware_promotion");
    ASSERT_NOT_NULL(hardware_doc);
    ASSERT_TRUE(strcmp(hardware_doc->asset_path, hala_robotics_kinematics_asset_path_at(9u)) == 0);
    ASSERT_TRUE(hala_robotics_kinematics_asset_document_find("missing_asset") == NULL);
    ASSERT_TRUE(hala_robotics_kinematics_asset_document_at(99u) == NULL);

    ASSERT_TRUE(hala_robotics_kinematics_foundation_json_read(foundation_json, sizeof(foundation_json)) > 0);
    ASSERT_TRUE(strstr(foundation_json, "\"stage_manifest\"") != NULL);
    ASSERT_TRUE(strstr(foundation_json, "\"workspace_entry_id\"") != NULL);
    ASSERT_TRUE(strstr(foundation_json, "\"public_sample_contracts\"") != NULL);

    ASSERT_TRUE(hala_robotics_kinematics_workspace_entry_json_read(workspace_json, sizeof(workspace_json)) > 0);
    ASSERT_TRUE(strstr(workspace_json, "\"stage_manifest\"") != NULL);
    ASSERT_TRUE(strstr(workspace_json, "\"route_contracts\"") != NULL);
    ASSERT_TRUE(strstr(workspace_json, "\"public_sample_contracts\"") != NULL);

    ASSERT_TRUE(hala_robotics_kinematics_asset_document_read(
        "sample_dynamics",
        sample_json,
        sizeof(sample_json)) > 0);
    ASSERT_TRUE(strstr(sample_json, "\"sample_name\"") != NULL);
    ASSERT_TRUE(strstr(sample_json, "dynamics_replay_3r") != NULL);
    ASSERT_TRUE(hala_robotics_kinematics_asset_document_read(
        "external_bridge_exit",
        bridge_json,
        sizeof(bridge_json)) > 0);
    ASSERT_TRUE(strstr(bridge_json, "\"replacement_plan\"") != NULL);
    ASSERT_TRUE(hala_robotics_kinematics_asset_document_read(
        "foundation_packet",
        small_buffer,
        sizeof(small_buffer)) < 0);
    ASSERT_TRUE(hala_robotics_kinematics_asset_document_read(
        "missing_asset",
        bridge_json,
        sizeof(bridge_json)) < 0);
    PASS();
}

TEST(performance_profile_and_bridge_exit_contracts) {
    const hala_robotics_kinematics_performance_baseline_t* baseline = NULL;
    const hala_robotics_kinematics_hardware_promotion_profile_t* promotion_profile = NULL;
    const hala_robotics_kinematics_hardware_promotion_lane_t* avx2_lane = NULL;
    const hala_robotics_kinematics_bridge_exit_plan_t* bridge_exit = NULL;
    const hala_robotics_kinematics_result_interpretation_t* interpretation = NULL;

    baseline = hala_robotics_kinematics_performance_baseline();
    ASSERT_NOT_NULL(baseline);
    ASSERT_TRUE(strcmp(baseline->profile_id, "foundation_frozen_cpu_baseline") == 0);
    ASSERT_EQ((int)baseline->stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(strcmp(baseline->hardware_lane, "self_hosted_c11_reference") == 0);
    ASSERT_NEAR(baseline->per_case_runtime_us_budget, 5000.0, 1e-12);
    ASSERT_NEAR(baseline->single_pose_capture_target_us, 2000.0, 1e-12);
    ASSERT_TRUE(baseline->batch_forward_reference_size == 256u);
    ASSERT_TRUE(strcmp(baseline->condition_metric_id, HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID) == 0);
    ASSERT_NEAR(baseline->rotation_drift_budget, 1.0e-9, 1e-18);
    ASSERT_TRUE(baseline->coverage_count == 3u);
    ASSERT_TRUE(hala_robotics_kinematics_performance_baseline_coverage_count() == 3u);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_performance_baseline_coverage_at(1u), "dynamics_replay_3r") == 0);
    ASSERT_TRUE(hala_robotics_kinematics_performance_baseline_coverage_at(99u) == NULL);

    promotion_profile = hala_robotics_kinematics_hardware_promotion_profile();
    ASSERT_NOT_NULL(promotion_profile);
    ASSERT_TRUE(strcmp(promotion_profile->profile_id, "hardware_promotion_evaluation") == 0);
    ASSERT_EQ((int)promotion_profile->stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_PERFORMANCE);
    ASSERT_TRUE(strcmp(promotion_profile->reference_lane, "self_hosted_c11_reference") == 0);
    ASSERT_TRUE(promotion_profile->lane_count == 3u);
    ASSERT_TRUE(hala_robotics_kinematics_hardware_promotion_lane_count() == 3u);
    ASSERT_TRUE(hala_robotics_kinematics_hardware_promotion_lane_at(99u) == NULL);
    avx2_lane = hala_robotics_kinematics_hardware_promotion_lane_find("avx2_batch_forward_kinematics");
    ASSERT_NOT_NULL(avx2_lane);
    ASSERT_EQ((int)avx2_lane->status, (int)HALA_ROBOTICS_KINEMATICS_CAP_VALIDATION);
    ASSERT_TRUE(strstr(avx2_lane->promotion_condition, "batch forward kinematics") != NULL);
    ASSERT_TRUE(hala_robotics_kinematics_hardware_promotion_lane_find("missing_lane") == NULL);

    bridge_exit = hala_robotics_kinematics_bridge_exit_plan();
    ASSERT_NOT_NULL(bridge_exit);
    ASSERT_TRUE(strcmp(bridge_exit->plan_id, "robotics_kinematics_external_reference_exit") == 0);
    ASSERT_TRUE(strstr(bridge_exit->scope, "interpretation thresholds only") != NULL);
    ASSERT_TRUE(hala_robotics_kinematics_bridge_exit_reference_count() == 3u);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_bridge_exit_reference_at(2u), "Isaac Sim") == 0);
    ASSERT_TRUE(hala_robotics_kinematics_bridge_exit_reference_at(99u) == NULL);
    ASSERT_TRUE(strstr(bridge_exit->replacement_plan, "self-owned implementations") != NULL);
    ASSERT_TRUE(strstr(bridge_exit->exit_condition, "external-library or external-format assumptions") != NULL);

    interpretation = hala_robotics_kinematics_result_interpretation();
    ASSERT_NOT_NULL(interpretation);
    ASSERT_TRUE(strcmp(interpretation->condition_metric_id, HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID) == 0);
    ASSERT_TRUE(strstr(interpretation->condition_estimate_formula, "singular_value") != NULL);
    ASSERT_NEAR(interpretation->condition_estimate_min, 0.0, 1e-12);
    ASSERT_NEAR(interpretation->condition_estimate_max, 1.0, 1e-12);
    ASSERT_NEAR(interpretation->condition_low_warning_threshold, 0.12, 1e-12);
    ASSERT_TRUE(strstr(interpretation->condition_estimate_note, "condition_estimate") != NULL);
    PASS();
}

TEST(sample_dynamics_acceptance) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_object_t* legacy_object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_acceptance_case_t legacy_case;
    hala_robotics_kinematics_acceptance_gate_t gate;
    hala_robotics_kinematics_acceptance_summary_t summary;
    hala_robotics_kinematics_pose_record_t record;

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_dynamics(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    ASSERT_EQ(hala_robotics_kinematics_sample_planning_control(&workspace, &legacy_object_handle, &legacy_case), HALA_OK);
    ASSERT_NOT_NULL(legacy_object_handle);
    ASSERT_TRUE(strcmp(legacy_case.case_name, sample_case.case_name) == 0);
    ASSERT_TRUE(strcmp(legacy_case.explanation_template, sample_case.explanation_template) == 0);

    hala_robotics_kinematics_pose_record_reset(&record);
    ASSERT_EQ(hala_robotics_kinematics_capture_pose(object_handle, sample_case.joint_values, &record), HALA_OK);
    ASSERT_NEAR(record.position[0], 0.6, 1e-9);
    ASSERT_NEAR(record.position[1], 0.3, 1e-9);
    ASSERT_NEAR(record.position[2], 0.2, 1e-9);
    ASSERT_TRUE(record.min_limit_margin > 0.0);
    hala_robotics_kinematics_pose_record_release(&record);

    hala_robotics_kinematics_acceptance_gate_default(&gate);
    gate.max_runtime_us = 8000.0;
    ASSERT_EQ(hala_robotics_kinematics_acceptance_run(object_handle, &sample_case, 1, &gate, &summary), HALA_OK);
    ASSERT_TRUE(summary.passes_functionality);
    ASSERT_TRUE(summary.passes_numerical_stability);
    ASSERT_TRUE(summary.passes_performance);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(sensor_loading_registry_and_packages) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_acceptance_gate_t gate;
    hala_robotics_kinematics_acceptance_summary_t summary;
    hala_robotics_kinematics_explain_report_t report;
    hala_robotics_kinematics_package_t result_package;
    hala_robotics_kinematics_package_t cache_package;
    hala_robotics_kinematics_package_t scenario_package;
    hala_robotics_kinematics_pose_record_t record;
    double condition_estimate = 0.0;
    char buffer[768];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_sensor_loading(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    ASSERT_TRUE(sample_case.sample_kind == HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_LOADING);
    ASSERT_TRUE(strcmp(hala_robotics_kinematics_sample_kind_name(sample_case.sample_kind), "sensor_loading") == 0);

    hala_robotics_kinematics_pose_record_reset(&record);
    ASSERT_EQ(hala_robotics_kinematics_capture_pose(object_handle, sample_case.joint_values, &record), HALA_OK);
    ASSERT_EQ(
        hala_robotics_kinematics_condition_estimate(
            object_handle,
            sample_case.joint_values,
            &condition_estimate),
        HALA_OK);
    ASSERT_NEAR(record.position[0], 0.0, 1e-9);
    ASSERT_NEAR(record.position[1], 0.7, 1e-9);
    ASSERT_NEAR(record.position[2], 0.45, 1e-9);
    ASSERT_NEAR(record.quaternion[0], 0.7071067811865476, 1e-9);
    ASSERT_NEAR(record.quaternion[3], 0.7071067811865476, 1e-9);
    ASSERT_NEAR(condition_estimate, 0.8192319205190405, 1e-9);
    ASSERT_TRUE(record.condition_estimate >= sample_case.min_condition_estimate);
    hala_robotics_kinematics_pose_record_release(&record);

    hala_robotics_kinematics_acceptance_gate_default(&gate);
    gate.max_runtime_us = 8000.0;
    ASSERT_EQ(hala_robotics_kinematics_acceptance_run(object_handle, &sample_case, 1, &gate, &summary), HALA_OK);
    ASSERT_TRUE(summary.passes_functionality);
    ASSERT_TRUE(summary.passes_numerical_stability);
    ASSERT_TRUE(summary.passes_performance);
    ASSERT_TRUE(summary.min_condition_estimate >= gate.min_condition_estimate);

    ASSERT_EQ(hala_robotics_kinematics_report_build(object_handle, &gate, &summary, &report), HALA_OK);
    ASSERT_TRUE(report.diagnostic_tag_count > 0);
    ASSERT_TRUE(strstr(report.public_template_name, "sensor") != NULL);
    ASSERT_TRUE(hala_robotics_kinematics_report_format(&report, buffer, sizeof(buffer)) > 0);
    ASSERT_TRUE(strstr(buffer, "diagnostic[") != NULL);

    ASSERT_EQ(hala_robotics_kinematics_result_package_init(
        &result_package, "sensor_result_package", object_handle, &sample_case, &report, &gate), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_cache_package_init(
        &cache_package, "sensor_cache_package", object_handle, &sample_case, &report, &gate), HALA_OK);
    ASSERT_EQ(hala_robotics_kinematics_scenario_package_init(
        &scenario_package, "sensor_scenario_package", object_handle, &sample_case, &report, &gate), HALA_OK);
    ASSERT_TRUE(result_package.package_kind == HALA_ROBOTICS_KINEMATICS_PACKAGE_RESULT_OBJECT);
    ASSERT_TRUE(cache_package.package_kind == HALA_ROBOTICS_KINEMATICS_PACKAGE_CACHE);
    ASSERT_TRUE(scenario_package.package_kind == HALA_ROBOTICS_KINEMATICS_PACKAGE_SCENARIO);
    ASSERT_TRUE(strstr(result_package.package_path, "sensor_mount_rp") != NULL);
    ASSERT_TRUE(strstr(cache_package.package_path, "planning-cache") != NULL);
    ASSERT_TRUE(strstr(scenario_package.package_path, "regression-samples") != NULL);
    ASSERT_TRUE(result_package.diagnostic_tag_count > 0);
    ASSERT_TRUE(strcmp(
        hala_robotics_kinematics_package_kind_name(scenario_package.package_kind),
        "scenario_package") == 0);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(public_sample_package_inventory) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_public_sample_package_t package_info;
    const hala_robotics_kinematics_public_sample_package_t* cached_package = NULL;
    const hala_robotics_kinematics_public_sample_package_t* cached_package_by_id = NULL;

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_TRUE(hala_robotics_kinematics_public_sample_package_count() == 3u);
    cached_package = hala_robotics_kinematics_public_sample_package_at(2u);
    ASSERT_NOT_NULL(cached_package);
    ASSERT_TRUE(hala_robotics_kinematics_public_sample_package_at(99u) == NULL);
    cached_package_by_id = hala_robotics_kinematics_public_sample_package_find("robotics_kinematics_sensor_case_v1");
    ASSERT_NOT_NULL(cached_package_by_id);
    ASSERT_TRUE(cached_package == cached_package_by_id);
    ASSERT_TRUE(hala_robotics_kinematics_public_sample_package_find("missing_sample") == NULL);
    ASSERT_TRUE(cached_package->contract == hala_robotics_kinematics_public_sample_contract_at(2u));
    ASSERT_TRUE(cached_package->acceptance_case == hala_robotics_kinematics_acceptance_case_at(2u));
    ASSERT_TRUE(cached_package->ready_for_freeze);
    ASSERT_NEAR(cached_package->pose_record.position[1], 0.7, 1e-9);
    ASSERT_NEAR(cached_package->pose_record.position[2], 0.45, 1e-9);
    ASSERT_TRUE(strcmp(
        cached_package->result_package.package_path,
        cached_package->contract->result_package_path) == 0);
    ASSERT_TRUE(strcmp(
        cached_package->cache_package.package_path,
        cached_package->contract->cache_package_path) == 0);
    ASSERT_TRUE(strcmp(
        cached_package->scenario_package.package_path,
        cached_package->contract->scenario_package_path) == 0);
    ASSERT_TRUE(cached_package->result_package.object_handle == NULL);
    ASSERT_TRUE(strcmp(
        cached_package->explain_report.public_template_name,
        cached_package->contract->template_id) == 0);
    ASSERT_TRUE(strcmp(
        cached_package->explain_report.public_template_name,
        cached_package->acceptance_case->explanation_template) == 0);

    hala_robotics_kinematics_public_sample_package_reset(&package_info);
    ASSERT_EQ(
        hala_robotics_kinematics_public_sample_package_build(
            &workspace,
            2u,
            &package_info),
        HALA_OK);
    ASSERT_NOT_NULL(package_info.contract);
    ASSERT_NOT_NULL(package_info.acceptance_case);
    ASSERT_TRUE(strcmp(package_info.contract->sample_id, "robotics_kinematics_sensor_case_v1") == 0);
    ASSERT_TRUE(package_info.ready_for_freeze);
    ASSERT_NEAR(package_info.pose_record.position[1], 0.7, 1e-9);
    ASSERT_NEAR(package_info.pose_record.position[2], 0.45, 1e-9);
    ASSERT_TRUE(package_info.acceptance_summary.passes_functionality);
    ASSERT_TRUE(package_info.acceptance_summary.passes_numerical_stability);
    ASSERT_TRUE(package_info.acceptance_summary.passes_performance);
    ASSERT_TRUE(strcmp(
        package_info.result_package.package_path,
        package_info.contract->result_package_path) == 0);
    ASSERT_TRUE(strcmp(
        package_info.cache_package.package_path,
        package_info.contract->cache_package_path) == 0);
    ASSERT_TRUE(strcmp(
        package_info.scenario_package.package_path,
        package_info.contract->scenario_package_path) == 0);
    ASSERT_TRUE(package_info.result_package.object_handle == NULL);
    ASSERT_TRUE(package_info.result_package.acceptance_case == hala_robotics_kinematics_acceptance_case_at(2u));
    ASSERT_TRUE(package_info.result_package.report == &package_info.explain_report);
    ASSERT_TRUE(strcmp(
        package_info.result_package.package_path,
        cached_package->result_package.package_path) == 0);
    ASSERT_TRUE(strcmp(
        package_info.cache_package.package_path,
        cached_package->cache_package.package_path) == 0);
    ASSERT_TRUE(strcmp(
        package_info.scenario_package.package_path,
        cached_package->scenario_package.package_path) == 0);
    ASSERT_TRUE(strcmp(
        package_info.explain_report.public_template_name,
        package_info.contract->template_id) == 0);
    ASSERT_TRUE(strcmp(
        package_info.explain_report.public_template_name,
        package_info.acceptance_case->explanation_template) == 0);
    hala_robotics_kinematics_public_sample_package_release(&package_info);
    PASS();
}

TEST(indexed_sample_entry_points) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_acceptance_summary_t summary;
    hala_robotics_kinematics_explain_report_t report;
    const hala_robotics_kinematics_acceptance_case_t* case_ref = NULL;
    size_t index;
    const size_t sample_count = hala_robotics_kinematics_acceptance_case_count();

    hala_robotics_kinematics_workspace_default(&workspace);

    for (index = 0u; index < sample_count; ++index) {
        case_ref = hala_robotics_kinematics_acceptance_case_at(index);
        ASSERT_NOT_NULL(case_ref);

        memset(&sample_case, 0xA5, sizeof(sample_case));
        object_handle = (hala_robotics_kinematics_object_t*)(uintptr_t)0x1u;
        ASSERT_EQ(
            hala_robotics_kinematics_sample_by_index(
                &workspace,
                index,
                &object_handle,
                &sample_case),
            HALA_OK);
        ASSERT_NOT_NULL(object_handle);
        ASSERT_TRUE(strcmp(sample_case.case_name, case_ref->case_name) == 0);
        ASSERT_TRUE(strcmp(sample_case.package_path, case_ref->package_path) == 0);
        ASSERT_EQ(sample_case.joint_count, case_ref->joint_count);
        ASSERT_EQ((int)sample_case.sample_kind, (int)case_ref->sample_kind);
        hala_robotics_kinematics_object_destroy(object_handle);
        object_handle = NULL;

        memset(&summary, 0xA5, sizeof(summary));
        ASSERT_EQ(
            hala_robotics_kinematics_run_acceptance_case_by_index(
                &workspace,
                index,
                NULL,
                &summary,
                NULL),
            HALA_OK);
        ASSERT_EQ(summary.abi_version, HALA_ROBOTICS_KINEMATICS_ABI_VERSION);
        ASSERT_EQ(summary.case_count, 1);
        ASSERT_EQ(summary.passed_case_count, 1);
        ASSERT_TRUE(summary.passes_functionality);
        ASSERT_TRUE(summary.passes_numerical_stability);
        ASSERT_TRUE(summary.passes_performance);
    }

    memset(&summary, 0xA5, sizeof(summary));
    memset(&report, 0xA5, sizeof(report));
    ASSERT_EQ(
        hala_robotics_kinematics_run_acceptance_case_by_index(
            &workspace,
            2u,
            NULL,
            &summary,
            &report),
        HALA_OK);
    ASSERT_EQ(report.abi_version, HALA_ROBOTICS_KINEMATICS_ABI_VERSION);
    ASSERT_EQ((int)report.stage, (int)HALA_ROBOTICS_KINEMATICS_STAGE_FOUNDATION_FREEZE);
    ASSERT_TRUE(report.ready_for_freeze);
    ASSERT_TRUE(report.diagnostic_tag_count > 0);
    ASSERT_TRUE(report.public_template_name[0] != '\0');

    memset(&sample_case, 0xA5, sizeof(sample_case));
    object_handle = (hala_robotics_kinematics_object_t*)(uintptr_t)0x1u;
    ASSERT_EQ(
        hala_robotics_kinematics_sample_by_index(
            &workspace,
            sample_count,
            &object_handle,
            &sample_case),
        HALA_ERR_INDEX);
    ASSERT_TRUE(object_handle == NULL);
    ASSERT_EQ(sample_case.joint_count, 0);
    ASSERT_TRUE(sample_case.case_name[0] == '\0');
    ASSERT_TRUE(sample_case.package_path[0] == '\0');

    memset(&summary, 0xA5, sizeof(summary));
    memset(&report, 0xA5, sizeof(report));
    ASSERT_EQ(
        hala_robotics_kinematics_run_acceptance_case_by_index(
            &workspace,
            sample_count,
            NULL,
            &summary,
            &report),
        HALA_ERR_INDEX);
    ASSERT_EQ(summary.abi_version, 0u);
    ASSERT_EQ(summary.case_count, 0);
    ASSERT_FALSE(summary.passes_functionality);
    ASSERT_EQ(report.abi_version, 0u);
    ASSERT_FALSE(report.ready_for_freeze);
    ASSERT_EQ(report.diagnostic_tag_count, 0);
    PASS();
}

TEST(sample_teaching_jacobian_and_velocity_kinematics) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    double jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double transform[16];
    double joint_velocities[2] = {0.5, -0.25};
    double twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS];
    double solved_joint_velocities[2];
    double q1;
    double q12;

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    q1 = sample_case.joint_values[0];
    q12 = sample_case.joint_values[0] + sample_case.joint_values[1];

    ASSERT_EQ(
        hala_robotics_kinematics_jacobian(
            object_handle,
            sample_case.joint_values,
            jacobian,
            transform),
        HALA_OK);
    ASSERT_NEAR(transform[3], sample_case.expected_position[0], 1e-9);
    ASSERT_NEAR(transform[7], sample_case.expected_position[1], 1e-9);
    ASSERT_NEAR(transform[11], sample_case.expected_position[2], 1e-9);
    ASSERT_NEAR(jacobian[0][0], -(sin(q1) + sin(q12)), 1e-9);
    ASSERT_NEAR(jacobian[0][1], -sin(q12), 1e-9);
    ASSERT_NEAR(jacobian[1][0], cos(q1) + cos(q12), 1e-9);
    ASSERT_NEAR(jacobian[1][1], cos(q12), 1e-9);
    ASSERT_NEAR(jacobian[2][0], 0.0, 1e-9);
    ASSERT_NEAR(jacobian[2][1], 0.0, 1e-9);
    ASSERT_NEAR(jacobian[5][0], 1.0, 1e-9);
    ASSERT_NEAR(jacobian[5][1], 1.0, 1e-9);

    ASSERT_EQ(
        hala_robotics_kinematics_end_effector_velocity(
            object_handle,
            sample_case.joint_values,
            joint_velocities,
            twist),
        HALA_OK);
    ASSERT_NEAR(twist[0], jacobian[0][0] * joint_velocities[0] + jacobian[0][1] * joint_velocities[1], 1e-9);
    ASSERT_NEAR(twist[1], jacobian[1][0] * joint_velocities[0] + jacobian[1][1] * joint_velocities[1], 1e-9);
    ASSERT_NEAR(twist[2], 0.0, 1e-9);
    ASSERT_NEAR(twist[3], 0.0, 1e-9);
    ASSERT_NEAR(twist[4], 0.0, 1e-9);
    ASSERT_NEAR(twist[5], 0.25, 1e-9);

    ASSERT_EQ(
        hala_robotics_kinematics_joint_velocities_from_twist(
            object_handle,
            sample_case.joint_values,
            twist,
            1.0e-3,
            solved_joint_velocities),
        HALA_OK);
    ASSERT_NEAR(solved_joint_velocities[0], joint_velocities[0], 1e-6);
    ASSERT_NEAR(solved_joint_velocities[1], joint_velocities[1], 1e-6);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(sensor_loading_jacobian_and_velocity_kinematics) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    double jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double transform[16];
    double joint_velocities[2] = {0.2, 0.05};
    double twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS];
    double solved_joint_velocities[2];
    double q1;
    const double radial_reach = 0.7;

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_sensor_loading(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    q1 = sample_case.joint_values[0];

    ASSERT_EQ(
        hala_robotics_kinematics_jacobian(
            object_handle,
            sample_case.joint_values,
            jacobian,
            transform),
        HALA_OK);
    ASSERT_NEAR(transform[3], sample_case.expected_position[0], 1e-9);
    ASSERT_NEAR(transform[7], sample_case.expected_position[1], 1e-9);
    ASSERT_NEAR(transform[11], sample_case.expected_position[2], 1e-9);
    ASSERT_NEAR(jacobian[0][0], -radial_reach * sin(q1), 1e-9);
    ASSERT_NEAR(jacobian[1][0], radial_reach * cos(q1), 1e-9);
    ASSERT_NEAR(jacobian[2][0], 0.0, 1e-9);
    ASSERT_NEAR(jacobian[0][1], 0.0, 1e-9);
    ASSERT_NEAR(jacobian[1][1], 0.0, 1e-9);
    ASSERT_NEAR(jacobian[2][1], 1.0, 1e-9);
    ASSERT_NEAR(jacobian[5][0], 1.0, 1e-9);
    ASSERT_NEAR(jacobian[5][1], 0.0, 1e-9);

    ASSERT_EQ(
        hala_robotics_kinematics_end_effector_velocity(
            object_handle,
            sample_case.joint_values,
            joint_velocities,
            twist),
        HALA_OK);
    ASSERT_NEAR(twist[0], -0.14, 1e-9);
    ASSERT_NEAR(twist[1], 0.0, 1e-9);
    ASSERT_NEAR(twist[2], 0.05, 1e-9);
    ASSERT_NEAR(twist[3], 0.0, 1e-9);
    ASSERT_NEAR(twist[4], 0.0, 1e-9);
    ASSERT_NEAR(twist[5], 0.2, 1e-9);

    ASSERT_EQ(
        hala_robotics_kinematics_joint_velocities_from_twist(
            object_handle,
            sample_case.joint_values,
            twist,
            1.0e-3,
            solved_joint_velocities),
        HALA_OK);
    ASSERT_NEAR(solved_joint_velocities[0], joint_velocities[0], 1e-6);
    ASSERT_NEAR(solved_joint_velocities[1], joint_velocities[1], 1e-6);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(velocity_kinematics_invalid_arguments) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    double jacobian[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS][HALA_ROBOTICS_KINEMATICS_MAX_JOINTS];
    double joint_velocities[2] = {NAN, 0.0};
    double twist[HALA_ROBOTICS_KINEMATICS_TWIST_COMPONENTS] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    double out_joint_velocities[2];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);

    ASSERT_EQ(
        hala_robotics_kinematics_jacobian(
            object_handle,
            sample_case.joint_values,
            NULL,
            NULL),
        HALA_ERR_NULL_PTR);
    ASSERT_EQ(
        hala_robotics_kinematics_end_effector_velocity(
            object_handle,
            sample_case.joint_values,
            joint_velocities,
            twist),
        HALA_ERR_INVALID_ARG);

    joint_velocities[0] = 0.0;
    twist[0] = NAN;
    ASSERT_EQ(
        hala_robotics_kinematics_joint_velocities_from_twist(
            object_handle,
            sample_case.joint_values,
            twist,
            1.0e-3,
            out_joint_velocities),
        HALA_ERR_INVALID_ARG);

    twist[0] = 0.0;
    ASSERT_EQ(
        hala_robotics_kinematics_joint_velocities_from_twist(
            object_handle,
            sample_case.joint_values,
            twist,
            -1.0,
            out_joint_velocities),
        HALA_ERR_INVALID_ARG);

    ASSERT_EQ(
        hala_robotics_kinematics_jacobian(
            object_handle,
            sample_case.joint_values,
            jacobian,
            NULL),
        HALA_OK);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(batch_forward_kinematics_matches_scalar_path) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    double joint_batches[3][2];
    double batch_transforms[3][16];
    double scalar_transform[16];
    size_t sample_index;
    size_t element_index;

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);

    joint_batches[0][0] = 0.0;
    joint_batches[0][1] = 0.0;
    joint_batches[1][0] = sample_case.joint_values[0];
    joint_batches[1][1] = sample_case.joint_values[1];
    joint_batches[2][0] = 0.35;
    joint_batches[2][1] = -0.60;

    ASSERT_EQ(
        hala_robotics_kinematics_forward_batch(
            object_handle,
            &joint_batches[0][0],
            3u,
            &batch_transforms[0][0]),
        HALA_OK);

    for (sample_index = 0u; sample_index < 3u; ++sample_index) {
        ASSERT_EQ(
            hala_robotics_kinematics_forward(
                object_handle,
                joint_batches[sample_index],
                scalar_transform),
            HALA_OK);
        for (element_index = 0u; element_index < 16u; ++element_index) {
            ASSERT_NEAR(batch_transforms[sample_index][element_index], scalar_transform[element_index], 1e-12);
        }
    }

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(batch_forward_kinematics_invalid_arguments) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    double joint_batches[2][2];
    double batch_transforms[2][16];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);

    joint_batches[0][0] = sample_case.joint_values[0];
    joint_batches[0][1] = sample_case.joint_values[1];
    joint_batches[1][0] = NAN;
    joint_batches[1][1] = 0.0;

    ASSERT_EQ(
        hala_robotics_kinematics_forward_batch(
            NULL,
            &joint_batches[0][0],
            2u,
            &batch_transforms[0][0]),
        HALA_ERR_NULL_PTR);
    ASSERT_EQ(
        hala_robotics_kinematics_forward_batch(
            object_handle,
            NULL,
            2u,
            &batch_transforms[0][0]),
        HALA_ERR_NULL_PTR);
    ASSERT_EQ(
        hala_robotics_kinematics_forward_batch(
            object_handle,
            &joint_batches[0][0],
            2u,
            NULL),
        HALA_ERR_NULL_PTR);
    ASSERT_EQ(
        hala_robotics_kinematics_forward_batch(
            object_handle,
            NULL,
            0u,
            NULL),
        HALA_OK);
    ASSERT_EQ(
        hala_robotics_kinematics_forward_batch(
            object_handle,
            &joint_batches[0][0],
            2u,
            &batch_transforms[0][0]),
        HALA_ERR_INVALID_ARG);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(sample_teaching_inverse_kinematics) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_inverse_options_t options;
    hala_robotics_kinematics_inverse_summary_t summary;
    double target_transform[16];
    double solved_joint_values[2];
    double solved_transform[16];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    ASSERT_EQ(
        hala_robotics_kinematics_forward(
            object_handle,
            sample_case.joint_values,
            target_transform),
        HALA_OK);

    hala_robotics_kinematics_inverse_options_default(&options);
    options.max_iterations = 80;
    options.max_step_norm = 0.40;
    ASSERT_EQ(
        hala_robotics_kinematics_inverse_solve(
            object_handle,
            target_transform,
            NULL,
            &options,
            solved_joint_values,
            &summary),
        HALA_OK);
    ASSERT_TRUE(summary.converged);
    ASSERT_TRUE(summary.iteration_count > 0);
    ASSERT_TRUE(summary.position_error <= 1.0e-6);
    ASSERT_TRUE(summary.orientation_error <= 1.0e-6);
    ASSERT_TRUE(summary.min_limit_margin >= 0.0);

    ASSERT_EQ(hala_robotics_kinematics_forward(object_handle, solved_joint_values, solved_transform), HALA_OK);
    ASSERT_NEAR(solved_transform[0], target_transform[0], 1e-6);
    ASSERT_NEAR(solved_transform[1], target_transform[1], 1e-6);
    ASSERT_NEAR(solved_transform[4], target_transform[4], 1e-6);
    ASSERT_NEAR(solved_transform[5], target_transform[5], 1e-6);
    ASSERT_NEAR(solved_transform[3], target_transform[3], 1e-6);
    ASSERT_NEAR(solved_transform[7], target_transform[7], 1e-6);
    ASSERT_NEAR(solved_transform[11], target_transform[11], 1e-6);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(sensor_loading_inverse_kinematics) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_inverse_options_t options;
    hala_robotics_kinematics_inverse_summary_t summary;
    double target_transform[16];
    double solved_joint_values[2];
    double solved_transform[16];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_sensor_loading(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    ASSERT_EQ(
        hala_robotics_kinematics_forward(
            object_handle,
            sample_case.joint_values,
            target_transform),
        HALA_OK);

    hala_robotics_kinematics_inverse_options_default(&options);
    options.max_iterations = 96;
    options.max_step_norm = 0.25;
    ASSERT_EQ(
        hala_robotics_kinematics_inverse_solve(
            object_handle,
            target_transform,
            NULL,
            &options,
            solved_joint_values,
            &summary),
        HALA_OK);
    ASSERT_TRUE(summary.converged);
    ASSERT_TRUE(summary.iteration_count > 0);
    ASSERT_TRUE(summary.position_error <= 1.0e-6);
    ASSERT_TRUE(summary.orientation_error <= 1.0e-6);
    ASSERT_TRUE(summary.min_limit_margin >= 0.0);

    ASSERT_EQ(hala_robotics_kinematics_forward(object_handle, solved_joint_values, solved_transform), HALA_OK);
    ASSERT_NEAR(solved_transform[0], target_transform[0], 1e-6);
    ASSERT_NEAR(solved_transform[1], target_transform[1], 1e-6);
    ASSERT_NEAR(solved_transform[4], target_transform[4], 1e-6);
    ASSERT_NEAR(solved_transform[5], target_transform[5], 1e-6);
    ASSERT_NEAR(solved_transform[3], target_transform[3], 1e-6);
    ASSERT_NEAR(solved_transform[7], target_transform[7], 1e-6);
    ASSERT_NEAR(solved_transform[11], target_transform[11], 1e-6);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(inverse_kinematics_unreachable_pose_reports_nonconverged) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    hala_robotics_kinematics_acceptance_case_t sample_case;
    hala_robotics_kinematics_inverse_options_t options;
    hala_robotics_kinematics_inverse_summary_t summary;
    double target_transform[16] = {
        1.0, 0.0, 0.0, 3.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0
    };
    double solved_joint_values[2];
    double solved_transform[16];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(hala_robotics_kinematics_sample_teaching(&workspace, &object_handle, &sample_case), HALA_OK);
    ASSERT_NOT_NULL(object_handle);

    hala_robotics_kinematics_inverse_options_default(&options);
    options.max_iterations = 32;
    options.position_tolerance = 1.0e-8;
    options.orientation_tolerance = 1.0e-8;
    ASSERT_EQ(
        hala_robotics_kinematics_inverse_solve(
            object_handle,
            target_transform,
            NULL,
            &options,
            solved_joint_values,
            &summary),
        HALA_OK);
    ASSERT_FALSE(summary.converged);
    ASSERT_TRUE(summary.iteration_count > 0);
    ASSERT_TRUE(summary.position_error > 0.5);
    ASSERT_TRUE(summary.min_limit_margin >= 0.0);

    ASSERT_EQ(hala_robotics_kinematics_forward(object_handle, solved_joint_values, solved_transform), HALA_OK);
    ASSERT_TRUE(solved_transform[3] <= 2.0 + 1.0e-6);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

TEST(modified_dh_single_joint_support) {
    hala_robotics_kinematics_workspace_t workspace;
    hala_robotics_kinematics_joint_table_t* table = NULL;
    hala_robotics_kinematics_object_t* object_handle = NULL;
    double home_values[1] = {0.0};
    double joint_values[1] = {1.5707963267948966};
    double transform[16];

    hala_robotics_kinematics_workspace_default(&workspace);
    ASSERT_EQ(
        hala_robotics_kinematics_joint_table_create(
            &workspace,
            1,
            HALA_ROBOTICS_KINEMATICS_DH_MODIFIED,
            &table),
        HALA_OK);
    ASSERT_EQ(
        hala_robotics_kinematics_joint_table_set_row(
            table,
            0,
            HALA_ROBOTICS_KINEMATICS_JOINT_REVOLUTE,
            0.25,
            0.0,
            0.1,
            0.0,
            -3.14159265358979323846,
            3.14159265358979323846,
            1.0,
            2.0,
            "joint_mod",
            "link_mod"),
        HALA_OK);
    ASSERT_EQ(
        hala_robotics_kinematics_object_create(
            &workspace,
            "modified_joint",
            "ModifiedJoint",
            "world",
            "tool0",
            table,
            home_values,
            &object_handle),
        HALA_OK);
    ASSERT_NOT_NULL(object_handle);
    ASSERT_EQ(hala_robotics_kinematics_forward(object_handle, joint_values, transform), HALA_OK);
    ASSERT_NEAR(transform[3], 0.25, 1e-9);
    ASSERT_NEAR(transform[7], 0.0, 1e-9);
    ASSERT_NEAR(transform[11], 0.1, 1e-9);

    hala_robotics_kinematics_object_destroy(object_handle);
    PASS();
}

int main(void) {
    hala_runtime_init();

    TEST_SUITE_BEGIN("hala_robotics_kinematics");
    RUN_TEST(manifest_default);
    RUN_TEST(capability_contract_boundaries);
    RUN_TEST(sample_teaching_acceptance);
    RUN_TEST(workspace_memory_stats_follow_topic03_contract);
    RUN_TEST(workspace_runtime_flows_through_shared_memory_stats);
    RUN_TEST(foundation_readiness_and_workspace_entry);
    RUN_TEST(foundation_manifest_builds_and_formats);
    RUN_TEST(foundation_contract_validation_rejects_commitment_drift);
    RUN_TEST(asset_document_registry_and_json_loading);
    RUN_TEST(performance_profile_and_bridge_exit_contracts);
    RUN_TEST(sample_dynamics_acceptance);
    RUN_TEST(sensor_loading_registry_and_packages);
    RUN_TEST(public_sample_package_inventory);
    RUN_TEST(indexed_sample_entry_points);
    RUN_TEST(sample_teaching_jacobian_and_velocity_kinematics);
    RUN_TEST(sensor_loading_jacobian_and_velocity_kinematics);
    RUN_TEST(velocity_kinematics_invalid_arguments);
    RUN_TEST(batch_forward_kinematics_matches_scalar_path);
    RUN_TEST(batch_forward_kinematics_invalid_arguments);
    RUN_TEST(sample_teaching_inverse_kinematics);
    RUN_TEST(sensor_loading_inverse_kinematics);
    RUN_TEST(inverse_kinematics_unreachable_pose_reports_nonconverged);
    RUN_TEST(modified_dh_single_joint_support);
    TEST_SUITE_END();

    hala_runtime_shutdown();
    return g_tests_failed == 0 ? 0 : 1;
}
