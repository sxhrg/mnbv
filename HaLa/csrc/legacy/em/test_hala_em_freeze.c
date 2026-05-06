#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_em.h"

#include "../../include/hala_memory.h"
#include <string.h>

#include "../../tests/hala_test.h"

int hala_em_freeze_legacy_self_check(void);

TEST(em_foundation_contracts_are_complete) {
    ASSERT_EQ(hala_em_foundation_packet_validate(), HALA_OK);
    ASSERT_NOT_NULL(hala_em_foundation_packet());
    ASSERT_TRUE(hala_em_public_capability_count() >= 5);
    ASSERT_TRUE(hala_em_internal_validation_capability_count() >= 5);
    ASSERT_TRUE(hala_em_formal_object_contract_count() >= 4);
    ASSERT_TRUE(hala_em_object_semantics_contract_count() >= 4);
    ASSERT_TRUE(hala_em_workflow_contract_count() >= 3);
    ASSERT_TRUE(hala_em_acceptance_gate_contract_count() >= 3);
    ASSERT_TRUE(hala_em_external_bridge_count() >= 3);
    ASSERT_TRUE(hala_em_relationship_contract_count() >= 10);
    ASSERT_TRUE(hala_em_reclaim_point_count() >= 5);
    ASSERT_TRUE(hala_em_asset_pack_contract_count() >= 3);
    ASSERT_TRUE(hala_em_stage_deliverable_count() >= 7);
    ASSERT_TRUE(hala_em_acceptance_case_desc_count() >= 2);
    ASSERT_TRUE(hala_em_integration_route_count() >= 3);
    ASSERT_TRUE(hala_em_hardware_lane_count() >= 3);
    ASSERT_TRUE(hala_em_promotion_rule_count() >= 3);
    ASSERT_NOT_NULL(hala_em_foundation_readiness());
    PASS();
}

TEST(em_foundation_docs_and_integration_routes_are_frozen) {
    const hala_em_object_semantics_contract_t* field_semantics =
        hala_em_object_semantics_contract_find("field_object");
    const hala_em_object_semantics_contract_t* potential_semantics =
        hala_em_object_semantics_contract_find("potential_record");
    const hala_em_object_semantics_contract_t* report_semantics =
        hala_em_object_semantics_contract_find_by_semantic_id(
            "em.interpretation_report.freeze");
    const hala_em_acceptance_case_desc_t* public_case =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_acceptance_case_desc_t* bridge_case =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    const hala_em_asset_pack_contract_t* result_pack =
        hala_em_asset_pack_contract_for_package_kind(HALA_EM_PACKAGE_RESULT_OBJECT);
    const hala_em_asset_pack_contract_t* solver_pack =
        hala_em_asset_pack_contract_for_package_kind(HALA_EM_PACKAGE_SOLVER_CACHE);
    const hala_em_asset_pack_contract_t* regression_pack =
        hala_em_asset_pack_contract_find("em.regression_sample_pack");
    const hala_em_template_asset_t* teaching_template =
        hala_em_template_asset_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_template_asset_t* bridge_template =
        hala_em_template_asset_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    const hala_em_integration_route_t* workspace_route =
        hala_em_integration_route_find("hala.em.desktop_workspace_entry");
    const hala_em_integration_route_t* scheduler_route =
        hala_em_integration_route_find("hala.em.scheduler_cache_entry");
    const hala_em_integration_route_t* project_route =
        hala_em_integration_route_find("hala.em.project_result_entry");
    char foundation_text[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(public_case);
    ASSERT_EQ(strcmp(public_case->case_id, "em.parallel_plate.reference"), 0);
    ASSERT_NOT_NULL(field_semantics);
    ASSERT_EQ(strcmp(field_semantics->primary_pack_id, "em.result_object_pack"), 0);
    ASSERT_EQ(strcmp(field_semantics->project_route_id, "hala.em.project_result_entry"), 0);
    ASSERT_EQ(strcmp(field_semantics->acceptance_gate_ids,
                     "functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate"), 0);
    ASSERT_NOT_NULL(potential_semantics);
    ASSERT_EQ(strcmp(potential_semantics->scheduler_route_id,
                     "hala.em.scheduler_cache_entry"), 0);
    ASSERT_NOT_NULL(report_semantics);
    ASSERT_EQ(report_semantics->object_kind, HALA_EM_OBJECT_INTERPRETATION_REPORT);
    ASSERT_EQ(strcmp(report_semantics->object_id, "interpretation_report"), 0);
    ASSERT_TRUE(hala_em_object_semantics_contract_find_by_semantic_id("") == NULL);
    ASSERT_TRUE(hala_em_object_semantics_contract_find_by_semantic_id("em.missing.freeze") == NULL);
    ASSERT_EQ(strcmp(public_case->documentation_asset,
                     "templates/em_parallel_plate_teaching_sample"), 0);
    ASSERT_NOT_NULL(result_pack);
    ASSERT_EQ(strcmp(result_pack->asset_path, "electromagnetics_optics_result_object_pack"), 0);
    ASSERT_NOT_NULL(solver_pack);
    ASSERT_EQ(strcmp(solver_pack->asset_path, "field_update_and_solver_cache_pack"), 0);
    ASSERT_NOT_NULL(regression_pack);
    ASSERT_EQ(strcmp(regression_pack->asset_path,
                     "standard_problem_and_regression_sample_pack"), 0);
    ASSERT_NOT_NULL(teaching_template);
    ASSERT_EQ(strcmp(teaching_template->template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(strcmp(teaching_template->documentation_asset,
                     "templates/em_parallel_plate_teaching_sample"), 0);
    ASSERT_NOT_NULL(bridge_case);
    ASSERT_EQ(strcmp(bridge_case->case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(strcmp(bridge_case->documentation_asset,
                     "research_samples/em_wire_bias_harmonic_bridge"), 0);
    ASSERT_NOT_NULL(bridge_template);
    ASSERT_EQ(strcmp(bridge_template->template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(strcmp(bridge_template->documentation_asset,
                     "research_samples/em_wire_bias_harmonic_bridge"), 0);
    ASSERT_TRUE(hala_em_template_asset_for_scenario((hala_em_scenario_t)0) == NULL);
    ASSERT_TRUE(hala_em_acceptance_case_desc_for_scenario((hala_em_scenario_t)0) == NULL);
    ASSERT_EQ(hala_em_foundation_packet_format(foundation_text, sizeof(foundation_text)), HALA_OK);
    ASSERT_NOT_NULL(strstr(
        foundation_text,
        "runtime_alignment=runtime.error_model,runtime.diagnostic_tags,memory.object_pool,array.tensor_sparse_container,numeric.special_function_core"));
    ASSERT_NOT_NULL(strstr(
        foundation_text,
        "documentation_assets=foundation_docs/em_static_freeze_packet,templates/em_parallel_plate_teaching_sample,research_samples/em_wire_bias_harmonic_bridge"));
    ASSERT_NOT_NULL(strstr(foundation_text, "blocking_items=none"));

    ASSERT_NOT_NULL(workspace_route);
    ASSERT_EQ(strcmp(workspace_route->target_system, "desktop_shell.workspace"), 0);
    ASSERT_EQ(strcmp(workspace_route->primary_object_id, "interpretation_report"), 0);
    ASSERT_EQ(strcmp(workspace_route->asset_path,
                     "electromagnetics_optics_result_object_pack/interpretation_report"), 0);

    ASSERT_NOT_NULL(scheduler_route);
    ASSERT_EQ(strcmp(scheduler_route->target_system, "task_scheduler"), 0);
    ASSERT_EQ(strcmp(scheduler_route->primary_object_id, "potential_record"), 0);
    ASSERT_EQ(strcmp(scheduler_route->asset_path,
                     "field_update_and_solver_cache_pack/potential_record"), 0);

    ASSERT_NOT_NULL(project_route);
    ASSERT_EQ(strcmp(project_route->target_system, "project_engineering_space"), 0);
    ASSERT_EQ(strcmp(project_route->primary_object_id, "field_object"), 0);
    ASSERT_EQ(strcmp(project_route->asset_path,
                     "electromagnetics_optics_result_object_pack/field_object"), 0);
    PASS();
}

TEST(em_standard_case_catalog_formats_frozen_samples_templates_and_routes) {
    char catalog_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_standard_case_catalog_format(catalog_text, sizeof(catalog_text)), HALA_OK);
    ASSERT_NOT_NULL(strstr(catalog_text, "catalog_id=em.standard_case_catalog"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case_count=2"));
    ASSERT_NOT_NULL(strstr(catalog_text, "template_count=2"));
    ASSERT_NOT_NULL(strstr(catalog_text, "workspace_entry=hala.em.desktop_workspace_entry"));
    ASSERT_NOT_NULL(strstr(catalog_text, "scheduler_entry=hala.em.scheduler_cache_entry"));
    ASSERT_NOT_NULL(strstr(catalog_text, "project_entry=hala.em.project_result_entry"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[0].case_id=em.parallel_plate.reference"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[0].capability_state=public_freeze"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[0].template_id=em.parallel_plate.teaching_template"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[0].documentation_asset=templates/em_parallel_plate_teaching_sample"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[0].bridge_active=0"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[1].case_id=em.wire_bias.reference"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[1].capability_state=internal_only"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[1].template_id=em.wire_bias.harmonic_template"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[1].bridge_name=hfss_workflow_reference_bridge"));
    ASSERT_NOT_NULL(strstr(catalog_text, "case[1].bridge_scope=hfss_reference+cst_comsol_threshold"));
    PASS();
}

TEST(em_formal_object_ledger_formats_frozen_object_semantics) {
    char ledger_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_formal_object_ledger_format(ledger_text, sizeof(ledger_text)), HALA_OK);
    ASSERT_NOT_NULL(strstr(ledger_text, "ledger_id=em.formal_object_ledger"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object_count=4"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[0].object_id=field_object"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[0].project_route=hala.em.project_result_entry"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[0].shared_foundation_contract=runtime.error_model+memory.object_pool+array.tensor_sparse_container+numeric.special_function_core"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[1].object_id=boundary_excitation_table"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[1].primary_pack=em.solver_cache_pack"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[2].object_id=potential_record"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[2].scheduler_route=hala.em.scheduler_cache_entry"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[3].object_id=interpretation_report"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[3].workspace_route=hala.em.desktop_workspace_entry"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[3].acceptance_gates=functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate"));
    ASSERT_NOT_NULL(strstr(ledger_text, "object[3].writeback_target=doc02://foundation/em_interpretation_report_semantics"));
    ASSERT_NOT_NULL(strstr(ledger_text, "result_pack_ledger=field_object,interpretation_report"));
    ASSERT_NOT_NULL(strstr(ledger_text, "solver_cache_pack_ledger=boundary_excitation_table,potential_record"));
    ASSERT_NOT_NULL(strstr(ledger_text, "regression_pack_ledger=field_object,boundary_excitation_table,potential_record,interpretation_report"));
    PASS();
}

TEST(em_formal_object_ledger_parses_into_frozen_summary) {
    hala_em_formal_object_ledger_summary_t summary;
    char ledger_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_formal_object_ledger_format(ledger_text, sizeof(ledger_text)), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_formal_object_ledger_parse(ledger_text, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.ledger_id, "em.formal_object_ledger"), 0);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(summary.object_count, 4);
    ASSERT_EQ(strcmp(summary.result_pack_ledger, "field_object,interpretation_report"), 0);
    ASSERT_EQ(strcmp(summary.solver_cache_pack_ledger, "boundary_excitation_table,potential_record"), 0);
    ASSERT_EQ(strcmp(summary.regression_pack_ledger,
                     "field_object,boundary_excitation_table,potential_record,interpretation_report"), 0);

    ASSERT_EQ(strcmp(summary.objects[0].object_id, "field_object"), 0);
    ASSERT_EQ(strcmp(summary.objects[0].semantic_id, "em.field_object.freeze"), 0);
    ASSERT_EQ(summary.objects[0].object_kind, HALA_EM_OBJECT_FIELD);
    ASSERT_EQ(summary.objects[0].capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(strcmp(summary.objects[0].primary_pack, "em.result_object_pack"), 0);
    ASSERT_EQ(strcmp(summary.objects[0].project_route, "hala.em.project_result_entry"), 0);
    ASSERT_EQ(strcmp(summary.objects[0].acceptance_gates,
                     "functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate"), 0);

    ASSERT_EQ(strcmp(summary.objects[1].object_id, "boundary_excitation_table"), 0);
    ASSERT_EQ(strcmp(summary.objects[1].workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(summary.objects[1].scheduler_route, "hala.em.scheduler_cache_entry"), 0);

    ASSERT_EQ(strcmp(summary.objects[2].object_id, "potential_record"), 0);
    ASSERT_EQ(summary.objects[2].object_kind, HALA_EM_OBJECT_POTENTIAL_RECORD);
    ASSERT_EQ(strcmp(summary.objects[2].reference_profile,
                     "comsol_result_interpretation_threshold"), 0);

    ASSERT_EQ(strcmp(summary.objects[3].object_id, "interpretation_report"), 0);
    ASSERT_EQ(summary.objects[3].object_kind, HALA_EM_OBJECT_INTERPRETATION_REPORT);
    ASSERT_EQ(strcmp(summary.objects[3].workspace_route, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(strcmp(summary.objects[3].writeback_target,
                     "doc02://foundation/em_interpretation_report_semantics"), 0);
    PASS();
}

TEST(em_formal_object_ledger_read_round_trips_frozen_summary) {
    hala_em_formal_object_ledger_summary_t summary;
    char ledger_text[HALA_EM_MANIFEST_CAP];

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_formal_object_ledger_read(&summary), HALA_OK);
    ASSERT_EQ(summary.object_count, 4);
    ASSERT_EQ(strcmp(summary.objects[0].shared_foundation_contract,
                     "runtime.error_model+memory.object_pool+array.tensor_sparse_container+numeric.special_function_core"), 0);
    ASSERT_EQ(strcmp(summary.objects[1].primary_pack, "em.solver_cache_pack"), 0);
    ASSERT_EQ(strcmp(summary.objects[2].scheduler_route, "hala.em.scheduler_cache_entry"), 0);
    ASSERT_EQ(strcmp(summary.objects[3].workspace_route, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(strcmp(summary.objects[3].acceptance_gates,
                     "functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate"), 0);

    ASSERT_EQ(hala_em_formal_object_ledger_format(ledger_text, sizeof(ledger_text)), HALA_OK);
    ASSERT_EQ(hala_em_formal_object_ledger_parse(ledger_text, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    PASS();
}

TEST(em_formal_object_ledger_parse_rejects_drifted_payload) {
    hala_em_formal_object_ledger_summary_t summary;
    char ledger_text[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_EQ(hala_em_formal_object_ledger_format(ledger_text, sizeof(ledger_text)), HALA_OK);
    drift = strstr(
        ledger_text,
        "object[2].acceptance_gates=functional_completeness_gate,numerical_stability_gate,performance_ceiling_gate");
    ASSERT_NOT_NULL(drift);
    drift[strlen("object[2].acceptance_gates=functional_")] = 'x';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_formal_object_ledger_parse(ledger_text, &summary),
              HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.ledger_id[0], '\0');
    PASS();
}

TEST(em_formal_objects_export_object_manifests_and_reject_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_field_object_manifest_summary_t field_summary;
    hala_em_boundary_excitation_table_manifest_summary_t boundary_summary;
    hala_em_potential_record_manifest_summary_t potential_summary;
    hala_em_interpretation_report_manifest_summary_t report_summary;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);

    memset(&field_summary, 0, sizeof(field_summary));
    ASSERT_EQ(
        hala_em_field_object_manifest_format(
            teaching->field_object,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(hala_em_field_object_manifest_parse(manifest, &field_summary), HALA_OK);
    ASSERT_EQ(strcmp(field_summary.field_object, teaching->field_object->object_id), 0);
    ASSERT_EQ(strcmp(field_summary.project_route, "hala.em.project_result_entry"), 0);
    ASSERT_EQ(hala_em_field_object_manifest_read(teaching->field_object, &field_summary), HALA_OK);
    ASSERT_EQ(strcmp(field_summary.coordinates_shape, "63x3"), 0);

    drift = strstr(manifest, "project_route=hala.em.project_result_entry");
    ASSERT_NOT_NULL(drift);
    drift[strlen("project_route=hala.em.")] = 'x';
    memset(&field_summary, 0x7f, sizeof(field_summary));
    ASSERT_EQ(
        hala_em_field_object_manifest_parse(manifest, &field_summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(field_summary.field_manifest_id[0], '\0');

    memset(&boundary_summary, 0, sizeof(boundary_summary));
    ASSERT_EQ(
        hala_em_boundary_excitation_table_manifest_format(
            teaching->boundary_table,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_boundary_excitation_table_manifest_parse(manifest, &boundary_summary),
        HALA_OK);
    ASSERT_EQ(strcmp(boundary_summary.boundary_table, teaching->boundary_table->object_id), 0);
    ASSERT_EQ(boundary_summary.active_entry_count, 2);
    ASSERT_EQ(
        hala_em_boundary_excitation_table_manifest_read(
            teaching->boundary_table,
            &boundary_summary),
        HALA_OK);
    ASSERT_EQ(strcmp(boundary_summary.primary_pack, "em.solver_cache_pack"), 0);

    drift = strstr(manifest, "reference_profile=cst_static_field_capability_threshold");
    ASSERT_NOT_NULL(drift);
    drift[strlen("reference_profile=")] = 'x';
    memset(&boundary_summary, 0x7f, sizeof(boundary_summary));
    ASSERT_EQ(
        hala_em_boundary_excitation_table_manifest_parse(manifest, &boundary_summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(boundary_summary.boundary_manifest_id[0], '\0');

    memset(&potential_summary, 0, sizeof(potential_summary));
    ASSERT_EQ(
        hala_em_potential_record_manifest_format(
            teaching->potential_record,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_potential_record_manifest_parse(manifest, &potential_summary),
        HALA_OK);
    ASSERT_EQ(strcmp(potential_summary.potential_record, teaching->potential_record->object_id), 0);
    ASSERT_EQ(strcmp(potential_summary.scheduler_route, "hala.em.scheduler_cache_entry"), 0);
    ASSERT_EQ(
        hala_em_potential_record_manifest_read(
            teaching->potential_record,
            &potential_summary),
        HALA_OK);
    ASSERT_EQ(strcmp(potential_summary.vector_potential_shape, "63x3"), 0);

    drift = strstr(manifest, "scheduler_route=hala.em.scheduler_cache_entry");
    ASSERT_NOT_NULL(drift);
    drift[strlen("scheduler_route=hala.em.")] = 'x';
    memset(&potential_summary, 0x7f, sizeof(potential_summary));
    ASSERT_EQ(
        hala_em_potential_record_manifest_parse(manifest, &potential_summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(potential_summary.potential_manifest_id[0], '\0');

    memset(&report_summary, 0, sizeof(report_summary));
    ASSERT_EQ(
        hala_em_interpretation_report_manifest_format(
            bridge->report,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_interpretation_report_manifest_parse(manifest, &report_summary),
        HALA_OK);
    ASSERT_EQ(strcmp(report_summary.report_object, bridge->report->object_id), 0);
    ASSERT_EQ(report_summary.bridge_active, 1);
    ASSERT_EQ(report_summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(
        hala_em_interpretation_report_manifest_read(bridge->report, &report_summary),
        HALA_OK);
    ASSERT_EQ(strcmp(report_summary.workspace_route, "hala.em.desktop_workspace_entry"), 0);

    drift = strstr(manifest, "bridge_name=hfss_workflow_reference_bridge");
    ASSERT_NOT_NULL(drift);
    drift[strlen("bridge_name=hfss_workflow_reference_")] = 'x';
    memset(&report_summary, 0x7f, sizeof(report_summary));
    ASSERT_EQ(
        hala_em_interpretation_report_manifest_parse(manifest, &report_summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(report_summary.report_manifest_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_formal_object_manifests_resolve_frozen_bindings) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_field_object_manifest_summary_t field_summary;
    hala_em_boundary_excitation_table_manifest_summary_t boundary_summary;
    hala_em_potential_record_manifest_summary_t potential_summary;
    hala_em_interpretation_report_manifest_summary_t report_summary;
    hala_em_formal_object_manifest_binding_t binding;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);

    memset(&field_summary, 0, sizeof(field_summary));
    ASSERT_EQ(hala_em_field_object_manifest_read(teaching->field_object, &field_summary), HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_field_object_manifest_binding_resolve(&field_summary, &binding), HALA_OK);
    ASSERT_NOT_NULL(binding.formal_object);
    ASSERT_NOT_NULL(binding.semantics);
    ASSERT_NOT_NULL(binding.primary_pack);
    ASSERT_NOT_NULL(binding.regression_pack);
    ASSERT_TRUE(binding.workspace_route == NULL);
    ASSERT_TRUE(binding.scheduler_route == NULL);
    ASSERT_NOT_NULL(binding.project_route);
    ASSERT_EQ(strcmp(binding.formal_object->object_id, "field_object"), 0);
    ASSERT_EQ(strcmp(binding.primary_pack->pack_id, "em.result_object_pack"), 0);
    ASSERT_EQ(strcmp(binding.project_route->entry_id, "hala.em.project_result_entry"), 0);

    memset(&boundary_summary, 0, sizeof(boundary_summary));
    ASSERT_EQ(
        hala_em_boundary_excitation_table_manifest_read(
            teaching->boundary_table,
            &boundary_summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_boundary_excitation_table_manifest_binding_resolve(
            &boundary_summary,
            &binding),
        HALA_OK);
    ASSERT_NOT_NULL(binding.formal_object);
    ASSERT_NOT_NULL(binding.semantics);
    ASSERT_NOT_NULL(binding.primary_pack);
    ASSERT_NOT_NULL(binding.regression_pack);
    ASSERT_TRUE(binding.workspace_route == NULL);
    ASSERT_TRUE(binding.scheduler_route == NULL);
    ASSERT_TRUE(binding.project_route == NULL);
    ASSERT_EQ(strcmp(binding.formal_object->object_id, "boundary_excitation_table"), 0);
    ASSERT_EQ(strcmp(binding.primary_pack->pack_id, "em.solver_cache_pack"), 0);

    memset(&potential_summary, 0, sizeof(potential_summary));
    ASSERT_EQ(
        hala_em_potential_record_manifest_read(
            teaching->potential_record,
            &potential_summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_potential_record_manifest_binding_resolve(
            &potential_summary,
            &binding),
        HALA_OK);
    ASSERT_NOT_NULL(binding.formal_object);
    ASSERT_NOT_NULL(binding.primary_pack);
    ASSERT_NOT_NULL(binding.regression_pack);
    ASSERT_TRUE(binding.workspace_route == NULL);
    ASSERT_NOT_NULL(binding.scheduler_route);
    ASSERT_TRUE(binding.project_route == NULL);
    ASSERT_EQ(strcmp(binding.formal_object->object_id, "potential_record"), 0);
    ASSERT_EQ(strcmp(binding.scheduler_route->entry_id, "hala.em.scheduler_cache_entry"), 0);

    memset(&report_summary, 0, sizeof(report_summary));
    ASSERT_EQ(
        hala_em_interpretation_report_manifest_read(bridge->report, &report_summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_interpretation_report_manifest_binding_resolve(
            &report_summary,
            &binding),
        HALA_OK);
    ASSERT_NOT_NULL(binding.formal_object);
    ASSERT_NOT_NULL(binding.primary_pack);
    ASSERT_NOT_NULL(binding.regression_pack);
    ASSERT_NOT_NULL(binding.workspace_route);
    ASSERT_TRUE(binding.scheduler_route == NULL);
    ASSERT_TRUE(binding.project_route == NULL);
    ASSERT_EQ(strcmp(binding.formal_object->object_id, "interpretation_report"), 0);
    ASSERT_EQ(strcmp(binding.workspace_route->entry_id, "hala.em.desktop_workspace_entry"), 0);

    memcpy(field_summary.project_route,
           "hala.em.scheduler_cache_entry",
           sizeof("hala.em.scheduler_cache_entry"));
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_field_object_manifest_binding_resolve(&field_summary, &binding),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_TRUE(binding.formal_object == NULL);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_foundation_packet_parses_into_frozen_summary) {
    hala_em_foundation_packet_summary_t summary;
    char foundation_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_foundation_packet_format(foundation_text, sizeof(foundation_text)), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_foundation_packet_parse(foundation_text, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(strcmp(summary.version_tag, "v1.0.0"), 0);
    ASSERT_EQ(summary.public_capability_count, 5);
    ASSERT_EQ(summary.internal_validation_count, 5);
    ASSERT_EQ(summary.formal_object_count, 4);
    ASSERT_EQ(summary.workflow_count, 3);
    ASSERT_EQ(summary.acceptance_gate_count, 3);
    ASSERT_EQ(summary.reclaim_point_count, 5);
    ASSERT_EQ(summary.stage_deliverable_count, 7);
    ASSERT_EQ(summary.template_count, 2);
    ASSERT_EQ(summary.acceptance_case_count, 2);
    ASSERT_EQ(summary.integration_route_count, 3);
    ASSERT_EQ(summary.hardware_lane_count, 3);
    ASSERT_EQ(summary.external_bridge_count, 3);
    ASSERT_EQ(summary.relationship_count, 10);
    ASSERT_EQ(summary.promotion_rule_count, 3);
    ASSERT_EQ(summary.readiness_target, HALA_EM_STAGE_FIRST_BATCH_USABLE);
    ASSERT_EQ(summary.promotion_ready, 1);
    ASSERT_EQ(summary.blocking_item_count, 0);
    ASSERT_EQ(strcmp(summary.stage_deliverables,
                     "formal_objects_contract_bundle:functionality,performance_budget_bundle:performance,diagnostic_contract_bundle:diagnostics,foundation_documentation_bundle:documentation,parallel_plate_teaching_template_bundle:template,parallel_plate_public_sample_bundle:public_sample,wire_bias_internal_sample_bundle:internal_sample"), 0);
    ASSERT_EQ(strcmp(summary.external_bridges,
                     "hfss_workflow_reference_bridge:ansys_hfss,cst_capability_threshold_reference:cst_studio_suite,comsol_result_interpretation_reference:comsol_rf"), 0);
    ASSERT_EQ(strcmp(summary.promotion_rules,
                     "foundation_freeze_to_first_batch_usable:foundation_freeze->first_batch_usable,first_batch_usable_to_cross_module_coordination:first_batch_usable->cross_module_coordination,cross_module_coordination_to_performance_closure:cross_module_coordination->performance_closure"), 0);
    ASSERT_EQ(strcmp(summary.runtime_alignment,
                     "runtime.error_model,runtime.diagnostic_tags,memory.object_pool,array.tensor_sparse_container,numeric.special_function_core"), 0);
    ASSERT_EQ(strcmp(summary.blocking_items, "none"), 0);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.bridge_scope, "hfss_reference+cst_comsol_threshold"), 0);
    PASS();
}

TEST(em_foundation_packet_read_round_trips_frozen_summary) {
    hala_em_foundation_packet_summary_t summary;
    char foundation_text[HALA_EM_MANIFEST_CAP];
    char* drift;

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_foundation_packet_read(&summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.documentation_assets,
                     "foundation_docs/em_static_freeze_packet,templates/em_parallel_plate_teaching_sample,research_samples/em_wire_bias_harmonic_bridge"), 0);
    ASSERT_EQ(strcmp(summary.bridge_replacement_plan,
                     "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage"), 0);
    ASSERT_EQ(strcmp(summary.bridge_exit_condition,
                     "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"), 0);

    ASSERT_EQ(hala_em_foundation_packet_format(foundation_text, sizeof(foundation_text)), HALA_OK);
    drift = strstr(foundation_text, "promotion_rules=foundation_freeze_to_first_batch_usable");
    ASSERT_NOT_NULL(drift);
    drift[strlen("promotion_rules=")] = 'x';
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_foundation_packet_parse(foundation_text, &summary),
              HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.packet_id[0], '\0');
    PASS();
}

TEST(em_foundation_readiness_parses_into_frozen_summary) {
    hala_em_foundation_readiness_summary_t summary;
    char readiness_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_foundation_readiness_format(readiness_text, sizeof(readiness_text)), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_foundation_readiness_parse(readiness_text, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.readiness_id, "em.foundation_readiness"), 0);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.current_stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(summary.promotion_target, HALA_EM_STAGE_FIRST_BATCH_USABLE);
    ASSERT_EQ(strcmp(summary.promotion_rule,
                     "foundation_freeze_to_first_batch_usable"), 0);
    ASSERT_EQ(summary.public_capability_coverage_ratio, 1.0);
    ASSERT_EQ(summary.formal_object_coverage_ratio, 1.0);
    ASSERT_EQ(summary.workflow_coverage_ratio, 1.0);
    ASSERT_EQ(summary.deliverable_coverage_ratio, 1.0);
    ASSERT_EQ(summary.reclaim_coverage_ratio, 1.0);
    ASSERT_EQ(summary.acceptance_case_coverage_ratio, 1.0);
    ASSERT_EQ(summary.integration_route_coverage_ratio, 1.0);
    ASSERT_EQ(summary.bridge_exit_plan_coverage_ratio, 1.0);
    ASSERT_EQ(summary.max_relative_linf_error, 1.0e-12);
    ASSERT_EQ(summary.min_performance_ratio, 1.0);
    ASSERT_EQ(summary.gate_public_capability_coverage, 1);
    ASSERT_EQ(summary.gate_formal_object_coverage, 1);
    ASSERT_EQ(summary.gate_workflow_coverage, 1);
    ASSERT_EQ(summary.gate_deliverable_coverage, 1);
    ASSERT_EQ(summary.gate_reclaim_coverage, 1);
    ASSERT_EQ(summary.gate_acceptance_case_coverage, 1);
    ASSERT_EQ(summary.gate_integration_route_coverage, 1);
    ASSERT_EQ(summary.gate_bridge_exit_plan_coverage, 1);
    ASSERT_EQ(summary.promotion_ready, 1);
    ASSERT_EQ(summary.blocking_item_count, 0);
    ASSERT_EQ(strcmp(summary.blocking_items, "none"), 0);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.bridge_scope, "hfss_reference+cst_comsol_threshold"), 0);
    ASSERT_EQ(strcmp(summary.bridge_replacement_plan,
                     "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage"), 0);
    ASSERT_EQ(strcmp(summary.bridge_exit_condition,
                     "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"), 0);
    ASSERT_EQ(strcmp(summary.promotion_note,
                     "foundation_freeze_only_promotes_when_the_four_frozen_objects_the_public_teaching_sample_and_the_shared_foundation_reclaim_points_are_all_locked_inside_hala_owned_assets"), 0);
    PASS();
}

TEST(em_foundation_readiness_read_round_trips_and_rejects_drift) {
    hala_em_foundation_readiness_summary_t summary;
    char readiness_text[HALA_EM_MANIFEST_CAP];
    char* drift;

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_foundation_readiness_read(&summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.promotion_rule,
                     "foundation_freeze_to_first_batch_usable"), 0);

    ASSERT_EQ(hala_em_foundation_readiness_format(readiness_text, sizeof(readiness_text)), HALA_OK);
    drift = strstr(readiness_text, "bridge_exit_plan_coverage_ratio=1.000000");
    ASSERT_NOT_NULL(drift);
    drift[strlen("bridge_exit_plan_coverage_ratio=")] = '0';
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_foundation_readiness_parse(readiness_text, &summary),
              HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.readiness_id[0], '\0');
    PASS();
}

TEST(em_capability_freeze_matrix_formats_frozen_commitment_lanes) {
    char matrix_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_capability_freeze_matrix_format(matrix_text, sizeof(matrix_text)), HALA_OK);
    ASSERT_NOT_NULL(strstr(matrix_text, "matrix_id=em.capability_freeze_matrix"));
    ASSERT_NOT_NULL(strstr(matrix_text, "packet_id=P1-EM-STATIC-FREEZE-018"));
    ASSERT_NOT_NULL(strstr(matrix_text, "stage=foundation_freeze"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability_count=10"));
    ASSERT_NOT_NULL(strstr(matrix_text, "public_commitment_count=5"));
    ASSERT_NOT_NULL(strstr(matrix_text, "internal_validation_count=5"));
    ASSERT_NOT_NULL(strstr(
        matrix_text,
        "public_commitments=formal_objects,result_package,regression_package,teaching_template,integration_entry"));
    ASSERT_NOT_NULL(strstr(
        matrix_text,
        "internal_validations=solver_cache,harmonic_bridge,avx2_candidate,avx512_candidate,cuda_candidate"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability[0].capability_id=formal_objects"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability[0].commitment_lane=public_commitment"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability[5].capability_id=solver_cache"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability[5].commitment_lane=internal_validation"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability[8].promotion_stage=performance_closure"));
    ASSERT_NOT_NULL(strstr(matrix_text, "capability[9].workflow_names=solver_config"));
    PASS();
}

TEST(em_capability_freeze_matrix_parses_into_frozen_summary) {
    hala_em_capability_freeze_matrix_summary_t summary;
    const hala_em_capability_freeze_matrix_entry_summary_t* formal_objects;
    const hala_em_capability_freeze_matrix_entry_summary_t* solver_cache;
    const hala_em_capability_freeze_matrix_entry_summary_t* cuda_candidate;
    char matrix_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_capability_freeze_matrix_format(matrix_text, sizeof(matrix_text)), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_capability_freeze_matrix_parse(matrix_text, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.matrix_id, "em.capability_freeze_matrix"), 0);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(summary.capability_count, 10);
    ASSERT_EQ(summary.public_commitment_count, 5);
    ASSERT_EQ(summary.internal_validation_count, 5);
    ASSERT_EQ(strcmp(summary.public_commitments,
                     "formal_objects,result_package,regression_package,teaching_template,integration_entry"), 0);
    ASSERT_EQ(strcmp(summary.internal_validations,
                     "solver_cache,harmonic_bridge,avx2_candidate,avx512_candidate,cuda_candidate"), 0);

    formal_objects = hala_em_capability_freeze_matrix_entry_find(&summary, "formal_objects");
    ASSERT_NOT_NULL(formal_objects);
    ASSERT_EQ(formal_objects->capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(formal_objects->promotion_stage, HALA_EM_STAGE_FIRST_BATCH_USABLE);
    ASSERT_EQ(formal_objects->workflow_mask,
              HALA_EM_WORKFLOW_FIELD_MODELING |
                  HALA_EM_WORKFLOW_ASSET_LOADING |
                  HALA_EM_WORKFLOW_SOLVER_CONFIG);
    ASSERT_EQ(strcmp(formal_objects->workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(formal_objects->commitment_lane, "public_commitment"), 0);

    solver_cache = hala_em_capability_freeze_matrix_entry_find(&summary, "solver_cache");
    ASSERT_NOT_NULL(solver_cache);
    ASSERT_EQ(solver_cache->capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(solver_cache->promotion_stage, HALA_EM_STAGE_FIRST_BATCH_USABLE);
    ASSERT_EQ(solver_cache->workflow_mask,
              HALA_EM_WORKFLOW_ASSET_LOADING |
                  HALA_EM_WORKFLOW_SOLVER_CONFIG);
    ASSERT_EQ(strcmp(solver_cache->workflow_names, "asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(solver_cache->commitment_lane, "internal_validation"), 0);

    cuda_candidate = hala_em_capability_freeze_matrix_entry_find(&summary, "cuda_candidate");
    ASSERT_NOT_NULL(cuda_candidate);
    ASSERT_EQ(cuda_candidate->capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(cuda_candidate->promotion_stage, HALA_EM_STAGE_PERFORMANCE_CLOSURE);
    ASSERT_EQ(cuda_candidate->workflow_mask, HALA_EM_WORKFLOW_SOLVER_CONFIG);
    ASSERT_EQ(strcmp(cuda_candidate->promotion_rule,
                     "promote_only_if_field_update_and_postprocess_batches_gain_visible_throughput"), 0);
    ASSERT_EQ(strcmp(cuda_candidate->commitment_lane, "internal_validation"), 0);

    ASSERT_TRUE(hala_em_capability_freeze_matrix_entry_find(&summary, "missing_capability") == NULL);
    ASSERT_TRUE(hala_em_capability_freeze_matrix_entry_find(&summary, "") == NULL);
    ASSERT_TRUE(hala_em_capability_freeze_matrix_entry_find(NULL, "formal_objects") == NULL);
    PASS();
}

TEST(em_capability_freeze_matrix_read_round_trips_frozen_summary) {
    hala_em_capability_freeze_matrix_summary_t summary;
    hala_em_capability_freeze_matrix_summary_t parsed;
    const hala_em_capability_freeze_matrix_entry_summary_t* integration_entry;
    const hala_em_capability_freeze_matrix_entry_summary_t* harmonic_bridge;
    char matrix_text[HALA_EM_MANIFEST_CAP];

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_capability_freeze_matrix_read(&summary), HALA_OK);
    ASSERT_EQ(summary.capability_count, 10);
    ASSERT_EQ(strcmp(summary.public_commitments,
                     "formal_objects,result_package,regression_package,teaching_template,integration_entry"), 0);
    ASSERT_EQ(strcmp(summary.internal_validations,
                     "solver_cache,harmonic_bridge,avx2_candidate,avx512_candidate,cuda_candidate"), 0);

    integration_entry = hala_em_capability_freeze_matrix_entry_find(&summary, "integration_entry");
    ASSERT_NOT_NULL(integration_entry);
    ASSERT_EQ(integration_entry->capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(strcmp(integration_entry->commitment_lane, "public_commitment"), 0);

    ASSERT_EQ(hala_em_capability_freeze_matrix_format(matrix_text, sizeof(matrix_text)), HALA_OK);
    memset(&parsed, 0, sizeof(parsed));
    ASSERT_EQ(hala_em_capability_freeze_matrix_parse(matrix_text, &parsed), HALA_OK);
    ASSERT_EQ(parsed.capability_count, summary.capability_count);
    ASSERT_EQ(parsed.public_commitment_count, summary.public_commitment_count);
    ASSERT_EQ(parsed.internal_validation_count, summary.internal_validation_count);
    ASSERT_EQ(strcmp(parsed.public_commitments, summary.public_commitments), 0);
    ASSERT_EQ(strcmp(parsed.internal_validations, summary.internal_validations), 0);

    harmonic_bridge = hala_em_capability_freeze_matrix_entry_find(&parsed, "harmonic_bridge");
    ASSERT_NOT_NULL(harmonic_bridge);
    ASSERT_EQ(harmonic_bridge->capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(harmonic_bridge->promotion_stage, HALA_EM_STAGE_FIRST_BATCH_USABLE);
    ASSERT_EQ(strcmp(harmonic_bridge->commitment_lane, "internal_validation"), 0);
    PASS();
}

TEST(em_capability_freeze_matrix_parse_rejects_header_and_lane_drift) {
    hala_em_capability_freeze_matrix_summary_t summary;
    char matrix_text[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_EQ(hala_em_capability_freeze_matrix_format(matrix_text, sizeof(matrix_text)), HALA_OK);
    drift = strstr(matrix_text, "public_commitment_count=5");
    ASSERT_NOT_NULL(drift);
    drift[strlen("public_commitment_count=")] = '6';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_capability_freeze_matrix_parse(matrix_text, &summary),
              HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.matrix_id[0], '\0');

    ASSERT_EQ(hala_em_capability_freeze_matrix_format(matrix_text, sizeof(matrix_text)), HALA_OK);
    drift = strstr(matrix_text, "capability[5].commitment_lane=internal_validation");
    ASSERT_NOT_NULL(drift);
    drift[strlen("capability[5].commitment_lane=")] = 'x';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_capability_freeze_matrix_parse(matrix_text, &summary),
              HALA_EM_STATUS_WORKFLOW_GAP);
    ASSERT_EQ(summary.matrix_id[0], '\0');
    PASS();
}

TEST(em_capability_commitment_read_classifies_public_and_internal_lanes) {
    hala_em_capability_commitment_summary_t formal_objects;
    hala_em_capability_commitment_summary_t solver_cache;
    hala_em_capability_commitment_summary_t cuda_candidate;
    hala_em_capability_commitment_summary_t missing;

    ASSERT_EQ(hala_em_capability_commitment_read("formal_objects", &formal_objects), HALA_OK);
    ASSERT_EQ(strcmp(formal_objects.capability_id, "formal_objects"), 0);
    ASSERT_EQ(formal_objects.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(formal_objects.current_stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(formal_objects.promotion_stage, HALA_EM_STAGE_FIRST_BATCH_USABLE);
    ASSERT_EQ(formal_objects.capability_bit, HALA_EM_CAP_FORMAL_OBJECTS);
    ASSERT_EQ(formal_objects.workflow_mask,
              HALA_EM_WORKFLOW_FIELD_MODELING |
                  HALA_EM_WORKFLOW_ASSET_LOADING |
                  HALA_EM_WORKFLOW_SOLVER_CONFIG);
    ASSERT_EQ(strcmp(formal_objects.workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(formal_objects.commitment_lane, "public_commitment"), 0);
    ASSERT_EQ(strcmp(formal_objects.promotion_rule,
                     "formal_objects_pass_long_regression_and_workspace_routing"), 0);
    ASSERT_EQ(formal_objects.public_commitment, 1);
    ASSERT_EQ(formal_objects.internal_validation, 0);
    ASSERT_EQ(formal_objects.foundation_gate_ready, 1);
    ASSERT_EQ(formal_objects.promotion_ready, 1);

    ASSERT_EQ(hala_em_capability_commitment_read("solver_cache", &solver_cache), HALA_OK);
    ASSERT_EQ(solver_cache.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(solver_cache.capability_bit, HALA_EM_CAP_SOLVER_CACHE);
    ASSERT_EQ(strcmp(solver_cache.commitment_lane, "internal_validation"), 0);
    ASSERT_EQ(solver_cache.public_commitment, 0);
    ASSERT_EQ(solver_cache.internal_validation, 1);
    ASSERT_EQ(solver_cache.foundation_gate_ready, 0);
    ASSERT_EQ(solver_cache.promotion_ready, 0);

    ASSERT_EQ(hala_em_capability_commitment_read("cuda_candidate", &cuda_candidate), HALA_OK);
    ASSERT_EQ(cuda_candidate.capability_bit, HALA_EM_CAP_CUDA_CANDIDATE);
    ASSERT_EQ(cuda_candidate.promotion_stage, HALA_EM_STAGE_PERFORMANCE_CLOSURE);
    ASSERT_EQ(cuda_candidate.workflow_mask, HALA_EM_WORKFLOW_SOLVER_CONFIG);
    ASSERT_EQ(strcmp(cuda_candidate.workflow_names, "solver_config"), 0);
    ASSERT_EQ(cuda_candidate.internal_validation, 1);
    ASSERT_EQ(cuda_candidate.promotion_ready, 0);

    memset(&missing, 0x7f, sizeof(missing));
    ASSERT_EQ(hala_em_capability_commitment_read("missing_capability", &missing),
              HALA_EM_STATUS_WORKFLOW_GAP);
    ASSERT_EQ(missing.capability_id[0], '\0');
    ASSERT_EQ(hala_em_capability_commitment_read("", &missing), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_em_capability_commitment_read("formal_objects", NULL), HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(em_foundation_default_helpers_are_stable) {
    hala_em_version_t version;
    hala_em_perf_metrics_t metrics;
    hala_em_acceptance_gate_t gate;
    hala_em_integration_entry_t integration;
    hala_em_bridge_plan_t bridge_plan;
    const hala_em_diagnostic_tag_t* diagnostic_tag;
    char diagnostic_tags[HALA_EM_REPORT_CAP];

    memset(&version, 0, sizeof(version));
    hala_em_version_default(&version);
    ASSERT_EQ(version.major, HALA_EM_VERSION_MAJOR);
    ASSERT_EQ(version.minor, HALA_EM_VERSION_MINOR);
    ASSERT_EQ(version.patch, HALA_EM_VERSION_PATCH);
    ASSERT_EQ(version.schema_id, HALA_EM_SCHEMA_ID);

    memset(&metrics, 0x7f, sizeof(metrics));
    hala_em_perf_metrics_zero(&metrics);
    ASSERT_EQ_I64(metrics.prepare_us, 0);
    ASSERT_EQ_I64(metrics.solve_us, 0);
    ASSERT_EQ_I64(metrics.post_us, 0);
    ASSERT_EQ_I64(metrics.total_us, 0);
    ASSERT_EQ_I64(metrics.workspace_bytes, 0);
    ASSERT_EQ(metrics.avx2_candidate, 0);
    ASSERT_EQ(metrics.avx512_candidate, 0);
    ASSERT_EQ(metrics.cuda_candidate, 0);

    memset(&gate, 0, sizeof(gate));
    hala_em_acceptance_gate_default(&gate);
    ASSERT_NEAR(gate.completeness_min, 1.0, 1e-15);
    ASSERT_NEAR(gate.rel_linf_error_max, 1.0e-10, 1e-24);

    memset(&integration, 0, sizeof(integration));
    hala_em_integration_entry_default(&integration);
    ASSERT_EQ(hala_em_integration_entry_validate(&integration), HALA_OK);
    ASSERT_EQ(integration.workspace_ready, 1);
    ASSERT_EQ(integration.scheduler_ready, 1);
    ASSERT_EQ(integration.project_ready, 1);
    ASSERT_EQ(strcmp(integration.workspace_entry, "workspace://em/static"), 0);
    ASSERT_EQ(strcmp(integration.scheduler_entry, "scheduler://em/static"), 0);
    ASSERT_EQ(strcmp(integration.project_entry, "project://em/static"), 0);
    ASSERT_TRUE(strcmp(integration.workspace_entry, "bad://em/static") != 0);
    memcpy(integration.workspace_entry, "bad://em/static", sizeof("bad://em/static"));
    ASSERT_EQ(hala_em_integration_entry_validate(&integration),
              HALA_EM_STATUS_INTEGRATION_GAP);

    memset(&bridge_plan, 0x7f, sizeof(bridge_plan));
    hala_em_bridge_plan_none(&bridge_plan);
    ASSERT_EQ(bridge_plan.active, 0);
    ASSERT_EQ(bridge_plan.bridge_name[0], '\0');
    ASSERT_EQ(hala_em_bridge_plan_validate(&bridge_plan), HALA_OK);
    bridge_plan.active = 1;
    ASSERT_EQ(hala_em_bridge_plan_validate(&bridge_plan),
              HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE);
    memcpy(bridge_plan.bridge_name, "hfss_bridge", sizeof("hfss_bridge"));
    memcpy(bridge_plan.scope, "hfss_reference", sizeof("hfss_reference"));
    memcpy(bridge_plan.replacement_plan,
           "replace_with_hala_static_entry",
           sizeof("replace_with_hala_static_entry"));
    memcpy(bridge_plan.exit_condition,
           "hala_owned_result_packages_only",
           sizeof("hala_owned_result_packages_only"));
    ASSERT_EQ(hala_em_bridge_plan_validate(&bridge_plan), HALA_OK);

    ASSERT_EQ(hala_em_diagnostic_tag_count_for_status(HALA_EM_STATUS_WORKFLOW_GAP), 1);
    diagnostic_tag = hala_em_diagnostic_tag_find_by_status(HALA_EM_STATUS_WORKFLOW_GAP);
    ASSERT_NOT_NULL(diagnostic_tag);
    ASSERT_EQ(strcmp(diagnostic_tag->tag_id, "em.freeze.workflow_gap"), 0);
    ASSERT_EQ(
        hala_em_diagnostic_tags_for_status(
            HALA_EM_STATUS_INTEGRATION_GAP,
            diagnostic_tags,
            sizeof(diagnostic_tags)),
        HALA_OK);
    ASSERT_EQ(strcmp(diagnostic_tags, "em.freeze.integration_gap"), 0);
    ASSERT_EQ(
        hala_em_diagnostic_tags_for_status(HALA_OK, diagnostic_tags, sizeof(diagnostic_tags)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(diagnostic_tags, "em.freeze.functionality_pass"));
    ASSERT_NOT_NULL(strstr(diagnostic_tags, "em.freeze.reclaim.runtime_ready"));
    ASSERT_EQ(
        hala_em_diagnostic_tags_for_status(
            (hala_status_t)0x7fffffff,
            diagnostic_tags,
            sizeof(diagnostic_tags)),
        HALA_OK);
    ASSERT_EQ(strcmp(diagnostic_tags, "none"), 0);
    ASSERT_TRUE(
        hala_em_diagnostic_tag_find_by_status((hala_status_t)0x7fffffff) == NULL);
    PASS();
}

TEST(em_capability_contract_freeze_and_promotion_follow_frozen_rules) {
    hala_em_capability_contract_t contract;
    hala_em_acceptance_result_t acceptance;
    uint32_t expected_mask;

    memset(&contract, 0, sizeof(contract));
    hala_em_capability_contract_freeze_stage(&contract);
    ASSERT_EQ(strcmp(contract.contract_id, "em_static_freeze_stage"), 0);
    ASSERT_EQ(contract.public_mask,
              HALA_EM_CAP_FORMAL_OBJECTS |
                  HALA_EM_CAP_RESULT_PACKAGE |
                  HALA_EM_CAP_REGRESSION_PACKAGE |
                  HALA_EM_CAP_INTEGRATION_ENTRY);
    ASSERT_EQ(contract.internal_mask,
              HALA_EM_CAP_SOLVER_CACHE |
                  HALA_EM_CAP_HARMONIC_BRIDGE |
                  HALA_EM_CAP_AVX2_CANDIDATE |
                  HALA_EM_CAP_AVX512_CANDIDATE |
                  HALA_EM_CAP_CUDA_CANDIDATE);
    ASSERT_EQ(contract.promotion_ready_mask, 0u);
    ASSERT_EQ(hala_em_capability_contract_validate(&contract), HALA_OK);

    contract.public_mask &= ~HALA_EM_CAP_RESULT_PACKAGE;
    ASSERT_EQ(hala_em_capability_contract_validate(&contract),
              HALA_EM_STATUS_WORKFLOW_GAP);

    hala_em_capability_contract_freeze_stage(&contract);
    contract.internal_mask &= ~HALA_EM_CAP_HARMONIC_BRIDGE;
    contract.bridge_plan.active = 1;
    memcpy(contract.bridge_plan.bridge_name,
           "hfss_workflow_reference_bridge",
           sizeof("hfss_workflow_reference_bridge"));
    memcpy(contract.bridge_plan.scope,
           "hfss_reference+cst_comsol_threshold",
           sizeof("hfss_reference+cst_comsol_threshold"));
    memcpy(contract.bridge_plan.replacement_plan,
           "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage",
           sizeof("replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage"));
    memcpy(contract.bridge_plan.exit_condition,
           "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts",
           sizeof("formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"));
    ASSERT_EQ(hala_em_capability_contract_validate(&contract),
              HALA_EM_STATUS_BRIDGE_PLAN_INCOMPLETE);

    hala_em_capability_contract_freeze_stage(&contract);
    memset(&acceptance, 0, sizeof(acceptance));
    acceptance.fully_passed = 1;
    hala_em_capability_contract_promote(
        &contract,
        &acceptance,
        HALA_EM_SCENARIO_TEACHING_SAMPLE);
    expected_mask =
        HALA_EM_CAP_FORMAL_OBJECTS |
        HALA_EM_CAP_RESULT_PACKAGE |
        HALA_EM_CAP_REGRESSION_PACKAGE |
        HALA_EM_CAP_INTEGRATION_ENTRY |
        HALA_EM_CAP_TEACHING_TEMPLATE;
    ASSERT_EQ(contract.promotion_ready_mask, expected_mask);
    ASSERT_EQ(hala_em_capability_contract_validate(&contract), HALA_OK);

    hala_em_capability_contract_freeze_stage(&contract);
    hala_em_capability_contract_promote(
        &contract,
        &acceptance,
        HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    expected_mask =
        HALA_EM_CAP_FORMAL_OBJECTS |
        HALA_EM_CAP_RESULT_PACKAGE |
        HALA_EM_CAP_REGRESSION_PACKAGE |
        HALA_EM_CAP_INTEGRATION_ENTRY |
        HALA_EM_CAP_HARMONIC_BRIDGE;
    ASSERT_EQ(contract.promotion_ready_mask, expected_mask);
    ASSERT_EQ(hala_em_capability_contract_validate(&contract), HALA_OK);
    PASS();
}

TEST(em_standard_case_catalog_parses_into_frozen_summary) {
    hala_em_standard_case_catalog_summary_t summary;
    char catalog_text[HALA_EM_MANIFEST_CAP];

    ASSERT_EQ(hala_em_standard_case_catalog_format(catalog_text, sizeof(catalog_text)), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_parse(catalog_text, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.catalog_id, "em.standard_case_catalog"), 0);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(summary.case_count, 2);
    ASSERT_EQ(summary.template_count, 2);
    ASSERT_EQ(strcmp(summary.workspace_entry, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(strcmp(summary.scheduler_entry, "hala.em.scheduler_cache_entry"), 0);
    ASSERT_EQ(strcmp(summary.project_entry, "hala.em.project_result_entry"), 0);

    ASSERT_EQ(strcmp(summary.cases[0].case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(summary.cases[0].scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(summary.cases[0].capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(summary.cases[0].public_sample, 1);
    ASSERT_EQ(strcmp(summary.cases[0].workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(summary.cases[0].template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(summary.cases[0].bridge_active, 0);
    ASSERT_EQ(summary.cases[0].bridge_name[0], '\0');

    ASSERT_EQ(strcmp(summary.cases[1].case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(summary.cases[1].scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(summary.cases[1].capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(summary.cases[1].public_sample, 0);
    ASSERT_EQ(strcmp(summary.cases[1].workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(summary.cases[1].template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(summary.cases[1].bridge_active, 1);
    ASSERT_EQ(strcmp(summary.cases[1].bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.cases[1].bridge_scope, "hfss_reference+cst_comsol_threshold"), 0);
    PASS();
}

TEST(em_standard_case_catalog_read_round_trips_frozen_summary) {
    hala_em_standard_case_catalog_summary_t summary;
    char catalog_text[HALA_EM_MANIFEST_CAP];
    char* drift;

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_read(&summary), HALA_OK);
    ASSERT_EQ(summary.case_count, 2);
    ASSERT_EQ(strcmp(summary.cases[1].bridge_replacement_plan,
                     "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage"), 0);
    ASSERT_EQ(strcmp(summary.cases[1].bridge_exit_condition,
                     "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"), 0);

    ASSERT_EQ(hala_em_standard_case_catalog_format(catalog_text, sizeof(catalog_text)), HALA_OK);
    drift = strstr(catalog_text, "case[1].bridge_name=hfss_workflow_reference_bridge");
    ASSERT_NOT_NULL(drift);
    drift[strlen("case[1].bridge_name=")] = 'c';
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_parse(catalog_text, &summary),
              HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.case_count, 0);
    PASS();
}

TEST(em_standard_case_catalog_rejects_public_sample_bridge_drift) {
    hala_em_standard_case_catalog_summary_t summary;
    char catalog_text[HALA_EM_MANIFEST_CAP];
    char* bridge_flag;

    ASSERT_EQ(hala_em_standard_case_catalog_format(catalog_text, sizeof(catalog_text)), HALA_OK);

    bridge_flag = strstr(catalog_text, "case[0].bridge_active=0");
    ASSERT_NOT_NULL(bridge_flag);
    bridge_flag[strlen("case[0].bridge_active=")] = '1';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_parse(catalog_text, &summary),
              HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.catalog_id[0], '\0');
    PASS();
}

TEST(em_standard_case_catalog_finds_frozen_case_summaries_by_case_id) {
    hala_em_standard_case_catalog_summary_t summary;
    const hala_em_standard_case_catalog_case_summary_t* teaching_case;
    const hala_em_standard_case_catalog_case_summary_t* bridge_case;

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_read(&summary), HALA_OK);

    teaching_case = hala_em_standard_case_catalog_case_find(
        &summary,
        "em.parallel_plate.reference");
    ASSERT_NOT_NULL(teaching_case);
    ASSERT_EQ(teaching_case->scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(teaching_case->capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(strcmp(teaching_case->template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(teaching_case->bridge_active, 0);

    bridge_case = hala_em_standard_case_catalog_case_find(
        &summary,
        "em.wire_bias.reference");
    ASSERT_NOT_NULL(bridge_case);
    ASSERT_EQ(bridge_case->scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(bridge_case->capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(strcmp(bridge_case->template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(bridge_case->bridge_active, 1);
    ASSERT_EQ(strcmp(bridge_case->bridge_name, "hfss_workflow_reference_bridge"), 0);

    ASSERT_TRUE(hala_em_standard_case_catalog_case_find(&summary, "em.missing.reference") == NULL);
    ASSERT_TRUE(hala_em_standard_case_catalog_case_find(&summary, "") == NULL);
    ASSERT_TRUE(hala_em_standard_case_catalog_case_find(NULL, "em.parallel_plate.reference") == NULL);
    PASS();
}

TEST(em_standard_case_catalog_case_resolves_frozen_bindings) {
    hala_em_standard_case_catalog_summary_t summary;
    const hala_em_standard_case_catalog_case_summary_t* teaching_case;
    const hala_em_standard_case_catalog_case_summary_t* bridge_case;
    hala_em_standard_case_catalog_case_summary_t drifted_case;
    hala_em_case_manifest_binding_t binding;

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_read(&summary), HALA_OK);

    teaching_case = hala_em_standard_case_catalog_case_find(
        &summary,
        "em.parallel_plate.reference");
    ASSERT_NOT_NULL(teaching_case);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_binding_resolve(
            teaching_case,
            &binding),
        HALA_OK);
    ASSERT_NOT_NULL(binding.acceptance_case);
    ASSERT_NOT_NULL(binding.template_asset);
    ASSERT_NOT_NULL(binding.workspace_route);
    ASSERT_NOT_NULL(binding.scheduler_route);
    ASSERT_NOT_NULL(binding.project_route);
    ASSERT_EQ(strcmp(binding.acceptance_case->case_id, teaching_case->case_id), 0);
    ASSERT_EQ(strcmp(binding.template_asset->template_id, teaching_case->template_id), 0);
    ASSERT_EQ(strcmp(binding.workspace_route->entry_id, teaching_case->workspace_entry), 0);
    ASSERT_EQ(strcmp(binding.scheduler_route->entry_id, teaching_case->scheduler_entry), 0);
    ASSERT_EQ(strcmp(binding.project_route->entry_id, teaching_case->project_entry), 0);

    bridge_case = hala_em_standard_case_catalog_case_find(
        &summary,
        "em.wire_bias.reference");
    ASSERT_NOT_NULL(bridge_case);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_binding_resolve(
            bridge_case,
            &binding),
        HALA_OK);
    ASSERT_EQ(strcmp(binding.acceptance_case->case_id, bridge_case->case_id), 0);
    ASSERT_EQ(strcmp(binding.template_asset->template_id, bridge_case->template_id), 0);
    ASSERT_EQ(strcmp(binding.project_route->entry_id, bridge_case->project_entry), 0);
    ASSERT_EQ(binding.acceptance_case->public_sample, 0);

    drifted_case = *bridge_case;
    memcpy(
        drifted_case.project_entry,
        "hala.em.desktop_workspace_entry",
        sizeof("hala.em.desktop_workspace_entry"));
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_binding_resolve(
            &drifted_case,
            &binding),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_TRUE(binding.acceptance_case == NULL);
    ASSERT_TRUE(binding.template_asset == NULL);
    ASSERT_TRUE(binding.project_route == NULL);
    PASS();
}

TEST(em_standard_case_catalog_case_builds_typed_handoff_bundle) {
    hala_em_standard_case_catalog_summary_t summary;
    const hala_em_standard_case_catalog_case_summary_t* teaching_case;
    const hala_em_standard_case_catalog_case_summary_t* bridge_case;
    hala_em_standard_case_handoff_t handoff;
    char catalog[HALA_EM_MANIFEST_CAP];

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_catalog_read(&summary), HALA_OK);
    teaching_case = hala_em_standard_case_catalog_case_find(
        &summary,
        "em.parallel_plate.reference");
    bridge_case = hala_em_standard_case_catalog_case_find(
        &summary,
        "em.wire_bias.reference");
    ASSERT_NOT_NULL(teaching_case);
    ASSERT_NOT_NULL(bridge_case);

    memset(&handoff, 0x7f, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_handoff_build(
            teaching_case,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, teaching_case->workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.scheduler_entry, teaching_case->scheduler_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching_case->case_id), 0);
    ASSERT_EQ(strcmp(handoff.sample_spec.spec_id, "em.parallel_plate.sample_spec.freeze"), 0);
    ASSERT_EQ(handoff.sample_spec.u_axis_count, 9);
    ASSERT_EQ(handoff.sample_spec.v_axis_count, 7);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, teaching_case->template_id), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.entry_id, teaching_case->workspace_entry), 0);
    ASSERT_EQ(handoff.runtime_present, 0);
    ASSERT_EQ(handoff.bridge_plan.active, 0);
    ASSERT_EQ(handoff.bridge_plan.bridge_name[0], '\0');
    ASSERT_EQ(handoff.report_summary[0], '\0');

    ASSERT_EQ(hala_em_standard_case_catalog_format(catalog, sizeof(catalog)), HALA_OK);
    memset(&handoff, 0x7f, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_handoff_parse(
            catalog,
            "em.parallel_plate.reference",
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, teaching_case->project_entry), 0);
    ASSERT_EQ(strcmp(handoff.project_route.entry_id, teaching_case->project_entry), 0);
    ASSERT_EQ(handoff.runtime_present, 0);

    memset(&handoff, 0x7f, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_handoff_read(
            "em.wire_bias.reference",
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, bridge_case->case_id), 0);
    ASSERT_EQ(strcmp(handoff.sample_spec.spec_id, "em.wire_bias.sample_spec.freeze"), 0);
    ASSERT_EQ(handoff.sample_spec.u_axis_count, 8);
    ASSERT_EQ(handoff.sample_spec.v_axis_count, 12);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, bridge_case->template_id), 0);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, bridge_case->project_entry), 0);
    ASSERT_EQ(handoff.acceptance_case.public_sample, 0);
    ASSERT_EQ(handoff.runtime_present, 0);
    ASSERT_EQ(handoff.bridge_plan.active, 1);
    ASSERT_EQ(strcmp(handoff.bridge_plan.bridge_name, bridge_case->bridge_name), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.scope, bridge_case->bridge_scope), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.replacement_plan,
                     bridge_case->bridge_replacement_plan), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.exit_condition,
                     bridge_case->bridge_exit_condition), 0);

    memset(&handoff, 0x7f, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_catalog_case_handoff_parse(
            catalog,
            "em.missing.reference",
            &handoff),
        HALA_EM_STATUS_DELIVERABLE_GAP);
    ASSERT_EQ(handoff.integration.workspace_entry[0], '\0');
    ASSERT_EQ(handoff.template_asset.template_id[0], '\0');
    PASS();
}

TEST(em_standard_case_manifest_formats_single_frozen_case_bundle) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_format(teaching, manifest, sizeof(manifest)), HALA_OK);
    ASSERT_NOT_NULL(strstr(manifest, "sample_manifest_id=em.standard_case_manifest"));
    ASSERT_NOT_NULL(strstr(manifest, "case_id=em.parallel_plate.reference"));
    ASSERT_NOT_NULL(strstr(manifest, "template_id=em.parallel_plate.teaching_template"));
    ASSERT_NOT_NULL(strstr(manifest, "acceptance_asset=standard_cases/em_parallel_plate_reference"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_spec_id=em.parallel_plate.sample_spec.freeze"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_grid=rectilinear_grid:nx=9,ny=7"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_extents=plate_gap_m=2.000000e-02,plate_height_m=6.000000e-02"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_excitation=voltage_v=5.000000e+00"));
    ASSERT_NOT_NULL(strstr(manifest, "public_sample=1"));
    ASSERT_NOT_NULL(strstr(manifest, "result_package=em.parallel_plate.result_pkg:em.result_object_pack"));
    ASSERT_NOT_NULL(strstr(manifest, "diagnostic_tags=em.freeze.functionality_pass,em.freeze.workflow_gap,em.freeze.integration_gap"));
    ASSERT_NOT_NULL(strstr(manifest, "stage_deliverables=formal_objects_contract_bundle,performance_budget_bundle,diagnostic_contract_bundle"));
    ASSERT_NOT_NULL(strstr(manifest, "bridge_active=0"));
    ASSERT_NOT_NULL(strstr(manifest, "report_summary=tag=teaching_sample packet=P1-EM-STATIC-FREEZE-018"));

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_format(bridge, manifest, sizeof(manifest)), HALA_OK);
    ASSERT_NOT_NULL(strstr(manifest, "case_id=em.wire_bias.reference"));
    ASSERT_NOT_NULL(strstr(manifest, "template_id=em.wire_bias.harmonic_template"));
    ASSERT_NOT_NULL(strstr(manifest, "acceptance_asset=standard_cases/em_wire_bias_reference"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_spec_id=em.wire_bias.sample_spec.freeze"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_grid=polar_grid:nr=8,ntheta=12"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_extents=inner_radius_m=1.000000e-02,outer_radius_m=5.000000e-02"));
    ASSERT_NOT_NULL(strstr(manifest, "sample_excitation=current_a=2.000000e+00"));
    ASSERT_NOT_NULL(strstr(manifest, "capability_state=internal_only"));
    ASSERT_NOT_NULL(strstr(manifest, "public_sample=0"));
    ASSERT_NOT_NULL(strstr(manifest, "bridge_active=1"));
    ASSERT_NOT_NULL(strstr(manifest, "bridge_name=hfss_workflow_reference_bridge"));
    ASSERT_NOT_NULL(strstr(manifest, "bridge_scope=hfss_reference+cst_comsol_threshold"));
    ASSERT_NOT_NULL(strstr(manifest, "report_summary=tag=harmonic_bridge packet=P1-EM-STATIC-FREEZE-018"));

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_manifest_parses_into_frozen_summary) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.sample_manifest_id, "em.standard_case_manifest"), 0);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(strcmp(summary.case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(summary.phase, HALA_EM_PHASE_ELECTROSTATIC);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(summary.public_sample, 1);
    ASSERT_EQ(strcmp(summary.sample_spec.spec_id, "em.parallel_plate.sample_spec.freeze"), 0);
    ASSERT_EQ(strcmp(summary.sample_spec.grid_kind, "rectilinear_grid"), 0);
    ASSERT_EQ(strcmp(summary.sample_spec.u_axis_name, "nx"), 0);
    ASSERT_EQ(summary.sample_spec.u_axis_count, 9);
    ASSERT_EQ(strcmp(summary.sample_spec.v_axis_name, "ny"), 0);
    ASSERT_EQ(summary.sample_spec.v_axis_count, 7);
    ASSERT_EQ(strcmp(summary.sample_spec.extent_u_name, "plate_gap_m"), 0);
    ASSERT_EQ(summary.sample_spec.extent_u_value, 0.02);
    ASSERT_EQ(strcmp(summary.sample_spec.extent_v_name, "plate_height_m"), 0);
    ASSERT_EQ(summary.sample_spec.extent_v_value, 0.06);
    ASSERT_EQ(strcmp(summary.sample_spec.excitation_name, "voltage_v"), 0);
    ASSERT_EQ(summary.sample_spec.excitation_value, 5.0);
    ASSERT_EQ(summary.workflow_mask, teaching->report->workflow_mask);
    ASSERT_EQ(strcmp(summary.workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(summary.template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(strcmp(summary.result_package_id, teaching->result_package->package_id), 0);
    ASSERT_EQ(strcmp(summary.result_package_pack, teaching->result_package->asset_pack_id), 0);
    ASSERT_EQ(strcmp(summary.solver_cache_package_id,
                     teaching->solver_cache_package->package_id), 0);
    ASSERT_EQ(strcmp(summary.regression_package_id,
                     teaching->regression_package->package_id), 0);
    ASSERT_EQ(strcmp(summary.field_object, teaching->field_object->object_id), 0);
    ASSERT_EQ(strcmp(summary.boundary_table, teaching->boundary_table->object_id), 0);
    ASSERT_EQ(strcmp(summary.potential_record, teaching->potential_record->object_id), 0);
    ASSERT_EQ(strcmp(summary.report_object, teaching->report->object_id), 0);
    ASSERT_EQ(summary.gate.completeness_min, teaching->gate.completeness_min);
    ASSERT_EQ(summary.gate.rel_linf_error_max, teaching->gate.rel_linf_error_max);
    ASSERT_EQ(summary.budget.total_us, teaching->budget.total_us);
    ASSERT_EQ(summary.measured.total_us, teaching->report->perf.total_us);
    ASSERT_EQ(summary.measured.workspace_bytes, teaching->report->perf.workspace_bytes);
    ASSERT_EQ(summary.measured.avx2_candidate, teaching->report->perf.avx2_candidate);
    ASSERT_EQ(summary.acceptance_status, teaching->report->acceptance.status);
    ASSERT_EQ(summary.acceptance_fully_passed, 1);
    ASSERT_NOT_NULL(strstr(summary.report_summary, "tag=teaching_sample"));
    ASSERT_NOT_NULL(strstr(summary.public_capabilities, "formal_objects"));
    ASSERT_NOT_NULL(strstr(summary.promotion_ready, "teaching_template"));
    ASSERT_EQ(strcmp(summary.workspace_route, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(summary.bridge_active, 0);
    ASSERT_EQ(summary.bridge_name[0], '\0');

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            bridge,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(summary.phase, HALA_EM_PHASE_MAGNETOSTATIC);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(summary.public_sample, 0);
    ASSERT_EQ(strcmp(summary.sample_spec.spec_id, "em.wire_bias.sample_spec.freeze"), 0);
    ASSERT_EQ(strcmp(summary.sample_spec.grid_kind, "polar_grid"), 0);
    ASSERT_EQ(strcmp(summary.sample_spec.u_axis_name, "nr"), 0);
    ASSERT_EQ(summary.sample_spec.u_axis_count, 8);
    ASSERT_EQ(strcmp(summary.sample_spec.v_axis_name, "ntheta"), 0);
    ASSERT_EQ(summary.sample_spec.v_axis_count, 12);
    ASSERT_EQ(strcmp(summary.sample_spec.extent_u_name, "inner_radius_m"), 0);
    ASSERT_EQ(summary.sample_spec.extent_u_value, 0.01);
    ASSERT_EQ(strcmp(summary.sample_spec.extent_v_name, "outer_radius_m"), 0);
    ASSERT_EQ(summary.sample_spec.extent_v_value, 0.05);
    ASSERT_EQ(strcmp(summary.sample_spec.excitation_name, "current_a"), 0);
    ASSERT_EQ(summary.sample_spec.excitation_value, 2.0);
    ASSERT_EQ(summary.workflow_mask, bridge->report->workflow_mask);
    ASSERT_EQ(strcmp(summary.template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(strcmp(summary.result_package_id, bridge->result_package->package_id), 0);
    ASSERT_EQ(summary.measured.total_us, bridge->report->perf.total_us);
    ASSERT_EQ(summary.acceptance_status, bridge->report->acceptance.status);
    ASSERT_NOT_NULL(strstr(summary.internal_validation, "harmonic_bridge"));
    ASSERT_NOT_NULL(strstr(summary.report_summary, "tag=harmonic_bridge"));
    ASSERT_EQ(summary.bridge_active, 1);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.bridge_scope, "hfss_reference+cst_comsol_threshold"), 0);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_manifest_read_round_trips_frozen_summary) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.sample_manifest_id, "em.standard_case_manifest"), 0);
    ASSERT_EQ(strcmp(summary.case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(summary.public_sample, 1);
    ASSERT_EQ(strcmp(summary.sample_spec.spec_id, "em.parallel_plate.sample_spec.freeze"), 0);
    ASSERT_EQ(summary.sample_spec.u_axis_count, 9);
    ASSERT_EQ(summary.sample_spec.v_axis_count, 7);
    ASSERT_EQ(strcmp(summary.workspace_entry, teaching->integration.workspace_entry), 0);
    ASSERT_EQ(summary.bridge_active, 0);
    ASSERT_EQ(summary.bridge_name[0], '\0');

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.sample_manifest_id, "em.standard_case_manifest"), 0);
    ASSERT_EQ(strcmp(summary.case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(summary.public_sample, 0);
    ASSERT_EQ(strcmp(summary.sample_spec.spec_id, "em.wire_bias.sample_spec.freeze"), 0);
    ASSERT_EQ(summary.sample_spec.u_axis_count, 8);
    ASSERT_EQ(summary.sample_spec.v_axis_count, 12);
    ASSERT_EQ(strcmp(summary.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(summary.bridge_active, 1);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_manifest_resolves_frozen_bindings) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_case_manifest_binding_t binding;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching, &summary), HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_standard_case_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_NOT_NULL(binding.acceptance_case);
    ASSERT_NOT_NULL(binding.template_asset);
    ASSERT_NOT_NULL(binding.workspace_route);
    ASSERT_NOT_NULL(binding.scheduler_route);
    ASSERT_NOT_NULL(binding.project_route);
    ASSERT_EQ(strcmp(binding.acceptance_case->case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(strcmp(binding.template_asset->template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(strcmp(binding.workspace_route->entry_id, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(strcmp(binding.scheduler_route->entry_id, "hala.em.scheduler_cache_entry"), 0);
    ASSERT_EQ(strcmp(binding.project_route->entry_id, "hala.em.project_result_entry"), 0);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge, &summary), HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_standard_case_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_EQ(strcmp(binding.acceptance_case->case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(strcmp(binding.template_asset->template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(strcmp(binding.workspace_route->entry_id, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(binding.acceptance_case->public_sample, 0);

    memcpy(
        summary.project_route,
        "hala.em.desktop_workspace_entry",
        sizeof("hala.em.desktop_workspace_entry"));
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_standard_case_manifest_binding_resolve(&summary, &binding),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_TRUE(binding.acceptance_case == NULL);
    ASSERT_TRUE(binding.template_asset == NULL);
    ASSERT_TRUE(binding.project_route == NULL);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_manifest_rejects_inactive_bridge_payload) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* bridge_flag;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);

    bridge_flag = strstr(manifest, "bridge_active=0");
    ASSERT_NOT_NULL(bridge_flag);
    bridge_flag[strlen("bridge_active=")] = '1';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_case_manifest_rejects_template_and_runtime_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);

    drift = strstr(manifest, "template_id=em.parallel_plate.teaching_template");
    ASSERT_NOT_NULL(drift);
    drift[strlen("template_id=em.parallel_plate.")] = 'w';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    drift = strstr(manifest, "runtime_alignment=");
    ASSERT_NOT_NULL(drift);
    drift[strlen("runtime_alignment=")] = 'x';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_case_manifest_rejects_sample_spec_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);

    drift = strstr(manifest, "sample_grid=rectilinear_grid:nx=9,ny=7");
    ASSERT_NOT_NULL(drift);
    drift[strlen("sample_grid=rectilinear_grid:n")] = 'r';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_case_manifest_builds_typed_handoff_bundle) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_standard_case_handoff_t handoff;
    char manifest[HALA_EM_MANIFEST_CAP];
    const hala_em_template_asset_t* teaching_template =
        hala_em_template_asset_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_template_asset_t* bridge_template =
        hala_em_template_asset_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    const hala_em_integration_route_t* workspace_route =
        hala_em_integration_route_find("hala.em.desktop_workspace_entry");
    const hala_em_integration_route_t* scheduler_route =
        hala_em_integration_route_find("hala.em.scheduler_cache_entry");
    const hala_em_integration_route_t* project_route =
        hala_em_integration_route_find("hala.em.project_result_entry");

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(teaching_template);
    ASSERT_NOT_NULL(bridge_template);
    ASSERT_NOT_NULL(workspace_route);
    ASSERT_NOT_NULL(scheduler_route);
    ASSERT_NOT_NULL(project_route);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_OK);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_manifest_handoff_build(
            &summary,
            &handoff),
        HALA_OK);
    ASSERT_EQ(hala_em_integration_entry_validate(&handoff.integration), HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, teaching->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.scheduler_entry, teaching->integration.scheduler_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, teaching->integration.project_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, teaching->scenario);
    ASSERT_EQ(strcmp(handoff.sample_spec.spec_id, summary.sample_spec.spec_id), 0);
    ASSERT_EQ(handoff.sample_spec.u_axis_count, summary.sample_spec.u_axis_count);
    ASSERT_EQ(handoff.sample_spec.v_axis_count, summary.sample_spec.v_axis_count);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, summary.template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, summary.template_asset), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.acceptance_status, summary.acceptance_status);
    ASSERT_EQ(handoff.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(handoff.report_summary, summary.report_summary), 0);
    ASSERT_EQ(handoff.budget.total_us, summary.budget.total_us);
    ASSERT_EQ(handoff.measured.total_us, summary.measured.total_us);
    ASSERT_NEAR(handoff.gate.completeness_min, summary.gate.completeness_min, 1e-15);
    ASSERT_EQ(handoff.bridge_plan.active, 0);
    ASSERT_EQ(handoff.bridge_plan.bridge_name[0], '\0');
    ASSERT_EQ(strcmp(handoff.workspace_route.entry_id, workspace_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.target_system, workspace_route->target_system), 0);
    ASSERT_EQ(strcmp(handoff.scheduler_route.entry_id, scheduler_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.project_route.entry_id, project_route->entry_id), 0);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_manifest_handoff_parse(
            manifest,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, teaching->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, teaching->scenario);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, summary.template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, summary.template_asset), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(handoff.report_summary, summary.report_summary), 0);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_manifest_handoff_read(
            teaching,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, teaching->integration.project_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching->case_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, summary.template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, teaching_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, summary.report_warning_count);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            bridge,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_manifest_handoff_parse(
            manifest,
            &handoff),
        HALA_OK);
    ASSERT_EQ(hala_em_integration_entry_validate(&handoff.integration), HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.scheduler_entry, bridge->integration.scheduler_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, bridge->integration.project_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, bridge->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, bridge->scenario);
    ASSERT_EQ(strcmp(handoff.sample_spec.spec_id, "em.wire_bias.sample_spec.freeze"), 0);
    ASSERT_EQ(handoff.sample_spec.u_axis_count, 8);
    ASSERT_EQ(handoff.sample_spec.v_axis_count, 12);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.acceptance_status, bridge->report->status);
    ASSERT_EQ(handoff.report_warning_count, bridge->report->warning_count);
    ASSERT_EQ(strcmp(handoff.report_summary, bridge->report->summary), 0);
    ASSERT_EQ(handoff.bridge_plan.active, bridge->contract.bridge_plan.active);
    ASSERT_EQ(strcmp(handoff.bridge_plan.bridge_name, bridge->contract.bridge_plan.bridge_name), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.scope, bridge->contract.bridge_plan.scope), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.replacement_plan,
                     bridge->contract.bridge_plan.replacement_plan), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.exit_condition,
                     bridge->contract.bridge_plan.exit_condition), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, bridge_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, bridge_template->asset_path), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.entry_id, workspace_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.scheduler_route.entry_id, scheduler_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.project_route.entry_id, project_route->entry_id), 0);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_manifest_handoff_read(
            bridge,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, bridge->case_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, bridge_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, bridge_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, bridge->report->warning_count);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_manifest_handoff_rejects_route_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_standard_case_handoff_t handoff;
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_OK);
    memcpy(
        summary.project_route,
        "hala.em.desktop_workspace_entry",
        sizeof("hala.em.desktop_workspace_entry"));

    memset(&handoff, 0x7f, sizeof(handoff));
    ASSERT_EQ(
        hala_em_standard_case_manifest_handoff_build(
            &summary,
            &handoff),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(handoff.integration.workspace_entry[0], '\0');
    ASSERT_TRUE(handoff.workspace_route.entry_id == NULL);

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_regression_package_case_manifest_read_round_trips_frozen_summary) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            teaching->regression_package,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.sample_manifest_id, "em.standard_case_manifest"), 0);
    ASSERT_EQ(strcmp(summary.case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(strcmp(summary.sample_spec.spec_id, "em.parallel_plate.sample_spec.freeze"), 0);
    ASSERT_EQ(summary.sample_spec.u_axis_count, 9);
    ASSERT_EQ(summary.sample_spec.v_axis_count, 7);
    ASSERT_EQ(strcmp(summary.workspace_entry, teaching->integration.workspace_entry), 0);
    ASSERT_EQ(summary.bridge_active, 0);
    ASSERT_EQ(summary.bridge_name[0], '\0');

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            bridge->regression_package,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.sample_manifest_id, "em.standard_case_manifest"), 0);
    ASSERT_EQ(strcmp(summary.case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(strcmp(summary.sample_spec.spec_id, "em.wire_bias.sample_spec.freeze"), 0);
    ASSERT_EQ(summary.sample_spec.u_axis_count, 8);
    ASSERT_EQ(summary.sample_spec.v_axis_count, 12);
    ASSERT_EQ(strcmp(summary.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(summary.bridge_active, 1);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_regression_package_case_manifest_resolves_frozen_bindings) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;
    hala_em_case_manifest_binding_t binding;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            teaching->regression_package,
            &summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_regression_case_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_NOT_NULL(binding.acceptance_case);
    ASSERT_NOT_NULL(binding.template_asset);
    ASSERT_NOT_NULL(binding.workspace_route);
    ASSERT_NOT_NULL(binding.scheduler_route);
    ASSERT_NOT_NULL(binding.project_route);
    ASSERT_EQ(strcmp(binding.acceptance_case->case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(strcmp(binding.template_asset->template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(strcmp(binding.project_route->entry_id, "hala.em.project_result_entry"), 0);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            bridge->regression_package,
            &summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_regression_case_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_EQ(strcmp(binding.acceptance_case->case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(strcmp(binding.template_asset->template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(strcmp(binding.workspace_route->entry_id, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(binding.acceptance_case->public_sample, 0);

    memcpy(
        summary.project_route,
        "hala.em.desktop_workspace_entry",
        sizeof("hala.em.desktop_workspace_entry"));
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_regression_case_manifest_binding_resolve(&summary, &binding),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_TRUE(binding.acceptance_case == NULL);
    ASSERT_TRUE(binding.template_asset == NULL);
    ASSERT_TRUE(binding.project_route == NULL);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_asset_package_manifest_parses_frozen_packages) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_asset_package_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_asset_package_manifest_read(teaching->result_package, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.package_id, "em.parallel_plate.result_pkg"), 0);
    ASSERT_EQ(summary.package_kind, HALA_EM_PACKAGE_RESULT_OBJECT);
    ASSERT_EQ(strcmp(summary.asset_pack_id, "em.result_object_pack"), 0);
    ASSERT_EQ(strcmp(summary.asset_pack_path,
                     "electromagnetics_optics_result_object_pack"), 0);
    ASSERT_EQ(strcmp(summary.asset_pack_targets,
                     "desktop_shell.workspace,project_engineering_space"), 0);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(summary.bridge_active, 0);
    ASSERT_EQ(strcmp(summary.field_manifest_id, "em.field_object_manifest"), 0);
    ASSERT_EQ(summary.boundary_manifest_id[0], '\0');
    ASSERT_EQ(summary.potential_manifest_id[0], '\0');
    ASSERT_EQ(strcmp(summary.report_manifest_id, "em.interpretation_report_manifest"), 0);
    ASSERT_EQ(strcmp(summary.field_object, "em.parallel_plate.field"), 0);
    ASSERT_EQ(summary.boundary_table[0], '\0');
    ASSERT_EQ(summary.potential_record[0], '\0');
    ASSERT_EQ(strcmp(summary.interpretation_report, "em.parallel_plate.report"), 0);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_asset_package_manifest_read(teaching->solver_cache_package, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.package_id, "em.parallel_plate.cache_pkg"), 0);
    ASSERT_EQ(summary.package_kind, HALA_EM_PACKAGE_SOLVER_CACHE);
    ASSERT_EQ(strcmp(summary.asset_pack_id, "em.solver_cache_pack"), 0);
    ASSERT_EQ(strcmp(summary.asset_pack_targets, "task_scheduler"), 0);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(summary.field_manifest_id[0], '\0');
    ASSERT_EQ(strcmp(summary.boundary_manifest_id,
                     "em.boundary_excitation_table_manifest"), 0);
    ASSERT_EQ(strcmp(summary.potential_manifest_id, "em.potential_record_manifest"), 0);
    ASSERT_EQ(summary.report_manifest_id[0], '\0');
    ASSERT_EQ(summary.field_object[0], '\0');
    ASSERT_EQ(strcmp(summary.boundary_table, "em.parallel_plate.boundary"), 0);
    ASSERT_EQ(strcmp(summary.potential_record, "em.parallel_plate.potential"), 0);
    ASSERT_EQ(summary.interpretation_report[0], '\0');

    ASSERT_EQ(
        hala_em_asset_package_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_asset_package_manifest_parse(manifest, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.package_id, "em.parallel_plate.regression_pkg"), 0);
    ASSERT_EQ(summary.package_kind, HALA_EM_PACKAGE_REGRESSION_SAMPLE);
    ASSERT_EQ(strcmp(summary.asset_pack_id, "em.regression_sample_pack"), 0);
    ASSERT_EQ(strcmp(summary.asset_pack_targets,
                     "desktop_shell.workspace,task_scheduler,project_engineering_space"), 0);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(strcmp(summary.field_manifest_id, "em.field_object_manifest"), 0);
    ASSERT_EQ(strcmp(summary.boundary_manifest_id,
                     "em.boundary_excitation_table_manifest"), 0);
    ASSERT_EQ(strcmp(summary.potential_manifest_id, "em.potential_record_manifest"), 0);
    ASSERT_EQ(strcmp(summary.report_manifest_id, "em.interpretation_report_manifest"), 0);
    ASSERT_EQ(strcmp(summary.field_object, "em.parallel_plate.field"), 0);
    ASSERT_EQ(strcmp(summary.boundary_table, "em.parallel_plate.boundary"), 0);
    ASSERT_EQ(strcmp(summary.potential_record, "em.parallel_plate.potential"), 0);
    ASSERT_EQ(strcmp(summary.interpretation_report, "em.parallel_plate.report"), 0);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_asset_package_manifest_read(bridge->result_package, &summary), HALA_OK);
    ASSERT_EQ(strcmp(summary.package_id, "em.wire_bias.result_pkg"), 0);
    ASSERT_EQ(summary.package_kind, HALA_EM_PACKAGE_RESULT_OBJECT);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(summary.bridge_active, 1);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.bridge_scope, "hfss_reference+cst_comsol_threshold"), 0);
    ASSERT_EQ(strcmp(summary.field_manifest_id, "em.field_object_manifest"), 0);
    ASSERT_EQ(strcmp(summary.report_manifest_id, "em.interpretation_report_manifest"), 0);
    ASSERT_EQ(strcmp(summary.field_object, "em.wire_bias.field"), 0);
    ASSERT_EQ(strcmp(summary.interpretation_report, "em.wire_bias.report"), 0);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_asset_package_manifest_resolves_frozen_bindings) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_asset_package_manifest_summary_t summary;
    hala_em_asset_package_manifest_binding_t binding;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_asset_package_manifest_read(teaching->result_package, &summary), HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_asset_package_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_NOT_NULL(binding.asset_pack);
    ASSERT_EQ(strcmp(binding.asset_pack->pack_id, "em.result_object_pack"), 0);
    ASSERT_NOT_NULL(binding.field_object.formal_object);
    ASSERT_TRUE(binding.boundary_table.formal_object == NULL);
    ASSERT_TRUE(binding.potential_record.formal_object == NULL);
    ASSERT_NOT_NULL(binding.interpretation_report.formal_object);
    ASSERT_EQ(strcmp(binding.field_object.project_route->entry_id,
                     "hala.em.project_result_entry"), 0);
    ASSERT_EQ(strcmp(binding.interpretation_report.workspace_route->entry_id,
                     "hala.em.desktop_workspace_entry"), 0);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_asset_package_manifest_read(
            teaching->solver_cache_package,
            &summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_asset_package_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_NOT_NULL(binding.asset_pack);
    ASSERT_EQ(strcmp(binding.asset_pack->pack_id, "em.solver_cache_pack"), 0);
    ASSERT_TRUE(binding.field_object.formal_object == NULL);
    ASSERT_NOT_NULL(binding.boundary_table.formal_object);
    ASSERT_NOT_NULL(binding.potential_record.formal_object);
    ASSERT_TRUE(binding.interpretation_report.formal_object == NULL);
    ASSERT_EQ(strcmp(binding.potential_record.scheduler_route->entry_id,
                     "hala.em.scheduler_cache_entry"), 0);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_asset_package_manifest_read(
            bridge->regression_package,
            &summary),
        HALA_OK);
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(hala_em_asset_package_manifest_binding_resolve(&summary, &binding), HALA_OK);
    ASSERT_NOT_NULL(binding.asset_pack);
    ASSERT_EQ(strcmp(binding.asset_pack->pack_id, "em.regression_sample_pack"), 0);
    ASSERT_NOT_NULL(binding.field_object.formal_object);
    ASSERT_NOT_NULL(binding.boundary_table.formal_object);
    ASSERT_NOT_NULL(binding.potential_record.formal_object);
    ASSERT_NOT_NULL(binding.interpretation_report.formal_object);
    ASSERT_EQ(strcmp(binding.field_object.project_route->entry_id,
                     "hala.em.project_result_entry"), 0);
    ASSERT_EQ(strcmp(binding.potential_record.scheduler_route->entry_id,
                     "hala.em.scheduler_cache_entry"), 0);
    ASSERT_EQ(strcmp(binding.interpretation_report.workspace_route->entry_id,
                     "hala.em.desktop_workspace_entry"), 0);

    memcpy(summary.asset_pack_id, "em.result_object_pack", sizeof("em.result_object_pack"));
    memset(&binding, 0x7f, sizeof(binding));
    ASSERT_EQ(
        hala_em_asset_package_manifest_binding_resolve(&summary, &binding),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_TRUE(binding.asset_pack == NULL);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_asset_package_manifest_rejects_contract_and_payload_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_asset_package_manifest_summary_t summary;
    char* drift;
    char saved;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);

    drift = strstr(
        (char*)teaching->solver_cache_package->manifest_utf8->data,
        "asset_pack_id=em.solver_cache_pack");
    ASSERT_NOT_NULL(drift);
    memcpy(
        drift + strlen("asset_pack_id=em."),
        "result",
        strlen("result"));

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(
        hala_em_asset_package_manifest_parse(
            (const char*)teaching->solver_cache_package->manifest_utf8->data,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.package_id[0], '\0');

    drift = strstr(
        (char*)teaching->result_package->manifest_utf8->data,
        "field_manifest_id=em.field_object_manifest");
    ASSERT_NOT_NULL(drift);
    drift += strlen("field_manifest_id=em.");
    saved = *drift;
    *drift = 'x';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(
        hala_em_asset_package_manifest_parse(
            (const char*)teaching->result_package->manifest_utf8->data,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.package_id[0], '\0');
    *drift = saved;

    drift = strstr(
        (char*)teaching->result_package->manifest_utf8->data,
        "package_id=em.parallel_plate.result_pkg");
    ASSERT_NOT_NULL(drift);
    memcpy(
        drift + strlen("package_id="),
        "em.parallel_plate.shadow_pkg",
        strlen("em.parallel_plate.shadow_pkg"));

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_asset_package_manifest_parse(
            (const char*)teaching->result_package->manifest_utf8->data,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.package_id, "em.parallel_plate.shadow_pkg"), 0);

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(
        hala_em_asset_package_manifest_read(
            teaching->result_package,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.package_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_regression_package_manifest_embeds_namespaced_case_manifest) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    char manifest[HALA_EM_MANIFEST_CAP];
    char expected_manifest[HALA_EM_MANIFEST_CAP];
    char extracted_manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            expected_manifest,
            sizeof(expected_manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_asset_package_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "sample_manifest_id=em.standard_case_manifest"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "case_id=em.parallel_plate.reference"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "template_id=em.parallel_plate.teaching_template"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "acceptance_asset=standard_cases/em_parallel_plate_reference"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "workspace_entry=workspace://em/static/parallel_plate"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "scheduler_entry=scheduler://em/static/parallel_plate"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "project_entry=project://em/static/parallel_plate"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "workspace_route=hala.em.desktop_workspace_entry"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "scheduler_route=hala.em.scheduler_cache_entry"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "project_route=hala.em.project_result_entry"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "bridge_active=0"));
    ASSERT_TRUE(strstr(
        (const char*)teaching->result_package->manifest_utf8->data,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "sample_manifest_id=em.standard_case_manifest") == NULL);
    ASSERT_TRUE(strstr(
        (const char*)teaching->solver_cache_package->manifest_utf8->data,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "sample_manifest_id=em.standard_case_manifest") == NULL);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->regression_package,
            extracted_manifest,
            sizeof(extracted_manifest)),
        HALA_OK);
    ASSERT_EQ(strcmp(extracted_manifest, expected_manifest), 0);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->result_package,
            extracted_manifest,
            sizeof(extracted_manifest)),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->solver_cache_package,
            extracted_manifest,
            sizeof(extracted_manifest)),
        HALA_EM_STATUS_PACKAGE_FAIL);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            bridge,
            expected_manifest,
            sizeof(expected_manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_asset_package_manifest_format(
            bridge->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "sample_manifest_id=em.standard_case_manifest"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "case_id=em.wire_bias.reference"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "template_id=em.wire_bias.harmonic_template"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "acceptance_asset=standard_cases/em_wire_bias_reference"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "workspace_entry=workspace://em/static/wire_bias"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "scheduler_entry=scheduler://em/static/wire_bias"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "project_entry=project://em/static/harmonic_bridge"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "workspace_route=hala.em.desktop_workspace_entry"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "scheduler_route=hala.em.scheduler_cache_entry"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "project_route=hala.em.project_result_entry"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "bridge_active=1"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "bridge_name=hfss_workflow_reference_bridge"));
    ASSERT_NOT_NULL(strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "bridge_scope=hfss_reference+cst_comsol_threshold"));
    ASSERT_TRUE(strstr(
        (const char*)bridge->result_package->manifest_utf8->data,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "sample_manifest_id=em.standard_case_manifest") == NULL);
    ASSERT_TRUE(strstr(
        (const char*)bridge->solver_cache_package->manifest_utf8->data,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "sample_manifest_id=em.standard_case_manifest") == NULL);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->regression_package,
            extracted_manifest,
            sizeof(extracted_manifest)),
        HALA_OK);
    ASSERT_EQ(strcmp(extracted_manifest, expected_manifest), 0);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->result_package,
            extracted_manifest,
            sizeof(extracted_manifest)),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->solver_cache_package,
            extracted_manifest,
            sizeof(extracted_manifest)),
        HALA_EM_STATUS_PACKAGE_FAIL);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_regression_package_manifest_parses_into_frozen_summary) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* mutated_manifest;
    char* packet_line;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_regression_case_manifest_parse(
            manifest,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.case_id, "em.parallel_plate.reference"), 0);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_parse(
            teaching->regression_package,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.sample_manifest_id, "em.standard_case_manifest"), 0);
    ASSERT_EQ(strcmp(summary.packet_id, "P1-EM-STATIC-FREEZE-018"), 0);
    ASSERT_EQ(summary.stage, HALA_EM_STAGE_FOUNDATION_FREEZE);
    ASSERT_EQ(strcmp(summary.case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(summary.phase, HALA_EM_PHASE_ELECTROSTATIC);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_PUBLIC_FREEZE);
    ASSERT_EQ(summary.workflow_mask, teaching->report->workflow_mask);
    ASSERT_EQ(strcmp(summary.workflow_names,
                     "field_modeling,asset_loading,solver_config"), 0);
    ASSERT_EQ(strcmp(summary.template_id, "em.parallel_plate.teaching_template"), 0);
    ASSERT_EQ(strcmp(summary.result_package_id, teaching->result_package->package_id), 0);
    ASSERT_EQ(strcmp(summary.solver_cache_package_id,
                     teaching->solver_cache_package->package_id), 0);
    ASSERT_EQ(strcmp(summary.regression_package_id,
                     teaching->regression_package->package_id), 0);
    ASSERT_EQ(summary.gate.completeness_min, teaching->gate.completeness_min);
    ASSERT_EQ(summary.budget.total_us, teaching->budget.total_us);
    ASSERT_EQ(summary.measured.total_us, teaching->report->perf.total_us);
    ASSERT_EQ(summary.acceptance_status, teaching->report->acceptance.status);
    ASSERT_EQ(summary.acceptance_fully_passed, 1);
    ASSERT_NOT_NULL(strstr(summary.report_summary, "tag=teaching_sample"));
    ASSERT_EQ(strcmp(summary.workspace_route, "hala.em.desktop_workspace_entry"), 0);
    ASSERT_EQ(summary.bridge_active, 0);
    ASSERT_EQ(summary.bridge_name[0], '\0');
    ASSERT_EQ(summary.bridge_scope[0], '\0');
    ASSERT_EQ(summary.bridge_replacement_plan[0], '\0');
    ASSERT_EQ(summary.bridge_exit_condition[0], '\0');

    memcpy(summary.sample_manifest_id, "dirty", sizeof("dirty"));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_parse(
            teaching->result_package,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_regression_case_manifest_parse(
            manifest,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.case_id, "em.wire_bias.reference"), 0);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_parse(
            bridge->regression_package,
            &summary),
        HALA_OK);
    ASSERT_EQ(strcmp(summary.case_id, "em.wire_bias.reference"), 0);
    ASSERT_EQ(summary.scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(summary.phase, HALA_EM_PHASE_MAGNETOSTATIC);
    ASSERT_EQ(summary.capability_state, HALA_EM_CAPABILITY_INTERNAL_ONLY);
    ASSERT_EQ(summary.workflow_mask, bridge->report->workflow_mask);
    ASSERT_EQ(strcmp(summary.template_id, "em.wire_bias.harmonic_template"), 0);
    ASSERT_EQ(strcmp(summary.result_package_id, bridge->result_package->package_id), 0);
    ASSERT_EQ(summary.measured.total_us, bridge->report->perf.total_us);
    ASSERT_EQ(summary.acceptance_status, bridge->report->acceptance.status);
    ASSERT_NOT_NULL(strstr(summary.report_summary, "tag=harmonic_bridge"));
    ASSERT_EQ(summary.bridge_active, 1);
    ASSERT_EQ(strcmp(summary.bridge_name, "hfss_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(summary.bridge_scope, "hfss_reference+cst_comsol_threshold"), 0);
    ASSERT_EQ(strcmp(summary.bridge_replacement_plan,
                     "replace_with_self_developed_static_field_and_harmonic_entry_before_first_usable_stage"), 0);
    ASSERT_EQ(strcmp(summary.bridge_exit_condition,
                     "formal_objects_and_packages_cover_public_workflows_without_external_bridge_or_ad_hoc_scripts"), 0);

    mutated_manifest = (char*)bridge->regression_package->manifest_utf8->data;
    packet_line = strstr(
        mutated_manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "packet_id=P1-EM-STATIC-FREEZE-018");
    ASSERT_NOT_NULL(packet_line);
    memcpy(
        packet_line +
            strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "packet_id=P1-EM-STATIC-FREEZE-"),
        "999",
        3);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_parse(
            bridge->regression_package,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.packet_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_regression_package_manifest_builds_typed_handoff_bundle) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_regression_case_handoff_t handoff;
    char manifest[HALA_EM_MANIFEST_CAP];
    const hala_em_template_asset_t* teaching_template =
        hala_em_template_asset_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_template_asset_t* bridge_template =
        hala_em_template_asset_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    const hala_em_integration_route_t* workspace_route =
        hala_em_integration_route_find("hala.em.desktop_workspace_entry");
    const hala_em_integration_route_t* scheduler_route =
        hala_em_integration_route_find("hala.em.scheduler_cache_entry");
    const hala_em_integration_route_t* project_route =
        hala_em_integration_route_find("hala.em.project_result_entry");

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(teaching_template);
    ASSERT_NOT_NULL(bridge_template);
    ASSERT_NOT_NULL(workspace_route);
    ASSERT_NOT_NULL(scheduler_route);
    ASSERT_NOT_NULL(project_route);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_case_manifest_handoff_parse(
            manifest,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, teaching->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, teaching->scenario);
    ASSERT_EQ(strcmp(handoff.sample_spec.spec_id, teaching->sample_spec.spec_id), 0);
    ASSERT_EQ(handoff.sample_spec.u_axis_count, teaching->sample_spec.u_axis_count);
    ASSERT_EQ(handoff.sample_spec.v_axis_count, teaching->sample_spec.v_axis_count);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, teaching_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, teaching_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.acceptance_status, teaching->report->status);
    ASSERT_EQ(handoff.report_warning_count, teaching->report->warning_count);
    ASSERT_EQ(strcmp(handoff.report_summary, teaching->report->summary), 0);
    ASSERT_EQ(handoff.bridge_plan.active, 0);
    ASSERT_EQ(handoff.bridge_plan.bridge_name[0], '\0');
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_package_case_handoff_parse(
            teaching->regression_package,
            &handoff),
        HALA_OK);
    ASSERT_EQ(hala_em_integration_entry_validate(&handoff.integration), HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, teaching->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.scheduler_entry, teaching->integration.scheduler_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, teaching->integration.project_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, teaching->scenario);
    ASSERT_EQ(strcmp(handoff.workspace_route.entry_id, workspace_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.target_system, workspace_route->target_system), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.primary_object_id, workspace_route->primary_object_id), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.asset_path, workspace_route->asset_path), 0);
    ASSERT_EQ(strcmp(handoff.scheduler_route.entry_id, scheduler_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.project_route.entry_id, project_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, teaching_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, teaching_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, teaching->report->warning_count);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_package_case_handoff_read(
            teaching->regression_package,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, teaching->integration.project_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, teaching->case_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, teaching_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, teaching_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, teaching->report->warning_count);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_case_manifest_handoff_parse(
            manifest,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, bridge->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, bridge->scenario);
    ASSERT_EQ(strcmp(handoff.sample_spec.spec_id, bridge->sample_spec.spec_id), 0);
    ASSERT_EQ(handoff.sample_spec.u_axis_count, bridge->sample_spec.u_axis_count);
    ASSERT_EQ(handoff.sample_spec.v_axis_count, bridge->sample_spec.v_axis_count);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, bridge_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, bridge_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.acceptance_status, bridge->report->status);
    ASSERT_EQ(handoff.report_warning_count, bridge->report->warning_count);
    ASSERT_EQ(strcmp(handoff.report_summary, bridge->report->summary), 0);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_package_case_handoff_parse(
            bridge->regression_package,
            &handoff),
        HALA_OK);
    ASSERT_EQ(hala_em_integration_entry_validate(&handoff.integration), HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.scheduler_entry, bridge->integration.scheduler_entry), 0);
    ASSERT_EQ(strcmp(handoff.integration.project_entry, bridge->integration.project_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, bridge->case_id), 0);
    ASSERT_EQ(handoff.acceptance_case.scenario, bridge->scenario);
    ASSERT_EQ(handoff.bridge_plan.active, bridge->contract.bridge_plan.active);
    ASSERT_EQ(strcmp(handoff.bridge_plan.bridge_name, bridge->contract.bridge_plan.bridge_name), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.scope, bridge->contract.bridge_plan.scope), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.replacement_plan,
                     bridge->contract.bridge_plan.replacement_plan), 0);
    ASSERT_EQ(strcmp(handoff.bridge_plan.exit_condition,
                     bridge->contract.bridge_plan.exit_condition), 0);
    ASSERT_EQ(strcmp(handoff.workspace_route.entry_id, workspace_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.scheduler_route.entry_id, scheduler_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.project_route.entry_id, project_route->entry_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, bridge_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, bridge_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, bridge->report->warning_count);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_package_case_handoff_read(
            bridge->regression_package,
            &handoff),
        HALA_OK);
    ASSERT_EQ(strcmp(handoff.integration.workspace_entry, bridge->integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(handoff.acceptance_case.case_id, bridge->case_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.template_id, bridge_template->template_id), 0);
    ASSERT_EQ(strcmp(handoff.template_asset.asset_path, bridge_template->asset_path), 0);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(handoff.report_warning_count, bridge->report->warning_count);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_regression_case_manifest_handoff_rejects_route_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;
    hala_em_regression_case_handoff_t handoff;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_parse(
            teaching->regression_package,
            &summary),
        HALA_OK);
    memcpy(
        summary.project_route,
        "hala.em.desktop_workspace_entry",
        sizeof("hala.em.desktop_workspace_entry"));

    memset(&handoff, 0x7f, sizeof(handoff));
    ASSERT_EQ(
        hala_em_regression_case_manifest_handoff_build(
            &summary,
            &handoff),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(handoff.integration.workspace_entry[0], '\0');
    ASSERT_TRUE(handoff.workspace_route.entry_id == NULL);

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_regression_package_manifest_rejects_inactive_bridge_payload) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;
    char* mutated_manifest;
    char* bridge_line;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);

    mutated_manifest = (char*)teaching->regression_package->manifest_utf8->data;
    bridge_line = strstr(
        mutated_manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "bridge_name=\n");
    ASSERT_NOT_NULL(bridge_line);
    memcpy(
        bridge_line +
            strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "bridge_name="),
        "hfss_workflow_reference_bridge",
        strlen("hfss_workflow_reference_bridge"));

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_parse(
            teaching->regression_package,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_regression_package_manifest_rejects_template_and_runtime_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);

    drift = strstr(manifest, "template_id=em.parallel_plate.teaching_template");
    ASSERT_NOT_NULL(drift);
    drift[strlen("template_id=em.parallel_plate.")] = 'w';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_case_manifest_parse(
            manifest,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    drift = strstr(manifest, "runtime_alignment=");
    ASSERT_NOT_NULL(drift);
    drift[strlen("runtime_alignment=")] = 'x';

    memset(&summary, 0x7f, sizeof(summary));
    ASSERT_EQ(
        hala_em_regression_case_manifest_parse(
            manifest,
            &summary),
        HALA_EM_STATUS_PACKAGE_FAIL);
    ASSERT_EQ(summary.sample_manifest_id[0], '\0');

    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_cases_validate) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    const hala_em_formal_object_contract_t* boundary_contract =
        hala_em_formal_object_contract_find("boundary_excitation_table");
    const hala_em_formal_object_contract_t* potential_contract =
        hala_em_formal_object_contract_find("potential_record");

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(boundary_contract);
    ASSERT_NOT_NULL(potential_contract);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(teaching->boundary_table->workflow_mask, boundary_contract->workflow_mask);
    ASSERT_EQ(teaching->potential_record->workflow_mask, potential_contract->workflow_mask);
    ASSERT_EQ(strcmp(teaching->result_package->asset_pack_id, "em.result_object_pack"), 0);
    ASSERT_EQ(strcmp(teaching->solver_cache_package->asset_path,
                     "field_update_and_solver_cache_pack"), 0);
    ASSERT_EQ(hala_em_standard_case_validate(teaching), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(bridge->boundary_table->workflow_mask, boundary_contract->workflow_mask);
    ASSERT_EQ(bridge->potential_record->workflow_mask, potential_contract->workflow_mask);
    ASSERT_EQ(strcmp(bridge->regression_package->asset_path,
                     "standard_problem_and_regression_sample_pack"), 0);
    ASSERT_EQ(hala_em_standard_case_validate(bridge), HALA_OK);
    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_catalog_entrypoint_builds_frozen_cases) {
    const hala_em_acceptance_case_desc_t* teaching_desc =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_acceptance_case_desc_t* bridge_desc =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_t* missing = hala_em_standard_case_create();
    hala_em_standard_case_handoff_t teaching_handoff;
    hala_em_standard_case_handoff_t bridge_handoff;
    hala_em_standard_case_manifest_summary_t teaching_summary;
    hala_em_standard_case_manifest_summary_t bridge_summary;

    ASSERT_NOT_NULL(teaching_desc);
    ASSERT_NOT_NULL(bridge_desc);
    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(missing);
    ASSERT_EQ(strcmp(teaching_desc->case_id, "em.parallel_plate.reference"), 0);
    ASSERT_EQ(strcmp(bridge_desc->case_id, "em.wire_bias.reference"), 0);

    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  teaching,
                  teaching_desc->case_id),
              HALA_OK);
    ASSERT_EQ(teaching->scenario, teaching_desc->scenario);
    memset(&teaching_handoff, 0, sizeof(teaching_handoff));
    memset(&teaching_summary, 0, sizeof(teaching_summary));
    ASSERT_EQ(hala_em_standard_case_catalog_case_handoff_read(
                  teaching_desc->case_id,
                  &teaching_handoff),
              HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching, &teaching_summary), HALA_OK);
    ASSERT_EQ(strcmp(teaching_summary.case_id, teaching_handoff.acceptance_case.case_id), 0);
    ASSERT_EQ(teaching_summary.scenario, teaching_handoff.acceptance_case.scenario);
    ASSERT_EQ(teaching_summary.workflow_mask, teaching_handoff.acceptance_case.workflow_mask);
    ASSERT_EQ(teaching_summary.capability_state, teaching_handoff.acceptance_case.capability_state);
    ASSERT_EQ(strcmp(teaching_summary.template_id, teaching_handoff.template_asset.template_id), 0);
    ASSERT_EQ(strcmp(teaching_summary.template_asset, teaching_handoff.template_asset.asset_path), 0);
    ASSERT_EQ(strcmp(teaching_summary.workspace_route, teaching_handoff.workspace_route.entry_id), 0);
    ASSERT_EQ(teaching_summary.bridge_active, 0);
    ASSERT_EQ(teaching_handoff.bridge_plan.active, 0);
    ASSERT_EQ(hala_em_standard_case_validate(teaching), HALA_OK);

    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  bridge,
                  bridge_desc->case_id),
              HALA_OK);
    ASSERT_EQ(bridge->scenario, bridge_desc->scenario);
    memset(&bridge_handoff, 0, sizeof(bridge_handoff));
    memset(&bridge_summary, 0, sizeof(bridge_summary));
    ASSERT_EQ(hala_em_standard_case_catalog_case_handoff_read(
                  bridge_desc->case_id,
                  &bridge_handoff),
              HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge, &bridge_summary), HALA_OK);
    ASSERT_EQ(strcmp(bridge_summary.case_id, bridge_handoff.acceptance_case.case_id), 0);
    ASSERT_EQ(bridge_summary.scenario, bridge_handoff.acceptance_case.scenario);
    ASSERT_EQ(bridge_summary.workflow_mask, bridge_handoff.acceptance_case.workflow_mask);
    ASSERT_EQ(bridge_summary.capability_state, bridge_handoff.acceptance_case.capability_state);
    ASSERT_EQ(strcmp(bridge_summary.template_id, bridge_handoff.template_asset.template_id), 0);
    ASSERT_EQ(strcmp(bridge_summary.template_asset, bridge_handoff.template_asset.asset_path), 0);
    ASSERT_EQ(strcmp(bridge_summary.project_route, bridge_handoff.project_route.entry_id), 0);
    ASSERT_EQ(bridge_handoff.bridge_plan.active, 1);
    ASSERT_EQ(bridge_summary.bridge_active, 1);
    ASSERT_EQ(strcmp(bridge_summary.bridge_name, bridge_handoff.bridge_plan.bridge_name), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_scope, bridge_handoff.bridge_plan.scope), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_replacement_plan,
                     bridge_handoff.bridge_plan.replacement_plan), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_exit_condition,
                     bridge_handoff.bridge_plan.exit_condition), 0);
    ASSERT_EQ(hala_em_standard_case_validate(bridge), HALA_OK);

    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  missing,
                  "em.missing.reference"),
              HALA_EM_STATUS_DELIVERABLE_GAP);
    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  teaching,
                  ""),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  NULL,
                  "em.parallel_plate.reference"),
              HALA_ERR_INVALID_ARG);

    hala_em_standard_case_destroy(missing);
    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_scenario_entrypoint_builds_frozen_cases) {
    const hala_em_acceptance_case_desc_t* teaching_desc =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_TEACHING_SAMPLE);
    const hala_em_acceptance_case_desc_t* bridge_desc =
        hala_em_acceptance_case_desc_for_scenario(HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_t* teaching_from_catalog = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge_from_catalog = hala_em_standard_case_create();
    hala_em_standard_case_handoff_t teaching_handoff;
    hala_em_standard_case_handoff_t bridge_handoff;
    hala_em_standard_case_manifest_summary_t teaching_summary;
    hala_em_standard_case_manifest_summary_t bridge_summary;
    hala_em_standard_case_manifest_summary_t rebuilt_summary;

    ASSERT_NOT_NULL(teaching_desc);
    ASSERT_NOT_NULL(bridge_desc);
    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(teaching_from_catalog);
    ASSERT_NOT_NULL(bridge_from_catalog);

    ASSERT_EQ(hala_em_standard_case_build_for_scenario(
                  teaching,
                  HALA_EM_SCENARIO_TEACHING_SAMPLE),
              HALA_OK);
    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  teaching_from_catalog,
                  teaching_desc->case_id),
              HALA_OK);
    ASSERT_EQ(teaching->scenario, HALA_EM_SCENARIO_TEACHING_SAMPLE);
    ASSERT_EQ(strcmp(teaching->case_id, "em.parallel_plate.reference"), 0);
    memset(&teaching_handoff, 0, sizeof(teaching_handoff));
    memset(&teaching_summary, 0, sizeof(teaching_summary));
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_catalog_case_handoff_read(
                  teaching_desc->case_id,
                  &teaching_handoff),
              HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching, &teaching_summary), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching_from_catalog, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(strcmp(teaching_summary.case_id, teaching_handoff.acceptance_case.case_id), 0);
    ASSERT_EQ(teaching_summary.scenario, teaching_handoff.acceptance_case.scenario);
    ASSERT_EQ(teaching_summary.workflow_mask, teaching_handoff.acceptance_case.workflow_mask);
    ASSERT_EQ(teaching_summary.capability_state, teaching_handoff.acceptance_case.capability_state);
    ASSERT_EQ(teaching_summary.public_sample, teaching_handoff.acceptance_case.public_sample);
    ASSERT_EQ(strcmp(teaching_summary.template_id, teaching_handoff.template_asset.template_id), 0);
    ASSERT_EQ(strcmp(teaching_summary.template_asset, teaching_handoff.template_asset.asset_path), 0);
    ASSERT_EQ(strcmp(teaching_summary.acceptance_asset, teaching_handoff.acceptance_case.asset_path), 0);
    ASSERT_EQ(strcmp(teaching_summary.reference_profile, teaching_handoff.acceptance_case.reference_profile), 0);
    ASSERT_EQ(strcmp(teaching_summary.documentation_asset,
                     teaching_handoff.acceptance_case.documentation_asset), 0);
    ASSERT_EQ(strcmp(teaching_summary.sample_spec.spec_id, teaching_handoff.sample_spec.spec_id), 0);
    ASSERT_EQ(teaching_summary.sample_spec.u_axis_count, teaching_handoff.sample_spec.u_axis_count);
    ASSERT_EQ(teaching_summary.sample_spec.v_axis_count, teaching_handoff.sample_spec.v_axis_count);
    ASSERT_EQ(teaching_summary.sample_spec.extent_u_value, teaching_handoff.sample_spec.extent_u_value);
    ASSERT_EQ(teaching_summary.sample_spec.extent_v_value, teaching_handoff.sample_spec.extent_v_value);
    ASSERT_EQ(teaching_summary.sample_spec.excitation_value, teaching_handoff.sample_spec.excitation_value);
    ASSERT_EQ(strcmp(teaching_summary.workspace_entry, teaching_handoff.integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(teaching_summary.scheduler_entry, teaching_handoff.integration.scheduler_entry), 0);
    ASSERT_EQ(strcmp(teaching_summary.project_entry, teaching_handoff.integration.project_entry), 0);
    ASSERT_EQ(strcmp(teaching_summary.workspace_route, teaching_handoff.workspace_route.entry_id), 0);
    ASSERT_EQ(strcmp(teaching_summary.scheduler_route, teaching_handoff.scheduler_route.entry_id), 0);
    ASSERT_EQ(strcmp(teaching_summary.project_route, teaching_handoff.project_route.entry_id), 0);
    ASSERT_EQ(teaching_summary.bridge_active, 0);
    ASSERT_EQ(teaching_handoff.bridge_plan.active, 0);
    ASSERT_EQ(strcmp(teaching_summary.case_id, rebuilt_summary.case_id), 0);
    ASSERT_EQ(teaching_summary.scenario, rebuilt_summary.scenario);
    ASSERT_EQ(teaching_summary.workflow_mask, rebuilt_summary.workflow_mask);
    ASSERT_EQ(teaching_summary.capability_state, rebuilt_summary.capability_state);
    ASSERT_EQ(strcmp(teaching_summary.template_id, rebuilt_summary.template_id), 0);
    ASSERT_EQ(strcmp(teaching_summary.template_asset, rebuilt_summary.template_asset), 0);
    ASSERT_EQ(strcmp(teaching_summary.workspace_entry, rebuilt_summary.workspace_entry), 0);
    ASSERT_EQ(strcmp(teaching_summary.scheduler_entry, rebuilt_summary.scheduler_entry), 0);
    ASSERT_EQ(strcmp(teaching_summary.project_entry, rebuilt_summary.project_entry), 0);
    ASSERT_EQ(strcmp(teaching_summary.workspace_route, rebuilt_summary.workspace_route), 0);
    ASSERT_EQ(strcmp(teaching_summary.scheduler_route, rebuilt_summary.scheduler_route), 0);
    ASSERT_EQ(strcmp(teaching_summary.project_route, rebuilt_summary.project_route), 0);
    ASSERT_EQ(hala_em_standard_case_validate(teaching), HALA_OK);

    ASSERT_EQ(hala_em_standard_case_build_for_scenario(
                  bridge,
                  HALA_EM_SCENARIO_HARMONIC_BRIDGE),
              HALA_OK);
    ASSERT_EQ(hala_em_standard_case_build_from_catalog(
                  bridge_from_catalog,
                  bridge_desc->case_id),
              HALA_OK);
    ASSERT_EQ(bridge->scenario, HALA_EM_SCENARIO_HARMONIC_BRIDGE);
    ASSERT_EQ(strcmp(bridge->case_id, "em.wire_bias.reference"), 0);
    memset(&bridge_handoff, 0, sizeof(bridge_handoff));
    memset(&bridge_summary, 0, sizeof(bridge_summary));
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_catalog_case_handoff_read(
                  bridge_desc->case_id,
                  &bridge_handoff),
              HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge, &bridge_summary), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge_from_catalog, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(strcmp(bridge_summary.case_id, bridge_handoff.acceptance_case.case_id), 0);
    ASSERT_EQ(bridge_summary.scenario, bridge_handoff.acceptance_case.scenario);
    ASSERT_EQ(bridge_summary.workflow_mask, bridge_handoff.acceptance_case.workflow_mask);
    ASSERT_EQ(bridge_summary.capability_state, bridge_handoff.acceptance_case.capability_state);
    ASSERT_EQ(bridge_summary.public_sample, bridge_handoff.acceptance_case.public_sample);
    ASSERT_EQ(strcmp(bridge_summary.template_id, bridge_handoff.template_asset.template_id), 0);
    ASSERT_EQ(strcmp(bridge_summary.template_asset, bridge_handoff.template_asset.asset_path), 0);
    ASSERT_EQ(strcmp(bridge_summary.acceptance_asset, bridge_handoff.acceptance_case.asset_path), 0);
    ASSERT_EQ(strcmp(bridge_summary.reference_profile, bridge_handoff.acceptance_case.reference_profile), 0);
    ASSERT_EQ(strcmp(bridge_summary.documentation_asset,
                     bridge_handoff.acceptance_case.documentation_asset), 0);
    ASSERT_EQ(strcmp(bridge_summary.sample_spec.spec_id, bridge_handoff.sample_spec.spec_id), 0);
    ASSERT_EQ(bridge_summary.sample_spec.u_axis_count, bridge_handoff.sample_spec.u_axis_count);
    ASSERT_EQ(bridge_summary.sample_spec.v_axis_count, bridge_handoff.sample_spec.v_axis_count);
    ASSERT_EQ(bridge_summary.sample_spec.extent_u_value, bridge_handoff.sample_spec.extent_u_value);
    ASSERT_EQ(bridge_summary.sample_spec.extent_v_value, bridge_handoff.sample_spec.extent_v_value);
    ASSERT_EQ(bridge_summary.sample_spec.excitation_value, bridge_handoff.sample_spec.excitation_value);
    ASSERT_EQ(strcmp(bridge_summary.workspace_entry, bridge_handoff.integration.workspace_entry), 0);
    ASSERT_EQ(strcmp(bridge_summary.scheduler_entry, bridge_handoff.integration.scheduler_entry), 0);
    ASSERT_EQ(strcmp(bridge_summary.project_entry, bridge_handoff.integration.project_entry), 0);
    ASSERT_EQ(strcmp(bridge_summary.workspace_route, bridge_handoff.workspace_route.entry_id), 0);
    ASSERT_EQ(strcmp(bridge_summary.scheduler_route, bridge_handoff.scheduler_route.entry_id), 0);
    ASSERT_EQ(strcmp(bridge_summary.project_route, bridge_handoff.project_route.entry_id), 0);
    ASSERT_EQ(bridge_summary.bridge_active, 1);
    ASSERT_EQ(bridge_handoff.bridge_plan.active, 1);
    ASSERT_EQ(strcmp(bridge_summary.bridge_name, bridge_handoff.bridge_plan.bridge_name), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_scope, bridge_handoff.bridge_plan.scope), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_replacement_plan,
                     bridge_handoff.bridge_plan.replacement_plan), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_exit_condition,
                     bridge_handoff.bridge_plan.exit_condition), 0);
    ASSERT_EQ(strcmp(bridge_summary.case_id, rebuilt_summary.case_id), 0);
    ASSERT_EQ(bridge_summary.scenario, rebuilt_summary.scenario);
    ASSERT_EQ(bridge_summary.workflow_mask, rebuilt_summary.workflow_mask);
    ASSERT_EQ(bridge_summary.capability_state, rebuilt_summary.capability_state);
    ASSERT_EQ(strcmp(bridge_summary.template_id, rebuilt_summary.template_id), 0);
    ASSERT_EQ(strcmp(bridge_summary.template_asset, rebuilt_summary.template_asset), 0);
    ASSERT_EQ(strcmp(bridge_summary.workspace_entry, rebuilt_summary.workspace_entry), 0);
    ASSERT_EQ(strcmp(bridge_summary.scheduler_entry, rebuilt_summary.scheduler_entry), 0);
    ASSERT_EQ(strcmp(bridge_summary.project_entry, rebuilt_summary.project_entry), 0);
    ASSERT_EQ(strcmp(bridge_summary.workspace_route, rebuilt_summary.workspace_route), 0);
    ASSERT_EQ(strcmp(bridge_summary.scheduler_route, rebuilt_summary.scheduler_route), 0);
    ASSERT_EQ(strcmp(bridge_summary.project_route, rebuilt_summary.project_route), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_name, rebuilt_summary.bridge_name), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_scope, rebuilt_summary.bridge_scope), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_replacement_plan,
                     rebuilt_summary.bridge_replacement_plan), 0);
    ASSERT_EQ(strcmp(bridge_summary.bridge_exit_condition,
                     rebuilt_summary.bridge_exit_condition), 0);
    ASSERT_EQ(hala_em_standard_case_validate(bridge), HALA_OK);

    ASSERT_EQ(hala_em_standard_case_build_for_scenario(
                  teaching,
                  (hala_em_scenario_t)0),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_em_standard_case_build_for_scenario(
                  NULL,
                  HALA_EM_SCENARIO_TEACHING_SAMPLE),
              HALA_ERR_INVALID_ARG);

    hala_em_standard_case_destroy(bridge_from_catalog);
    hala_em_standard_case_destroy(teaching_from_catalog);
    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_manifest_entrypoints_build_frozen_cases) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_manifest = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_handoff = hala_em_standard_case_create();
    hala_em_standard_case_t* invalid = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_standard_case_manifest_summary_t rebuilt_summary;
    hala_em_standard_case_handoff_t handoff;
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(rebuilt_from_manifest);
    ASSERT_NOT_NULL(rebuilt_from_handoff);
    ASSERT_NOT_NULL(invalid);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_manifest(
            rebuilt_from_manifest,
            manifest),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching, &summary), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(rebuilt_from_manifest, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(strcmp(rebuilt_summary.case_id, summary.case_id), 0);
    ASSERT_EQ(rebuilt_summary.scenario, summary.scenario);
    ASSERT_EQ(strcmp(rebuilt_summary.sample_spec.spec_id, summary.sample_spec.spec_id), 0);
    ASSERT_EQ(rebuilt_summary.sample_spec.u_axis_count, summary.sample_spec.u_axis_count);
    ASSERT_EQ(rebuilt_summary.sample_spec.v_axis_count, summary.sample_spec.v_axis_count);
    ASSERT_EQ(rebuilt_summary.bridge_active, 0);
    ASSERT_EQ(strcmp(rebuilt_summary.template_id, summary.template_id), 0);
    ASSERT_EQ(strcmp(rebuilt_summary.workspace_route, summary.workspace_route), 0);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_manifest), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_manifest(
            NULL,
            manifest),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_em_standard_case_build_from_manifest(
            rebuilt_from_manifest,
            ""),
        HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            bridge,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(hala_em_standard_case_manifest_handoff_parse(manifest, &handoff), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            rebuilt_from_handoff,
            &handoff),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge, &summary), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(rebuilt_from_handoff, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(strcmp(rebuilt_summary.case_id, summary.case_id), 0);
    ASSERT_EQ(rebuilt_summary.scenario, summary.scenario);
    ASSERT_EQ(strcmp(rebuilt_summary.sample_spec.spec_id, summary.sample_spec.spec_id), 0);
    ASSERT_EQ(rebuilt_summary.sample_spec.u_axis_count, summary.sample_spec.u_axis_count);
    ASSERT_EQ(rebuilt_summary.sample_spec.v_axis_count, summary.sample_spec.v_axis_count);
    ASSERT_EQ(rebuilt_summary.bridge_active, 1);
    ASSERT_EQ(strcmp(rebuilt_summary.bridge_name, summary.bridge_name), 0);
    ASSERT_EQ(strcmp(rebuilt_summary.project_route, summary.project_route), 0);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_handoff), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            NULL,
            &handoff),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            rebuilt_from_handoff,
            NULL),
        HALA_ERR_INVALID_ARG);

    handoff.project_route.entry_id = "hala.em.desktop_workspace_entry";
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            invalid,
            &handoff),
        HALA_EM_STATUS_PACKAGE_FAIL);

    handoff.project_route.entry_id = "hala.em.project_result_entry";
    handoff.project_route.primary_object_id = "interpretation_report";
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            invalid,
            &handoff),
        HALA_EM_STATUS_PACKAGE_FAIL);

    handoff.project_route.primary_object_id = "field_object";
    memcpy(
        handoff.integration.project_entry,
        "project://em/static/drifted_wire_bias",
        sizeof("project://em/static/drifted_wire_bias"));
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            invalid,
            &handoff),
        HALA_EM_STATUS_PACKAGE_FAIL);

    hala_em_standard_case_destroy(invalid);
    hala_em_standard_case_destroy(rebuilt_from_handoff);
    hala_em_standard_case_destroy(rebuilt_from_manifest);
    hala_em_standard_case_destroy(bridge);
    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_case_regression_entrypoints_build_frozen_cases) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_manifest = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_package = hala_em_standard_case_create();
    hala_em_standard_case_t* invalid = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_standard_case_manifest_summary_t rebuilt_summary;
    char* drift;
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(rebuilt_from_manifest);
    ASSERT_NOT_NULL(rebuilt_from_package);
    ASSERT_NOT_NULL(invalid);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            teaching->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_manifest(
            rebuilt_from_manifest,
            manifest),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(teaching, &summary), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(rebuilt_from_manifest, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(strcmp(rebuilt_summary.case_id, summary.case_id), 0);
    ASSERT_EQ(rebuilt_summary.scenario, summary.scenario);
    ASSERT_EQ(strcmp(rebuilt_summary.sample_spec.spec_id, summary.sample_spec.spec_id), 0);
    ASSERT_EQ(rebuilt_summary.sample_spec.u_axis_count, summary.sample_spec.u_axis_count);
    ASSERT_EQ(rebuilt_summary.sample_spec.v_axis_count, summary.sample_spec.v_axis_count);
    ASSERT_EQ(rebuilt_summary.bridge_active, 0);
    ASSERT_EQ(strcmp(rebuilt_summary.template_id, summary.template_id), 0);
    ASSERT_EQ(strcmp(rebuilt_summary.workspace_route, summary.workspace_route), 0);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_manifest), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_manifest(
            NULL,
            manifest),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_manifest(
            rebuilt_from_manifest,
            ""),
        HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_package(
            rebuilt_from_package,
            bridge->regression_package),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(bridge, &summary), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_manifest_read(rebuilt_from_package, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(strcmp(rebuilt_summary.case_id, summary.case_id), 0);
    ASSERT_EQ(rebuilt_summary.scenario, summary.scenario);
    ASSERT_EQ(strcmp(rebuilt_summary.sample_spec.spec_id, summary.sample_spec.spec_id), 0);
    ASSERT_EQ(rebuilt_summary.sample_spec.u_axis_count, summary.sample_spec.u_axis_count);
    ASSERT_EQ(rebuilt_summary.sample_spec.v_axis_count, summary.sample_spec.v_axis_count);
    ASSERT_EQ(rebuilt_summary.bridge_active, 1);
    ASSERT_EQ(strcmp(rebuilt_summary.bridge_name, summary.bridge_name), 0);
    ASSERT_EQ(strcmp(rebuilt_summary.project_route, summary.project_route), 0);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_package), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_package(
            NULL,
            bridge->regression_package),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_package(
            rebuilt_from_package,
            NULL),
        HALA_ERR_INVALID_ARG);

    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    drift = strstr(
        manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "project_entry=project://em/static/harmonic_bridge");
    ASSERT_NOT_NULL(drift);
    drift += strlen(
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "project_entry=project://em/static/");
    drift[0] = 'x';
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_manifest(
            invalid,
            manifest),
        HALA_EM_STATUS_PACKAGE_FAIL);

    hala_em_standard_case_destroy(invalid);
    hala_em_standard_case_destroy(rebuilt_from_package);
    hala_em_standard_case_destroy(rebuilt_from_manifest);
    hala_em_standard_case_destroy(bridge);
    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_case_manifest_entrypoint_consumes_runtime_fields_and_rejects_structural_drift) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_handoff = hala_em_standard_case_create();
    hala_em_standard_case_t* invalid = hala_em_standard_case_create();
    hala_em_standard_case_manifest_summary_t summary;
    hala_em_standard_case_manifest_summary_t rebuilt_summary;
    hala_em_regression_case_manifest_summary_t rebuilt_regression_summary;
    hala_em_standard_case_handoff_t handoff;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* drift;

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(rebuilt);
    ASSERT_NOT_NULL(rebuilt_from_handoff);
    ASSERT_NOT_NULL(invalid);

    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);

    drift = strstr(manifest, "gate_completeness_min=");
    ASSERT_NOT_NULL(drift);
    memcpy(
        drift + strlen("gate_completeness_min="),
        "0.875000",
        strlen("0.875000"));
    drift = strstr(manifest, "report_warning_count=");
    ASSERT_NOT_NULL(drift);
    drift += strlen("report_warning_count=");
    *drift = '2';
    drift = strstr(manifest, "tag=teaching_sample");
    ASSERT_NOT_NULL(drift);
    memcpy(
        drift,
        "tag=teaching_replay",
        strlen("tag=teaching_replay"));

    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_standard_case_manifest_parse(manifest, &summary), HALA_OK);
    ASSERT_EQ(summary.gate.completeness_min, 0.875);
    ASSERT_EQ(summary.report_warning_count, 2);
    ASSERT_NOT_NULL(strstr(summary.report_summary, "tag=teaching_replay"));
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(hala_em_standard_case_manifest_handoff_parse(manifest, &handoff), HALA_OK);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            rebuilt_from_handoff,
            &handoff),
        HALA_OK);

    ASSERT_EQ(
        hala_em_standard_case_build_from_manifest(
            rebuilt,
            manifest),
        HALA_OK);
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(hala_em_standard_case_manifest_read(rebuilt, &rebuilt_summary), HALA_OK);
    ASSERT_EQ(rebuilt_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_summary.report_summary, summary.report_summary), 0);
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(
        hala_em_standard_case_manifest_read(
            rebuilt_from_handoff,
            &rebuilt_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_summary.report_summary, summary.report_summary), 0);

    memset(&rebuilt_regression_summary, 0, sizeof(rebuilt_regression_summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            rebuilt->regression_package,
            &rebuilt_regression_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_regression_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_regression_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_regression_summary.report_summary, summary.report_summary), 0);
    memset(&rebuilt_regression_summary, 0, sizeof(rebuilt_regression_summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            rebuilt_from_handoff->regression_package,
            &rebuilt_regression_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_regression_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_regression_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_regression_summary.report_summary, summary.report_summary), 0);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_handoff), HALA_OK);

    ASSERT_EQ(
        hala_em_standard_case_manifest_format(
            teaching,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    drift = strstr(manifest, "result_package=em.parallel_plate.result_pkg:");
    ASSERT_NOT_NULL(drift);
    drift += strlen("result_package=em.parallel_plate.");
    *drift = 'x';
    ASSERT_EQ(
        hala_em_standard_case_build_from_manifest(
            invalid,
            manifest),
        HALA_EM_STATUS_PACKAGE_FAIL);

    hala_em_standard_case_destroy(invalid);
    hala_em_standard_case_destroy(rebuilt_from_handoff);
    hala_em_standard_case_destroy(rebuilt);
    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_regression_package_entrypoint_consumes_runtime_fields_and_rejects_structural_drift) {
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_manifest = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_package = hala_em_standard_case_create();
    hala_em_standard_case_t* rebuilt_from_handoff = hala_em_standard_case_create();
    hala_em_standard_case_t* invalid = hala_em_standard_case_create();
    hala_em_regression_case_manifest_summary_t summary;
    hala_em_standard_case_manifest_summary_t rebuilt_summary;
    hala_em_regression_case_manifest_summary_t rebuilt_regression_summary;
    hala_em_regression_case_handoff_t handoff;
    char manifest[HALA_EM_MANIFEST_CAP];
    char* drift;
    char* embedded_manifest;

    ASSERT_NOT_NULL(bridge);
    ASSERT_NOT_NULL(rebuilt_from_manifest);
    ASSERT_NOT_NULL(rebuilt_from_package);
    ASSERT_NOT_NULL(rebuilt_from_handoff);
    ASSERT_NOT_NULL(invalid);

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);

    embedded_manifest = (char*)bridge->regression_package->manifest_utf8->data;
    drift = strstr(
        embedded_manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "gate_completeness_min=");
    ASSERT_NOT_NULL(drift);
    memcpy(
        drift + strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "gate_completeness_min="),
        "0.910000",
        strlen("0.910000"));
    drift = strstr(
        embedded_manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "report_warning_count=");
    ASSERT_NOT_NULL(drift);
    drift += strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "report_warning_count=");
    *drift = '4';
    drift = strstr(
        embedded_manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "report_summary=tag=harmonic_bridge");
    ASSERT_NOT_NULL(drift);
    drift += strlen(HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX "report_summary=");
    memcpy(
        drift,
        "tag=harmonic_replay",
        strlen("tag=harmonic_replay"));

    ASSERT_EQ(
        hala_em_regression_package_case_manifest_format(
            bridge->regression_package,
            manifest,
            sizeof(manifest)),
        HALA_OK);
    memset(&summary, 0, sizeof(summary));
    ASSERT_EQ(hala_em_regression_case_manifest_parse(manifest, &summary), HALA_OK);
    ASSERT_EQ(summary.gate.completeness_min, 0.91);
    ASSERT_EQ(summary.report_warning_count, 4);
    ASSERT_NOT_NULL(strstr(summary.report_summary, "tag=harmonic_replay"));
    memset(&handoff, 0, sizeof(handoff));
    ASSERT_EQ(hala_em_regression_case_manifest_handoff_parse(manifest, &handoff), HALA_OK);
    ASSERT_EQ(handoff.runtime_present, 1);
    ASSERT_EQ(
        hala_em_standard_case_build_from_handoff(
            rebuilt_from_handoff,
            &handoff),
        HALA_OK);

    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_manifest(
            rebuilt_from_manifest,
            manifest),
        HALA_OK);
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_package(
            rebuilt_from_package,
            bridge->regression_package),
        HALA_OK);

    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(
        hala_em_standard_case_manifest_read(
            rebuilt_from_manifest,
            &rebuilt_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_summary.report_summary, summary.report_summary), 0);
    memset(&rebuilt_summary, 0, sizeof(rebuilt_summary));
    ASSERT_EQ(
        hala_em_standard_case_manifest_read(
            rebuilt_from_handoff,
            &rebuilt_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_summary.report_summary, summary.report_summary), 0);

    memset(&rebuilt_regression_summary, 0, sizeof(rebuilt_regression_summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            rebuilt_from_package->regression_package,
            &rebuilt_regression_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_regression_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_regression_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_regression_summary.report_summary, summary.report_summary), 0);
    memset(&rebuilt_regression_summary, 0, sizeof(rebuilt_regression_summary));
    ASSERT_EQ(
        hala_em_regression_package_case_manifest_read(
            rebuilt_from_handoff->regression_package,
            &rebuilt_regression_summary),
        HALA_OK);
    ASSERT_EQ(rebuilt_regression_summary.gate.completeness_min, summary.gate.completeness_min);
    ASSERT_EQ(rebuilt_regression_summary.report_warning_count, summary.report_warning_count);
    ASSERT_EQ(strcmp(rebuilt_regression_summary.report_summary, summary.report_summary), 0);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_package), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_validate(rebuilt_from_handoff), HALA_OK);

    drift = strstr(
        embedded_manifest,
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "result_package=em.wire_bias.result_pkg:");
    ASSERT_NOT_NULL(drift);
    drift += strlen(
        HALA_EM_REGRESSION_CASE_MANIFEST_PREFIX
        "result_package=em.wire_bias.");
    *drift = 'x';
    ASSERT_EQ(
        hala_em_standard_case_build_from_regression_package(
            invalid,
            bridge->regression_package),
        HALA_EM_STATUS_PACKAGE_FAIL);

    hala_em_standard_case_destroy(invalid);
    hala_em_standard_case_destroy(rebuilt_from_handoff);
    hala_em_standard_case_destroy(rebuilt_from_package);
    hala_em_standard_case_destroy(rebuilt_from_manifest);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_standard_case_rejects_oversized_dimensions) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_EQ(
        hala_em_standard_case_parallel_plate(teaching, 46341, 46341, 0.02, 0.06, 5.0),
        HALA_ERR_INVALID_ARG);
    ASSERT_EQ(
        hala_em_standard_case_wire_bias(bridge, 46341, 46341, 0.01, 0.05, 2.0),
        HALA_ERR_INVALID_ARG);

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_manual_build_and_acceptance_path_validate) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_interpretation_report_t* manual_report = hala_em_interpretation_report_create();
    hala_em_asset_package_t* manual_package = hala_em_asset_package_create();
    hala_em_acceptance_result_t acceptance;
    hala_em_perf_metrics_t perf;
    char manifest[HALA_EM_MANIFEST_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(manual_report);
    ASSERT_NOT_NULL(manual_package);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    memcpy(manual_report->object_id,
           "em.parallel_plate.manual_report",
           sizeof("em.parallel_plate.manual_report"));

    perf = teaching->report->perf;
    ASSERT_EQ(
        hala_em_acceptance_evaluate(
            teaching,
            teaching->field_object,
            teaching->boundary_table,
            teaching->potential_record,
            teaching->report,
            &perf,
            &acceptance),
        HALA_OK);
    ASSERT_TRUE(acceptance.fully_passed);
    ASSERT_EQ(acceptance.status, HALA_OK);

    ASSERT_EQ(
        hala_em_interpretation_report_build(
            manual_report,
            teaching->field_object,
            teaching->boundary_table,
            teaching->potential_record,
            &teaching->contract,
            &teaching->integration,
            &acceptance,
            &perf,
            "manual_acceptance"),
        HALA_OK);
    ASSERT_EQ(
        hala_em_asset_package_build(
            manual_package,
            HALA_EM_PACKAGE_RESULT_OBJECT,
            "em.parallel_plate.manual_pkg",
            &teaching->contract,
            &teaching->integration,
            teaching->field_object,
            teaching->boundary_table,
            teaching->potential_record,
            manual_report),
        HALA_OK);
    ASSERT_EQ(
        hala_em_asset_package_manifest_format(manual_package, manifest, sizeof(manifest)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(manifest, "package_id=em.parallel_plate.manual_pkg"));
    ASSERT_NOT_NULL(strstr(manifest, "asset_pack_id=em.result_object_pack"));

    perf.total_us = -1;
    ASSERT_EQ(
        hala_em_acceptance_evaluate(
            teaching,
            teaching->field_object,
            teaching->boundary_table,
            teaching->potential_record,
            teaching->report,
            &perf,
            &acceptance),
        HALA_EM_STATUS_INVALID_OBJECT);

    perf = teaching->report->perf;
    manual_report->phase = HALA_EM_PHASE_MAGNETOSTATIC;
    ASSERT_EQ(
        hala_em_acceptance_evaluate(
            teaching,
            teaching->field_object,
            teaching->boundary_table,
            teaching->potential_record,
            manual_report,
            &perf,
            &acceptance),
        HALA_EM_STATUS_INVALID_OBJECT);

    hala_em_asset_package_destroy(manual_package);
    hala_em_interpretation_report_destroy(manual_report);
    hala_em_standard_case_destroy(teaching);
    PASS();
}

TEST(em_standard_cases_bind_to_frozen_acceptance_catalog) {
    hala_em_standard_case_t* teaching = hala_em_standard_case_create();
    hala_em_standard_case_t* bridge = hala_em_standard_case_create();
    char saved_case_id[HALA_EM_ID_CAP];

    ASSERT_NOT_NULL(teaching);
    ASSERT_NOT_NULL(bridge);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_validate(teaching), HALA_OK);

    memcpy(saved_case_id, teaching->case_id, sizeof(saved_case_id));
    memset(teaching->case_id, 0, sizeof(teaching->case_id));
    memcpy(teaching->case_id, "em.unregistered.reference", sizeof("em.unregistered.reference"));
    ASSERT_EQ(hala_em_standard_case_validate(teaching), HALA_EM_STATUS_DELIVERABLE_GAP);
    memcpy(teaching->case_id, saved_case_id, sizeof(saved_case_id));

    ASSERT_EQ(hala_em_standard_case_wire_bias(bridge, 8, 12, 0.01, 0.05, 2.0), HALA_OK);
    ASSERT_EQ(hala_em_standard_case_validate(bridge), HALA_OK);

    memcpy(saved_case_id, bridge->case_id, sizeof(saved_case_id));
    memset(bridge->case_id, 0, sizeof(bridge->case_id));
    memcpy(bridge->case_id, "em.parallel_plate.reference", sizeof("em.parallel_plate.reference"));
    ASSERT_EQ(hala_em_standard_case_validate(bridge), HALA_EM_STATUS_DELIVERABLE_GAP);
    memcpy(bridge->case_id, saved_case_id, sizeof(saved_case_id));

    hala_em_standard_case_destroy(teaching);
    hala_em_standard_case_destroy(bridge);
    PASS();
}

TEST(em_foundation_self_test_passes) {
    ASSERT_EQ(hala_em_freeze_run_self_test(), 0);
    PASS();
}

TEST(em_standard_case_flows_through_shared_memory_stats) {
    hala_em_standard_case_t* teaching = NULL;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    teaching = hala_em_standard_case_create();
    ASSERT_NOT_NULL(teaching);
    ASSERT_EQ(hala_em_standard_case_parallel_plate(teaching, 9, 7, 0.02, 0.06, 5.0), HALA_OK);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_em_standard_case_destroy(teaching);
    teaching = NULL;

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    PASS();
}

TEST(em_legacy_assert_self_check_passes) {
    ASSERT_EQ(hala_em_freeze_legacy_self_check(), 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_em_freeze");
    RUN_TEST(em_foundation_contracts_are_complete);
    RUN_TEST(em_foundation_docs_and_integration_routes_are_frozen);
    RUN_TEST(em_standard_case_catalog_formats_frozen_samples_templates_and_routes);
    RUN_TEST(em_formal_object_ledger_formats_frozen_object_semantics);
    RUN_TEST(em_formal_object_ledger_parses_into_frozen_summary);
    RUN_TEST(em_formal_object_ledger_read_round_trips_frozen_summary);
    RUN_TEST(em_formal_object_ledger_parse_rejects_drifted_payload);
    RUN_TEST(em_formal_object_manifests_resolve_frozen_bindings);
    RUN_TEST(em_foundation_packet_parses_into_frozen_summary);
    RUN_TEST(em_foundation_packet_read_round_trips_frozen_summary);
    RUN_TEST(em_foundation_readiness_parses_into_frozen_summary);
    RUN_TEST(em_foundation_readiness_read_round_trips_and_rejects_drift);
    RUN_TEST(em_capability_freeze_matrix_formats_frozen_commitment_lanes);
    RUN_TEST(em_capability_freeze_matrix_parses_into_frozen_summary);
    RUN_TEST(em_capability_freeze_matrix_read_round_trips_frozen_summary);
    RUN_TEST(em_capability_freeze_matrix_parse_rejects_header_and_lane_drift);
    RUN_TEST(em_capability_commitment_read_classifies_public_and_internal_lanes);
    RUN_TEST(em_foundation_default_helpers_are_stable);
    RUN_TEST(em_capability_contract_freeze_and_promotion_follow_frozen_rules);
    RUN_TEST(em_standard_case_catalog_parses_into_frozen_summary);
    RUN_TEST(em_standard_case_catalog_read_round_trips_frozen_summary);
    RUN_TEST(em_standard_case_catalog_rejects_public_sample_bridge_drift);
    RUN_TEST(em_standard_case_catalog_finds_frozen_case_summaries_by_case_id);
    RUN_TEST(em_standard_case_catalog_case_resolves_frozen_bindings);
    RUN_TEST(em_standard_case_catalog_case_builds_typed_handoff_bundle);
    RUN_TEST(em_standard_case_manifest_formats_single_frozen_case_bundle);
    RUN_TEST(em_standard_case_manifest_parses_into_frozen_summary);
    RUN_TEST(em_standard_case_manifest_read_round_trips_frozen_summary);
    RUN_TEST(em_standard_case_manifest_resolves_frozen_bindings);
    RUN_TEST(em_standard_case_manifest_rejects_inactive_bridge_payload);
    RUN_TEST(em_standard_case_manifest_rejects_template_and_runtime_drift);
    RUN_TEST(em_standard_case_manifest_rejects_sample_spec_drift);
    RUN_TEST(em_standard_case_manifest_builds_typed_handoff_bundle);
    RUN_TEST(em_standard_case_manifest_handoff_rejects_route_drift);
    RUN_TEST(em_regression_package_case_manifest_read_round_trips_frozen_summary);
    RUN_TEST(em_regression_package_case_manifest_resolves_frozen_bindings);
    RUN_TEST(em_asset_package_manifest_parses_frozen_packages);
    RUN_TEST(em_asset_package_manifest_resolves_frozen_bindings);
    RUN_TEST(em_asset_package_manifest_rejects_contract_and_payload_drift);
    RUN_TEST(em_regression_package_manifest_embeds_namespaced_case_manifest);
    RUN_TEST(em_regression_package_manifest_parses_into_frozen_summary);
    RUN_TEST(em_regression_package_manifest_builds_typed_handoff_bundle);
    RUN_TEST(em_regression_case_manifest_handoff_rejects_route_drift);
    RUN_TEST(em_regression_package_manifest_rejects_inactive_bridge_payload);
    RUN_TEST(em_regression_package_manifest_rejects_template_and_runtime_drift);
    RUN_TEST(em_standard_cases_validate);
    RUN_TEST(em_standard_case_catalog_entrypoint_builds_frozen_cases);
    RUN_TEST(em_standard_case_scenario_entrypoint_builds_frozen_cases);
    RUN_TEST(em_standard_case_manifest_entrypoints_build_frozen_cases);
    RUN_TEST(em_standard_case_regression_entrypoints_build_frozen_cases);
    RUN_TEST(em_standard_case_rejects_oversized_dimensions);
    RUN_TEST(em_manual_build_and_acceptance_path_validate);
    RUN_TEST(em_standard_cases_bind_to_frozen_acceptance_catalog);
    RUN_TEST(em_foundation_self_test_passes);
    RUN_TEST(em_standard_case_flows_through_shared_memory_stats);
    RUN_TEST(em_legacy_assert_self_check_passes);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
