#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_em.h"

#include <assert.h>
#include <string.h>

int hala_em_freeze_legacy_self_check(void)
{
    const hala_em_foundation_packet_t* packet = hala_em_foundation_packet();
    const hala_em_formal_object_contract_t* boundary_contract =
        hala_em_formal_object_contract_find("boundary_excitation_table");
    const hala_em_formal_object_contract_t* potential_contract =
        hala_em_formal_object_contract_find("potential_record");
    const hala_em_object_semantics_contract_t* field_semantics =
        hala_em_object_semantics_contract_find("field_object");
    const hala_em_object_semantics_contract_t* boundary_semantics =
        hala_em_object_semantics_contract_find("boundary_excitation_table");
    const hala_em_object_semantics_contract_t* report_semantics =
        hala_em_object_semantics_contract_find("interpretation_report");
    const hala_em_asset_pack_contract_t* result_pack_contract =
        hala_em_asset_pack_contract_for_package_kind(HALA_EM_PACKAGE_RESULT_OBJECT);
    const hala_em_asset_pack_contract_t* solver_cache_pack_contract =
        hala_em_asset_pack_contract_for_package_kind(HALA_EM_PACKAGE_SOLVER_CACHE);
    const hala_em_asset_pack_contract_t* regression_pack_contract =
        hala_em_asset_pack_contract_find("em.regression_sample_pack");
    const hala_em_integration_route_t* workspace_route =
        hala_em_integration_route_find("hala.em.desktop_workspace_entry");
    const hala_em_integration_route_t* scheduler_route =
        hala_em_integration_route_find("hala.em.scheduler_cache_entry");
    const hala_em_integration_route_t* project_route =
        hala_em_integration_route_find("hala.em.project_result_entry");
    hala_em_formal_object_ledger_summary_t parsed_ledger;
    hala_em_standard_case_catalog_summary_t parsed_catalog;
    hala_em_standard_case_manifest_summary_t parsed_standard_manifest;
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t parsed_summary;
    hala_em_regression_case_handoff_t parsed_handoff;
    hala_em_case_manifest_binding_t parsed_binding;
    hala_em_interpretation_report_t* manual_report = hala_em_interpretation_report_create();
    hala_em_asset_package_t* manual_package = hala_em_asset_package_create();
    char saved_workspace[HALA_EM_ID_CAP];
    char saved_case_id[HALA_EM_ID_CAP];
    char foundation_text[HALA_EM_MANIFEST_CAP];
    char ledger_text[HALA_EM_MANIFEST_CAP];
    char report_text[HALA_EM_MANIFEST_CAP];
    char package_manifest[HALA_EM_MANIFEST_CAP];
    char manual_manifest[HALA_EM_MANIFEST_CAP];
    char expected_case_manifest[HALA_EM_MANIFEST_CAP];
    char extracted_case_manifest[HALA_EM_MANIFEST_CAP];
    char workflow_text[HALA_EM_NOTE_CAP];
    char capability_text[HALA_EM_NOTE_CAP];
    char diagnostic_text[HALA_EM_REPORT_CAP];
    hala_em_acceptance_result_t manual_acceptance;
    hala_em_perf_metrics_t manual_perf;
    int32_t saved_boundary_kind;
    uint8_t saved_enabled;
    int32_t saved_result_kind;
    double saved_frequency;

    assert(packet != NULL);
    assert(boundary_contract != NULL);
    assert(potential_contract != NULL);
    assert(field_semantics != NULL);
    assert(boundary_semantics != NULL);
    assert(report_semantics != NULL);
    assert(result_pack_contract != NULL);
    assert(solver_cache_pack_contract != NULL);
    assert(regression_pack_contract != NULL);
    assert(workspace_route != NULL);
    assert(scheduler_route != NULL);
    assert(project_route != NULL);
    assert(teaching != NULL);
    assert(bridge != NULL);
    assert(manual_report != NULL);
    assert(manual_package != NULL);
    memcpy(manual_report->object_id,
           "em.parallel_plate.manual_report",
           sizeof("em.parallel_plate.manual_report"));
    assert(hala_em_foundation_packet_validate() == HALA_OK);
    assert(packet->stage == HALA_EM_STAGE_FOUNDATION_FREEZE);
    assert(packet->external_bridge_plan != NULL);
    assert(strcmp(packet->external_bridge_plan->bridge_name,
                  "hfss_workflow_reference_bridge") == 0);
    assert(hala_em_public_capability_count() == 5);
    assert(strcmp(hala_em_public_capability_get(0), "formal_objects") == 0);
    assert(hala_em_internal_validation_capability_count() == 5);
    assert(strcmp(hala_em_internal_validation_capability_get(1), "harmonic_bridge") == 0);
    assert(hala_em_runtime_alignment_count() == 5);
    assert(strcmp(hala_em_runtime_alignment_get(2), "memory.object_pool") == 0);
    assert(hala_em_reference_profile_count() == 3);
    assert(strcmp(hala_em_reference_profile_get(0), "hfss_workflow_reference") == 0);
    assert(hala_em_documentation_asset_count() == 3);
    assert(strcmp(hala_em_documentation_asset_get(1),
                  "templates/em_parallel_plate_teaching_sample") == 0);
    assert(strcmp(hala_em_object_kind_name(HALA_EM_OBJECT_FIELD), "field_object") == 0);
    assert(strcmp(hala_em_phase_name(HALA_EM_PHASE_ELECTROSTATIC), "electrostatic") == 0);
    assert(strcmp(hala_em_boundary_kind_name(HALA_EM_BOUNDARY_TOTAL_CURRENT),
                  "total_current") == 0);
    assert(strcmp(hala_em_capability_state_name(HALA_EM_CAPABILITY_PUBLIC_FREEZE),
                  "public_freeze") == 0);
    assert(strcmp(hala_em_package_kind_name(HALA_EM_PACKAGE_REGRESSION_SAMPLE),
                  "regression_sample_package") == 0);
    assert(strcmp(hala_em_scenario_name(HALA_EM_SCENARIO_HARMONIC_BRIDGE),
                  "harmonic_bridge") == 0);
    assert(strcmp(hala_em_stage_name(HALA_EM_STAGE_FOUNDATION_FREEZE),
                  "foundation_freeze") == 0);
    assert(strcmp(hala_em_gate_dimension_name(HALA_EM_GATE_PERFORMANCE_CEILING),
                  "performance_ceiling") == 0);
    assert(hala_em_workflow_mask_describe(
               HALA_EM_WORKFLOW_FIELD_MODELING | HALA_EM_WORKFLOW_SOLVER_CONFIG,
               workflow_text,
               sizeof(workflow_text)) == HALA_OK);
    assert(strcmp(workflow_text, "field_modeling,solver_config") == 0);
    assert(hala_em_capability_mask_describe(
               HALA_EM_CAP_FORMAL_OBJECTS | HALA_EM_CAP_RESULT_PACKAGE,
               capability_text,
               sizeof(capability_text)) == HALA_OK);
    assert(strcmp(capability_text, "formal_objects,result_package") == 0);
    assert(hala_em_foundation_packet_format(foundation_text, sizeof(foundation_text)) == HALA_OK);
    assert(strstr(foundation_text, "packet_id=P1-EM-STATIC-FREEZE-018") != NULL);
    assert(strstr(foundation_text,
                  "bridge_name=hfss_workflow_reference_bridge") != NULL);
    assert(strstr(foundation_text,
                  "reclaim_points=runtime_error_model:runtime.error_model") != NULL);
    assert(strstr(foundation_text,
                  "object_semantics=em.field_object.freeze,em.boundary_excitation_table.freeze,em.potential_record.freeze,em.interpretation_report.freeze") != NULL);
    assert(strstr(foundation_text,
                  "asset_packs=em.result_object_pack:electromagnetics_optics_result_object_pack,em.solver_cache_pack:field_update_and_solver_cache_pack,em.regression_sample_pack:standard_problem_and_regression_sample_pack") != NULL);
    assert(strstr(foundation_text,
                  "stage_deliverables=formal_objects_contract_bundle:functionality") != NULL);
    assert(strstr(foundation_text,
                  "external_bridges=hfss_workflow_reference_bridge:hfss") != NULL);
    assert(strstr(foundation_text,
                  "relationships=workflow_field_modeling_and_boundary_confirmation:field_modeling_and_physical_boundary_confirmation") != NULL);
    assert(strstr(foundation_text,
                  "promotion_rules=foundation_freeze_to_first_batch_usable:foundation_freeze->first_batch_usable") != NULL);
    assert(strstr(foundation_text,
                  "foundation_readiness_target=first_batch_usable") != NULL);
    assert(strstr(foundation_text,
                  "runtime_alignment=runtime.error_model,runtime.diagnostic_tags,memory.object_pool,array.tensor_sparse_container,numeric.special_function_core") != NULL);
    assert(strstr(foundation_text,
                  "reference_profiles=hfss_workflow_reference,cst_static_field_capability_threshold,comsol_result_interpretation_threshold") != NULL);
    assert(strstr(foundation_text,
                  "documentation_assets=foundation_docs/em_static_freeze_packet,templates/em_parallel_plate_teaching_sample,research_samples/em_wire_bias_harmonic_bridge") != NULL);
    assert(strstr(foundation_text,
                  "diagnostic_tags=em.freeze.functionality_pass,em.freeze.workflow_gap,em.freeze.integration_gap") != NULL);
    assert(strstr(foundation_text,
                  "blocking_items=none") != NULL);
    assert(strstr(foundation_text,
                  "integration_routes=hala.em.desktop_workspace_entry,hala.em.scheduler_cache_entry,hala.em.project_result_entry") != NULL);
    {
        char catalog_text[HALA_EM_MANIFEST_CAP];
        char* bridge_flag;

        assert(hala_em_standard_case_catalog_format(
                   catalog_text,
                   sizeof(catalog_text)) == HALA_OK);
        bridge_flag = strstr(catalog_text, "case[0].bridge_active=0");
        assert(bridge_flag != NULL);
        bridge_flag[strlen("case[0].bridge_active=")] = '1';
        memset(&parsed_catalog, 0x7f, sizeof(parsed_catalog));
        assert(hala_em_standard_case_catalog_parse(
                   catalog_text,
                   &parsed_catalog) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_catalog.catalog_id[0] == '\0');
    }
    {
        const hala_em_standard_case_catalog_case_summary_t* teaching_case;
        const hala_em_standard_case_catalog_case_summary_t* bridge_case;
        char catalog_text[HALA_EM_MANIFEST_CAP];

        memset(&parsed_catalog, 0, sizeof(parsed_catalog));
        assert(hala_em_standard_case_catalog_read(&parsed_catalog) == HALA_OK);
        teaching_case = hala_em_standard_case_catalog_case_find(
            &parsed_catalog,
            "em.parallel_plate.reference");
        bridge_case = hala_em_standard_case_catalog_case_find(
            &parsed_catalog,
            "em.wire_bias.reference");
        assert(teaching_case != NULL);
        assert(bridge_case != NULL);

        memset(&parsed_binding, 0x7f, sizeof(parsed_binding));
        assert(hala_em_standard_case_catalog_case_binding_resolve(
                   teaching_case,
                   &parsed_binding) == HALA_OK);
        assert(strcmp(parsed_binding.acceptance_case->case_id, teaching_case->case_id) == 0);
        assert(strcmp(parsed_binding.template_asset->template_id, teaching_case->template_id) == 0);
        assert(strcmp(parsed_binding.project_route->entry_id, teaching_case->project_entry) == 0);

        assert(hala_em_standard_case_catalog_format(
                   catalog_text,
                   sizeof(catalog_text)) == HALA_OK);
        memset(&parsed_handoff, 0x7f, sizeof(parsed_handoff));
        assert(hala_em_standard_case_catalog_case_handoff_parse(
                   catalog_text,
                   teaching_case->case_id,
                   &parsed_handoff) == HALA_OK);
        assert(strcmp(parsed_handoff.integration.workspace_entry,
                      teaching_case->workspace_entry) == 0);
        assert(strcmp(parsed_handoff.template_asset.template_id,
                      teaching_case->template_id) == 0);

        memset(&parsed_handoff, 0x7f, sizeof(parsed_handoff));
        assert(hala_em_standard_case_catalog_case_handoff_read(
                   bridge_case->case_id,
                   &parsed_handoff) == HALA_OK);
        assert(strcmp(parsed_handoff.integration.scheduler_entry,
                      bridge_case->scheduler_entry) == 0);
        assert(strcmp(parsed_handoff.template_asset.template_id,
                      bridge_case->template_id) == 0);

        memset(&parsed_handoff, 0x7f, sizeof(parsed_handoff));
        assert(hala_em_standard_case_catalog_case_handoff_read(
                   "em.missing.reference",
                   &parsed_handoff) == HALA_EM_STATUS_DELIVERABLE_GAP);
        assert(parsed_handoff.integration.workspace_entry[0] == '\0');
    }
    assert(hala_em_formal_object_ledger_format(ledger_text, sizeof(ledger_text)) == HALA_OK);
    assert(strstr(ledger_text, "ledger_id=em.formal_object_ledger") != NULL);
    assert(strstr(ledger_text,
                  "object[0].acceptance_gates=functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate") != NULL);
    assert(strstr(ledger_text,
                  "result_pack_ledger=field_object,interpretation_report") != NULL);
    memset(&parsed_ledger, 0, sizeof(parsed_ledger));
    assert(hala_em_formal_object_ledger_parse(ledger_text, &parsed_ledger) == HALA_OK);
    assert(strcmp(parsed_ledger.packet_id, "P1-EM-STATIC-FREEZE-018") == 0);
    assert(parsed_ledger.object_count == 4);
    assert(strcmp(parsed_ledger.objects[0].semantic_id, "em.field_object.freeze") == 0);
    assert(strcmp(parsed_ledger.objects[0].acceptance_gates,
                  "functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate") == 0);
    assert(strcmp(parsed_ledger.objects[1].primary_pack, "em.solver_cache_pack") == 0);
    assert(strcmp(parsed_ledger.objects[2].scheduler_route,
                  "hala.em.scheduler_cache_entry") == 0);
    assert(strcmp(parsed_ledger.objects[3].workspace_route,
                  "hala.em.desktop_workspace_entry") == 0);
    memset(&parsed_ledger, 0, sizeof(parsed_ledger));
    assert(hala_em_formal_object_ledger_read(&parsed_ledger) == HALA_OK);
    assert(strcmp(parsed_ledger.objects[3].writeback_target,
                  "doc02://foundation/em_interpretation_report_semantics") == 0);
    {
        char* drift = strstr(
            ledger_text,
            "object[1].acceptance_gates=functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate");
        assert(drift != NULL);
        drift[strlen("object[1].acceptance_gates=functional_")] = 'x';
        memset(&parsed_ledger, 0x7f, sizeof(parsed_ledger));
        assert(hala_em_formal_object_ledger_parse(ledger_text, &parsed_ledger) ==
               HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_ledger.ledger_id[0] == '\0');
    }
    assert(hala_em_capability_descriptor_count() == 10);
    assert(hala_em_capability_descriptor_get(0) != NULL);
    assert(strcmp(hala_em_capability_descriptor_get(0)->capability_id,
                  "formal_objects") == 0);
    assert(hala_em_capability_descriptor_find("solver_cache") != NULL);
    assert(hala_em_formal_object_contract_count() == 4);
    assert(hala_em_formal_object_contract_get(3) != NULL);
    assert(hala_em_formal_object_contract_get(3)->object_kind ==
           HALA_EM_OBJECT_INTERPRETATION_REPORT);
    assert(hala_em_formal_object_contract_find("field_object") != NULL);
    assert(hala_em_object_semantics_contract_count() == 4);
    assert(hala_em_object_semantics_contract_get(0) != NULL);
    assert(strcmp(hala_em_object_semantics_contract_get(0)->semantic_id,
                  "em.field_object.freeze") == 0);
    assert(strcmp(field_semantics->primary_pack_id, "em.result_object_pack") == 0);
    assert(strcmp(field_semantics->project_route_id,
                  "hala.em.project_result_entry") == 0);
    assert(strcmp(field_semantics->acceptance_gate_ids,
                  "functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate") == 0);
    assert(strcmp(boundary_semantics->primary_pack_id, "em.solver_cache_pack") == 0);
    assert(boundary_semantics->workspace_route_id[0] == '\0');
    assert(strcmp(report_semantics->workspace_route_id,
                  "hala.em.desktop_workspace_entry") == 0);
    assert(hala_em_workflow_contract_count() == 3);
    assert(hala_em_workflow_contract_get(0) != NULL);
    assert(hala_em_workflow_contract_get(0)->workflow_flag ==
           HALA_EM_WORKFLOW_FIELD_MODELING);
    assert(hala_em_workflow_contract_find(
               "geometry_material_and_excitation_asset_loading") != NULL);
    assert(hala_em_acceptance_gate_contract_count() == 3);
    assert(hala_em_acceptance_gate_contract_get(2) != NULL);
    assert(hala_em_acceptance_gate_contract_get(2)->dimension ==
           HALA_EM_GATE_PERFORMANCE_CEILING);
    assert(hala_em_acceptance_gate_contract_find("performance_ceiling_gate") != NULL);
    assert(hala_em_diagnostic_tag_count() == 15);
    assert(hala_em_diagnostic_tag_get(4) != NULL);
    assert(hala_em_diagnostic_tag_get(4)->status == HALA_EM_STATUS_PERFORMANCE_FAIL);
    assert(hala_em_diagnostic_tag_find("em.freeze.reclaim.runtime_ready") != NULL);
    assert(hala_em_diagnostic_tag_count_for_status(HALA_EM_STATUS_WORKFLOW_GAP) == 1);
    assert(hala_em_diagnostic_tag_find_by_status(HALA_EM_STATUS_WORKFLOW_GAP) != NULL);
    assert(strcmp(
               hala_em_diagnostic_tag_find_by_status(HALA_EM_STATUS_WORKFLOW_GAP)->tag_id,
               "em.freeze.workflow_gap") == 0);
    assert(hala_em_diagnostic_tags_for_status(
               HALA_EM_STATUS_INTEGRATION_GAP,
               diagnostic_text,
               sizeof(diagnostic_text)) == HALA_OK);
    assert(strcmp(diagnostic_text, "em.freeze.integration_gap") == 0);
    assert(hala_em_diagnostic_tags_for_status(
               HALA_OK,
               diagnostic_text,
               sizeof(diagnostic_text)) == HALA_OK);
    assert(strstr(diagnostic_text, "em.freeze.functionality_pass") != NULL);
    assert(strstr(diagnostic_text, "em.freeze.reclaim.runtime_ready") != NULL);
    assert(hala_em_diagnostic_tags_for_status(
               (hala_status_t)0x7fffffff,
               diagnostic_text,
               sizeof(diagnostic_text)) == HALA_OK);
    assert(strcmp(diagnostic_text, "none") == 0);
    assert(hala_em_diagnostic_tag_find_by_status((hala_status_t)0x7fffffff) == NULL);
    assert(hala_em_external_bridge_count() == 3);
    assert(hala_em_external_bridge_get(0) != NULL);
    assert(strcmp(hala_em_external_bridge_get(0)->bridge_id,
                  "hfss_workflow_reference_bridge") == 0);
    assert(hala_em_external_bridge_find("comsol_result_interpretation_bridge") != NULL);
    assert(hala_em_relationship_contract_count() == 10);
    assert(hala_em_relationship_contract_get(3) != NULL);
    assert(strcmp(hala_em_relationship_contract_get(3)->relation_id,
                  "shared_runtime_and_error_model") == 0);
    assert(hala_em_relationship_contract_find("reference_hfss") != NULL);
    assert(hala_em_reclaim_point_count() == 5);
    assert(hala_em_reclaim_point_get(0) != NULL);
    assert(strcmp(hala_em_reclaim_point_get(0)->shared_layer,
                  "runtime.error_model") == 0);
    assert(hala_em_reclaim_point_find("numeric_special_core") != NULL);
    assert(hala_em_asset_pack_contract_count() == 3);
    assert(hala_em_asset_pack_contract_get(0) != NULL);
    assert(strcmp(hala_em_asset_pack_contract_get(0)->pack_id,
                  "em.result_object_pack") == 0);
    assert(strcmp(result_pack_contract->asset_path,
                  "electromagnetics_optics_result_object_pack") == 0);
    assert(strcmp(solver_cache_pack_contract->object_ids,
                  "boundary_excitation_table,potential_record") == 0);
    assert(regression_pack_contract->allows_internal_instances == 1);
    assert(hala_em_stage_deliverable_count() == 7);
    assert(hala_em_stage_deliverable_get(6) != NULL);
    assert(hala_em_stage_deliverable_get(6)->capability_state ==
           HALA_EM_CAPABILITY_INTERNAL_ONLY);
    assert(hala_em_stage_deliverable_find("parallel_plate_public_sample_bundle") != NULL);
    assert(hala_em_template_asset_count() == 2);
    assert(hala_em_template_asset_get(0) != NULL);
    assert(hala_em_template_asset_get(0)->scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE);
    assert(hala_em_template_asset_find("em.parallel_plate.teaching_template") != NULL);
    assert(hala_em_acceptance_case_desc_count() == 2);
    assert(hala_em_acceptance_case_desc_get(0) != NULL);
    assert(hala_em_acceptance_case_desc_get(0)->public_sample == 1);
    assert(strcmp(hala_em_acceptance_case_desc_get(0)->documentation_asset,
                  "templates/em_parallel_plate_teaching_sample") == 0);
    assert(hala_em_acceptance_case_desc_find("em.wire_bias.reference") != NULL);
    assert(hala_em_integration_route_count() == 3);
    assert(hala_em_integration_route_get(0) != NULL);
    assert(strcmp(hala_em_integration_route_get(0)->primary_object_id,
                  "interpretation_report") == 0);
    assert(strcmp(hala_em_integration_route_get(0)->asset_path,
                  "electromagnetics_optics_result_object_pack/interpretation_report") == 0);
    assert(hala_em_integration_route_get(1) != NULL);
    assert(strcmp(hala_em_integration_route_get(1)->target_system,
                  "task_scheduler") == 0);
    assert(strcmp(hala_em_integration_route_get(1)->primary_object_id,
                  "potential_record") == 0);
    assert(hala_em_integration_route_get(2) != NULL);
    assert(strcmp(hala_em_integration_route_get(2)->target_system,
                  "project_engineering_space") == 0);
    assert(strcmp(hala_em_integration_route_get(2)->primary_object_id,
                  "field_object") == 0);
    assert(hala_em_integration_route_find("hala.em.project_result_entry") != NULL);
    assert(hala_em_hardware_lane_count() == 3);
    assert(hala_em_hardware_lane_get(2) != NULL);
    assert(hala_em_hardware_lane_get(2)->capability_bit == HALA_EM_CAP_CUDA_CANDIDATE);
    assert(hala_em_hardware_lane_find("avx2_static_batch_lane") != NULL);
    assert(hala_em_promotion_rule_count() == 3);
    assert(hala_em_promotion_rule_get(0) != NULL);
    assert(hala_em_promotion_rule_get(0)->to_stage == HALA_EM_STAGE_FIRST_BATCH_USABLE);
    assert(hala_em_promotion_rule_find("cross_module_coordination_to_performance_closure") != NULL);
    assert(hala_em_foundation_readiness() != NULL);
    assert(hala_em_foundation_readiness()->promotion_target ==
           HALA_EM_STAGE_FIRST_BATCH_USABLE);
    assert(hala_em_foundation_readiness()->promotion_ready == 1);
    assert(hala_em_object_semantics_contract_get(-1) == NULL);
    assert(hala_em_reclaim_point_get(-1) == NULL);
    assert(hala_em_stage_deliverable_get(7) == NULL);
    assert(hala_em_public_capability_get(-1) == NULL);
    assert(hala_em_workflow_contract_get(3) == NULL);
    assert(hala_em_promotion_rule_get(3) == NULL);
    assert(hala_em_external_bridge_find("missing_bridge") == NULL);

    assert(hala_em_standard_case_parallel_plate(
               teaching, 9, 7, 0.02, 0.06, 5.0) == HALA_OK);
    assert(teaching->boundary_table->workflow_mask == boundary_contract->workflow_mask);
    assert(teaching->potential_record->workflow_mask == potential_contract->workflow_mask);
    assert(hala_em_field_object_validate(teaching->field_object) == HALA_OK);
    assert(hala_em_boundary_excitation_table_validate(teaching->boundary_table) == HALA_OK);
    assert(hala_em_potential_record_validate(teaching->potential_record) == HALA_OK);
    assert(hala_em_interpretation_report_validate(teaching->report) == HALA_OK);
    assert(hala_em_asset_package_validate(teaching->result_package) == HALA_OK);
    assert(hala_em_asset_package_validate(teaching->solver_cache_package) == HALA_OK);
    assert(hala_em_asset_package_validate(teaching->regression_package) == HALA_OK);
    assert(strcmp(teaching->result_package->asset_pack_id,
                  "em.result_object_pack") == 0);
    assert(strcmp(teaching->result_package->asset_path,
                  "electromagnetics_optics_result_object_pack") == 0);
    assert(strcmp(teaching->solver_cache_package->asset_pack_id,
                  "em.solver_cache_pack") == 0);
    assert(strcmp(teaching->regression_package->asset_path,
                  "standard_problem_and_regression_sample_pack") == 0);
    assert(hala_em_interpretation_report_format(
               teaching->report, report_text, sizeof(report_text)) == HALA_OK);
    assert(strstr(report_text, "report_id=em.parallel_plate.report") != NULL);
    assert(strstr(report_text, "summary=tag=teaching_sample") != NULL);
    assert(strstr(report_text,
                  "reclaim_points=runtime_error_model,runtime_diagnostic_tags,allocator_object_pool,tensor_sparse_container,numeric_special_core") != NULL);
    assert(strstr(report_text,
                  "object_semantics=em.field_object.freeze,em.boundary_excitation_table.freeze,em.potential_record.freeze,em.interpretation_report.freeze") != NULL);
    assert(strstr(report_text,
                  "stage_deliverables=formal_objects_contract_bundle,performance_budget_bundle,diagnostic_contract_bundle,foundation_documentation_bundle,parallel_plate_teaching_template_bundle,parallel_plate_public_sample_bundle,wire_bias_internal_sample_bundle") != NULL);
    assert(strstr(report_text,
                  "promotion_rules=foundation_freeze_to_first_batch_usable,first_batch_usable_to_cross_module_coordination,cross_module_coordination_to_performance_closure") != NULL);
    assert(strstr(report_text,
                  "foundation_promotion_target=first_batch_usable") != NULL);
    assert(hala_em_asset_package_manifest_format(
               teaching->result_package,
               package_manifest,
               sizeof(package_manifest)) == HALA_OK);
    assert(strstr(package_manifest, "package_id=em.parallel_plate.result_pkg") != NULL);
    assert(strstr(package_manifest, "asset_pack_id=em.result_object_pack") != NULL);
    assert(strstr(package_manifest,
                  "asset_pack_path=electromagnetics_optics_result_object_pack") != NULL);
    assert(strstr(package_manifest,
                  "reclaim_points=runtime_error_model,runtime_diagnostic_tags,allocator_object_pool,tensor_sparse_container,numeric_special_core") != NULL);
    assert(strstr(package_manifest,
                  "object_semantics=em.field_object.freeze,em.boundary_excitation_table.freeze,em.potential_record.freeze,em.interpretation_report.freeze") != NULL);
    assert(strstr(package_manifest,
                  "stage_deliverables=formal_objects_contract_bundle,performance_budget_bundle,diagnostic_contract_bundle,foundation_documentation_bundle,parallel_plate_teaching_template_bundle,parallel_plate_public_sample_bundle,wire_bias_internal_sample_bundle") != NULL);
    assert(strstr(package_manifest,
                  "external_bridges=hfss_workflow_reference_bridge,cst_static_field_capability_threshold_bridge,comsol_result_interpretation_bridge") != NULL);
    assert(strstr(package_manifest,
                  "promotion_rules=foundation_freeze_to_first_batch_usable,first_batch_usable_to_cross_module_coordination,cross_module_coordination_to_performance_closure") != NULL);
    assert(hala_em_asset_package_manifest_format(
               teaching->regression_package,
               package_manifest,
               sizeof(package_manifest)) == HALA_OK);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_manifest_id=em.standard_case_manifest") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "case_id=em.parallel_plate.reference") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "template_id=em.parallel_plate.teaching_template") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "acceptance_asset=standard_cases/em_parallel_plate_reference") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_spec_id=em.parallel_plate.sample_spec.freeze") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_grid=rectilinear_grid:nx=9,ny=7") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "workspace_entry=workspace://em/static/parallel_plate") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "scheduler_entry=scheduler://em/static/parallel_plate") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "project_entry=project://em/static/parallel_plate") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "workspace_route=hala.em.desktop_workspace_entry") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "scheduler_route=hala.em.scheduler_cache_entry") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "project_route=hala.em.project_result_entry") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "bridge_active=0") != NULL);
    assert(strstr((const char*)teaching->result_package->manifest_utf8->data,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_manifest_id=em.standard_case_manifest") == NULL);
    assert(strstr((const char*)teaching->solver_cache_package->manifest_utf8->data,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_manifest_id=em.standard_case_manifest") == NULL);
    assert(hala_em_standard_case_manifest_format(
               teaching,
               expected_case_manifest,
               sizeof(expected_case_manifest)) == HALA_OK);
    memset(&parsed_standard_manifest, 0, sizeof(parsed_standard_manifest));
    assert(hala_em_standard_case_manifest_parse(
               expected_case_manifest,
               &parsed_standard_manifest) == HALA_OK);
    assert(strcmp(parsed_standard_manifest.case_id,
                  "em.parallel_plate.reference") == 0);
    assert(parsed_standard_manifest.scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE);
    assert(parsed_standard_manifest.phase == HALA_EM_PHASE_ELECTROSTATIC);
    assert(parsed_standard_manifest.capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    assert(strcmp(parsed_standard_manifest.sample_spec.spec_id,
                  "em.parallel_plate.sample_spec.freeze") == 0);
    assert(parsed_standard_manifest.sample_spec.u_axis_count == 9);
    assert(parsed_standard_manifest.sample_spec.v_axis_count == 7);
    assert(parsed_standard_manifest.public_sample == 1);
    assert(parsed_standard_manifest.bridge_active == 0);
    assert(parsed_standard_manifest.bridge_name[0] == '\0');
    memset(&parsed_binding, 0, sizeof(parsed_binding));
    assert(hala_em_standard_case_manifest_binding_resolve(
               &parsed_standard_manifest,
               &parsed_binding) == HALA_OK);
    assert(parsed_binding.acceptance_case != NULL);
    assert(strcmp(parsed_binding.acceptance_case->case_id,
                  "em.parallel_plate.reference") == 0);
    assert(parsed_binding.template_asset != NULL);
    assert(strcmp(parsed_binding.template_asset->template_id,
                  "em.parallel_plate.teaching_template") == 0);
    assert(parsed_binding.project_route != NULL);
    assert(strcmp(parsed_binding.project_route->entry_id,
                  project_route->entry_id) == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_standard_case_manifest_handoff_build(
               &parsed_standard_manifest,
               &parsed_handoff) == HALA_OK);
    assert(hala_em_integration_entry_validate(&parsed_handoff.integration) == HALA_OK);
    assert(strcmp(parsed_handoff.acceptance_case.case_id,
                  parsed_standard_manifest.case_id) == 0);
    assert(parsed_handoff.acceptance_case.scenario ==
           parsed_standard_manifest.scenario);
    assert(strcmp(parsed_handoff.template_asset.template_id,
                  parsed_standard_manifest.template_id) == 0);
    assert(strcmp(parsed_handoff.template_asset.asset_path,
                  parsed_standard_manifest.template_asset) == 0);
    assert(strcmp(parsed_handoff.integration.workspace_entry,
                  teaching->integration.workspace_entry) == 0);
    assert(strcmp(parsed_handoff.integration.scheduler_entry,
                  teaching->integration.scheduler_entry) == 0);
    assert(strcmp(parsed_handoff.integration.project_entry,
                  teaching->integration.project_entry) == 0);
    assert(strcmp(parsed_handoff.workspace_route.entry_id,
                  workspace_route->entry_id) == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_standard_case_manifest_handoff_parse(
               expected_case_manifest,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.project_route.entry_id,
                  project_route->entry_id) == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_standard_case_manifest_handoff_read(
               teaching,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.acceptance_case.case_id,
                  teaching->case_id) == 0);
    assert(strcmp(parsed_handoff.template_asset.template_id,
                  parsed_standard_manifest.template_id) == 0);
    assert(strcmp(parsed_handoff.integration.workspace_entry,
                  teaching->integration.workspace_entry) == 0);
    assert(hala_em_regression_package_case_manifest_format(
               teaching->regression_package,
               extracted_case_manifest,
               sizeof(extracted_case_manifest)) == HALA_OK);
    assert(strcmp(extracted_case_manifest, expected_case_manifest) == 0);
    memset(&parsed_summary, 0, sizeof(parsed_summary));
    assert(hala_em_regression_package_case_manifest_parse(
               teaching->regression_package,
               &parsed_summary) == HALA_OK);
    assert(strcmp(parsed_summary.sample_manifest_id,
                  "em.standard_case_manifest") == 0);
    assert(strcmp(parsed_summary.packet_id,
                  "P1-EM-STATIC-FREEZE-018") == 0);
    assert(parsed_summary.stage == HALA_EM_STAGE_FOUNDATION_FREEZE);
    assert(strcmp(parsed_summary.case_id,
                  "em.parallel_plate.reference") == 0);
    assert(parsed_summary.scenario == HALA_EM_SCENARIO_TEACHING_SAMPLE);
    assert(parsed_summary.phase == HALA_EM_PHASE_ELECTROSTATIC);
    assert(parsed_summary.capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    assert(strcmp(parsed_summary.sample_spec.spec_id,
                  "em.parallel_plate.sample_spec.freeze") == 0);
    assert(parsed_summary.sample_spec.u_axis_count == 9);
    assert(parsed_summary.sample_spec.v_axis_count == 7);
    assert(strcmp(parsed_summary.template_id,
                  "em.parallel_plate.teaching_template") == 0);
    assert(strcmp(parsed_summary.workspace_route,
                  "hala.em.desktop_workspace_entry") == 0);
    assert(parsed_summary.bridge_active == 0);
    assert(parsed_summary.bridge_name[0] == '\0');
    assert(parsed_summary.bridge_scope[0] == '\0');
    memset(&parsed_binding, 0, sizeof(parsed_binding));
    assert(hala_em_regression_case_manifest_binding_resolve(
               &parsed_summary,
               &parsed_binding) == HALA_OK);
    assert(parsed_binding.acceptance_case != NULL);
    assert(strcmp(parsed_binding.acceptance_case->case_id,
                  "em.parallel_plate.reference") == 0);
    assert(parsed_binding.template_asset != NULL);
    assert(strcmp(parsed_binding.template_asset->template_id,
                  "em.parallel_plate.teaching_template") == 0);
    assert(parsed_binding.workspace_route != NULL);
    assert(strcmp(parsed_binding.workspace_route->entry_id,
                  workspace_route->entry_id) == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_regression_case_manifest_handoff_build(
               &parsed_summary,
               &parsed_handoff) == HALA_OK);
    assert(hala_em_integration_entry_validate(&parsed_handoff.integration) == HALA_OK);
    assert(strcmp(parsed_handoff.acceptance_case.case_id,
                  parsed_summary.case_id) == 0);
    assert(parsed_handoff.acceptance_case.scenario ==
           parsed_summary.scenario);
    assert(strcmp(parsed_handoff.template_asset.template_id,
                  parsed_summary.template_id) == 0);
    assert(strcmp(parsed_handoff.template_asset.asset_path,
                  parsed_summary.template_asset) == 0);
    assert(strcmp(parsed_handoff.integration.workspace_entry,
                  teaching->integration.workspace_entry) == 0);
    assert(strcmp(parsed_handoff.integration.scheduler_entry,
                  teaching->integration.scheduler_entry) == 0);
    assert(strcmp(parsed_handoff.integration.project_entry,
                  teaching->integration.project_entry) == 0);
    assert(strcmp(parsed_handoff.workspace_route.entry_id,
                  workspace_route->entry_id) == 0);
    assert(strcmp(parsed_handoff.workspace_route.target_system,
                  workspace_route->target_system) == 0);
    assert(strcmp(parsed_handoff.scheduler_route.entry_id,
                  scheduler_route->entry_id) == 0);
    assert(strcmp(parsed_handoff.project_route.entry_id,
                  project_route->entry_id) == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_regression_package_case_handoff_read(
               teaching->regression_package,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.acceptance_case.case_id,
                  teaching->case_id) == 0);
    assert(strcmp(parsed_handoff.template_asset.template_id,
                  parsed_summary.template_id) == 0);
    assert(strcmp(parsed_handoff.integration.project_entry,
                  teaching->integration.project_entry) == 0);
    assert(hala_em_regression_package_case_manifest_format(
               teaching->result_package,
               extracted_case_manifest,
               sizeof(extracted_case_manifest)) == HALA_EM_STATUS_PACKAGE_FAIL);
    assert(hala_em_regression_package_case_manifest_format(
               teaching->solver_cache_package,
               extracted_case_manifest,
               sizeof(extracted_case_manifest)) == HALA_EM_STATUS_PACKAGE_FAIL);
    memcpy(parsed_summary.sample_manifest_id, "dirty", sizeof("dirty"));
    assert(hala_em_regression_package_case_manifest_parse(
               teaching->result_package,
               &parsed_summary) == HALA_EM_STATUS_PACKAGE_FAIL);
    assert(parsed_summary.sample_manifest_id[0] == '\0');
    {
        char* mutated_manifest = (char*)teaching->regression_package->manifest_utf8->data;
        char* bridge_line = strstr(
            mutated_manifest,
            HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
            "bridge_name=\n");
        assert(bridge_line != NULL);
        memcpy(
            bridge_line +
                strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "bridge_name="),
            "hfss_workflow_reference_bridge",
            strlen("hfss_workflow_reference_bridge"));
        memset(&parsed_summary, 0, sizeof(parsed_summary));
        assert(hala_em_regression_package_case_manifest_parse(
                   teaching->regression_package,
                   &parsed_summary) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_summary.sample_manifest_id[0] == '\0');
    }
    {
        char mutated_manifest[HALA_EM_MANIFEST_CAP];
        char* drift;

        assert(hala_em_regression_package_case_manifest_format(
                   teaching->regression_package,
                   mutated_manifest,
                   sizeof(mutated_manifest)) == HALA_OK);
        drift = strstr(mutated_manifest,
                       "template_id=em.parallel_plate.teaching_template");
        assert(drift != NULL);
        drift[strlen("template_id=em.parallel_plate.")] = 'w';
        memset(&parsed_summary, 0x7f, sizeof(parsed_summary));
        assert(hala_em_regression_case_manifest_parse(
                   mutated_manifest,
                   &parsed_summary) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_summary.sample_manifest_id[0] == '\0');

        assert(hala_em_regression_package_case_manifest_format(
                   teaching->regression_package,
                   mutated_manifest,
                   sizeof(mutated_manifest)) == HALA_OK);
        drift = strstr(mutated_manifest, "runtime_alignment=");
        assert(drift != NULL);
        drift[strlen("runtime_alignment=")] = 'x';
        memset(&parsed_summary, 0x7f, sizeof(parsed_summary));
        assert(hala_em_regression_case_manifest_parse(
                   mutated_manifest,
                   &parsed_summary) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_summary.sample_manifest_id[0] == '\0');
    }
    {
        char mutated_standard_manifest[HALA_EM_MANIFEST_CAP];
        char* bridge_flag;

        memcpy(mutated_standard_manifest,
               expected_case_manifest,
               sizeof(mutated_standard_manifest));
        bridge_flag = strstr(mutated_standard_manifest, "bridge_active=0");
        assert(bridge_flag != NULL);
        bridge_flag[strlen("bridge_active=")] = '1';
        memset(&parsed_standard_manifest, 0x7f, sizeof(parsed_standard_manifest));
        assert(hala_em_standard_case_manifest_parse(
                   mutated_standard_manifest,
                   &parsed_standard_manifest) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_standard_manifest.sample_manifest_id[0] == '\0');
    }
    {
        char mutated_standard_manifest[HALA_EM_MANIFEST_CAP];
        char* drift;

        memcpy(mutated_standard_manifest,
               expected_case_manifest,
               sizeof(mutated_standard_manifest));
        drift = strstr(mutated_standard_manifest,
                       "template_id=em.parallel_plate.teaching_template");
        assert(drift != NULL);
        drift[strlen("template_id=em.parallel_plate.")] = 'w';
        memset(&parsed_standard_manifest, 0x7f, sizeof(parsed_standard_manifest));
        assert(hala_em_standard_case_manifest_parse(
                   mutated_standard_manifest,
                   &parsed_standard_manifest) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_standard_manifest.sample_manifest_id[0] == '\0');

        memcpy(mutated_standard_manifest,
               expected_case_manifest,
               sizeof(mutated_standard_manifest));
        drift = strstr(mutated_standard_manifest, "runtime_alignment=");
        assert(drift != NULL);
        drift[strlen("runtime_alignment=")] = 'x';
        memset(&parsed_standard_manifest, 0x7f, sizeof(parsed_standard_manifest));
        assert(hala_em_standard_case_manifest_parse(
                   mutated_standard_manifest,
                   &parsed_standard_manifest) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_standard_manifest.sample_manifest_id[0] == '\0');
    }
    assert(hala_em_standard_case_wire_bias(
               bridge, 8, 12, 0.01, 0.05, 2.0) == HALA_OK);
    assert(hala_em_standard_case_manifest_format(
               bridge,
               expected_case_manifest,
               sizeof(expected_case_manifest)) == HALA_OK);
    memset(&parsed_standard_manifest, 0, sizeof(parsed_standard_manifest));
    assert(hala_em_standard_case_manifest_parse(
               expected_case_manifest,
               &parsed_standard_manifest) == HALA_OK);
    assert(strcmp(parsed_standard_manifest.case_id,
                  "em.wire_bias.reference") == 0);
    assert(parsed_standard_manifest.scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    assert(parsed_standard_manifest.phase == HALA_EM_PHASE_MAGNETOSTATIC);
    assert(parsed_standard_manifest.capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY);
    assert(parsed_standard_manifest.public_sample == 0);
    assert(parsed_standard_manifest.bridge_active == 1);
    assert(strcmp(parsed_standard_manifest.bridge_name,
                  "hfss_workflow_reference_bridge") == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_standard_case_manifest_handoff_parse(
               expected_case_manifest,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.integration.workspace_entry,
                  bridge->integration.workspace_entry) == 0);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_standard_case_manifest_handoff_read(
               bridge,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.integration.project_entry,
                  bridge->integration.project_entry) == 0);
    {
        hala_em_standard_case_t* rebuilt_from_manifest = hala_em_standard_case_create();
        hala_em_standard_case_t* rebuilt_from_handoff = hala_em_standard_case_create();
        hala_em_standard_case_t* invalid_rebuild = hala_em_standard_case_create();
        hala_em_standard_case_manifest_summary_t rebuilt_summary;
        hala_em_standard_case_handoff_t rebuild_handoff;

        assert(rebuilt_from_manifest != NULL);
        assert(rebuilt_from_handoff != NULL);
        assert(invalid_rebuild != NULL);

        memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
        assert(hala_em_standard_case_build_from_manifest(
                   rebuilt_from_manifest,
                   expected_case_manifest) == HALA_OK);
        assert(hala_em_standard_case_manifest_read(
                   rebuilt_from_manifest,
                   &rebuilt_summary) == HALA_OK);
        assert(strcmp(rebuilt_summary.case_id,
                      "em.wire_bias.reference") == 0);
        assert(rebuilt_summary.bridge_active == 1);

        memset(&rebuild_handoff, 0, sizeof(rebuild_handoff));
        assert(hala_em_standard_case_manifest_handoff_parse(
                   expected_case_manifest,
                   &rebuild_handoff) == HALA_OK);
        assert(hala_em_standard_case_build_from_handoff(
                   rebuilt_from_handoff,
                   &rebuild_handoff) == HALA_OK);
        memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
        assert(hala_em_standard_case_manifest_read(
                   rebuilt_from_handoff,
                   &rebuilt_summary) == HALA_OK);
        assert(strcmp(rebuilt_summary.project_route,
                      project_route->entry_id) == 0);
        rebuild_handoff.project_route.entry_id =
            "hala.em.desktop_workspace_entry";
        assert(hala_em_standard_case_build_from_handoff(
                   invalid_rebuild,
                   &rebuild_handoff) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(hala_em_standard_case_build_from_manifest(
                   NULL,
                   expected_case_manifest) == HALA_ERR_INVALID_ARG);

        hala_em_standard_case_destroy(invalid_rebuild);
        hala_em_standard_case_destroy(rebuilt_from_handoff);
        hala_em_standard_case_destroy(rebuilt_from_manifest);
    }
    memset(&parsed_standard_manifest, 0, sizeof(parsed_standard_manifest));
    assert(hala_em_standard_case_manifest_read(
               bridge,
               &parsed_standard_manifest) == HALA_OK);
    assert(strcmp(parsed_standard_manifest.case_id,
                  "em.wire_bias.reference") == 0);
    assert(parsed_standard_manifest.bridge_active == 1);
    memcpy(parsed_standard_manifest.project_route,
           "hala.em.desktop_workspace_entry",
           sizeof("hala.em.desktop_workspace_entry"));
    memset(&parsed_handoff, 0x7f, sizeof(parsed_handoff));
    assert(hala_em_standard_case_manifest_handoff_build(
               &parsed_standard_manifest,
               &parsed_handoff) == HALA_EM_STATUS_PACKAGE_FAIL);
    assert(parsed_handoff.integration.workspace_entry[0] == '\0');
    assert(parsed_handoff.workspace_route.entry_id == NULL);
    memset(&parsed_summary, 0, sizeof(parsed_summary));
    assert(hala_em_regression_package_case_manifest_parse(
               bridge->regression_package,
               &parsed_summary) == HALA_OK);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_regression_package_case_handoff_read(
               bridge->regression_package,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.integration.workspace_entry,
                  bridge->integration.workspace_entry) == 0);
    memcpy(parsed_summary.project_route,
           "hala.em.desktop_workspace_entry",
           sizeof("hala.em.desktop_workspace_entry"));
    memset(&parsed_handoff, 0x7f, sizeof(parsed_handoff));
    assert(hala_em_regression_case_manifest_handoff_build(
               &parsed_summary,
               &parsed_handoff) == HALA_EM_STATUS_PACKAGE_FAIL);
    assert(parsed_handoff.integration.workspace_entry[0] == '\0');
    assert(parsed_handoff.workspace_route.entry_id == NULL);
    assert(hala_em_standard_case_validate(teaching) == HALA_OK);
    memcpy(saved_case_id, teaching->case_id, sizeof(saved_case_id));
    memset(teaching->case_id, 0, sizeof(teaching->case_id));
    memcpy(teaching->case_id, "em.unregistered.reference", sizeof("em.unregistered.reference"));
    assert(hala_em_standard_case_validate(teaching) == HALA_EM_STATUS_DELIVERABLE_GAP);
    memcpy(teaching->case_id, saved_case_id, sizeof(saved_case_id));
    assert(teaching->report->acceptance.fully_passed == 1);
    assert(teaching->report->capability_state == HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    assert(strstr((const char*)teaching->result_package->manifest_utf8->data,
                  "public_capabilities=formal_objects,result_package,regression_package,teaching_template,integration_entry") != NULL);
    assert(hala_em_standard_case_parallel_plate(
               teaching, 9, 7, 0.02, 0.06, 0.0) == HALA_ERR_INVALID_ARG);
    assert(hala_em_standard_case_parallel_plate(
               teaching, 46341, 46341, 0.02, 0.06, 5.0) == HALA_ERR_INVALID_ARG);

    memcpy(saved_workspace, teaching->integration.workspace_entry, sizeof(saved_workspace));
    strcpy(teaching->integration.workspace_entry, "bad://entry");
    assert(hala_em_integration_entry_validate(&teaching->integration) != HALA_OK);
    memcpy(teaching->integration.workspace_entry, saved_workspace, sizeof(saved_workspace));

    saved_boundary_kind = ((int32_t*)teaching->boundary_table->boundary_kinds->data)[0];
    ((int32_t*)teaching->boundary_table->boundary_kinds->data)[0] = HALA_EM_BOUNDARY_TOTAL_CURRENT;
    assert(hala_em_boundary_excitation_table_validate(teaching->boundary_table) != HALA_OK);
    ((int32_t*)teaching->boundary_table->boundary_kinds->data)[0] = saved_boundary_kind;

    saved_enabled = ((uint8_t*)teaching->boundary_table->enabled->data)[0];
    ((uint8_t*)teaching->boundary_table->enabled->data)[0] = 2u;
    assert(hala_em_boundary_excitation_table_validate(teaching->boundary_table) != HALA_OK);
    ((uint8_t*)teaching->boundary_table->enabled->data)[0] = saved_enabled;

    saved_frequency = teaching->field_object->frequency_hz;
    teaching->field_object->frequency_hz = 1.0;
    assert(hala_em_field_object_validate(teaching->field_object) != HALA_OK);
    teaching->field_object->frequency_hz = saved_frequency;

    saved_result_kind = ((int32_t*)teaching->result_package->object_kinds->data)[1];
    ((int32_t*)teaching->result_package->object_kinds->data)[1] = HALA_EM_OBJECT_POTENTIAL_RECORD;
    assert(hala_em_asset_package_validate(teaching->result_package) != HALA_OK);
    ((int32_t*)teaching->result_package->object_kinds->data)[1] = saved_result_kind;

    assert(hala_em_standard_case_wire_bias(
               bridge, 8, 12, 0.01, 0.05, 2.0) == HALA_OK);
    assert(bridge->boundary_table->workflow_mask == boundary_contract->workflow_mask);
    assert(bridge->potential_record->workflow_mask == potential_contract->workflow_mask);
    assert(hala_em_field_object_validate(bridge->field_object) == HALA_OK);
    assert(hala_em_boundary_excitation_table_validate(bridge->boundary_table) == HALA_OK);
    assert(hala_em_potential_record_validate(bridge->potential_record) == HALA_OK);
    assert(hala_em_interpretation_report_validate(bridge->report) == HALA_OK);
    assert(hala_em_asset_package_validate(bridge->result_package) == HALA_OK);
    assert(hala_em_asset_package_validate(bridge->solver_cache_package) == HALA_OK);
    assert(hala_em_asset_package_validate(bridge->regression_package) == HALA_OK);
    assert(strcmp(bridge->result_package->asset_pack_id,
                  "em.result_object_pack") == 0);
    assert(strcmp(bridge->solver_cache_package->asset_path,
                  "field_update_and_solver_cache_pack") == 0);
    assert(hala_em_interpretation_report_format(
               bridge->report, report_text, sizeof(report_text)) == HALA_OK);
    assert(strstr(report_text, "capability_state=internal_only") != NULL);
    assert(hala_em_asset_package_manifest_format(
               bridge->regression_package,
               package_manifest,
               sizeof(package_manifest)) == HALA_OK);
    assert(strstr(package_manifest, "package_id=em.wire_bias.regression_pkg") != NULL);
    assert(strstr(package_manifest,
                  "asset_pack_path=standard_problem_and_regression_sample_pack") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_manifest_id=em.standard_case_manifest") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "case_id=em.wire_bias.reference") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "template_id=em.wire_bias.harmonic_template") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "acceptance_asset=standard_cases/em_wire_bias_reference") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "workspace_entry=workspace://em/static/wire_bias") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "scheduler_entry=scheduler://em/static/wire_bias") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "project_entry=project://em/static/harmonic_bridge") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "workspace_route=hala.em.desktop_workspace_entry") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "scheduler_route=hala.em.scheduler_cache_entry") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "project_route=hala.em.project_result_entry") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "bridge_active=1") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "bridge_name=hfss_workflow_reference_bridge") != NULL);
    assert(strstr(package_manifest,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "bridge_scope=hfss_reference+cst_comsol_threshold") != NULL);
    assert(strstr((const char*)bridge->result_package->manifest_utf8->data,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_manifest_id=em.standard_case_manifest") == NULL);
    assert(strstr((const char*)bridge->solver_cache_package->manifest_utf8->data,
                  HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                  "sample_manifest_id=em.standard_case_manifest") == NULL);
    assert(hala_em_standard_case_manifest_format(
               bridge,
               expected_case_manifest,
               sizeof(expected_case_manifest)) == HALA_OK);
    assert(hala_em_regression_package_case_manifest_format(
               bridge->regression_package,
               extracted_case_manifest,
               sizeof(extracted_case_manifest)) == HALA_OK);
    assert(strcmp(extracted_case_manifest, expected_case_manifest) == 0);
    memset(&parsed_summary, 0, sizeof(parsed_summary));
    assert(hala_em_regression_case_manifest_parse(
               extracted_case_manifest,
               &parsed_summary) == HALA_OK);
    assert(strcmp(parsed_summary.case_id,
                  "em.wire_bias.reference") == 0);
    memset(&parsed_summary, 0, sizeof(parsed_summary));
    assert(hala_em_regression_package_case_manifest_parse(
               bridge->regression_package,
               &parsed_summary) == HALA_OK);
    assert(strcmp(parsed_summary.case_id,
                  "em.wire_bias.reference") == 0);
    assert(parsed_summary.scenario == HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    assert(parsed_summary.phase == HALA_EM_PHASE_MAGNETOSTATIC);
    assert(parsed_summary.capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY);
    assert(strcmp(parsed_summary.template_id,
                  "em.wire_bias.harmonic_template") == 0);
    assert(parsed_summary.bridge_active == 1);
    assert(strcmp(parsed_summary.bridge_name,
                  "hfss_workflow_reference_bridge") == 0);
    assert(strcmp(parsed_summary.bridge_scope,
                  "hfss_reference+cst_comsol_threshold") == 0);
    memset(&parsed_summary, 0, sizeof(parsed_summary));
    assert(hala_em_regression_package_case_manifest_read(
               bridge->regression_package,
               &parsed_summary) == HALA_OK);
    assert(strcmp(parsed_summary.case_id,
                  "em.wire_bias.reference") == 0);
    assert(parsed_summary.bridge_active == 1);
    memset(&parsed_handoff, 0, sizeof(parsed_handoff));
    assert(hala_em_regression_case_manifest_handoff_parse(
               extracted_case_manifest,
               &parsed_handoff) == HALA_OK);
    assert(strcmp(parsed_handoff.integration.workspace_entry,
                  bridge->integration.workspace_entry) == 0);
    assert(hala_em_regression_package_case_manifest_format(
               bridge->result_package,
               extracted_case_manifest,
               sizeof(extracted_case_manifest)) == HALA_EM_STATUS_PACKAGE_FAIL);
    assert(hala_em_regression_package_case_manifest_format(
               bridge->solver_cache_package,
               extracted_case_manifest,
               sizeof(extracted_case_manifest)) == HALA_EM_STATUS_PACKAGE_FAIL);
    {
        char* mutated_manifest = (char*)bridge->regression_package->manifest_utf8->data;
        char* packet_line = strstr(
            mutated_manifest,
            HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
            "packet_id=P1-EM-STATIC-FREEZE-018");
        assert(packet_line != NULL);
        memcpy(
            packet_line +
                strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
                       "packet_id=P1-EM-STATIC-FREEZE-"),
            "999",
            3);
        memset(&parsed_summary, 0, sizeof(parsed_summary));
        assert(hala_em_regression_package_case_manifest_parse(
                   bridge->regression_package,
                   &parsed_summary) == HALA_EM_STATUS_PACKAGE_FAIL);
        assert(parsed_summary.packet_id[0] == '\0');
    }
    assert(hala_em_standard_case_validate(bridge) == HALA_OK);
    memcpy(saved_case_id, bridge->case_id, sizeof(saved_case_id));
    memset(bridge->case_id, 0, sizeof(bridge->case_id));
    memcpy(bridge->case_id, "em.parallel_plate.reference", sizeof("em.parallel_plate.reference"));
    assert(hala_em_standard_case_validate(bridge) == HALA_EM_STATUS_DELIVERABLE_GAP);
    memcpy(bridge->case_id, saved_case_id, sizeof(saved_case_id));
    assert(bridge->report->acceptance.fully_passed == 1);
    assert(bridge->report->capability_state == HALA_EM_CAPABILITY_INTERNAL_ONLY);
    assert(bridge->contract.bridge_plan.active == 1);
    assert(strcmp(bridge->contract.bridge_plan.bridge_name,
                  packet->external_bridge_plan->bridge_name) == 0);
    assert(strstr((const char*)bridge->regression_package->manifest_utf8->data,
                  "bridge_name=hfss_workflow_reference_bridge") != NULL);
    assert(strstr((const char*)bridge->report->explanation,
                  "bridge_scope=hfss_reference+cst_comsol_threshold") != NULL);
    assert(strstr((const char*)bridge->result_package->manifest_utf8->data,
                  "foundation_packet=P1-EM-STATIC-FREEZE-018") != NULL);
    assert(strstr((const char*)teaching->report->summary,
                  "packet=P1-EM-STATIC-FREEZE-018") != NULL);
    manual_perf = teaching->report->perf;
    assert(hala_em_acceptance_evaluate(
               teaching,
               teaching->field_object,
               teaching->boundary_table,
               teaching->potential_record,
               teaching->report,
               &manual_perf,
               &manual_acceptance) == HALA_OK);
    assert(manual_acceptance.fully_passed == 1);
    assert(manual_acceptance.status == HALA_OK);
    assert(hala_em_interpretation_report_build(
               manual_report,
               teaching->field_object,
               teaching->boundary_table,
               teaching->potential_record,
               &teaching->contract,
               &teaching->integration,
               &manual_acceptance,
               &manual_perf,
               "manual_acceptance") == HALA_OK);
    assert(hala_em_asset_package_build(
               manual_package,
               HALA_EM_PACKAGE_RESULT_OBJECT,
               "em.parallel_plate.manual_pkg",
               &teaching->contract,
               &teaching->integration,
               teaching->field_object,
               teaching->boundary_table,
               teaching->potential_record,
               manual_report) == HALA_OK);
    assert(hala_em_asset_package_manifest_format(
               manual_package,
               manual_manifest,
               sizeof(manual_manifest)) == HALA_OK);
    assert(strstr(manual_manifest, "package_id=em.parallel_plate.manual_pkg") != NULL);
    assert(strstr(manual_manifest, "asset_pack_id=em.result_object_pack") != NULL);
    manual_perf.total_us = -1;
    assert(hala_em_acceptance_evaluate(
               teaching,
               teaching->field_object,
               teaching->boundary_table,
               teaching->potential_record,
               teaching->report,
               &manual_perf,
               &manual_acceptance) == HALA_EM_STATUS_INVALID_OBJECT);
    manual_perf = teaching->report->perf;
    manual_report->phase = HALA_EM_PHASE_MAGNETOSTATIC;
    assert(hala_em_acceptance_evaluate(
               teaching,
               teaching->field_object,
               teaching->boundary_table,
               teaching->potential_record,
               manual_report,
               &manual_perf,
               &manual_acceptance) == HALA_EM_STATUS_INVALID_OBJECT);
    manual_report->phase = teaching->phase;
    assert(hala_em_standard_case_wire_bias(
               bridge, 8, 12, 0.01, 0.05, 0.0) == HALA_ERR_INVALID_ARG);
    assert(hala_em_standard_case_wire_bias(
               bridge, 46341, 46341, 0.01, 0.05, 2.0) == HALA_ERR_INVALID_ARG);

    assert(hala_em_freeze_run_self_test() == 0);

    hala_em_asset_package_destroy(manual_package);
    hala_em_interpretation_report_destroy(manual_report);
    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    return 0;
}
