#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_circuit.h"
#include "../../include/hala_memory.h"

#include "../../tests/hala_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hala_circuit_test_file_exists(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    fclose(file);
    return 1;
}

static int hala_circuit_test_file_contains(const char* path, const char* needle) {
    FILE* file;
    char* text = NULL;
    long size = 0;
    size_t read_count;
    int contains = 0;

    if (path == NULL || needle == NULL) {
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    size = ftell(file);
    if (size < 0) {
        fclose(file);
        return 0;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    text = (char*)malloc((size_t)size + 1u);
    if (text == NULL) {
        fclose(file);
        return 0;
    }
    read_count = fread(text, 1u, (size_t)size, file);
    fclose(file);
    text[read_count] = '\0';
    contains = strstr(text, needle) != NULL;
    free(text);
    return contains;
}

static int hala_circuit_test_file_equals_text(const char* path, const char* expected) {
    FILE* file;
    char* text = NULL;
    long size = 0;
    size_t read_count;
    int matches = 0;

    if (path == NULL || expected == NULL) {
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    size = ftell(file);
    if (size < 0) {
        fclose(file);
        return 0;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    text = (char*)malloc((size_t)size + 1u);
    if (text == NULL) {
        fclose(file);
        return 0;
    }
    read_count = fread(text, 1u, (size_t)size, file);
    fclose(file);
    text[read_count] = '\0';
    matches = strcmp(text, expected) == 0;
    free(text);
    return matches;
}

static int hala_circuit_test_write_text_file(const char* path, const char* text) {
    FILE* file;
    size_t length;

    if (path == NULL || text == NULL) {
        return 0;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        return 0;
    }
    length = strlen(text);
    if (length > 0u && fwrite(text, 1u, length, file) != length) {
        fclose(file);
        return 0;
    }
    return fclose(file) == 0;
}

TEST(circuit_schematic_foundation_manifest_is_public_and_quantified) {
    hala_circuit_foundation_manifest_t manifest;

    memset(&manifest, 0, sizeof(manifest));
    hala_circuit_foundation_manifest_init(&manifest);

    ASSERT_EQ(hala_circuit_foundation_manifest_build(&manifest), HALA_OK);
    ASSERT_EQ(strcmp(manifest.packet_id, "P1-CIRCUIT-SCHEMATIC-001"), 0);
    ASSERT_EQ(strcmp(manifest.stage_name, "foundation_frozen"), 0);
    ASSERT_EQ(
        strcmp(manifest.workspace_entry_id, "workspace_entry.circuit_schematic_modeling_foundation"),
        0);
    ASSERT_TRUE(manifest.public_capability_count >= 8u);
    ASSERT_TRUE(manifest.internal_validation_capability_count >= 4u);
    ASSERT_EQ(manifest.integration_target_count, 3u);
    ASSERT_EQ(manifest.reference_profile_count, 3u);
    ASSERT_EQ(manifest.shared_foundation_alignment_count, 5u);
    ASSERT_EQ(manifest.reference_alignment_count, 3u);
    ASSERT_EQ(manifest.external_bridge_count, 3u);
    ASSERT_EQ(manifest.hardware_evaluation_lane_count, 3u);
    ASSERT_EQ(manifest.asset_path_count, 10u);
    ASSERT_EQ(
        strcmp(
            manifest.external_bridge_policy.replacement_phase,
            "first_usable_capability"),
        0);
    ASSERT_EQ(strcmp(manifest.external_bridges[0].bridge_id, "ltspice_workflow_reference"), 0);
    ASSERT_EQ(
        strcmp(
            manifest.hardware_evaluation_lanes[2],
            "cuda_parameter_scan_and_waveform_postprocess_evaluation"),
        0);
    ASSERT_EQ(manifest.object_semantic_count, HALA_CIRCUIT_FOUNDATION_OBJECT_MAX);
    ASSERT_EQ(manifest.parameter_semantic_count, HALA_CIRCUIT_FOUNDATION_PARAMETER_MAX);
    ASSERT_EQ(manifest.result_rule_count, HALA_CIRCUIT_FOUNDATION_RULE_MAX);
    PASS();
}

TEST(circuit_schematic_foundation_manifest_exposes_capability_commitment_lookup) {
    hala_circuit_foundation_manifest_t manifest;
    const hala_circuit_capability_commitment_t* public_capability;
    const hala_circuit_capability_commitment_t* internal_capability;

    memset(&manifest, 0, sizeof(manifest));
    hala_circuit_foundation_manifest_init(&manifest);

    ASSERT_EQ(hala_circuit_foundation_manifest_build(&manifest), HALA_OK);

    public_capability = hala_circuit_foundation_manifest_capability_commitment(
        &manifest,
        "formal_schematic_object");
    ASSERT_TRUE(public_capability != NULL);
    ASSERT_EQ(strcmp(public_capability->commitment, "public_mainline"), 0);
    ASSERT_EQ(strcmp(public_capability->promotion_stage, "foundation_frozen"), 0);
    ASSERT_EQ(public_capability->related_workflow_count, 3u);
    ASSERT_EQ(public_capability->integration_target_count, 3u);

    internal_capability = hala_circuit_foundation_manifest_capability_commitment(
        &manifest,
        "external_bridge_exit_plan");
    ASSERT_TRUE(internal_capability != NULL);
    ASSERT_EQ(strcmp(internal_capability->commitment, "internal_validation"), 0);
    ASSERT_EQ(strcmp(internal_capability->promotion_stage, "first_usable_capability"), 0);
    ASSERT_EQ(internal_capability->integration_target_count, 0u);

    ASSERT_TRUE(hala_circuit_foundation_manifest_capability_commitment(
                    &manifest,
                    "missing_capability") == NULL);
    ASSERT_TRUE(hala_circuit_foundation_manifest_capability_commitment(
                    NULL,
                    "formal_schematic_object") == NULL);
    PASS();
}

TEST(circuit_schematic_foundation_manifest_exposes_external_bridge_lookup) {
    hala_circuit_foundation_manifest_t manifest;
    const hala_circuit_foundation_external_bridge_t* internal_bridge;
    const hala_circuit_foundation_external_bridge_t* threshold_bridge;

    memset(&manifest, 0, sizeof(manifest));
    hala_circuit_foundation_manifest_init(&manifest);

    ASSERT_EQ(hala_circuit_foundation_manifest_build(&manifest), HALA_OK);

    internal_bridge = hala_circuit_foundation_manifest_external_bridge(
        &manifest,
        "ltspice_workflow_reference");
    ASSERT_TRUE(internal_bridge != NULL);
    ASSERT_EQ(strcmp(internal_bridge->upstream, "LTspice"), 0);
    ASSERT_EQ(strcmp(internal_bridge->commitment, "internal_validation"), 0);
    ASSERT_TRUE(strstr(internal_bridge->replacement_plan, "self-owned object model") != NULL);

    threshold_bridge = hala_circuit_foundation_manifest_external_bridge(
        &manifest,
        "pspice_capability_threshold");
    ASSERT_TRUE(threshold_bridge != NULL);
    ASSERT_EQ(strcmp(threshold_bridge->commitment, "internal_validation"), 0);
    ASSERT_EQ(strcmp(threshold_bridge->upstream, "PSpice"), 0);
    ASSERT_TRUE(strstr(threshold_bridge->exit_condition, "self-owned implementations") != NULL);

    ASSERT_TRUE(hala_circuit_foundation_manifest_external_bridge(
                    &manifest,
                    "missing_bridge") == NULL);
    ASSERT_TRUE(hala_circuit_foundation_manifest_external_bridge(
                    NULL,
                    "ltspice_workflow_reference") == NULL);
    PASS();
}

TEST(circuit_schematic_foundation_manifest_exposes_frozen_semantic_lookups) {
    hala_circuit_foundation_manifest_t manifest;
    const hala_circuit_formal_object_semantic_t* layout_semantic;
    const hala_circuit_parameter_semantic_t* initial_state_semantic;
    const hala_circuit_result_interpretation_rule_t* explanation_rule;

    memset(&manifest, 0, sizeof(manifest));
    hala_circuit_foundation_manifest_init(&manifest);

    ASSERT_EQ(hala_circuit_foundation_manifest_build(&manifest), HALA_OK);

    layout_semantic = hala_circuit_foundation_manifest_object_semantic(
        &manifest,
        "layout_record");
    ASSERT_TRUE(layout_semantic != NULL);
    ASSERT_EQ(strcmp(layout_semantic->version_tag, "hala.circuit.foundation.v1"), 0);
    ASSERT_EQ(strcmp(layout_semantic->payload_fields[0], "layout_id"), 0);
    ASSERT_EQ(strcmp(layout_semantic->runtime_alignment[2], "memory.object_pool"), 0);

    initial_state_semantic = hala_circuit_foundation_manifest_parameter_semantic(
        &manifest,
        "passive_initial_state");
    ASSERT_TRUE(initial_state_semantic != NULL);
    ASSERT_EQ(initial_state_semantic->parameter_key_count, 2u);
    ASSERT_EQ(strcmp(initial_state_semantic->parameter_keys[0], "initial_voltage"), 0);
    ASSERT_EQ(
        strcmp(
            initial_state_semantic->required_workflows[0],
            "solver_strategy_and_operating_condition_configuration"),
        0);

    explanation_rule = hala_circuit_foundation_manifest_result_rule(
        &manifest,
        "explanation_card_public_narrative");
    ASSERT_TRUE(explanation_rule != NULL);
    ASSERT_EQ(strcmp(explanation_rule->object_id, "explanation_card"), 0);
    ASSERT_EQ(strcmp(explanation_rule->required_evidence[1], "public_promises"), 0);
    ASSERT_EQ(strcmp(explanation_rule->diagnostic_tags[0], "runtime.error_model"), 0);

    ASSERT_TRUE(hala_circuit_foundation_manifest_object_semantic(
                    &manifest,
                    "missing_object") == NULL);
    ASSERT_TRUE(hala_circuit_foundation_manifest_parameter_semantic(
                    NULL,
                    "passive_initial_state") == NULL);
    ASSERT_TRUE(hala_circuit_foundation_manifest_result_rule(
                    &manifest,
                    "missing_rule") == NULL);
    PASS();
}

TEST(circuit_schematic_external_bridge_and_hardware_promotion_assets_are_public) {
    hala_circuit_external_reference_exit_plan_t exit_plan;
    hala_circuit_hardware_promotion_evaluation_t evaluation;

    memset(&exit_plan, 0, sizeof(exit_plan));
    memset(&evaluation, 0, sizeof(evaluation));
    hala_circuit_external_reference_exit_plan_init(&exit_plan);
    hala_circuit_hardware_promotion_evaluation_init(&evaluation);

    ASSERT_EQ(hala_circuit_external_reference_exit_plan_build(&exit_plan), HALA_OK);
    ASSERT_EQ(hala_circuit_external_reference_exit_plan_validate(&exit_plan), HALA_OK);
    ASSERT_EQ(exit_plan.bridge_count, 3u);
    ASSERT_EQ(strcmp(exit_plan.plan_id, "external_reference_exit"), 0);

    ASSERT_EQ(hala_circuit_hardware_promotion_evaluation_build(&evaluation), HALA_OK);
    ASSERT_EQ(hala_circuit_hardware_promotion_evaluation_validate(&evaluation), HALA_OK);
    ASSERT_EQ(strcmp(evaluation.profile_id, "hardware_promotion_evaluation"), 0);
    ASSERT_EQ(strcmp(evaluation.baseline.path, "cpu_baseline"), 0);
    ASSERT_EQ(evaluation.promotion_lane_count, 3u);
    ASSERT_EQ(evaluation.evidence_asset_count, 3u);
    PASS();
}

TEST(circuit_schematic_workspace_entry_exposes_public_sample_package_lookup) {
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;
    const hala_circuit_public_sample_package_t* package;

    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));
    hala_circuit_bundle_init(&bundle);
    hala_circuit_workspace_entry_init(&entry);

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_build(&entry, &bundle), HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_validate(&entry, &bundle), HALA_OK);

    package = hala_circuit_workspace_entry_public_sample_package(
        &entry,
        "teaching_voltage_divider_bundle");
    ASSERT_TRUE(package != NULL);
    ASSERT_EQ(
        strcmp(
            package->workflow_id,
            "circuit_object_modeling_and_system_boundary_confirmation"),
        0);
    ASSERT_EQ(strcmp(package->bundle_name, "teaching_voltage_divider"), 0);
    ASSERT_EQ(package->required_object_count, 4u);
    ASSERT_EQ(strcmp(package->integration_targets[0], "desktop_shell.workspace"), 0);

    ASSERT_TRUE(hala_circuit_workspace_entry_public_sample_package(
                    &entry,
                    "missing_sample") == NULL);
    ASSERT_TRUE(hala_circuit_workspace_entry_public_sample_package(
                    NULL,
                    "teaching_voltage_divider_bundle") == NULL);

    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_workspace_entry_exposes_route_template_and_target_lookup) {
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;
    const hala_circuit_workspace_route_t* route;
    const hala_circuit_template_asset_t* asset;
    const char* target;

    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));
    hala_circuit_bundle_init(&bundle);
    hala_circuit_workspace_entry_init(&entry);

    ASSERT_EQ(
        hala_circuit_build_public_sample("solver_condition_lc_startup", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_build(&entry, &bundle), HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_validate(&entry, &bundle), HALA_OK);

    target = hala_circuit_workspace_entry_integration_target(
        &entry,
        "task_scheduler");
    ASSERT_TRUE(target != NULL);
    ASSERT_EQ(strcmp(target, "task_scheduler"), 0);
    ASSERT_TRUE(hala_circuit_workspace_entry_integration_target(
                    &entry,
                    "missing_target") == NULL);
    ASSERT_TRUE(hala_circuit_workspace_entry_integration_target(
                    NULL,
                    "task_scheduler") == NULL);

    route = hala_circuit_workspace_entry_route_contract(
        &entry,
        "circuit.schematic.project_space_entry");
    ASSERT_TRUE(route != NULL);
    ASSERT_EQ(strcmp(route->target, "project_space"), 0);
    ASSERT_EQ(strcmp(route->entry_target, "hala.project.circuit"), 0);
    ASSERT_EQ(strcmp(route->package_id, "industry_case_regression_sample_package"), 0);
    ASSERT_EQ(route->required_object_count, 4u);
    ASSERT_TRUE(hala_circuit_workspace_entry_route_contract(
                    &entry,
                    "missing_route") == NULL);
    ASSERT_TRUE(hala_circuit_workspace_entry_route_contract(
                    NULL,
                    "circuit.schematic.project_space_entry") == NULL);

    asset = hala_circuit_workspace_entry_template_asset(
        &entry,
        "solver_condition_setup_contract");
    ASSERT_TRUE(asset != NULL);
    ASSERT_EQ(
        strcmp(
            asset->workflow_id,
            "solver_strategy_and_operating_condition_configuration"),
        0);
    ASSERT_EQ(strcmp(asset->commitment, "public_mainline"), 0);
    ASSERT_EQ(
        strcmp(
            asset->reference_profile,
            "matlab_simscape_electrical_result_interpretation_threshold"),
        0);
    ASSERT_TRUE(hala_circuit_workspace_entry_template_asset(
                    &entry,
                    "missing_template") == NULL);
    ASSERT_TRUE(hala_circuit_workspace_entry_template_asset(
                    NULL,
                    "solver_condition_setup_contract") == NULL);

    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_project_entry_field_matches_frozen_contract) {
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;

    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));
    hala_circuit_bundle_init(&bundle);
    hala_circuit_workspace_entry_init(&entry);

    ASSERT_EQ(
        hala_circuit_build_public_sample("solver_condition_lc_startup", &bundle),
        HALA_OK);
    ASSERT_EQ(strcmp(bundle.project_entry, "hala.project.circuit"), 0);
    ASSERT_EQ(hala_circuit_workspace_entry_build(&entry, &bundle), HALA_OK);
    ASSERT_EQ(strcmp(entry.project_entry, bundle.project_entry), 0);
    ASSERT_EQ(strcmp(entry.project_space_entry, entry.project_entry), 0);

    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_template_contract_builders_cover_public_templates) {
    hala_circuit_schematic_boundary_confirmation_contract_t boundary_contract;
    hala_circuit_device_library_loading_contract_t loading_contract;
    hala_circuit_solver_condition_setup_contract_t solver_contract;
    char* json = NULL;
    size_t json_size = 0u;

    memset(&boundary_contract, 0, sizeof(boundary_contract));
    memset(&loading_contract, 0, sizeof(loading_contract));
    memset(&solver_contract, 0, sizeof(solver_contract));
    hala_circuit_schematic_boundary_confirmation_contract_init(&boundary_contract);
    hala_circuit_device_library_loading_contract_init(&loading_contract);
    hala_circuit_solver_condition_setup_contract_init(&solver_contract);

    ASSERT_EQ(
        hala_circuit_schematic_boundary_confirmation_contract_build(&boundary_contract),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_schematic_boundary_confirmation_contract_validate(&boundary_contract),
        HALA_OK);
    ASSERT_EQ(
        strcmp(
            boundary_contract.required_entries.solver_entry,
            "hala.circuit.solver.config"),
        0);

    ASSERT_EQ(
        hala_circuit_device_library_loading_contract_build(&loading_contract),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_device_library_loading_contract_validate(&loading_contract),
        HALA_OK);
    ASSERT_TRUE(loading_contract.bridge_policy.external_bridge_allowed != 0u);

    ASSERT_EQ(
        hala_circuit_solver_condition_setup_contract_build(&solver_contract),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_solver_condition_setup_contract_validate(&solver_contract),
        HALA_OK);
    ASSERT_EQ(strcmp(solver_contract.hardware_policy.default_path, "cpu_baseline"), 0);

    ASSERT_EQ(
        hala_circuit_export_template_json(
            "schematic_boundary_confirmation_contract",
            NULL,
            0u,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(json_size > 0u);
    json = (char*)hala_alloc(json_size);
    ASSERT_TRUE(json != NULL);
    ASSERT_EQ(
        hala_circuit_export_template_json(
            "schematic_boundary_confirmation_contract",
            json,
            json_size,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(json, "\"required_entries\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"hala.circuit.solver.config\"") != NULL);
    hala_free(json);
    json = NULL;
    json_size = 0u;

    ASSERT_EQ(
        hala_circuit_export_template_json(
            "device_library_loading_contract",
            NULL,
            0u,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(json_size > 0u);
    json = (char*)hala_alloc(json_size);
    ASSERT_TRUE(json != NULL);
    ASSERT_EQ(
        hala_circuit_export_template_json(
            "device_library_loading_contract",
            json,
            json_size,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(json, "\"bridge_policy\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"first_usable_capability\"") != NULL);
    hala_free(json);
    json = NULL;
    json_size = 0u;

    ASSERT_EQ(
        hala_circuit_export_template_json(
            "solver_condition_setup_contract",
            NULL,
            0u,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(json_size > 0u);
    json = (char*)hala_alloc(json_size);
    ASSERT_TRUE(json != NULL);
    ASSERT_EQ(
        hala_circuit_export_template_json(
            "solver_condition_setup_contract",
            json,
            json_size,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(json, "\"hardware_policy\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"cpu_baseline\"") != NULL);

    hala_free(json);
    PASS();
}

TEST(circuit_schematic_frozen_asset_catalog_and_archive_are_public) {
    const hala_circuit_asset_entry_t* first_asset;
    hala_circuit_archived_asset_t archived_assets[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX];
    char* asset_text = NULL;
    size_t asset_text_size = 0u;
    int32_t asset_count = hala_circuit_frozen_asset_count();
    int32_t archived_count = 0;

    memset(archived_assets, 0, sizeof(archived_assets));

    ASSERT_EQ(hala_circuit_asset_index_count(), asset_count);
    ASSERT_EQ(hala_circuit_frozen_asset_name_count(), asset_count);
    ASSERT_EQ(asset_count, 10);
    ASSERT_TRUE(hala_circuit_asset_index_at(-1) == NULL);
    ASSERT_TRUE(hala_circuit_asset_index_at(asset_count) == NULL);

    first_asset = hala_circuit_asset_index_at(0);
    ASSERT_TRUE(first_asset != NULL);
    ASSERT_EQ(strcmp(first_asset->asset_name, "foundation_packet"), 0);
    ASSERT_TRUE(first_asset->public_asset != 0u);
    ASSERT_EQ(
        strcmp(
            hala_circuit_frozen_asset_path_by_name("solver_condition_setup_contract"),
            "rsrc/hala-circuit/templates/solver_condition_setup_contract.json"),
        0);
    ASSERT_TRUE(hala_circuit_frozen_asset_path_by_name("missing_asset") == NULL);

    ASSERT_EQ(
        hala_circuit_load_frozen_asset_text("foundation_packet", NULL, 0u, &asset_text_size),
        HALA_OK);
    ASSERT_TRUE(asset_text_size > 0u);
    asset_text = (char*)hala_alloc(asset_text_size);
    ASSERT_TRUE(asset_text != NULL);
    ASSERT_EQ(
        hala_circuit_load_frozen_asset_text(
            "foundation_packet",
            asset_text,
            asset_text_size,
            &asset_text_size),
        HALA_OK);
    ASSERT_TRUE(strstr(asset_text, "P1-CIRCUIT-SCHEMATIC-001") != NULL);
    hala_free(asset_text);
    asset_text = NULL;

    ASSERT_EQ(
        hala_circuit_archive_assets(
            ".tmp/hala_circuit_schematic_asset_archive/native-copy",
            archived_assets,
            HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX,
            &archived_count),
        HALA_OK);
    ASSERT_EQ(archived_count, asset_count);
    ASSERT_EQ(
        strcmp(
            archived_assets[0].asset_path,
            "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json"),
        0);
    ASSERT_TRUE(archived_assets[0].archived_path[0] != '\0');
    ASSERT_TRUE(hala_circuit_test_file_exists(archived_assets[0].archived_path));
    ASSERT_TRUE(
        hala_circuit_test_file_exists(archived_assets[archived_count - 1].archived_path));
    PASS();
}

TEST(circuit_schematic_public_frozen_asset_export_surface_covers_all_asset_kinds) {
    const char* const asset_names[] = {
        "foundation_packet",
        "foundation_workspace_entry",
        "external_reference_exit",
        "hardware_promotion_evaluation",
        "solver_condition_setup_contract",
        "solver_condition_lc_startup",
    };
    const char* const required_fragments[] = {
        "P1-CIRCUIT-SCHEMATIC-001",
        "\"foundation_packet_asset\"",
        "\"ltspice_workflow_reference\"",
        "\"cpu_baseline\"",
        "\"hardware_policy\"",
        "\"solver_condition_lc_startup_schematic\"",
    };
    const char* const output_paths[] = {
        ".tmp/hala_circuit_schematic_frozen_asset_export/foundation_packet.json",
        ".tmp/hala_circuit_schematic_frozen_asset_export/workspace_entry.json",
        ".tmp/hala_circuit_schematic_frozen_asset_export/external_reference_exit.json",
        ".tmp/hala_circuit_schematic_frozen_asset_export/hardware_promotion_evaluation.json",
        ".tmp/hala_circuit_schematic_frozen_asset_export/solver_condition_setup_contract.json",
        ".tmp/hala_circuit_schematic_frozen_asset_export/solver_condition_lc_startup.json",
    };
    uint32_t i;

    for (i = 0u; i < (uint32_t)(sizeof(asset_names) / sizeof(asset_names[0])); ++i) {
        char* json = NULL;
        size_t json_size = 0u;

        ASSERT_EQ(
            hala_circuit_export_frozen_asset_json(
                asset_names[i],
                NULL,
                0u,
                &json_size),
            HALA_OK);
        ASSERT_TRUE(json_size > 0u);

        json = (char*)hala_alloc(json_size);
        ASSERT_TRUE(json != NULL);
        ASSERT_EQ(
            hala_circuit_export_frozen_asset_json(
                asset_names[i],
                json,
                json_size,
                &json_size),
            HALA_OK);
        ASSERT_TRUE(strstr(json, required_fragments[i]) != NULL);

        ASSERT_EQ(
            hala_circuit_export_frozen_asset_write_json_file(
                asset_names[i],
                output_paths[i]),
            HALA_OK);
        ASSERT_TRUE(hala_circuit_test_file_equals_text(output_paths[i], json));

        hala_free(json);
    }

    ASSERT_TRUE(
        hala_circuit_export_frozen_asset_json("missing_asset", NULL, 0u, NULL) != HALA_OK);
    ASSERT_TRUE(
        hala_circuit_export_frozen_asset_write_json_file("missing_asset", ".tmp/missing.json") !=
        HALA_OK);
    PASS();
}

TEST(circuit_schematic_foundation_asset_sync_report_is_public) {
    hala_circuit_foundation_asset_sync_report_t report;
    char* json = NULL;
    char* text = NULL;
    size_t json_size = 0u;
    size_t text_size = 0u;

    memset(&report, 0, sizeof(report));
    hala_circuit_foundation_asset_sync_report_init(&report);

    ASSERT_EQ(hala_circuit_verify_foundation_assets(NULL, &report), HALA_OK);
    ASSERT_EQ(
        hala_circuit_foundation_asset_sync_report_validate(&report),
        HALA_OK);
    ASSERT_EQ(report.checked_asset_count, 10u);
    ASSERT_EQ(report.asset_status_count, report.checked_asset_count);
    ASSERT_TRUE(report.root_path[0] != '\0');
    ASSERT_TRUE(report.in_sync != 0u);
    ASSERT_EQ(strcmp(report.asset_statuses[0].asset_name, "foundation_packet"), 0);
    ASSERT_TRUE(report.asset_statuses[0].exists != 0u);
    ASSERT_TRUE(report.asset_statuses[0].in_sync != 0u);
    ASSERT_EQ(report.asset_statuses[0].drift_field_count, 0u);

    ASSERT_EQ(
        hala_circuit_foundation_asset_sync_report_format_json(
            &report,
            NULL,
            0u,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(json_size > 0u);

    json = (char*)hala_alloc(json_size);
    ASSERT_TRUE(json != NULL);
    ASSERT_EQ(
        hala_circuit_foundation_asset_sync_report_format_json(
            &report,
            json,
            json_size,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(json, "\"asset_statuses\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"checked_assets\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"HALA_CIRCUIT_RESOURCE_ASSETS_IN_SYNC\"") != NULL);

    ASSERT_EQ(
        hala_circuit_foundation_asset_sync_report_format_text(
            &report,
            NULL,
            0u,
            &text_size),
        HALA_OK);
    ASSERT_TRUE(text_size > 0u);

    text = (char*)hala_alloc(text_size);
    ASSERT_TRUE(text != NULL);
    ASSERT_EQ(
        hala_circuit_foundation_asset_sync_report_format_text(
            &report,
            text,
            text_size,
            &text_size),
        HALA_OK);
    ASSERT_TRUE(strstr(text, "CheckedAssets: 10") != NULL);
    ASSERT_TRUE(strstr(text, "InSync: yes") != NULL);
    ASSERT_TRUE(strstr(
                    text,
                    "AssetStatus[0]: rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json exists=yes in_sync=yes drift=-") != NULL);
    ASSERT_EQ(
        hala_circuit_foundation_asset_sync_report_write_text_file(
            &report,
            ".tmp/hala_circuit_schematic_asset_sync/foundation-sync.txt"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_equals_text(
        ".tmp/hala_circuit_schematic_asset_sync/foundation-sync.txt",
        text));

    hala_free(text);
    hala_free(json);
    PASS();
}

TEST(circuit_schematic_bundle_self_check_passes) {
    ASSERT_EQ(hala_circuit_bundle_run_self_check(), 0);
    PASS();
}

TEST(circuit_schematic_explanation_card_rejects_orphan_bridge_exit_fields) {
    hala_circuit_bundle_t bundle;
    hala_circuit_acceptance_report_t report;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_circuit_explanation_card_validate(&bundle.explanation), HALA_OK);
    ASSERT_TRUE(bundle.explanation.external_bridge_provider[0] == '\0');
    ASSERT_TRUE(bundle.explanation.exit_condition[0] == '\0');

    strcpy(bundle.explanation.replacement_phase, "first_usable_capability");
    ASSERT_TRUE(hala_circuit_explanation_card_validate(&bundle.explanation) != HALA_OK);

    ASSERT_EQ(hala_circuit_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(report.failure_count > 0u);
    ASSERT_TRUE(strstr(report.messages[0], "explanation card") != NULL);

    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_explanation_card_requires_frozen_bridge_exit_stage) {
    hala_circuit_bundle_t bundle;
    hala_circuit_acceptance_report_t report;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_circuit_build_public_sample("device_library_rc_filter_repro_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_circuit_explanation_card_validate(&bundle.explanation), HALA_OK);

    strcpy(bundle.explanation.replacement_phase, "cross_module_coordination");
    ASSERT_TRUE(hala_circuit_explanation_card_validate(&bundle.explanation) != HALA_OK);

    ASSERT_EQ(hala_circuit_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(report.failure_count > 0u);
    ASSERT_TRUE(strstr(report.messages[0], "explanation card") != NULL);

    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_rejects_generic_only_primary_parameters) {
    hala_circuit_bundle_t bundle;
    hala_circuit_acceptance_report_t report;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(strcmp(bundle.schematic.components[0].kind, "resistor"), 0);
    ASSERT_EQ(strcmp(bundle.schematic.components[0].parameters[0].key, "resistance"), 0);

    strcpy(bundle.schematic.components[0].parameters[0].key, "value");

    ASSERT_TRUE(hala_circuit_schematic_object_validate(&bundle.schematic) != HALA_OK);
    ASSERT_EQ(hala_circuit_bundle_validate(&bundle, &report), HALA_OK);
    ASSERT_TRUE(report.accepted == 0u);
    ASSERT_TRUE(report.failure_count > 0u);
    ASSERT_TRUE(strstr(report.messages[0], "schematic object") != NULL);

    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_public_sample_builders_cover_workspace_packages) {
    const char* const sample_ids[] = {
        "teaching_voltage_divider_bundle",
        "device_library_rc_filter_repro_bundle",
        "solver_condition_lc_startup_bundle",
    };
    const char* const required_fragments[] = {
        "\"teaching_voltage_divider_schematic\"",
        "\"temporary_model_card_bridge\"",
        "\"scheduler reuse\"",
    };
    uint32_t i;

    for (i = 0u; i < (uint32_t)(sizeof(sample_ids) / sizeof(sample_ids[0])); ++i) {
        hala_circuit_bundle_t bundle;
        hala_circuit_acceptance_report_t report;
        char* json = NULL;
        size_t json_size = 0u;

        memset(&bundle, 0, sizeof(bundle));
        memset(&report, 0, sizeof(report));

        ASSERT_EQ(hala_circuit_build_public_sample(sample_ids[i], &bundle), HALA_OK);
        ASSERT_EQ(strcmp(bundle.schematic.schema_version, "hala.circuit.schematic.v1"), 0);
        ASSERT_EQ(strcmp(bundle.topology.schema_version, "hala.circuit.schematic.v1"), 0);
        ASSERT_EQ(strcmp(bundle.layout.schema_version, "hala.circuit.schematic.v1"), 0);
        ASSERT_EQ(strcmp(bundle.explanation.schema_version, "hala.circuit.schematic.v1"), 0);
        ASSERT_EQ(hala_circuit_bundle_validate(&bundle, &report), HALA_OK);
        ASSERT_TRUE(report.accepted != 0u);
        ASSERT_EQ(hala_circuit_export_sample_json(sample_ids[i], NULL, 0u, &json_size), HALA_OK);
        ASSERT_TRUE(json_size > 0u);

        json = (char*)hala_alloc(json_size);
        ASSERT_TRUE(json != NULL);
        ASSERT_EQ(
            hala_circuit_export_sample_json(sample_ids[i], json, json_size, &json_size),
            HALA_OK);
        ASSERT_TRUE(strstr(json, required_fragments[i]) != NULL);

        hala_free(json);
        hala_circuit_bundle_destroy(&bundle);
    }
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_export_cover_result_cache_and_regression_packages) {
    hala_circuit_bundle_t bundle;
    char* snapshot_json = NULL;
    char* documents_json = NULL;
    size_t snapshot_json_size = 0u;
    size_t documents_json_size = 0u;

    memset(&bundle, 0, sizeof(bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("solver_condition_lc_startup_bundle", &bundle),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_solver_condition_snapshot_format_json(
            &bundle,
            NULL,
            0u,
            &snapshot_json_size),
        HALA_OK);
    ASSERT_TRUE(snapshot_json_size > 0u);
    snapshot_json = (char*)hala_alloc(snapshot_json_size);
    ASSERT_TRUE(snapshot_json != NULL);
    ASSERT_EQ(
        hala_circuit_solver_condition_snapshot_format_json(
            &bundle,
            snapshot_json,
            snapshot_json_size,
            &snapshot_json_size),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_solver_condition_snapshot_write_json_file(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/native-snapshot.json"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_equals_text(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-snapshot.json",
        snapshot_json));
    ASSERT_TRUE(strstr(snapshot_json, "\"snapshot_id\"") != NULL);
    ASSERT_TRUE(strstr(snapshot_json, "\"source_schematic_object\": \"solver_condition_lc_startup_schematic\"") != NULL);
    ASSERT_TRUE(strstr(snapshot_json, "\"solver_ready\": true") != NULL);
    ASSERT_TRUE(strstr(snapshot_json, "\"HALA_CIRCUIT_ACCEPTANCE_EVALUATED\"") != NULL);

    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_json(
            "solver_condition_lc_startup_bundle",
            NULL,
            0u,
            &documents_json_size),
        HALA_OK);
    ASSERT_TRUE(documents_json_size > 0u);
    documents_json = (char*)hala_alloc(documents_json_size);
    ASSERT_TRUE(documents_json != NULL);
    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_json(
            "solver_condition_lc_startup_bundle",
            documents_json,
            documents_json_size,
            &documents_json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(documents_json, "\"circuit_result_object_package/schematic_object\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"netlist_solver_cache_package/connection_topology_table\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"circuit_result_object_package/layout_record\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"circuit_result_object_package/explanation_card\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"netlist_solver_cache_package/solver_condition_snapshot\"") != NULL);
    ASSERT_TRUE(strstr(
                    documents_json,
                    "\"rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"workflow_reviews\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"derived_output_deliverables\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"foundation_solver_snapshot_output\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"industry_case_regression_sample_package/solver_condition_lc_startup.json\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"HALA_CIRCUIT_ACCEPTANCE_EVALUATED\"") != NULL);
    ASSERT_TRUE(strstr(documents_json, "\"HALA_CIRCUIT_WORKSPACE_ENTRY_READY\"") != NULL);

    hala_free(documents_json);
    hala_free(snapshot_json);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_write_directory_materializes_official_asset_paths) {
    hala_circuit_bundle_t bundle;

    memset(&bundle, 0, sizeof(bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("device_library_rc_filter_repro_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_directory(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/circuit_result_object_package/schematic_object"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/netlist_solver_cache_package/connection_topology_table"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/netlist_solver_cache_package/solver_condition_snapshot"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/industry_case_regression_sample_package/device_library_rc_filter_repro.json"));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/circuit_result_object_package/schematic_object",
        "\"object_id\": \"device_library_rc_filter_repro_schematic\""));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/netlist_solver_cache_package/solver_condition_snapshot",
        "\"solver_ready\": true"));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        "\"entry_id\": \"workspace_entry.circuit_schematic_modeling_foundation\""));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        "\"foundation_solver_snapshot_output\""));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle/industry_case_regression_sample_package/device_library_rc_filter_repro.json",
        "\"temporary_model_card_bridge\""));
    hala_circuit_bundle_destroy(&bundle);

    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_write_directory(
            "solver_condition_lc_startup_bundle",
            ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/circuit_result_object_package/layout_record"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/netlist_solver_cache_package/solver_condition_snapshot"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json"));
    ASSERT_TRUE(hala_circuit_test_file_exists(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/industry_case_regression_sample_package/solver_condition_lc_startup.json"));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/netlist_solver_cache_package/solver_condition_snapshot",
        "\"source_schematic_object\": \"solver_condition_lc_startup_schematic\""));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        "\"HALA_CIRCUIT_WORKSPACE_ENTRY_READY\""));
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample/industry_case_regression_sample_package/solver_condition_lc_startup.json",
        "\"initial_current\""));
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_write_json_file_matches_export_surface) {
    hala_circuit_bundle_t bundle;
    char* documents_json = NULL;
    char* sample_documents_json = NULL;
    size_t documents_json_size = 0u;
    size_t sample_documents_json_size = 0u;

    memset(&bundle, 0, sizeof(bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("device_library_rc_filter_repro_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_format_json(
            &bundle,
            NULL,
            0u,
            &documents_json_size),
        HALA_OK);
    ASSERT_TRUE(documents_json_size > 0u);
    documents_json = (char*)hala_alloc(documents_json_size);
    ASSERT_TRUE(documents_json != NULL);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_format_json(
            &bundle,
            documents_json,
            documents_json_size,
            &documents_json_size),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_json_file(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle-documents.json"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_equals_text(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-bundle-documents.json",
        documents_json));
    ASSERT_TRUE(strstr(
                    documents_json,
                    "\"rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json\"") != NULL);
    hala_circuit_bundle_destroy(&bundle);

    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_json(
            "solver_condition_lc_startup_bundle",
            NULL,
            0u,
            &sample_documents_json_size),
        HALA_OK);
    ASSERT_TRUE(sample_documents_json_size > 0u);
    sample_documents_json = (char*)hala_alloc(sample_documents_json_size);
    ASSERT_TRUE(sample_documents_json != NULL);
    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_json(
            "solver_condition_lc_startup_bundle",
            sample_documents_json,
            sample_documents_json_size,
            &sample_documents_json_size),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_write_json_file(
            "solver_condition_lc_startup_bundle",
            ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample-documents.json"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_equals_text(
        ".tmp/hala_circuit_schematic_formal_asset_documents/native-sample-documents.json",
        sample_documents_json));
    ASSERT_TRUE(strstr(
                    sample_documents_json,
                    "\"rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json\"") != NULL);

    hala_free(sample_documents_json);
    hala_free(documents_json);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_load_bundle_round_trips_written_directory) {
    hala_circuit_bundle_t bundle;
    hala_circuit_bundle_t loaded_bundle;
    char* bundle_json = NULL;
    char* loaded_json = NULL;
    size_t bundle_json_size = 0u;
    size_t loaded_json_size = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&loaded_bundle, 0, sizeof(loaded_bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("solver_condition_lc_startup_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_directory(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-roundtrip"),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_load_formal_asset_bundle(
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-roundtrip",
            NULL,
            &loaded_bundle),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_bundle_format_json(&bundle, NULL, 0u, &bundle_json_size),
        HALA_OK);
    ASSERT_TRUE(bundle_json_size > 0u);
    bundle_json = (char*)hala_alloc(bundle_json_size);
    ASSERT_TRUE(bundle_json != NULL);
    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &bundle,
            bundle_json,
            bundle_json_size,
            &bundle_json_size),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &loaded_bundle,
            NULL,
            0u,
            &loaded_json_size),
        HALA_OK);
    ASSERT_TRUE(loaded_json_size > 0u);
    loaded_json = (char*)hala_alloc(loaded_json_size);
    ASSERT_TRUE(loaded_json != NULL);
    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &loaded_bundle,
            loaded_json,
            loaded_json_size,
            &loaded_json_size),
        HALA_OK);
    ASSERT_EQ(strcmp(bundle_json, loaded_json), 0);

    hala_free(loaded_json);
    hala_free(bundle_json);
    hala_circuit_bundle_destroy(&loaded_bundle);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_load_bundle_json_round_trips_rendered_payload) {
    hala_circuit_bundle_t bundle;
    hala_circuit_bundle_t loaded_bundle;
    char* documents_json = NULL;
    char* bundle_json = NULL;
    char* loaded_json = NULL;
    size_t documents_json_size = 0u;
    size_t bundle_json_size = 0u;
    size_t loaded_json_size = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&loaded_bundle, 0, sizeof(loaded_bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("solver_condition_lc_startup_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_format_json(
            &bundle,
            NULL,
            0u,
            &documents_json_size),
        HALA_OK);
    ASSERT_TRUE(documents_json_size > 0u);
    documents_json = (char*)hala_alloc(documents_json_size);
    ASSERT_TRUE(documents_json != NULL);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_format_json(
            &bundle,
            documents_json,
            documents_json_size,
            &documents_json_size),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_load_formal_asset_bundle_json(
            documents_json,
            NULL,
            &loaded_bundle),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_bundle_format_json(&bundle, NULL, 0u, &bundle_json_size),
        HALA_OK);
    ASSERT_TRUE(bundle_json_size > 0u);
    bundle_json = (char*)hala_alloc(bundle_json_size);
    ASSERT_TRUE(bundle_json != NULL);
    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &bundle,
            bundle_json,
            bundle_json_size,
            &bundle_json_size),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &loaded_bundle,
            NULL,
            0u,
            &loaded_json_size),
        HALA_OK);
    ASSERT_TRUE(loaded_json_size > 0u);
    loaded_json = (char*)hala_alloc(loaded_json_size);
    ASSERT_TRUE(loaded_json != NULL);
    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &loaded_bundle,
            loaded_json,
            loaded_json_size,
            &loaded_json_size),
        HALA_OK);
    ASSERT_EQ(strcmp(bundle_json, loaded_json), 0);

    hala_free(loaded_json);
    hala_free(bundle_json);
    hala_free(documents_json);
    hala_circuit_bundle_destroy(&loaded_bundle);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_load_bundle_json_file_round_trips_written_document) {
    hala_circuit_bundle_t bundle;
    hala_circuit_bundle_t loaded_bundle;
    char* bundle_json = NULL;
    char* loaded_json = NULL;
    size_t bundle_json_size = 0u;
    size_t loaded_json_size = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&loaded_bundle, 0, sizeof(loaded_bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("device_library_rc_filter_repro_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_json_file(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-document.json"),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_load_formal_asset_bundle_json_file(
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-document.json",
            NULL,
            &loaded_bundle),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_bundle_format_json(&bundle, NULL, 0u, &bundle_json_size),
        HALA_OK);
    ASSERT_TRUE(bundle_json_size > 0u);
    bundle_json = (char*)hala_alloc(bundle_json_size);
    ASSERT_TRUE(bundle_json != NULL);
    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &bundle,
            bundle_json,
            bundle_json_size,
            &bundle_json_size),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &loaded_bundle,
            NULL,
            0u,
            &loaded_json_size),
        HALA_OK);
    ASSERT_TRUE(loaded_json_size > 0u);
    loaded_json = (char*)hala_alloc(loaded_json_size);
    ASSERT_TRUE(loaded_json != NULL);
    ASSERT_EQ(
        hala_circuit_bundle_format_json(
            &loaded_bundle,
            loaded_json,
            loaded_json_size,
            &loaded_json_size),
        HALA_OK);
    ASSERT_EQ(strcmp(bundle_json, loaded_json), 0);

    hala_free(loaded_json);
    hala_free(bundle_json);
    hala_circuit_bundle_destroy(&loaded_bundle);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_load_bundle_json_rejects_drifted_payload) {
    hala_circuit_bundle_t loaded_bundle;
    const char* drifted_documents_json =
        "{\n"
        "  \"rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json\": {\n"
        "    \"entry_id\": \"workspace_entry.invalid\"\n"
        "  },\n"
        "  \"industry_case_regression_sample_package/device_library_rc_filter_repro.json\": {}\n"
        "}\n";

    memset(&loaded_bundle, 0, sizeof(loaded_bundle));

    ASSERT_TRUE(
        hala_circuit_load_formal_asset_bundle_json(
            drifted_documents_json,
            NULL,
            &loaded_bundle) != HALA_OK);

    hala_circuit_bundle_destroy(&loaded_bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_load_bundle_rejects_directory_drift) {
    hala_circuit_bundle_t bundle;
    hala_circuit_bundle_t loaded_bundle;

    memset(&bundle, 0, sizeof(bundle));
    memset(&loaded_bundle, 0, sizeof(loaded_bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("device_library_rc_filter_repro_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_directory(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-drift"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_write_text_file(
        ".tmp/hala_circuit_schematic_formal_asset_documents/load-drift/rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
        "{\n  \"entry_id\": \"workspace_entry.invalid\"\n}\n"));
    ASSERT_TRUE(
        hala_circuit_load_formal_asset_bundle(
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-drift",
            "device_library_rc_filter_repro",
            &loaded_bundle) != HALA_OK);

    hala_circuit_bundle_destroy(&loaded_bundle);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_documents_load_bundle_requires_single_sample_when_omitted) {
    hala_circuit_bundle_t bundle;
    hala_circuit_bundle_t loaded_bundle;

    memset(&bundle, 0, sizeof(bundle));
    memset(&loaded_bundle, 0, sizeof(loaded_bundle));

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_directory(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-ambiguous"),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_export_sample_formal_asset_documents_write_directory(
            "solver_condition_lc_startup_bundle",
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-ambiguous"),
        HALA_OK);
    ASSERT_TRUE(
        hala_circuit_load_formal_asset_bundle(
            ".tmp/hala_circuit_schematic_formal_asset_documents/load-ambiguous",
            NULL,
            &loaded_bundle) != HALA_OK);

    hala_circuit_bundle_destroy(&loaded_bundle);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_formal_asset_sync_report_text_surface_matches_written_summary) {
    hala_circuit_bundle_t bundle;
    hala_circuit_formal_asset_sync_report_t report;
    char* text = NULL;
    size_t text_size = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&report, 0, sizeof(report));

    ASSERT_EQ(
        hala_circuit_build_public_sample("device_library_rc_filter_repro_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_documents_write_directory(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/sync-report"),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_verify_formal_asset_documents(
            &bundle,
            ".tmp/hala_circuit_schematic_formal_asset_documents/sync-report",
            &report),
        HALA_OK);
    ASSERT_EQ(
        hala_circuit_formal_asset_sync_report_validate(&report),
        HALA_OK);
    ASSERT_TRUE(report.in_sync != 0u);
    ASSERT_EQ(report.checked_asset_count, 7u);
    ASSERT_EQ(
        strcmp(
            report.regression_sample_asset_path,
            "industry_case_regression_sample_package/device_library_rc_filter_repro.json"),
        0);

    ASSERT_EQ(
        hala_circuit_formal_asset_sync_report_format_text(
            &report,
            NULL,
            0u,
            &text_size),
        HALA_OK);
    ASSERT_TRUE(text_size > 0u);

    text = (char*)hala_alloc(text_size);
    ASSERT_TRUE(text != NULL);
    ASSERT_EQ(
        hala_circuit_formal_asset_sync_report_format_text(
            &report,
            text,
            text_size,
            &text_size),
        HALA_OK);
    ASSERT_TRUE(strstr(text, "CheckedAssets: 7") != NULL);
    ASSERT_TRUE(strstr(text, "InSync: yes") != NULL);
    ASSERT_TRUE(strstr(
                    text,
                    "AssetStatus[5]: rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json exists=yes in_sync=yes drift=-") != NULL);
    ASSERT_TRUE(strstr(
                    text,
                    "AssetStatus[6]: industry_case_regression_sample_package/device_library_rc_filter_repro.json exists=yes in_sync=yes drift=-") != NULL);
    ASSERT_EQ(
        hala_circuit_formal_asset_sync_report_write_text_file(
            &report,
            ".tmp/hala_circuit_schematic_formal_asset_documents/sync-report.txt"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_equals_text(
        ".tmp/hala_circuit_schematic_formal_asset_documents/sync-report.txt",
        text));

    hala_free(text);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_workspace_entry_json_carries_acceptance_and_inventory) {
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;
    char* json = NULL;
    size_t json_size = 0u;

    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_build(&entry, &bundle), HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_validate(&entry, &bundle), HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_format_json(&entry, NULL, 0u, &json_size), HALA_OK);
    ASSERT_TRUE(json_size > 0u);

    json = (char*)hala_alloc(json_size);
    ASSERT_TRUE(json != NULL);
    ASSERT_EQ(
        hala_circuit_workspace_entry_format_json(&entry, json, json_size, &json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(json, "\"acceptance_evaluation\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"workflow_reviews\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"asset_inventory\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"solver_strategy_and_operating_condition_configuration\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"derived_output_deliverables\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"foundation_solver_snapshot_output\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"HALA_CIRCUIT_ACCEPTANCE_EVALUATED\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"HALA_CIRCUIT_WORKSPACE_ENTRY_READY\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"sha256\"") != NULL);

    hala_free(json);
    hala_circuit_bundle_destroy(&bundle);
    PASS();
}

TEST(circuit_schematic_foundation_freeze_gate_report_is_public_and_ready) {
    hala_circuit_foundation_freeze_gate_report_t report;
    char* json = NULL;
    size_t json_size = 0u;

    memset(&report, 0, sizeof(report));

    ASSERT_EQ(hala_circuit_evaluate_foundation_freeze_gate(&report), HALA_OK);
    ASSERT_EQ(hala_circuit_foundation_freeze_gate_report_validate(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.gate_id, "schematic_modeling_foundation_freeze_gate"), 0);
    ASSERT_EQ(strcmp(report.stage_name, "foundation_frozen"), 0);
    ASSERT_EQ(strcmp(report.version_tag, "hala.circuit.foundation.v1"), 0);
    ASSERT_TRUE(report.ready != 0u);
    ASSERT_EQ(report.failure_count, 0u);
    ASSERT_EQ(report.failing_gate_count, 0u);
    ASSERT_EQ(report.formal_object_count, 4u);
    ASSERT_EQ(report.object_semantic_ready_count, 4u);
    ASSERT_EQ(report.public_workflow_count, 3u);
    ASSERT_EQ(report.public_sample_workflow_count, 3u);
    ASSERT_EQ(report.public_template_workflow_count, 3u);
    ASSERT_EQ(report.acceptance_case_count, 3u);
    ASSERT_EQ(report.accepted_acceptance_case_count, 3u);
    ASSERT_EQ(report.integration_target_count, 3u);
    ASSERT_TRUE(report.route_contract_count >= 3u);
    ASSERT_EQ(report.shared_reuse_point_count, 5u);
    ASSERT_EQ(report.shared_reuse_ready_count, 5u);
    ASSERT_EQ(report.external_bridge_count, 3u);
    ASSERT_EQ(report.hardware_evaluation_lane_count, 3u);
    ASSERT_EQ(report.asset_path_count, 10u);
    ASSERT_TRUE(report.object_semantic_coverage_ratio >= 1.0);
    ASSERT_TRUE(report.workflow_service_coverage_ratio >= 1.0);
    ASSERT_TRUE(report.workflow_acceptance_coverage_ratio >= 1.0);
    ASSERT_TRUE(report.shared_foundation_reuse_ratio >= 1.0);
    ASSERT_TRUE(report.integration_target_coverage_ratio >= 1.0);
    ASSERT_TRUE(report.min_builtin_numerical_score >= 0.99);
    ASSERT_TRUE(report.min_builtin_performance_score >= 0.6);

    ASSERT_EQ(
        hala_circuit_foundation_freeze_gate_report_format_json(
            &report,
            NULL,
            0u,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(json_size > 0u);
    json = (char*)hala_alloc(json_size);
    ASSERT_TRUE(json != NULL);
    ASSERT_EQ(
        hala_circuit_foundation_freeze_gate_report_format_json(
            &report,
            json,
            json_size,
            &json_size),
        HALA_OK);
    ASSERT_TRUE(strstr(json, "\"schematic_modeling_foundation_freeze_gate\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"ready\": true") != NULL);
    ASSERT_TRUE(strstr(json, "\"object_semantic_coverage_ratio\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"workflow_acceptance_coverage_ratio\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"shared_foundation_reuse_ratio\"") != NULL);
    ASSERT_TRUE(strstr(json, "\"HALA_CIRCUIT_FOUNDATION_FREEZE_GATE_READY\"") != NULL);
    ASSERT_EQ(
        hala_circuit_foundation_freeze_gate_report_write_json_file(
            &report,
            ".tmp/hala_circuit_schematic_freeze_gate/report.json"),
        HALA_OK);
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_freeze_gate/report.json",
        "\"whole_machine_integration_routes\"") == 0);
    ASSERT_TRUE(hala_circuit_test_file_contains(
        ".tmp/hala_circuit_schematic_freeze_gate/report.json",
        "\"failure_count\": 0"));

    hala_free(json);
    PASS();
}

TEST(circuit_schematic_foundation_freeze_gate_report_rejects_drift) {
    hala_circuit_foundation_freeze_gate_report_t report;

    memset(&report, 0, sizeof(report));

    ASSERT_EQ(hala_circuit_evaluate_foundation_freeze_gate(&report), HALA_OK);
    report.ready = 1u;
    report.failure_count = 1u;
    report.failing_gate_count = 1u;
    strcpy(report.failing_gate_ids[0], "formal_object_semantics_frozen");
    ASSERT_TRUE(hala_circuit_foundation_freeze_gate_report_validate(&report) != HALA_OK);

    ASSERT_EQ(hala_circuit_evaluate_foundation_freeze_gate(&report), HALA_OK);
    report.object_semantic_coverage_ratio = 1.5;
    ASSERT_TRUE(hala_circuit_foundation_freeze_gate_report_validate(&report) != HALA_OK);
    PASS();
}

TEST(circuit_schematic_export_and_workspace_json_flow_through_shared_memory_stats) {
    hala_circuit_bundle_t bundle;
    hala_circuit_workspace_entry_t entry;
    char* sample_json = NULL;
    char* workspace_json = NULL;
    size_t sample_json_size = 0u;
    size_t workspace_json_size = 0u;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(&bundle, 0, sizeof(bundle));
    memset(&entry, 0, sizeof(entry));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle),
        HALA_OK);
    ASSERT_EQ(hala_circuit_workspace_entry_build(&entry, &bundle), HALA_OK);

    ASSERT_EQ(
        hala_circuit_export_sample_json(
            "teaching_voltage_divider_bundle",
            NULL,
            0u,
            &sample_json_size),
        HALA_OK);
    ASSERT_TRUE(sample_json_size > 0u);
    sample_json = (char*)hala_alloc(sample_json_size);
    ASSERT_TRUE(sample_json != NULL);
    ASSERT_EQ(
        hala_circuit_export_sample_json(
            "teaching_voltage_divider_bundle",
            sample_json,
            sample_json_size,
            &sample_json_size),
        HALA_OK);

    ASSERT_EQ(
        hala_circuit_workspace_entry_format_json(&entry, NULL, 0u, &workspace_json_size),
        HALA_OK);
    ASSERT_TRUE(workspace_json_size > 0u);
    workspace_json = (char*)hala_alloc(workspace_json_size);
    ASSERT_TRUE(workspace_json != NULL);
    ASSERT_EQ(
        hala_circuit_workspace_entry_format_json(
            &entry,
            workspace_json,
            workspace_json_size,
            &workspace_json_size),
        HALA_OK);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);
    ASSERT_TRUE(strstr(sample_json, "\"teaching_voltage_divider_schematic\"") != NULL);
    ASSERT_TRUE(strstr(workspace_json, "\"entry_id\"") != NULL);

    hala_free(workspace_json);
    hala_free(sample_json);
    hala_circuit_bundle_destroy(&bundle);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes >= during.peak_bytes);
    PASS();
}

TEST(circuit_schematic_public_bundle_lifecycle_flows_through_shared_memory_stats) {
    hala_circuit_bundle_t bundle;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(&bundle, 0, sizeof(bundle));

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_circuit_build_public_sample("teaching_voltage_divider_bundle", &bundle),
        HALA_OK);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_circuit_bundle_destroy(&bundle);
    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes >= during.peak_bytes);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_circuit_schematic");
    RUN_TEST(circuit_schematic_foundation_manifest_is_public_and_quantified);
    RUN_TEST(circuit_schematic_foundation_manifest_exposes_capability_commitment_lookup);
    RUN_TEST(circuit_schematic_foundation_manifest_exposes_external_bridge_lookup);
    RUN_TEST(circuit_schematic_foundation_manifest_exposes_frozen_semantic_lookups);
    RUN_TEST(circuit_schematic_external_bridge_and_hardware_promotion_assets_are_public);
    RUN_TEST(circuit_schematic_workspace_entry_exposes_public_sample_package_lookup);
    RUN_TEST(circuit_schematic_workspace_entry_exposes_route_template_and_target_lookup);
    RUN_TEST(circuit_schematic_project_entry_field_matches_frozen_contract);
    RUN_TEST(circuit_schematic_template_contract_builders_cover_public_templates);
    RUN_TEST(circuit_schematic_frozen_asset_catalog_and_archive_are_public);
    RUN_TEST(circuit_schematic_public_frozen_asset_export_surface_covers_all_asset_kinds);
    RUN_TEST(circuit_schematic_foundation_asset_sync_report_is_public);
    RUN_TEST(circuit_schematic_bundle_self_check_passes);
    RUN_TEST(circuit_schematic_explanation_card_rejects_orphan_bridge_exit_fields);
    RUN_TEST(circuit_schematic_explanation_card_requires_frozen_bridge_exit_stage);
    RUN_TEST(circuit_schematic_rejects_generic_only_primary_parameters);
    RUN_TEST(circuit_schematic_public_sample_builders_cover_workspace_packages);
    RUN_TEST(circuit_schematic_formal_asset_documents_export_cover_result_cache_and_regression_packages);
    RUN_TEST(circuit_schematic_formal_asset_documents_write_directory_materializes_official_asset_paths);
    RUN_TEST(circuit_schematic_formal_asset_documents_write_json_file_matches_export_surface);
    RUN_TEST(circuit_schematic_formal_asset_documents_load_bundle_round_trips_written_directory);
    RUN_TEST(circuit_schematic_formal_asset_documents_load_bundle_json_round_trips_rendered_payload);
    RUN_TEST(circuit_schematic_formal_asset_documents_load_bundle_json_file_round_trips_written_document);
    RUN_TEST(circuit_schematic_formal_asset_documents_load_bundle_json_rejects_drifted_payload);
    RUN_TEST(circuit_schematic_formal_asset_documents_load_bundle_rejects_directory_drift);
    RUN_TEST(circuit_schematic_formal_asset_documents_load_bundle_requires_single_sample_when_omitted);
    RUN_TEST(circuit_schematic_formal_asset_sync_report_text_surface_matches_written_summary);
    RUN_TEST(circuit_schematic_workspace_entry_json_carries_acceptance_and_inventory);
    RUN_TEST(circuit_schematic_foundation_freeze_gate_report_is_public_and_ready);
    RUN_TEST(circuit_schematic_foundation_freeze_gate_report_rejects_drift);
    RUN_TEST(circuit_schematic_export_and_workspace_json_flow_through_shared_memory_stats);
    RUN_TEST(circuit_schematic_public_bundle_lifecycle_flows_through_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
