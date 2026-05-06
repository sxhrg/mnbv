#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_physics.h"

#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <string.h>

TEST(physics_fv_foundation_packet_is_public_and_quantified) {
    const hala_physics_fv_foundation_packet_t* packet = hala_physics_fv_foundation_packet();
    const hala_physics_fv_foundation_readiness_t* readiness = hala_physics_fv_foundation_readiness();
    size_t i;
    bool found_commitment_ledger = false;

    ASSERT_NOT_NULL(packet);
    ASSERT_NOT_NULL(readiness);
    ASSERT_EQ(strcmp(packet->packet_id, HALA_PHYSICS_FV_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(packet->stage, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(packet->public_capability_count, 25u);
    ASSERT_TRUE(packet->formal_object_count >= 4u);
    ASSERT_TRUE(packet->workflow_count >= 3u);
    ASSERT_TRUE(packet->acceptance_gate_count >= 3u);
    ASSERT_TRUE(packet->route_contract_count >= 3u);
    ASSERT_NOT_NULL(packet->readiness);
    ASSERT_TRUE(packet->readiness->promotion_ready);
    ASSERT_TRUE(readiness->promotion_ready);

    for (i = 0u; i < packet->public_capability_count; ++i) {
        if (strcmp(packet->public_capabilities[i], "finite_volume_foundation_commitment_ledger") == 0) {
            found_commitment_ledger = true;
            break;
        }
    }

    ASSERT_TRUE(found_commitment_ledger);
    PASS();
}

TEST(physics_fv_commitment_ledger_separates_public_and_internal_contracts) {
    const hala_physics_fv_foundation_commitment_ledger_t* ledger =
        hala_physics_fv_foundation_commitment_ledger();
    size_t i;
    bool found_exit_plan_binding = false;

    ASSERT_NOT_NULL(ledger);
    ASSERT_EQ(ledger->stage, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(ledger->public_external_bridge_count, 0u);
    ASSERT_EQ(ledger->internal_validation_external_bridge_count, 4u);
    ASSERT_EQ(
        ledger->public_capability_contract_count + ledger->internal_validation_capability_contract_count,
        hala_physics_fv_capability_contract_count());
    ASSERT_EQ(ledger->promotion_path_count, hala_physics_fv_capability_contract_count());
    ASSERT_TRUE(ledger->diagnostic_count >= 1u);
    ASSERT_EQ(
        strcmp(ledger->diagnostics[0].code, "HALA_PHYSICS_FV_COMMITMENT_LEDGER_READY"),
        0);

    for (i = 0u; i < ledger->promotion_path_count; ++i) {
        const hala_physics_fv_capability_promotion_path_t* path = &ledger->promotion_paths[i];
        if (strcmp(path->capability_id, "external_bridge_exit_plan") == 0) {
            ASSERT_EQ(path->current_commitment, HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION);
            ASSERT_EQ(strcmp(path->mainline_target, "first_usable_capability"), 0);
            ASSERT_EQ(path->promotion_rule_count, 1u);
            ASSERT_NOT_NULL(path->promotion_rule_ids);
            ASSERT_EQ(
                strcmp(path->promotion_rule_ids[0], "foundation_freeze_to_first_usable_capability"),
                0);
            found_exit_plan_binding = true;
        }
    }

    for (i = 1u; i < ledger->diagnostic_count; ++i) {
        const hala_physics_fv_commitment_diagnostic_t* diagnostic = &ledger->diagnostics[i];
        if (strcmp(diagnostic->code, "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND") == 0 &&
            diagnostic->context_entry_count >= 2u &&
            strcmp(diagnostic->context_entries[0].key, "capability_id") == 0 &&
            strcmp(diagnostic->context_entries[0].value, "external_bridge_exit_plan") == 0) {
            ASSERT_TRUE(false);
        }
    }

    ASSERT_TRUE(found_exit_plan_binding);
    PASS();
}

TEST(physics_fv_commitment_lookup_helpers_resolve_paths_and_diagnostics) {
    const hala_physics_fv_capability_promotion_path_t* path;
    const hala_physics_fv_commitment_diagnostic_t* diagnostic;

    ASSERT_EQ(
        hala_physics_fv_commitment_promotion_path_count(),
        hala_physics_fv_capability_contract_count());
    ASSERT_NOT_NULL(hala_physics_fv_commitment_promotion_path_at(0u));
    ASSERT_TRUE(hala_physics_fv_commitment_diagnostic_count() >= 2u);
    ASSERT_NOT_NULL(hala_physics_fv_commitment_diagnostic_at(0u));

    path = hala_physics_fv_commitment_promotion_path_find("external_bridge_exit_plan");
    ASSERT_NOT_NULL(path);
    ASSERT_EQ(path->current_commitment, HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(strcmp(path->mainline_target, "first_usable_capability"), 0);
    ASSERT_EQ(path->promotion_rule_count, 1u);
    ASSERT_NOT_NULL(path->promotion_rule_ids);
    ASSERT_EQ(
        strcmp(path->promotion_rule_ids[0], "foundation_freeze_to_first_usable_capability"),
        0);

    diagnostic = hala_physics_fv_commitment_diagnostic_find(
        "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
        "external_bridge_exit_plan");
    ASSERT_TRUE(diagnostic == NULL);

    ASSERT_TRUE(hala_physics_fv_commitment_promotion_path_find("") == NULL);
    ASSERT_TRUE(hala_physics_fv_commitment_promotion_path_find("missing_capability") == NULL);
    ASSERT_TRUE(hala_physics_fv_commitment_promotion_path_at(
        hala_physics_fv_commitment_promotion_path_count()) == NULL);
    ASSERT_TRUE(hala_physics_fv_commitment_diagnostic_find("", NULL) == NULL);
    ASSERT_TRUE(hala_physics_fv_commitment_diagnostic_find(
        "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND",
        "missing_capability") == NULL);
    ASSERT_TRUE(hala_physics_fv_commitment_diagnostic_at(
        hala_physics_fv_commitment_diagnostic_count()) == NULL);
    PASS();
}

TEST(physics_fv_workspace_entry_routes_and_public_samples_are_public) {
    hala_physics_fv_workspace_entry_t workspace;

    memset(&workspace, 0, sizeof(workspace));
    ASSERT_EQ(hala_physics_fv_workspace_entry_build(&workspace, true), HALA_OK);
    ASSERT_EQ(strcmp(workspace.entry_id, "workspace_entry.control_volume_finite_volume_framework"), 0);
    ASSERT_NOT_NULL(workspace.foundation_packet);
    ASSERT_EQ(workspace.route_contract_count, 3u);
    ASSERT_EQ(workspace.regression_sample_count, 3u);
    ASSERT_TRUE(workspace.route_contracts[0].public_route);
    ASSERT_EQ(strcmp(workspace.route_contracts[0].target, "unified_desktop_shell_workspace"), 0);
    ASSERT_TRUE(workspace.regression_samples[0].public_case);
    ASSERT_EQ(strcmp(workspace.regression_samples[0].sample_id, "teaching_scalar_transport_1d"), 0);
    hala_physics_fv_workspace_entry_reset(&workspace);
    PASS();
}

TEST(physics_fv_acceptance_and_result_packs_roundtrip_via_public_header) {
    hala_physics_fv_interpretation_report_t report;
    hala_physics_fv_result_object_pack_t result_pack;
    hala_physics_fv_field_cache_pack_t field_pack;

    memset(&report, 0, sizeof(report));
    memset(&result_pack, 0, sizeof(result_pack));
    memset(&field_pack, 0, sizeof(field_pack));

    ASSERT_NOT_NULL(hala_physics_fv_acceptance_case_find("teaching_scalar_transport_1d"));
    ASSERT_EQ(
        hala_physics_fv_run_acceptance_case_by_id("teaching_scalar_transport_1d", &report),
        HALA_OK);
    ASSERT_TRUE(report.functional_completeness);
    ASSERT_TRUE(report.numerical_stability);
    ASSERT_TRUE(report.performance_ceiling);
    ASSERT_EQ(
        hala_physics_fv_result_object_pack_build_for_sample(
            &result_pack,
            "teaching_scalar_transport_1d"),
        HALA_OK);
    ASSERT_EQ(
        hala_physics_fv_field_cache_pack_build_for_sample(
            &field_pack,
            "teaching_scalar_transport_1d"),
        HALA_OK);
    ASSERT_TRUE(result_pack.result_cell_count > 0u);
    ASSERT_TRUE(field_pack.face_update_count >= field_pack.baseline_face_updates);
    ASSERT_TRUE(field_pack.throughput_ratio >= 1.0);

    hala_physics_fv_field_cache_pack_reset(&field_pack);
    hala_physics_fv_result_object_pack_reset(&result_pack);
    PASS();
}

TEST(physics_fv_sample_entrypoints_support_by_id_and_missing_inputs) {
    hala_physics_fv_interpretation_report_t report;
    hala_physics_fv_result_object_pack_t result_pack;
    hala_physics_fv_field_cache_pack_t field_pack;

    memset(&report, 0, sizeof(report));
    memset(&result_pack, 0, sizeof(result_pack));
    memset(&field_pack, 0, sizeof(field_pack));

    ASSERT_EQ(
        hala_physics_fv_run_acceptance_case_by_id(
            "research_mesh_import_boundary_reproduction",
            &report),
        HALA_OK);
    ASSERT_EQ(strcmp(report.control_volume_id, "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_TRUE(report.functional_completeness);
    ASSERT_TRUE(report.numerical_stability);
    ASSERT_TRUE(report.performance_ceiling);

    ASSERT_EQ(
        hala_physics_fv_result_object_pack_build_for_sample(
            &result_pack,
            "research_mesh_import_boundary_reproduction"),
        HALA_OK);
    ASSERT_EQ(
        hala_physics_fv_field_cache_pack_build_for_sample(
            &field_pack,
            "research_mesh_import_boundary_reproduction"),
        HALA_OK);
    ASSERT_EQ(
        strcmp(
            result_pack.sample_id,
            "research_mesh_import_boundary_reproduction"),
        0);
    ASSERT_EQ(
        strcmp(
            field_pack.sample_id,
            "research_mesh_import_boundary_reproduction"),
        0);
    ASSERT_TRUE(result_pack.result_preview_count > 0u);
    ASSERT_TRUE(field_pack.discretization_record.cell_count > 0u);

    ASSERT_EQ(
        hala_physics_fv_run_acceptance_case_by_id("missing_case", &report),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_result_object_pack_build_for_sample(&result_pack, "missing_case"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_field_cache_pack_build_for_sample(&field_pack, "missing_case"),
        HALA_ERR_INVALID_ARG);

    hala_physics_fv_field_cache_pack_reset(&field_pack);
    hala_physics_fv_result_object_pack_reset(&result_pack);
    PASS();
}

TEST(physics_fv_metadata_and_pack_finders_resolve_frozen_samples) {
    const hala_physics_fv_bridge_policy_t* bridge_policy;
    hala_physics_fv_result_object_pack_t result_pack;
    hala_physics_fv_field_cache_pack_t field_pack;
    hala_physics_fv_regression_sample_pack_t regression_pack;
    hala_physics_fv_result_object_pack_t missing_result_pack;
    hala_physics_fv_field_cache_pack_t missing_field_pack;
    hala_physics_fv_regression_sample_pack_t missing_regression_pack;

    memset(&result_pack, 0, sizeof(result_pack));
    memset(&field_pack, 0, sizeof(field_pack));
    memset(&regression_pack, 0, sizeof(regression_pack));
    memset(&missing_result_pack, 0, sizeof(missing_result_pack));
    memset(&missing_field_pack, 0, sizeof(missing_field_pack));
    memset(&missing_regression_pack, 0, sizeof(missing_regression_pack));

    bridge_policy = hala_physics_fv_bridge_policy_find("openfoam_threshold_bridge");
    ASSERT_NOT_NULL(bridge_policy);
    ASSERT_EQ(strcmp(bridge_policy->bridge_id, "openfoam_threshold_bridge"), 0);
    ASSERT_EQ(strcmp(bridge_policy->policy, "capability_bar_and_template_reference_only"), 0);
    ASSERT_TRUE(
        hala_physics_fv_bridge_policy_find("openfoam") == bridge_policy);
    ASSERT_TRUE(
        hala_physics_fv_bridge_policy_find("mesh_format_bridge") ==
        hala_physics_fv_bridge_policy_find("mesh_format_ingress_bridge"));

    ASSERT_EQ(
        hala_physics_fv_result_object_pack_find(
            &result_pack,
            "research_mesh_import_boundary_reproduction"),
        HALA_OK);
    ASSERT_EQ(strcmp(result_pack.sample_id, "research_mesh_import_boundary_reproduction"), 0);

    ASSERT_EQ(
        hala_physics_fv_field_cache_pack_find(
            &field_pack,
            "industrial_regression_mixing_channel"),
        HALA_OK);
    ASSERT_EQ(strcmp(field_pack.hardware_lane, "c_reference"), 0);

    ASSERT_EQ(
        hala_physics_fv_regression_sample_pack_find(
            &regression_pack,
            "teaching_scalar_transport_1d"),
        HALA_OK);
    ASSERT_EQ(
        strcmp(
            regression_pack.reference_profile,
            "ansys_fluent_workflow_reference"),
        0);
    ASSERT_TRUE(regression_pack.public_case);

    ASSERT_EQ(
        hala_physics_fv_result_object_pack_find(&missing_result_pack, "missing_sample"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_field_cache_pack_find(&missing_field_pack, "missing_sample"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_regression_sample_pack_find(
            &missing_regression_pack,
            "missing_sample"),
        HALA_ERR_INVALID_ARG);

    hala_physics_fv_regression_sample_pack_reset(&regression_pack);
    hala_physics_fv_field_cache_pack_reset(&field_pack);
    hala_physics_fv_result_object_pack_reset(&result_pack);
    PASS();
}

TEST(physics_fv_workflow_entrypoints_materialize_promoted_capabilities) {
    const hala_physics_fv_acceptance_case_t* teaching_case;
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t record;
    hala_physics_fv_interpretation_report_t report;

    memset(&control_volume, 0, sizeof(control_volume));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(&record, 0, sizeof(record));
    memset(&report, 0, sizeof(report));

    teaching_case = hala_physics_fv_acceptance_case_find("teaching_scalar_transport_1d");
    ASSERT_NOT_NULL(teaching_case);
    ASSERT_EQ(
        hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
            teaching_case,
            &control_volume,
            &record),
        HALA_OK);
    ASSERT_EQ(strcmp(control_volume.control_volume_id, "teaching_scalar_transport_1d"), 0);
    ASSERT_EQ(
        strcmp(
            control_volume.asset_path,
            "fluid_thermal_result_object_package/control_volume_object/teaching_scalar_transport_1d"),
        0);
    ASSERT_EQ(record.cell_count, teaching_case->cell_count);
    ASSERT_EQ(
        strcmp(
            record.asset_path,
            "solver_and_field_cache_package/discretization_record/teaching_scalar_transport_1d"),
        0);
    ASSERT_TRUE(record.updated_field[0] >= teaching_case->expected_minimum);
    hala_physics_fv_discretization_record_reset(&record);
    hala_physics_fv_control_volume_reset(&control_volume);

    ASSERT_EQ(
        hala_physics_fv_mesh_asset_and_material_loading_by_id(
            "research_mesh_import_boundary_reproduction",
            &control_volume,
            &flux_table),
        HALA_OK);
    ASSERT_EQ(
        strcmp(
            flux_table.control_volume_id,
            "research_mesh_import_boundary_reproduction"),
        0);
    ASSERT_EQ(
        strcmp(
            flux_table.asset_path,
            "solver_and_field_cache_package/flux_table/research_mesh_import_boundary_reproduction"),
        0);
    ASSERT_EQ(flux_table.face_count, control_volume.face_count);
    ASSERT_EQ(strcmp(flux_table.reconstruction_scheme, "upwind_two_point_flux"), 0);
    hala_physics_fv_flux_table_reset(&flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);

    ASSERT_EQ(
        hala_physics_fv_solver_strategy_and_turbulence_configuration_by_id(
            "industrial_regression_mixing_channel",
            &record,
            &report),
        HALA_OK);
    ASSERT_EQ(strcmp(record.control_volume_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_EQ(
        strcmp(
            report.asset_path,
            "fluid_thermal_result_object_package/interpretation_report/industrial_regression_mixing_channel"),
        0);
    ASSERT_EQ(
        strcmp(
            report.workflow_lane,
            "solver_strategy_and_turbulence_configuration"),
        0);
    ASSERT_TRUE(report.functional_completeness);
    ASSERT_TRUE(report.numerical_stability);
    ASSERT_TRUE(report.performance_ceiling);
    hala_physics_fv_discretization_record_reset(&record);
    PASS();
}

TEST(physics_fv_workflow_entrypoints_reject_missing_cases) {
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t record;
    hala_physics_fv_interpretation_report_t report;

    memset(&control_volume, 0, sizeof(control_volume));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(&record, 0, sizeof(record));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_physics_fv_fluid_object_modeling_and_boundary_confirmation_by_id(
            "missing_case",
            &control_volume,
            &record),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_mesh_asset_and_material_loading_by_id(
            "missing_case",
            &control_volume,
            &flux_table),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_solver_strategy_and_turbulence_configuration_by_id(
            "missing_case",
            &record,
            &report),
        HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(physics_fv_performance_profiles_are_typed_and_queryable) {
    const hala_physics_fv_face_update_baseline_t* baseline;
    const hala_physics_fv_hardware_promotion_evaluation_t* evaluation;
    const hala_physics_fv_performance_metric_t* baseline_metric;
    const hala_physics_fv_hardware_promotion_candidate_t* candidate;

    baseline = hala_physics_fv_face_update_baseline();
    evaluation = hala_physics_fv_hardware_promotion_evaluation();

    ASSERT_NOT_NULL(baseline);
    ASSERT_NOT_NULL(evaluation);
    ASSERT_EQ(strcmp(baseline->packet_id, "P1-PHYSICS-FV-FACE-UPDATE-BASELINE-001"), 0);
    ASSERT_EQ(baseline->stage, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    ASSERT_TRUE(baseline->baseline_metric_count >= 3u);
    ASSERT_EQ(baseline->runtime_alignment_count, 5u);

    baseline_metric =
        hala_physics_fv_face_update_baseline_metric_find("face_updates_per_second");
    ASSERT_NOT_NULL(baseline_metric);
    ASSERT_EQ(strcmp(baseline_metric->workflow_id, "solver_strategy_and_turbulence_configuration"), 0);
    ASSERT_TRUE(baseline_metric->value > 1000000.0);
    ASSERT_EQ(hala_physics_fv_face_update_baseline_metric_at(99u), NULL);

    ASSERT_EQ(strcmp(evaluation->packet_id, "P1-PHYSICS-FV-HARDWARE-EVAL-001"), 0);
    ASSERT_EQ(evaluation->stage, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    ASSERT_TRUE(evaluation->promotion_candidate_count >= 3u);

    candidate =
        hala_physics_fv_hardware_promotion_candidate_find(
            "cuda_field_solve_postprocess_evaluation");
    ASSERT_NOT_NULL(candidate);
    ASSERT_EQ(strcmp(candidate->baseline_metric_id, "field_cache_pack_builds_per_second"), 0);
    ASSERT_TRUE(candidate->candidate_value > candidate->baseline_value);
    ASSERT_TRUE(candidate->user_visible_gain_required);
    ASSERT_EQ(hala_physics_fv_hardware_promotion_candidate_at(99u), NULL);
    PASS();
}

TEST(physics_fv_asset_catalog_exposes_frozen_snapshots) {
    const hala_physics_fv_asset_record_t* foundation_asset;
    const hala_physics_fv_asset_record_t* workspace_asset;
    const hala_physics_fv_asset_record_t* manifest_asset;

    ASSERT_EQ(hala_physics_fv_asset_count(), 8u);

    foundation_asset = hala_physics_fv_asset_find("foundation_packet");
    workspace_asset = hala_physics_fv_asset_find("workspace_entry");
    manifest_asset = hala_physics_fv_asset_find("finite_volume_foundation_freeze_manifest");

    ASSERT_NOT_NULL(foundation_asset);
    ASSERT_NOT_NULL(workspace_asset);
    ASSERT_NOT_NULL(manifest_asset);
    ASSERT_TRUE(foundation_asset->payload_size > 0u);
    ASSERT_TRUE(workspace_asset->payload_size > 0u);
    ASSERT_TRUE(manifest_asset->payload_size > 0u);
    ASSERT_TRUE(strstr(foundation_asset->payload_json, "\"readiness\"") != NULL);
    ASSERT_TRUE(strstr(workspace_asset->payload_json, "\"entry_id\"") != NULL);
    ASSERT_TRUE(strstr(manifest_asset->payload_json, "\"promotion_rules\"") != NULL);
    ASSERT_EQ(hala_physics_fv_asset_at(99u), NULL);
    ASSERT_EQ(hala_physics_fv_asset_find("missing_asset"), NULL);
    PASS();
}

TEST(physics_fv_foundation_asset_helpers_resolve_documents_and_status) {
    const hala_physics_fv_asset_record_t* foundation_asset;
    hala_physics_fv_foundation_asset_status_t status;
    char* buffer;
    size_t payload_len = 0u;

    foundation_asset = hala_physics_fv_asset_find("foundation_packet");
    ASSERT_NOT_NULL(foundation_asset);
    ASSERT_TRUE(foundation_asset->payload_size > 0u);

    buffer = (char*)hala_alloc(foundation_asset->payload_size + 1u);
    ASSERT_NOT_NULL(buffer);

    ASSERT_EQ(
        hala_physics_fv_foundation_asset_document_read(
            "foundation_packet",
            NULL,
            buffer,
            foundation_asset->payload_size + 1u,
            &payload_len),
        HALA_OK);
    ASSERT_EQ(payload_len, foundation_asset->payload_size);
    ASSERT_TRUE(strstr(buffer, "\"readiness\"") != NULL);

    memset(&status, 0, sizeof(status));
    ASSERT_EQ(
        hala_physics_fv_foundation_asset_status(
            "foundation_packet.json",
            NULL,
            &status),
        HALA_OK);
    ASSERT_EQ(strcmp(status.asset_id, "foundation_packet"), 0);
    ASSERT_EQ(strcmp(status.asset_path, "foundation_packet.json"), 0);
    ASSERT_TRUE(status.exists);
    ASSERT_TRUE(status.in_sync);
    ASSERT_EQ(status.drift_field_count, 0u);
    ASSERT_TRUE(strstr(status.resolved_path, "rsrc/hala-physics/foundation_packet.json") != NULL);

    memset(&status, 0, sizeof(status));
    ASSERT_EQ(
        hala_physics_fv_foundation_asset_status(
            "assets/control_volume_finite_volume_foundation_freeze.json",
            NULL,
            &status),
        HALA_OK);
    ASSERT_EQ(strcmp(status.asset_id, "finite_volume_foundation_freeze_manifest"), 0);
    ASSERT_TRUE(status.exists);
    ASSERT_TRUE(status.in_sync);

    ASSERT_EQ(
        hala_physics_fv_foundation_asset_document_read(
            "missing_asset",
            NULL,
            buffer,
            foundation_asset->payload_size + 1u,
            &payload_len),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_foundation_asset_status(
            "missing_asset",
            NULL,
            &status),
        HALA_ERR_INVALID_ARG);

    hala_free(buffer);
    PASS();
}

TEST(physics_fv_topic_shell_helpers_group_workflow_boundaries) {
    const hala_physics_fv_topic_shell_t* mesh_shell;
    const hala_physics_fv_topic_shell_t* mesh_shell_by_path;
    const hala_physics_fv_topic_shell_t* solver_shell;

    ASSERT_EQ(hala_physics_fv_topic_shell_count(), 3u);
    ASSERT_EQ(hala_physics_fv_topic_shell_at(99u), NULL);

    mesh_shell = hala_physics_fv_topic_shell_find("mesh_asset_and_material_loading");
    ASSERT_NOT_NULL(mesh_shell);
    ASSERT_EQ(mesh_shell->topic_order, 2u);
    ASSERT_EQ(mesh_shell->stage, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(
        strcmp(mesh_shell->asset_path, "topic_shells/mesh_asset_and_material_loading/foundation_freeze.json"),
        0);
    ASSERT_NOT_NULL(mesh_shell->workflow);
    ASSERT_EQ(strcmp(mesh_shell->workflow->workflow_id, "mesh_asset_and_material_loading"), 0);

    mesh_shell_by_path = hala_physics_fv_topic_shell_find_by_asset_path(
        "rsrc/hala-physics/topic_shells/mesh_asset_and_material_loading/foundation_freeze.json");
    ASSERT_NOT_NULL(mesh_shell_by_path);
    ASSERT_EQ(strcmp(mesh_shell_by_path->topic_id, mesh_shell->topic_id), 0);

    ASSERT_EQ(mesh_shell->template_id_count, 1u);
    ASSERT_EQ(strcmp(mesh_shell->template_ids[0], "mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(mesh_shell->sample_id_count, 1u);
    ASSERT_EQ(strcmp(mesh_shell->sample_ids[0], "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(mesh_shell->acceptance_case_count, 1u);
    ASSERT_EQ(
        strcmp(mesh_shell->acceptance_cases[0]->case_id, "research_mesh_import_boundary_reproduction"),
        0);
    ASSERT_EQ(mesh_shell->stage_deliverable_count, 1u);
    ASSERT_EQ(strcmp(mesh_shell->stage_deliverables[0]->deliverable_id, "foundation_public_samples"), 0);
    ASSERT_EQ(mesh_shell->relationship_contract_count, 1u);
    ASSERT_EQ(
        strcmp(mesh_shell->relationship_contracts[0]->relation_id, "workflow_mesh_asset_and_material_loading"),
        0);
    ASSERT_EQ(mesh_shell->route_contract_count, 2u);
    ASSERT_EQ(strcmp(mesh_shell->route_contracts[0]->target, "unified_task_scheduler"), 0);
    ASSERT_EQ(strcmp(mesh_shell->route_contracts[1]->target, "unified_project_engineering_space"), 0);
    ASSERT_EQ(mesh_shell->whole_machine_target_count, 2u);
    ASSERT_EQ(mesh_shell->package_integration_target_count, 4u);
    ASSERT_EQ(mesh_shell->integration_target_count, 6u);

    solver_shell = hala_physics_fv_topic_shell_find_by_asset_path(
        "topic_shells\\solver_strategy_and_turbulence_configuration\\foundation_freeze");
    ASSERT_NOT_NULL(solver_shell);
    ASSERT_EQ(solver_shell->acceptance_case_count, 3u);
    ASSERT_EQ(solver_shell->sample_id_count, 1u);
    ASSERT_EQ(strcmp(solver_shell->sample_ids[0], "industrial_regression_mixing_channel"), 0);
    ASSERT_EQ(solver_shell->route_contract_count, 3u);
    ASSERT_EQ(solver_shell->whole_machine_target_count, 3u);

    ASSERT_EQ(hala_physics_fv_topic_shell_find("missing_topic_shell"), NULL);
    ASSERT_EQ(
        hala_physics_fv_topic_shell_find_by_asset_path("topic_shells/missing_topic_shell/foundation_freeze.json"),
        NULL);
    PASS();
}

TEST(physics_fv_pack_asset_path_helpers_resolve_frozen_samples) {
    hala_physics_fv_result_object_pack_t result_pack;
    hala_physics_fv_field_cache_pack_t field_pack;
    hala_physics_fv_regression_sample_pack_t regression_pack;

    memset(&result_pack, 0, sizeof(result_pack));
    memset(&field_pack, 0, sizeof(field_pack));
    memset(&regression_pack, 0, sizeof(regression_pack));

    ASSERT_EQ(
        hala_physics_fv_result_object_pack_find_by_asset_path(
            &result_pack,
            "fluid_thermal_result_object_package/result_object_pack/teaching_scalar_transport_1d.json"),
        HALA_OK);
    ASSERT_EQ(strcmp(result_pack.sample_id, "teaching_scalar_transport_1d"), 0);

    ASSERT_EQ(
        hala_physics_fv_field_cache_pack_find_by_asset_path(
            &field_pack,
            "solver_and_field_cache_package\\field_cache_pack\\industrial_regression_mixing_channel"),
        HALA_OK);
    ASSERT_EQ(strcmp(field_pack.sample_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_EQ(strcmp(field_pack.hardware_lane, "c_reference"), 0);

    ASSERT_EQ(
        hala_physics_fv_regression_sample_pack_find_by_asset_path(
            &regression_pack,
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/research_mesh_import_boundary_reproduction"),
        HALA_OK);
    ASSERT_EQ(strcmp(regression_pack.sample_id, "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(
        strcmp(
            regression_pack.reference_profile,
            "openfoam_capability_threshold"),
        0);

    ASSERT_EQ(
        hala_physics_fv_result_object_pack_find_by_asset_path(
            &result_pack,
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_regression_sample_pack_find_by_asset_path(
            &regression_pack,
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/missing_sample"),
        HALA_ERR_INVALID_ARG);

    hala_physics_fv_regression_sample_pack_reset(&regression_pack);
    hala_physics_fv_field_cache_pack_reset(&field_pack);
    hala_physics_fv_result_object_pack_reset(&result_pack);
    PASS();
}

TEST(physics_fv_contract_asset_path_helpers_resolve_typed_records) {
    const hala_physics_fv_formal_object_t* formal_object;
    const hala_physics_fv_template_asset_t* template_asset;
    const hala_physics_fv_stage_deliverable_t* stage_deliverable;

    formal_object = hala_physics_fv_formal_object_find_by_asset_path(
        "fluid_thermal_result_object_package/control_volume_object.json");
    ASSERT_NOT_NULL(formal_object);
    ASSERT_EQ(strcmp(formal_object->object_id, "control_volume_object"), 0);

    template_asset = hala_physics_fv_template_asset_find_by_asset_path(
        "rsrc/hala-physics/research_samples/mesh_import_boundary_reproduction.json");
    ASSERT_NOT_NULL(template_asset);
    ASSERT_EQ(strcmp(template_asset->template_id, "mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(strcmp(template_asset->workflow_id, "mesh_asset_and_material_loading"), 0);

    stage_deliverable = hala_physics_fv_stage_deliverable_find_by_asset_path(
        "performance_profiles/foundation_frozen_face_update_baseline");
    ASSERT_NOT_NULL(stage_deliverable);
    ASSERT_EQ(strcmp(stage_deliverable->deliverable_id, "foundation_performance_baseline"), 0);

    stage_deliverable = hala_physics_fv_stage_deliverable_find_by_asset_path(
        "assets/control_volume_finite_volume_foundation_freeze.json");
    ASSERT_NOT_NULL(stage_deliverable);
    ASSERT_EQ(strcmp(stage_deliverable->deliverable_id, "foundation_reference_documentation"), 0);

    ASSERT_EQ(hala_physics_fv_formal_object_find_by_asset_path("missing_asset"), NULL);
    ASSERT_EQ(
        hala_physics_fv_template_asset_find_by_asset_path(
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d"),
        NULL);
    ASSERT_EQ(
        hala_physics_fv_stage_deliverable_find_by_asset_path("missing_foundation_asset"),
        NULL);
    PASS();
}

TEST(physics_fv_object_asset_path_helpers_resolve_frozen_objects) {
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t record;
    hala_physics_fv_interpretation_report_t report;

    memset(&control_volume, 0, sizeof(control_volume));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(&record, 0, sizeof(record));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_physics_fv_control_volume_object_find_by_asset_path(
            &control_volume,
            "fluid_thermal_result_object_package/control_volume_object/teaching_scalar_transport_1d.json"),
        HALA_OK);
    ASSERT_EQ(strcmp(control_volume.control_volume_id, "teaching_scalar_transport_1d"), 0);
    ASSERT_EQ(
        strcmp(
            control_volume.asset_path,
            "fluid_thermal_result_object_package/control_volume_object/teaching_scalar_transport_1d"),
        0);
    ASSERT_EQ(control_volume.face_count, 5u);

    ASSERT_EQ(
        hala_physics_fv_flux_table_find_by_asset_path(
            &flux_table,
            "solver_and_field_cache_package/flux_table/research_mesh_import_boundary_reproduction"),
        HALA_OK);
    ASSERT_EQ(strcmp(flux_table.control_volume_id, "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(
        strcmp(
            flux_table.asset_path,
            "solver_and_field_cache_package/flux_table/research_mesh_import_boundary_reproduction"),
        0);
    ASSERT_EQ(flux_table.face_count, 6u);

    ASSERT_EQ(
        hala_physics_fv_discretization_record_find_by_asset_path(
            &record,
            "solver_and_field_cache_package/discretization_record/industrial_regression_mixing_channel"),
        HALA_OK);
    ASSERT_EQ(strcmp(record.control_volume_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_EQ(
        strcmp(
            record.asset_path,
            "solver_and_field_cache_package/discretization_record/industrial_regression_mixing_channel"),
        0);
    ASSERT_EQ(record.cell_count, 6u);

    ASSERT_EQ(
        hala_physics_fv_interpretation_report_find_by_asset_path(
            &report,
            "fluid_thermal_result_object_package/interpretation_report/industrial_regression_mixing_channel"),
        HALA_OK);
    ASSERT_EQ(strcmp(report.control_volume_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_EQ(
        strcmp(
            report.asset_path,
            "fluid_thermal_result_object_package/interpretation_report/industrial_regression_mixing_channel"),
        0);
    ASSERT_TRUE(report.functional_completeness);
    ASSERT_TRUE(report.numerical_stability);
    ASSERT_TRUE(report.performance_ceiling);

    ASSERT_EQ(
        hala_physics_fv_control_volume_object_find_by_asset_path(
            &control_volume,
            "solver_and_field_cache_package/field_cache_pack/teaching_scalar_transport_1d"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_flux_table_find_by_asset_path(
            &flux_table,
            "fluid_thermal_result_object_package/control_volume_object/teaching_scalar_transport_1d"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_discretization_record_find_by_asset_path(
            &record,
            "solver_and_field_cache_package/flux_table/industrial_regression_mixing_channel"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_interpretation_report_find_by_asset_path(
            &report,
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/industrial_regression_mixing_channel"),
        HALA_ERR_INVALID_ARG);

    hala_physics_fv_discretization_record_reset(&record);
    hala_physics_fv_flux_table_reset(&flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);
    PASS();
}

TEST(physics_fv_object_find_helpers_resolve_frozen_samples) {
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t record;
    hala_physics_fv_interpretation_report_t report;

    memset(&control_volume, 0, sizeof(control_volume));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(&record, 0, sizeof(record));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_physics_fv_control_volume_object_find(
            &control_volume,
            "teaching_scalar_transport_1d"),
        HALA_OK);
    ASSERT_EQ(strcmp(control_volume.control_volume_id, "teaching_scalar_transport_1d"), 0);
    ASSERT_EQ(control_volume.face_count, 5u);

    ASSERT_EQ(
        hala_physics_fv_flux_table_find(
            &flux_table,
            "research_mesh_import_boundary_reproduction"),
        HALA_OK);
    ASSERT_EQ(strcmp(flux_table.control_volume_id, "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(flux_table.face_count, 6u);

    ASSERT_EQ(
        hala_physics_fv_discretization_record_find(
            &record,
            "industrial_regression_mixing_channel"),
        HALA_OK);
    ASSERT_EQ(strcmp(record.control_volume_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_EQ(record.cell_count, 6u);

    ASSERT_EQ(
        hala_physics_fv_interpretation_report_find(
            &report,
            "industrial_regression_mixing_channel"),
        HALA_OK);
    ASSERT_EQ(strcmp(report.control_volume_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_TRUE(report.functional_completeness);
    ASSERT_TRUE(report.numerical_stability);
    ASSERT_TRUE(report.performance_ceiling);

    ASSERT_EQ(
        hala_physics_fv_control_volume_object_find(
            &control_volume,
            "missing_sample"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_flux_table_find(
            &flux_table,
            "missing_sample"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_discretization_record_find(
            &record,
            "missing_sample"),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_physics_fv_interpretation_report_find(
            &report,
            "missing_sample"),
        HALA_ERR_INVALID_ARG);

    hala_physics_fv_discretization_record_reset(&record);
    hala_physics_fv_flux_table_reset(&flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);
    PASS();
}

TEST(physics_fv_foundation_manifest_builds_live_bundle) {
    hala_physics_fv_foundation_manifest_t manifest;

    memset(&manifest, 0, sizeof(manifest));
    ASSERT_EQ(hala_physics_fv_foundation_manifest_build(&manifest), HALA_OK);
    ASSERT_NOT_NULL(manifest.foundation_packet);
    ASSERT_NOT_NULL(manifest.face_update_baseline);
    ASSERT_NOT_NULL(manifest.hardware_promotion_evaluation);
    ASSERT_EQ(strcmp(manifest.workspace_entry.entry_id, "workspace_entry.control_volume_finite_volume_framework"), 0);
    ASSERT_EQ(manifest.topic_shell_count, hala_physics_fv_topic_shell_count());
    ASSERT_NOT_NULL(manifest.topic_shells);
    ASSERT_EQ(strcmp(manifest.topic_shells[1].topic_id, "mesh_asset_and_material_loading"), 0);
    ASSERT_EQ(strcmp(manifest.topic_shells[1].sample_ids[0], "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(manifest.topic_shells[2].whole_machine_target_count, 3u);
    ASSERT_EQ(manifest.result_object_pack_count, hala_physics_fv_acceptance_case_count());
    ASSERT_EQ(manifest.field_cache_pack_count, hala_physics_fv_acceptance_case_count());
    ASSERT_EQ(manifest.regression_sample_pack_count, hala_physics_fv_acceptance_case_count());
    ASSERT_EQ(manifest.public_sample_id_count, 3u);
    ASSERT_EQ(manifest.asset_count, 8u);
    ASSERT_EQ(manifest.integration_target_count, 6u);
    ASSERT_TRUE(manifest.asset_path_count >= 8u);
    ASSERT_EQ(strcmp(manifest.public_sample_ids[0], "teaching_scalar_transport_1d"), 0);
    ASSERT_EQ(strcmp(manifest.result_object_packs[1].sample_id, "research_mesh_import_boundary_reproduction"), 0);
    ASSERT_EQ(strcmp(manifest.field_cache_packs[2].sample_id, "industrial_regression_mixing_channel"), 0);
    ASSERT_TRUE(strstr(manifest.assets[1].payload_json, "\"readiness\"") != NULL);
    ASSERT_TRUE(manifest.diagnostic_count >= 3u);
    hala_physics_fv_foundation_manifest_reset(&manifest);
    PASS();
}

TEST(physics_fv_foundation_freeze_contract_report_closes_c_entrypoint) {
    const hala_physics_fv_foundation_freeze_contract_report_t* report =
        hala_physics_fv_foundation_freeze_contract_report(NULL);

    ASSERT_NOT_NULL(report);
    ASSERT_EQ(strcmp(report->gate_id, "foundation_freeze_contract"), 0);
    ASSERT_EQ(report->stage, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(strcmp(report->foundation_packet_id, HALA_PHYSICS_FV_FOUNDATION_PACKET_ID), 0);
    ASSERT_TRUE(report->passes);
    ASSERT_TRUE(report->promotion_ready);
    ASSERT_TRUE(report->asset_sync_passes);
    ASSERT_TRUE(report->object_instance_load_passes);
    ASSERT_TRUE(report->workspace_route_passes);
    ASSERT_TRUE(report->acceptance_sample_passes);
    ASSERT_NOT_NULL(report->readiness);
    ASSERT_TRUE(report->readiness->promotion_ready);
    ASSERT_EQ(report->sample_count, hala_physics_fv_acceptance_case_count());
    ASSERT_EQ(report->public_sample_count, report->sample_count);
    ASSERT_EQ(report->formal_object_kind_count, 4u);
    ASSERT_EQ(report->object_instance_count, report->sample_count * report->formal_object_kind_count);
    ASSERT_EQ(report->loadable_object_instance_count, report->object_instance_count);
    ASSERT_EQ(report->asset_count, hala_physics_fv_asset_count());
    ASSERT_EQ(report->asset_in_sync_count, report->asset_count);
    ASSERT_EQ(report->asset_missing_count, 0u);
    ASSERT_EQ(report->asset_drift_count, 0u);
    ASSERT_EQ(report->route_contract_count, 3u);
    ASSERT_EQ(report->whole_machine_target_count, 3u);
    ASSERT_TRUE(report->package_target_count >= 3u);
    ASSERT_EQ(report->topic_shell_count, hala_physics_fv_topic_shell_count());
    ASSERT_TRUE(report->diagnostic_count >= 5u);
    ASSERT_EQ(
        strcmp(
            report->diagnostics[report->diagnostic_count - 1u],
            "HALA_PHYSICS_FV_FOUNDATION_FREEZE_CONTRACT_READY"),
        0);
    PASS();
}

TEST(physics_fv_foundation_manifest_flows_through_shared_memory_stats) {
    hala_physics_fv_foundation_manifest_t manifest;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(&manifest, 0, sizeof(manifest));
    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(hala_physics_fv_foundation_manifest_build(&manifest), HALA_OK);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_physics_fv_foundation_manifest_reset(&manifest);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_physics_finite_volume");
    RUN_TEST(physics_fv_foundation_packet_is_public_and_quantified);
    RUN_TEST(physics_fv_commitment_ledger_separates_public_and_internal_contracts);
    RUN_TEST(physics_fv_commitment_lookup_helpers_resolve_paths_and_diagnostics);
    RUN_TEST(physics_fv_workspace_entry_routes_and_public_samples_are_public);
    RUN_TEST(physics_fv_acceptance_and_result_packs_roundtrip_via_public_header);
    RUN_TEST(physics_fv_sample_entrypoints_support_by_id_and_missing_inputs);
    RUN_TEST(physics_fv_metadata_and_pack_finders_resolve_frozen_samples);
    RUN_TEST(physics_fv_workflow_entrypoints_materialize_promoted_capabilities);
    RUN_TEST(physics_fv_workflow_entrypoints_reject_missing_cases);
    RUN_TEST(physics_fv_performance_profiles_are_typed_and_queryable);
    RUN_TEST(physics_fv_asset_catalog_exposes_frozen_snapshots);
    RUN_TEST(physics_fv_foundation_asset_helpers_resolve_documents_and_status);
    RUN_TEST(physics_fv_topic_shell_helpers_group_workflow_boundaries);
    RUN_TEST(physics_fv_pack_asset_path_helpers_resolve_frozen_samples);
    RUN_TEST(physics_fv_contract_asset_path_helpers_resolve_typed_records);
    RUN_TEST(physics_fv_object_asset_path_helpers_resolve_frozen_objects);
    RUN_TEST(physics_fv_object_find_helpers_resolve_frozen_samples);
    RUN_TEST(physics_fv_foundation_manifest_builds_live_bundle);
    RUN_TEST(physics_fv_foundation_freeze_contract_report_closes_c_entrypoint);
    RUN_TEST(physics_fv_foundation_manifest_flows_through_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
