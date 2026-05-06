#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_gis.h"

#include "../../include/hala_memory.h"
#include "../../include/hala_mempool.h"
#include "../../tests/hala_test.h"

#include <string.h>

TEST(foundation_packet_counts_align) {
    const hala_gis_crs_foundation_packet_t packet = hala_gis_crs_foundation_packet();

    ASSERT_EQ(packet.stage, HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(packet.formal_object_count, 4);
    ASSERT_EQ(packet.workflow_count, 3);
    ASSERT_EQ(packet.registry_entry_count, hala_gis_crs_registry_count());
    ASSERT_EQ(packet.public_sample_count, hala_gis_crs_public_sample_count());
    ASSERT_EQ(hala_gis_crs_archive_record_count(),
              packet.registry_entry_count +
                  packet.survey_area_template_count +
                  packet.remote_task_sheet_count +
              packet.dem_layer_cache_count);
    PASS();
}

TEST(foundation_packet_exposes_all_frozen_counts) {
    const hala_gis_crs_foundation_packet_t packet = hala_gis_crs_foundation_packet();

    ASSERT_EQ(packet.shared_reuse_point_count, hala_gis_crs_shared_reuse_point_count());
    ASSERT_EQ(packet.stage_delivery_count, hala_gis_crs_stage_delivery_count());
    ASSERT_EQ(packet.promotion_plan_count, hala_gis_crs_promotion_plan_count());
    ASSERT_EQ(packet.reference_relation_count, hala_gis_crs_reference_relation_count());
    ASSERT_EQ(packet.frozen_metric_count, hala_gis_crs_frozen_metric_count());
    PASS();
}

TEST(registry_lookup_and_compare_work) {
    const hala_gis_crs_registry_entry_t* cgcs2000 = hala_gis_crs_registry_lookup("EPSG:4490");
    hala_gis_crs_registry_diff_t diff;
    hala_gis_crs_registry_diff_t cross_group_diff;
    char buf[512];

    ASSERT_NOT_NULL(cgcs2000);
    ASSERT_EQ(cgcs2000->srid, 4490);
    ASSERT_EQ(hala_gis_crs_registry_compare("EPSG:4490",
                                            "HALA:CGCS2000_GK_CM114E",
                                            &diff),
              HALA_OK);
    ASSERT_TRUE(diff.same_datum);
    ASSERT_TRUE(diff.same_temporal_frame);
    ASSERT_FALSE(diff.same_unit);
    ASSERT_TRUE(diff.compatibility_score > 40.0);
    ASSERT_EQ(strcmp(diff.compare_basis, "china_surveying"), 0);
    ASSERT_EQ(hala_gis_crs_registry_diff_format(&diff, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "compatibility_score="));
    ASSERT_NOT_NULL(strstr(buf, "compare_basis=china_surveying"));
    ASSERT_EQ(hala_gis_crs_registry_compare("EPSG:4490", "EPSG:4326", &cross_group_diff), HALA_OK);
    ASSERT_EQ(strcmp(cross_group_diff.compare_basis, "cross_group_baseline"), 0);
    PASS();
}

TEST(all_frozen_assets_validate) {
    int32_t i;

    for (i = 0; i < hala_gis_crs_registry_count(); ++i) {
        ASSERT_EQ(hala_gis_crs_registry_entry_validate(hala_gis_crs_registry_get(i)), HALA_OK);
    }
    for (i = 0; i < hala_gis_crs_survey_area_template_count(); ++i) {
        ASSERT_EQ(hala_gis_crs_survey_area_template_validate(
                      hala_gis_crs_survey_area_template_get(i)),
                  HALA_OK);
    }
    for (i = 0; i < hala_gis_crs_dem_layer_cache_count(); ++i) {
        ASSERT_EQ(hala_gis_crs_dem_layer_cache_validate(
                      hala_gis_crs_dem_layer_cache_get(i)),
                  HALA_OK);
    }
    for (i = 0; i < hala_gis_crs_remote_task_sheet_count(); ++i) {
        ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(
                      hala_gis_crs_remote_task_sheet_get(i)),
                  HALA_OK);
    }
    ASSERT_EQ(hala_gis_crs_foundation_validate(), HALA_OK);
    PASS();
}

TEST(task_sheet_has_metadata_diagnostics_and_versions) {
    const hala_gis_crs_remote_task_sheet_t* task_sheet =
        hala_gis_crs_remote_task_sheet_lookup("rs_orthorectify_national_survey_block");
    char buf[2048];

    ASSERT_NOT_NULL(task_sheet);
    ASSERT_TRUE(task_sheet->metadata_field_count > 0);
    ASSERT_TRUE(task_sheet->diagnostic_count > 0);
    ASSERT_TRUE(task_sheet->version_trace_count > 0);
    ASSERT_EQ(hala_gis_crs_remote_task_sheet_format(task_sheet, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "scene_id=GF7-20260315-114E-001"));
    ASSERT_NOT_NULL(strstr(buf, "source_temporal_frame_id=WGS84_ensemble_dynamic"));
    ASSERT_NOT_NULL(strstr(buf, "target_reference_epoch=2000.0"));
    ASSERT_NOT_NULL(strstr(buf, "CRS_CHAIN_TRACE"));
    PASS();
}

TEST(task_sheet_trace_links_are_frozen_for_cross_module_replay) {
    const hala_gis_crs_remote_task_sheet_t* task_sheet =
        hala_gis_crs_remote_task_sheet_lookup("rs_urban_road_network_update");
    char buf[2048];

    ASSERT_NOT_NULL(task_sheet);
    ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(task_sheet), HALA_OK);
    ASSERT_EQ(hala_gis_crs_remote_task_sheet_format(task_sheet, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "scenario=Remote sensing preprocessing and thematic interpretation"));
    ASSERT_NOT_NULL(strstr(buf, "CRS_CHAIN_TRACE"));
    ASSERT_NOT_NULL(strstr(buf, "remote_sensing_assets/task_sheets/rs_urban_road_network_update"));
    PASS();
}

TEST(snapshot_pool_clones_assets) {
    hala_gis_crs_asset_snapshot_t* snapshot;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_asset_snapshot_subsystem_init(), HALA_OK);
    snapshot = hala_gis_crs_asset_snapshot_clone(HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE,
                                                 "dem_cache_remote_sensing");
    ASSERT_NOT_NULL(snapshot);
    ASSERT_EQ(snapshot->payload.dem_layer_cache.level_count, 4);
    ASSERT_EQ(hala_gis_crs_asset_snapshot_format(snapshot, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "cache_id=dem_cache_remote_sensing"));
    hala_gis_crs_asset_snapshot_free(snapshot);
    hala_gis_crs_asset_snapshot_subsystem_shutdown();
    PASS();
}

TEST(snapshot_pool_updates_topic03_global_stats) {
    hala_gis_crs_asset_snapshot_t* registry_snapshot = NULL;
    hala_gis_crs_asset_snapshot_t* cache_snapshot = NULL;
    hala_frag_stats_t before;
    hala_frag_stats_t during;
    hala_frag_stats_t after;

    memset(&before, 0, sizeof(before));
    memset(&during, 0, sizeof(during));
    memset(&after, 0, sizeof(after));

    hala_gis_crs_asset_snapshot_subsystem_shutdown();
    hala_mem_reset_stats();
    hala_mempool_capture_global_stats(&before);

    registry_snapshot = hala_gis_crs_asset_snapshot_clone(HALA_GIS_CRS_OBJECT_CRS_REGISTRY, "EPSG:4490");
    cache_snapshot = hala_gis_crs_asset_snapshot_clone(HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE,
                                                       "dem_cache_remote_sensing");
    ASSERT_NOT_NULL(registry_snapshot);
    ASSERT_NOT_NULL(cache_snapshot);

    hala_mempool_capture_global_stats(&during);
    ASSERT_TRUE(during.obj_pool_count >= before.obj_pool_count + 1u);
    ASSERT_TRUE(during.obj_pool_active_objects >= before.obj_pool_active_objects + 2u);
    ASSERT_TRUE(during.obj_pool_total_objects >= during.obj_pool_active_objects);
    ASSERT_TRUE(during.global_alloc_count > before.global_alloc_count);
    ASSERT_TRUE(during.global_peak_bytes >= during.global_bytes_current);

    hala_gis_crs_asset_snapshot_free(registry_snapshot);
    hala_gis_crs_asset_snapshot_free(cache_snapshot);
    hala_gis_crs_asset_snapshot_subsystem_shutdown();

    hala_mempool_capture_global_stats(&after);
    ASSERT_EQ(after.obj_pool_count, before.obj_pool_count);
    ASSERT_EQ(after.obj_pool_active_objects, before.obj_pool_active_objects);
    ASSERT_EQ_I64(after.global_bytes_current, before.global_bytes_current);
    PASS();
}

TEST(template_boundary_and_archive_records_are_frozen) {
    const hala_gis_crs_survey_area_template_t* template_asset =
        hala_gis_crs_survey_area_template_lookup("urban_road_network_navigation");
    hala_gis_crs_archive_record_t record;
    char buf[2048];

    ASSERT_NOT_NULL(template_asset);
    ASSERT_NOT_NULL(template_asset->boundary_version_declaration);
    ASSERT_NOT_NULL(template_asset->boundary_encoding_declaration);
    ASSERT_EQ(hala_gis_crs_survey_area_template_format(template_asset, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "boundary_version=Shapefile=ESRI_Shape_3.x;FileGDB=10.x_boundary_probe"));
    ASSERT_NOT_NULL(strstr(buf, "boundary_encoding=Shapefile=UTF-8 sidecar required;FileGDB=UTF-8 normalized"));
    ASSERT_EQ(hala_gis_crs_archive_record_lookup(HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE,
                                                 template_asset->template_id,
                                                 &record),
              HALA_OK);
    ASSERT_EQ(record.object_type, HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE);
    ASSERT_EQ(record.commitment, HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(strcmp(record.compare_anchor, "EPSG:4490"), 0);
    ASSERT_EQ(hala_gis_crs_archive_record_format(&record, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "object_type=survey_area_template"));
    ASSERT_NOT_NULL(strstr(buf, "compare_anchor=EPSG:4490"));
    ASSERT_NOT_NULL(strstr(buf, "archive_scope=Urban road network and traffic navigation"));
    PASS();
}

TEST(template_temporal_contracts_are_frozen) {
    const hala_gis_crs_survey_area_template_t* template_asset =
        hala_gis_crs_survey_area_template_lookup("national_land_survey_topographic_mapping");
    char buf[2048];

    ASSERT_NOT_NULL(template_asset);
    ASSERT_EQ(strcmp(template_asset->default_temporal_frame_id, "CGCS2000_epoch_2000.0"), 0);
    ASSERT_EQ(strcmp(template_asset->temporal_reference_policy,
                     "source_observation_epoch_to_target_reference_epoch"),
              0);
    ASSERT_EQ(template_asset->default_reference_epoch, 2000.0);
    ASSERT_EQ(hala_gis_crs_survey_area_template_validate(template_asset), HALA_OK);
    ASSERT_EQ(hala_gis_crs_survey_area_template_format(template_asset, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "temporal_frame=CGCS2000_epoch_2000.0"));
    ASSERT_NOT_NULL(strstr(buf, "temporal_reference_policy=source_observation_epoch_to_target_reference_epoch"));
    PASS();
}

TEST(temporal_reference_contract_table_supports_lookup_owner_workflow_and_format) {
    const hala_gis_crs_temporal_reference_contract_t* task_contract =
        hala_gis_crs_temporal_reference_contract_lookup(
            "remote_sensing_task_sheet::rs_urban_road_network_update");
    const hala_gis_crs_temporal_reference_contract_t* owner_contract =
        hala_gis_crs_temporal_reference_contract_lookup_for_owner(
            "survey_area_template",
            "urban_road_network_navigation");
    const hala_gis_crs_temporal_reference_contract_t* workflow_contract;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_temporal_reference_contract_count(),
              hala_gis_crs_survey_area_template_count() +
                  hala_gis_crs_remote_task_sheet_count());
    ASSERT_NOT_NULL(task_contract);
    ASSERT_EQ(strcmp(task_contract->target_crs_id, "EPSG:4490"), 0);
    ASSERT_EQ(strcmp(task_contract->target_temporal_frame_id, "CGCS2000_epoch_2000.0"), 0);
    ASSERT_TRUE(task_contract->has_source_reference_epoch);
    ASSERT_NEAR(task_contract->source_reference_epoch, 2026.205, 1.0e-12);
    ASSERT_EQ(hala_gis_crs_temporal_reference_contract_count_for_workflow(
                  "remote_sensing_preprocessing_and_thematic_interpretation"),
              3);
    workflow_contract =
        hala_gis_crs_temporal_reference_contract_get_for_workflow(
            "remote_sensing_preprocessing_and_thematic_interpretation",
            2);
    ASSERT_NOT_NULL(workflow_contract);
    ASSERT_EQ(strcmp(workflow_contract->owner_id, "rs_urban_road_network_update"), 0);
    ASSERT_NOT_NULL(owner_contract);
    ASSERT_EQ(owner_contract->source_crs_id[0], '\0');
    ASSERT_EQ(owner_contract->source_temporal_frame_id[0], '\0');
    ASSERT_FALSE(owner_contract->has_source_reference_epoch);
    ASSERT_EQ(strcmp(owner_contract->linked_dem_cache_id, "dem_cache_urban_navigation"), 0);
    ASSERT_EQ(hala_gis_crs_temporal_reference_contract_format(task_contract, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "contract_kind=remote_task_sheet_temporal_trace"));
    ASSERT_NOT_NULL(strstr(buf, "source_reference_epoch=2026.205"));
    ASSERT_NOT_NULL(strstr(buf, "alignment_status=aligned_with_registry_and_template"));
    PASS();
}

TEST(workspace_assets_support_view_and_workflow_reuse) {
    hala_gis_crs_workspace_asset_t asset;
    int32_t count = 0;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_workspace_asset_count(),
              hala_gis_crs_archive_record_count());
    ASSERT_EQ(hala_gis_crs_workspace_asset_lookup(HALA_GIS_CRS_OBJECT_CRS_REGISTRY,
                                                  "EPSG:4490",
                                                  &asset),
              HALA_OK);
    ASSERT_EQ(asset.object_type, HALA_GIS_CRS_OBJECT_CRS_REGISTRY);
    ASSERT_EQ(asset.commitment, HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(hala_gis_crs_workspace_asset_format(&asset, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "compare_anchor=china_surveying"));
    ASSERT_NOT_NULL(strstr(buf, "trace_anchor=geodetic_identity;ellipsoid_forward_inverse"));
    ASSERT_EQ(hala_gis_crs_workflow_asset_count(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  &count),
              HALA_OK);
    ASSERT_TRUE(count >= 7);
    ASSERT_EQ(hala_gis_crs_workflow_asset_get(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  count - 1,
                  &asset),
              HALA_OK);
    ASSERT_EQ(asset.object_type, HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE);
    ASSERT_EQ(strcmp(asset.object_id, "dem_cache_remote_sensing"), 0);
    PASS();
}

TEST(workflow_asset_bundles_track_public_mainline_reuse_contract) {
    hala_gis_crs_workflow_asset_bundle_t bundle;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_workflow_asset_bundle_count(),
              hala_gis_crs_workflow_count());
    ASSERT_EQ(hala_gis_crs_workflow_asset_bundle_lookup(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  &bundle),
              HALA_OK);
    ASSERT_EQ(strcmp(bundle.workflow_id,
                     "remote_sensing_preprocessing_and_thematic_interpretation"),
              0);
    ASSERT_EQ(strcmp(bundle.display_name,
                     "Remote Sensing Preprocessing And Thematic Interpretation"),
              0);
    ASSERT_NOT_NULL(strstr(bundle.required_objects, "remote_sensing_task_sheet"));
    ASSERT_NOT_NULL(strstr(bundle.output_objects, "dem_layer_cache"));
    ASSERT_NOT_NULL(strstr(bundle.asset_ids, "dem_cache_remote_sensing"));
    ASSERT_NOT_NULL(strstr(bundle.compare_ready_asset_ids, "rs_urban_road_network_update"));
    ASSERT_NOT_NULL(strstr(bundle.integration_targets, "task_scheduler"));
    ASSERT_EQ(bundle.missing_required_objects[0], '\0');
    ASSERT_TRUE(bundle.public_mainline_ready);
    ASSERT_EQ(hala_gis_crs_workflow_asset_bundle_format(&bundle, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "workflow_id=remote_sensing_preprocessing_and_thematic_interpretation"));
    ASSERT_NOT_NULL(strstr(buf, "public_mainline_ready=1"));
    PASS();
}

TEST(workflow_freeze_records_expose_stage_frozen_asset_graph) {
    hala_gis_crs_workflow_freeze_record_t survey;
    hala_gis_crs_workflow_freeze_record_t validation;
    hala_gis_crs_workflow_freeze_record_t remote;
    char buf[4096];

    ASSERT_EQ(hala_gis_crs_workflow_freeze_record_count(), hala_gis_crs_workflow_count());
    ASSERT_EQ(hala_gis_crs_workflow_freeze_record_get(0, &survey), HALA_OK);
    ASSERT_EQ(strcmp(survey.workflow_id,
                     "coordinate_system_repository_and_survey_area_preparation"),
              0);
    ASSERT_TRUE(survey.freeze_ready);
    ASSERT_TRUE(survey.public_mainline_ready);
    ASSERT_NOT_NULL(strstr(survey.workspace_asset_keys, "crs_registry::EPSG:4490"));
    ASSERT_NOT_NULL(strstr(survey.workspace_asset_keys,
                           "dem_layer_cache::dem_cache_national_survey"));
    ASSERT_NOT_NULL(strstr(survey.internal_validation_chain_ids,
                           "ellipsoid_geodesic_cgcs2000_mainline"));
    ASSERT_NOT_NULL(strstr(survey.reference_relation_ids,
                           "relation_qgis_template_assets"));
    ASSERT_NOT_NULL(strstr(survey.public_sample_ids, "national_survey_control_pack"));

    ASSERT_EQ(hala_gis_crs_workflow_freeze_record_lookup(
                  "vector_raster_import_and_quality_validation",
                  &validation),
              HALA_OK);
    ASSERT_TRUE(validation.freeze_ready);
    ASSERT_NOT_NULL(strstr(validation.public_sample_ids, "vector_raster_overlay_pack"));
    ASSERT_NOT_NULL(strstr(validation.public_sample_ids, "filegdb_precision_boundary"));

    ASSERT_EQ(hala_gis_crs_workflow_freeze_record_lookup(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  &remote),
              HALA_OK);
    ASSERT_TRUE(remote.freeze_ready);
    ASSERT_TRUE(remote.temporal_reference_aligned);
    ASSERT_TRUE(remote.task_traceability_ready);
    ASSERT_NOT_NULL(strstr(remote.public_execution_chain_ids,
                           "projection_pipeline_national_survey_mainline"));
    ASSERT_NOT_NULL(strstr(remote.internal_validation_chain_ids,
                           "seven_parameter_urban_navigation_alignment"));
    ASSERT_NOT_NULL(strstr(remote.task_trace_report_ids,
                           "rs_urban_road_network_update"));
    ASSERT_NOT_NULL(strstr(remote.public_sample_ids, "national_survey_control_pack"));
    ASSERT_NOT_NULL(strstr(remote.public_sample_ids, "urban_navigation_change_pack"));
    ASSERT_NOT_NULL(strstr(remote.shared_reuse_ids, "reuse_runtime_error_model"));
    ASSERT_EQ(remote.blocking_reasons[0], '\0');

    ASSERT_EQ(hala_gis_crs_workflow_freeze_record_format(&remote, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(
        buf,
        "workflow_id=remote_sensing_preprocessing_and_thematic_interpretation\n"));
    ASSERT_NOT_NULL(strstr(
        buf,
        "format_route_ids=survey_area_template:remote_sensing_interpretation_block;"
        "remote_task_sheet:rs_orthorectify_national_survey_block;"
        "remote_task_sheet:rs_urban_road_network_update\n"));
    ASSERT_NOT_NULL(strstr(
        buf,
        "temporal_contract_ids=survey_area_template::remote_sensing_interpretation_block;"
        "remote_sensing_task_sheet::rs_orthorectify_national_survey_block;"
        "remote_sensing_task_sheet::rs_urban_road_network_update\n"));
    ASSERT_NOT_NULL(strstr(
        buf,
        "public_sample_ids=national_survey_control_pack;urban_navigation_change_pack\n"));
    ASSERT_NOT_NULL(strstr(buf, "freeze_ready=1\n"));
    PASS();
}

TEST(acceptance_gates_evaluate_quantitative_baselines) {
    const hala_gis_crs_metric_observation_t metrics[] = {
        { "max_horizontal_rmse", 0.018 },
        { "max_vertical_rmse", 0.032 },
        { "max_overlay_area_mismatch_ratio", 5.0e-7 },
        { "normalized_throughput_to_frozen_baseline", 1.06 },
        { "peak_memory_bytes_per_input_pixel", 84.0 },
        { "required_trace_fields_coverage", 1.0 },
        { "temporal_reference_contract_coverage", 1.0 }
    };
    hala_gis_crs_acceptance_report_t report;
    hala_gis_crs_gate_evaluation_t evaluation;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_acceptance_report_evaluate(metrics,
                                                      (int32_t)(sizeof(metrics) / sizeof(metrics[0])),
                                                      &report),
              HALA_OK);
    ASSERT_TRUE(report.all_passed);
    ASSERT_EQ(report.gate_count, hala_gis_crs_acceptance_gate_count());
    ASSERT_EQ(report.failed_gate_count, 0);
    ASSERT_EQ(hala_gis_crs_acceptance_report_gate_get(metrics,
                                                      (int32_t)(sizeof(metrics) / sizeof(metrics[0])),
                                                      0,
                                                      &evaluation),
              HALA_OK);
    ASSERT_TRUE(evaluation.passed);
    ASSERT_EQ(hala_gis_crs_gate_evaluation_format(&evaluation, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.acceptance.survey_horizontal"));
    ASSERT_EQ(hala_gis_crs_acceptance_report_format(&report, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "all_passed=1"));
    PASS();
}

TEST(failing_acceptance_gate_is_reported) {
    hala_gis_crs_gate_evaluation_t evaluation;

    ASSERT_EQ(hala_gis_crs_acceptance_gate_evaluate("large_imagery_peak_memory",
                                                    120.0,
                                                    &evaluation),
              HALA_OK);
    ASSERT_FALSE(evaluation.passed);
    ASSERT_EQ(strcmp(evaluation.diagnostic_tag, "crs.acceptance.imagery_peak_memory"), 0);
    PASS();
}

TEST(freeze_summary_tracks_foundation_readiness) {
    hala_gis_crs_freeze_summary_t summary;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_freeze_summary_build(&summary), HALA_OK);
    ASSERT_EQ(summary.public_capability_count, 6);
    ASSERT_EQ(summary.internal_capability_count, 4);
    ASSERT_EQ(summary.compare_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(summary.archive_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(summary.traceable_task_sheet_count, hala_gis_crs_remote_task_sheet_count());
    ASSERT_EQ(summary.formal_object_count, 4);
    ASSERT_EQ(summary.workflow_count, 3);
    ASSERT_EQ(summary.stage_delivery_count, hala_gis_crs_stage_delivery_count());
    ASSERT_EQ(summary.public_sample_count, hala_gis_crs_public_sample_count());
    ASSERT_EQ(summary.bridge_plan_count, hala_gis_crs_bridge_plan_count());
    ASSERT_EQ(summary.promotion_plan_count, hala_gis_crs_promotion_plan_count());
    ASSERT_TRUE(summary.all_acceptance_passed);
    ASSERT_TRUE(summary.all_core_formats_covered);
    ASSERT_EQ(hala_gis_crs_freeze_summary_format(&summary, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "traceable_task_sheet_count=2"));
    ASSERT_NOT_NULL(strstr(buf, "all_core_formats_covered=1"));
    PASS();
}

TEST(workspace_coverage_tracks_full_workspace_contract) {
    hala_gis_crs_workspace_coverage_t coverage;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_workspace_coverage_build(&coverage), HALA_OK);
    ASSERT_EQ(strcmp(coverage.entry_id, "workspace_entry.geometry.coordinate_reference_system"), 0);
    ASSERT_EQ(coverage.workspace_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(coverage.compare_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(coverage.archive_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(coverage.trace_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_TRUE(coverage.all_workspace_assets_compare_ready);
    ASSERT_TRUE(coverage.all_workspace_assets_archive_ready);
    ASSERT_TRUE(coverage.all_task_sheets_trace_ready);
    ASSERT_EQ(hala_gis_crs_workspace_coverage_format(&coverage, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "all_task_sheets_trace_ready=1"));
    PASS();
}

TEST(workspace_entry_freezes_workspace_view_contract) {
    hala_gis_crs_workspace_entry_t entry;
    char buf[4096];

    ASSERT_EQ(hala_gis_crs_workspace_entry_get(&entry), HALA_OK);
    ASSERT_EQ(strcmp(entry.entry_id, "workspace_entry.geometry.coordinate_reference_system"), 0);
    ASSERT_EQ(strcmp(entry.display_name, "Coordinate Reference System Foundation Workspace"), 0);
    ASSERT_NOT_NULL(strstr(entry.focus_workflows,
                           "coordinate_system_repository_and_survey_area_preparation"));
    ASSERT_NOT_NULL(strstr(entry.view_modes, "view;reuse;compare;archive"));
    ASSERT_NOT_NULL(strstr(entry.compare_ready_assets,
                           "remote_sensing_task_sheet::rs_urban_road_network_update"));
    ASSERT_NOT_NULL(strstr(entry.archive_ready_assets,
                           "dem_layer_cache::dem_cache_remote_sensing"));
    ASSERT_NOT_NULL(strstr(entry.formal_asset_manifest,
                           "registry_catalog=src/hala/geometry/assets/crs_registry_catalog.json"));
    ASSERT_NOT_NULL(strstr(entry.formal_asset_manifest_keys, "temporal_reference_contracts"));
    ASSERT_EQ(entry.workspace_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_TRUE(entry.all_workspace_assets_compare_ready);
    ASSERT_TRUE(entry.all_workspace_assets_archive_ready);
    ASSERT_TRUE(entry.all_task_sheets_trace_ready);
    ASSERT_EQ(hala_gis_crs_workspace_entry_lookup("workspace_entry.geometry.coordinate_reference_system",
                                                  &entry),
              HALA_OK);
    ASSERT_EQ(hala_gis_crs_workspace_entry_format(&entry, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "view_modes=view;reuse;compare;archive"));
    ASSERT_NOT_NULL(strstr(buf, "compare_ready_asset_count=12"));
    ASSERT_NOT_NULL(strstr(
        buf,
        "formal_asset_manifest_keys=foundation_packet;foundation_freeze_manifest;workspace_entry;"
        "registry_catalog;registry_compare_pairs;survey_area_templates;"
        "remote_sensing_task_sheets;dem_layer_caches;execution_chains;bridge_plans;"
        "promotion_plans;workspace_assets;temporal_reference_contracts"));
    PASS();
}

TEST(format_routes_freeze_import_export_boundaries) {
    hala_gis_crs_format_route_t route;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_format_route_count(),
              hala_gis_crs_survey_area_template_count() + hala_gis_crs_remote_task_sheet_count());
    ASSERT_EQ(hala_gis_crs_format_route_lookup("survey_area_template:urban_road_network_navigation",
                                               &route),
              HALA_OK);
    ASSERT_EQ(strcmp(route.route_kind, "survey_area_template"), 0);
    ASSERT_EQ(strcmp(route.compare_anchor, "EPSG:4490"), 0);
    ASSERT_EQ(hala_gis_crs_format_route_format(&route, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "boundary_version=Shapefile=ESRI_Shape_3.x;FileGDB=10.x_boundary_probe"));
    ASSERT_NOT_NULL(strstr(buf, "input_formats=GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB"));

    ASSERT_EQ(hala_gis_crs_format_route_lookup("remote_task_sheet:rs_urban_road_network_update",
                                               &route),
              HALA_OK);
    ASSERT_EQ(strcmp(route.route_kind, "remote_task_sheet"), 0);
    ASSERT_EQ(strcmp(route.baseline_reference, "acceptance_samples/urban_navigation_change_pack"), 0);
    ASSERT_EQ(hala_gis_crs_format_route_format(&route, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "output_formats=GeoPackage_change_set;COG;routing_report"));
    PASS();
}

TEST(format_routes_support_workflow_scoped_queries) {
    hala_gis_crs_workflow_freeze_record_t validation;
    hala_gis_crs_format_route_t route;
    int32_t count = 0;

    ASSERT_EQ(hala_gis_crs_workflow_freeze_record_lookup(
                  "vector_raster_import_and_quality_validation",
                  &validation),
              HALA_OK);
    ASSERT_EQ(hala_gis_crs_format_route_count_for_workflow(
                  "vector_raster_import_and_quality_validation",
                  &count),
              HALA_OK);
    ASSERT_EQ(count, 3);
    ASSERT_EQ(hala_gis_crs_format_route_get_for_workflow(
                  "vector_raster_import_and_quality_validation",
                  0,
                  &route),
              HALA_OK);
    ASSERT_EQ(strcmp(route.route_id,
                     "survey_area_template:national_land_survey_topographic_mapping"),
              0);
    ASSERT_EQ(hala_gis_crs_format_route_get_for_workflow(
                  "vector_raster_import_and_quality_validation",
                  2,
                  &route),
              HALA_OK);
    ASSERT_EQ(strcmp(route.route_id, "survey_area_template:remote_sensing_interpretation_block"), 0);
    ASSERT_NOT_NULL(strstr(validation.format_route_ids, route.route_id));
    ASSERT_EQ(hala_gis_crs_format_route_get_for_workflow(
                  "vector_raster_import_and_quality_validation",
                  count,
                  &route),
              HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(task_trace_reports_expose_cross_module_details) {
    hala_gis_crs_task_trace_report_t report;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_task_trace_report_count(), hala_gis_crs_remote_task_sheet_count());
    ASSERT_EQ(hala_gis_crs_task_trace_report_lookup("rs_urban_road_network_update", &report), HALA_OK);
    ASSERT_EQ(strcmp(report.target_template_id, "urban_road_network_navigation"), 0);
    ASSERT_EQ(strcmp(report.latest_version_tag, "hala.gis.crs.foundation.v1.3"), 0);
    ASSERT_EQ(strcmp(report.latest_evidence_asset,
                     "remote_sensing_assets/task_sheets/rs_urban_road_network_update"),
              0);
    ASSERT_TRUE(report.traceable);
    ASSERT_TRUE(report.temporal_reference_aligned);
    ASSERT_EQ(strcmp(report.source_temporal_frame_id, "WGS84_ensemble_dynamic"), 0);
    ASSERT_EQ(strcmp(report.target_temporal_frame_id, "CGCS2000_epoch_2000.0"), 0);
    ASSERT_NOT_NULL(strstr(report.diagnostic_tags, "crs.chain.trace"));
    ASSERT_NOT_NULL(strstr(report.version_tags, "hala.gis.crs.foundation.v1.1"));
    ASSERT_EQ(hala_gis_crs_task_trace_report_format(&report, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "target_template_id=urban_road_network_navigation"));
    ASSERT_NOT_NULL(strstr(buf, "temporal_reference_aligned=1"));
    ASSERT_NOT_NULL(strstr(buf, "traceable=1"));
    PASS();
}

TEST(task_trace_reports_support_workflow_scoped_queries) {
    hala_gis_crs_task_trace_report_t report;
    int32_t count = 0;

    ASSERT_EQ(hala_gis_crs_task_trace_report_count_for_workflow(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  &count),
              HALA_OK);
    ASSERT_EQ(count, 2);
    ASSERT_EQ(hala_gis_crs_task_trace_report_get_for_workflow(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  0,
                  &report),
              HALA_OK);
    ASSERT_EQ(strcmp(report.task_sheet_id, "rs_orthorectify_national_survey_block"), 0);
    ASSERT_EQ(hala_gis_crs_task_trace_report_get_for_workflow(
                  "remote_sensing_preprocessing_and_thematic_interpretation",
                  1,
                  &report),
              HALA_OK);
    ASSERT_EQ(strcmp(report.task_sheet_id, "rs_urban_road_network_update"), 0);
    ASSERT_EQ(hala_gis_crs_task_trace_report_count_for_workflow(
                  "vector_raster_import_and_quality_validation",
                  &count),
              HALA_OK);
    ASSERT_EQ(count, 0);
    ASSERT_EQ(hala_gis_crs_task_trace_report_get_for_workflow(
                  "vector_raster_import_and_quality_validation",
                  0,
                  &report),
              HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(freeze_readiness_report_exposes_detail_surface) {
    hala_gis_crs_freeze_readiness_report_t report;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_freeze_readiness_report_build(&report), HALA_OK);
    ASSERT_EQ(strcmp(report.status, "ready"), 0);
    ASSERT_EQ(report.compare_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(report.archive_ready_asset_count, hala_gis_crs_workspace_asset_count());
    ASSERT_EQ(report.traceable_task_sheet_count, hala_gis_crs_remote_task_sheet_count());
    ASSERT_EQ(report.workflow_bundle_count, hala_gis_crs_workflow_asset_bundle_count());
    ASSERT_TRUE(report.all_acceptance_passed);
    ASSERT_TRUE(report.all_core_formats_covered);
    ASSERT_TRUE(report.all_view_modes_covered);
    ASSERT_EQ(report.missing_core_formats[0], '\0');
    ASSERT_EQ(report.missing_required_objects[0], '\0');
    ASSERT_EQ(report.blocking_reasons[0], '\0');
    ASSERT_NOT_NULL(strstr(report.covered_core_formats, "GeoPackage"));
    ASSERT_EQ(hala_gis_crs_freeze_readiness_report_format(&report, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "status=ready"));
    ASSERT_NOT_NULL(strstr(buf, "workflow_bundle_count=3"));
    ASSERT_NOT_NULL(strstr(buf, "covered_core_formats=GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB"));
    PASS();
}

TEST(frozen_contract_tables_support_lookup_and_format) {
    const hala_gis_crs_capability_t* capability =
        hala_gis_crs_capability_lookup("projection_pipeline_evaluation");
    const hala_gis_crs_capability_t* temporal_capability =
        hala_gis_crs_capability_lookup("temporal_reference_contracts");
    const hala_gis_crs_formal_object_t* formal_object =
        hala_gis_crs_formal_object_lookup("remote_sensing_task_sheet");
    const hala_gis_crs_formal_object_t* survey_template_formal_object =
        hala_gis_crs_formal_object_lookup("survey_area_template");
    const hala_gis_crs_workflow_contract_t* workflow =
        hala_gis_crs_workflow_lookup("remote_sensing_preprocessing_and_thematic_interpretation");
    const hala_gis_crs_shared_reuse_point_t* reuse_point =
        hala_gis_crs_shared_reuse_point_lookup("reuse_runtime_error_model");
    const hala_gis_crs_stage_delivery_t* delivery =
        hala_gis_crs_stage_delivery_lookup("delivery_public_samples");
    const hala_gis_crs_stage_delivery_t* execution_delivery =
        hala_gis_crs_stage_delivery_lookup("delivery_execution_chains");
    const hala_gis_crs_stage_delivery_t* temporal_delivery =
        hala_gis_crs_stage_delivery_lookup("delivery_temporal_reference_contracts");
    const hala_gis_crs_promotion_plan_t* promotion =
        hala_gis_crs_promotion_plan_lookup("promote_seven_parameter_chain");
    const hala_gis_crs_promotion_plan_t* promotion_for_capability =
        hala_gis_crs_promotion_plan_lookup_for_capability("seven_parameter_chain");
    const hala_gis_crs_reference_relation_t* relation =
        hala_gis_crs_reference_relation_lookup("relation_arcgis_projection_pipeline");
    const hala_gis_crs_bridge_plan_t* bridge_plan =
        hala_gis_crs_bridge_plan_lookup("bridge_filegdb_boundary_probe");
    const hala_gis_crs_public_sample_t* public_sample =
        hala_gis_crs_public_sample_lookup("filegdb_precision_boundary");
    const hala_gis_crs_metric_observation_t* metric =
        hala_gis_crs_frozen_metric_lookup("required_trace_fields_coverage");
    const hala_gis_crs_metric_observation_t* temporal_metric =
        hala_gis_crs_frozen_metric_lookup("temporal_reference_contract_coverage");
    char buf[2048];

    ASSERT_NOT_NULL(capability);
    ASSERT_EQ(hala_gis_crs_capability_format(capability, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "capability_id=projection_pipeline_evaluation"));
    ASSERT_NOT_NULL(strstr(buf, "commitment=public_mainline"));
    ASSERT_NOT_NULL(temporal_capability);
    ASSERT_EQ(hala_gis_crs_capability_format(temporal_capability, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "capability_id=temporal_reference_contracts"));

    ASSERT_NOT_NULL(formal_object);
    ASSERT_EQ(hala_gis_crs_formal_object_format(formal_object, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "object_type=remote_sensing_task_sheet"));
    ASSERT_NOT_NULL(strstr(buf, "required_workflows=remote_sensing_preprocessing_and_thematic_interpretation"));
    ASSERT_NOT_NULL(survey_template_formal_object);
    ASSERT_EQ(hala_gis_crs_formal_object_format(survey_template_formal_object, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "object_type=survey_area_template"));
    ASSERT_NOT_NULL(strstr(
        buf,
        "required_workflows=coordinate_system_repository_and_survey_area_preparation;"
        "vector_raster_import_and_quality_validation;"
        "remote_sensing_preprocessing_and_thematic_interpretation"));

    ASSERT_NOT_NULL(workflow);
    ASSERT_EQ(hala_gis_crs_workflow_contract_format(workflow, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "workflow_id=remote_sensing_preprocessing_and_thematic_interpretation"));
    ASSERT_NOT_NULL(strstr(buf, "required_objects=crs_registry;survey_area_template;remote_sensing_task_sheet;dem_layer_cache"));

    ASSERT_NOT_NULL(reuse_point);
    ASSERT_EQ(hala_gis_crs_shared_reuse_point_format(reuse_point, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "shared_components=runtime.error_model;runtime.diagnostic_tags"));
    ASSERT_NOT_NULL(strstr(buf, "frozen_stage=foundation_frozen"));

    ASSERT_NOT_NULL(delivery);
    ASSERT_EQ(hala_gis_crs_stage_delivery_format(delivery, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "delivery_id=delivery_public_samples"));
    ASSERT_NOT_NULL(strstr(buf, "commitment=public_mainline"));
    ASSERT_NOT_NULL(execution_delivery);
    ASSERT_EQ(hala_gis_crs_stage_delivery_format(execution_delivery, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "delivery_id=delivery_execution_chains"));
    ASSERT_NOT_NULL(strstr(buf, "category=execution_chain"));
    ASSERT_NOT_NULL(strstr(buf, "asset_id=execution_chains"));
    ASSERT_NOT_NULL(temporal_delivery);
    ASSERT_EQ(hala_gis_crs_stage_delivery_format(temporal_delivery, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "delivery_id=delivery_temporal_reference_contracts"));

    ASSERT_NOT_NULL(promotion);
    ASSERT_EQ(promotion_for_capability, promotion);
    ASSERT_TRUE(hala_gis_crs_promotion_plan_lookup_for_capability("projection_pipeline_evaluation") == NULL);
    ASSERT_EQ(hala_gis_crs_promotion_plan_format(promotion, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "capability_id=seven_parameter_chain"));
    ASSERT_NOT_NULL(strstr(buf, "promotion_stage=first_usable"));

    ASSERT_NOT_NULL(relation);
    ASSERT_EQ(hala_gis_crs_reference_relation_format(relation, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "reference_profile=arcgis_pro_workflow_reference"));
    ASSERT_NOT_NULL(strstr(buf, "subject_id=projection_pipeline_evaluation"));

    ASSERT_NOT_NULL(bridge_plan);
    ASSERT_EQ(hala_gis_crs_bridge_plan_format(bridge_plan, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "bridge_id=bridge_filegdb_boundary_probe"));
    ASSERT_NOT_NULL(strstr(buf, "allowed_stage=foundation_frozen"));

    ASSERT_NOT_NULL(public_sample);
    ASSERT_EQ(strcmp(public_sample->asset_path, bridge_plan->validation_reference), 0);
    ASSERT_EQ(hala_gis_crs_public_sample_format(public_sample, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "sample_id=filegdb_precision_boundary"));
    ASSERT_NOT_NULL(strstr(buf, "commitment=public_mainline"));

    ASSERT_NOT_NULL(metric);
    ASSERT_EQ(metric->value, 1.0);
    ASSERT_NOT_NULL(temporal_metric);
    ASSERT_EQ(temporal_metric->value, 1.0);
    ASSERT_EQ(hala_gis_crs_frozen_metric_get(0)->value, 0.018);
    PASS();
}

TEST(execution_chain_catalog_freezes_algorithm_promotion_paths) {
    const hala_gis_crs_execution_chain_t* chain =
        hala_gis_crs_execution_chain_lookup("seven_parameter_urban_navigation_alignment");
    const hala_gis_crs_execution_chain_t* hardware_chain =
        hala_gis_crs_execution_chain_lookup("hardware_promotion_imagery_performance_closure");
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_execution_chain_count(), 5);
    ASSERT_EQ(hala_gis_crs_execution_chain_count_for_capability("seven_parameter_chain"), 1);
    ASSERT_EQ(hala_gis_crs_execution_chain_count_for_capability("hardware_promotion_evaluation"), 1);
    ASSERT_NOT_NULL(chain);
    ASSERT_EQ(strcmp(chain->chain_kind, "seven_parameter"), 0);
    ASSERT_EQ(chain->current_commitment, HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(chain->promotion_stage, HALA_GIS_CRS_STAGE_FIRST_USABLE);
    ASSERT_EQ(strcmp(chain->bridge_dependencies, "bridge_grid_reference_sample"), 0);
    ASSERT_EQ(hala_gis_crs_execution_chain_get_for_capability("seven_parameter_chain", 0), chain);
    ASSERT_EQ(hala_gis_crs_execution_chain_format(chain, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "capability_id=seven_parameter_chain"));
    ASSERT_NOT_NULL(strstr(buf, "bridge_dependencies=bridge_grid_reference_sample"));
    ASSERT_NOT_NULL(strstr(buf, "public_mainline_ready=0"));
    ASSERT_NOT_NULL(hardware_chain);
    ASSERT_EQ(strcmp(hardware_chain->chain_kind, "hardware_promotion"), 0);
    ASSERT_EQ(hardware_chain->promotion_stage, HALA_GIS_CRS_STAGE_PERFORMANCE_CLOSURE);
    ASSERT_EQ(strcmp(hardware_chain->trace_anchor, "crs.hardware.fallback"), 0);
    PASS();
}

TEST(capability_boundaries_freeze_public_internal_and_asset_only_surfaces) {
    hala_gis_crs_capability_boundary_t projection;
    hala_gis_crs_capability_boundary_t seven_parameter;
    hala_gis_crs_capability_boundary_t registry;
    char buf[4096];

    ASSERT_EQ(hala_gis_crs_capability_boundary_count(), hala_gis_crs_capability_count());

    ASSERT_EQ(hala_gis_crs_capability_boundary_lookup("projection_pipeline_evaluation",
                                                      &projection),
              HALA_OK);
    ASSERT_EQ(projection.commitment, HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE);
    ASSERT_EQ(projection.promotion_stage, HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(strcmp(projection.promised_surface, "public_workspace_contract"), 0);
    ASSERT_TRUE(projection.public_mainline_ready);
    ASSERT_EQ(strcmp(projection.boundary_status, "public_mainline_frozen"), 0);
    ASSERT_NOT_NULL(strstr(projection.workflow_ids,
                           "remote_sensing_preprocessing_and_thematic_interpretation"));
    ASSERT_NOT_NULL(strstr(projection.execution_chain_ids,
                           "projection_pipeline_national_survey_mainline"));
    ASSERT_NOT_NULL(strstr(projection.diagnostic_tags,
                           "crs.pipeline.geodesic_projection"));
    ASSERT_NOT_NULL(strstr(projection.shared_reuse_ids,
                           "reuse_scheduler_and_hardware_promotion"));
    ASSERT_NOT_NULL(strstr(projection.integration_targets, "task_scheduler"));
    ASSERT_EQ(projection.bridge_dependency_ids[0], '\0');
    ASSERT_EQ(hala_gis_crs_capability_boundary_format(&projection, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "boundary_status=public_mainline_frozen"));
    ASSERT_NOT_NULL(strstr(buf, "promised_surface=public_workspace_contract"));

    ASSERT_EQ(hala_gis_crs_capability_boundary_lookup("seven_parameter_chain",
                                                      &seven_parameter),
              HALA_OK);
    ASSERT_EQ(seven_parameter.commitment, HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(seven_parameter.promotion_stage, HALA_GIS_CRS_STAGE_FIRST_USABLE);
    ASSERT_FALSE(seven_parameter.public_mainline_ready);
    ASSERT_EQ(strcmp(seven_parameter.boundary_status,
                     "internal_until_promotion_gates_close"),
              0);
    ASSERT_NOT_NULL(strstr(seven_parameter.required_gate_ids,
                           "survey_horizontal_datum_consistency"));
    ASSERT_NOT_NULL(strstr(seven_parameter.execution_chain_ids,
                           "seven_parameter_urban_navigation_alignment"));
    ASSERT_NOT_NULL(strstr(seven_parameter.bridge_dependency_ids,
                           "bridge_grid_reference_sample"));
    ASSERT_NOT_NULL(strstr(seven_parameter.bridge_exit_conditions,
                           "bridge_grid_reference_sample:Grid correction chain passes acceptance gates and exposes unified diagnostics."));
    ASSERT_NOT_NULL(strstr(seven_parameter.promotion_exit_condition,
                           "Seven-parameter diagnostic chain matches archived baselines"));
    ASSERT_EQ(hala_gis_crs_capability_boundary_format(&seven_parameter, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "promised_surface=internal_validation_contract"));
    ASSERT_NOT_NULL(strstr(buf, "boundary_status=internal_until_promotion_gates_close"));

    ASSERT_EQ(hala_gis_crs_capability_boundary_get(0, &registry), HALA_OK);
    ASSERT_EQ(strcmp(registry.capability_id, "crs_registry_asset"), 0);
    ASSERT_TRUE(registry.public_mainline_ready);
    ASSERT_EQ(strcmp(registry.boundary_status, "public_mainline_frozen"), 0);
    ASSERT_EQ(registry.execution_chain_ids[0], '\0');
    ASSERT_EQ(registry.integration_targets[0], '\0');
    PASS();
}

TEST(execution_chain_workflow_views_preserve_freeze_order) {
    const char* remote_workflow = "remote_sensing_preprocessing_and_thematic_interpretation";
    const char* validation_workflow = "vector_raster_import_and_quality_validation";
    const hala_gis_crs_execution_chain_t* remote_projection =
        hala_gis_crs_execution_chain_get_for_workflow(remote_workflow, 0);
    const hala_gis_crs_execution_chain_t* remote_alignment =
        hala_gis_crs_execution_chain_get_for_workflow(remote_workflow, 1);
    const hala_gis_crs_execution_chain_t* remote_hardware =
        hala_gis_crs_execution_chain_get_for_workflow(remote_workflow, 2);
    const hala_gis_crs_execution_chain_t* validation_probe =
        hala_gis_crs_execution_chain_get_for_workflow(validation_workflow, 0);

    ASSERT_EQ(hala_gis_crs_execution_chain_count_for_workflow(remote_workflow), 3);
    ASSERT_EQ(hala_gis_crs_execution_chain_count_for_workflow(validation_workflow), 1);
    ASSERT_NOT_NULL(remote_projection);
    ASSERT_NOT_NULL(remote_alignment);
    ASSERT_NOT_NULL(remote_hardware);
    ASSERT_NOT_NULL(validation_probe);
    ASSERT_EQ(strcmp(remote_projection->chain_id, "projection_pipeline_national_survey_mainline"), 0);
    ASSERT_EQ(strcmp(remote_alignment->chain_id, "seven_parameter_urban_navigation_alignment"), 0);
    ASSERT_EQ(strcmp(remote_hardware->chain_id, "hardware_promotion_imagery_performance_closure"), 0);
    ASSERT_EQ(strcmp(validation_probe->chain_id, "grid_correction_internal_validation_probe"), 0);
    ASSERT_TRUE(hala_gis_crs_execution_chain_get_for_workflow(remote_workflow, 3) == NULL);
    ASSERT_TRUE(hala_gis_crs_execution_chain_get_for_workflow("", 0) == NULL);
    PASS();
}

TEST(execution_chain_route_lookup_resolves_frozen_bridge_and_promotion_path) {
    const hala_gis_crs_execution_chain_t* geodesic_chain =
        hala_gis_crs_execution_chain_lookup_for_route("EPSG:4490",
                                                      "HALA:CGCS2000_GK_CM114E",
                                                      "coordinate_system_repository_and_survey_area_preparation");
    const hala_gis_crs_execution_chain_t* seven_parameter_chain =
        hala_gis_crs_execution_chain_lookup_for_route("EPSG:4326",
                                                      "EPSG:4490",
                                                      "remote_sensing_preprocessing_and_thematic_interpretation");
    const hala_gis_crs_execution_chain_t* grid_chain =
        hala_gis_crs_execution_chain_lookup_for_route("EPSG:4326",
                                                      "HALA:CGCS2000_GK_CM114E",
                                                      "vector_raster_import_and_quality_validation");
    const hala_gis_crs_execution_chain_t* missing_chain =
        hala_gis_crs_execution_chain_lookup_for_route("EPSG:4490",
                                                      "EPSG:4326",
                                                      "remote_sensing_preprocessing_and_thematic_interpretation");
    hala_gis_crs_promotion_readiness_t readiness;

    ASSERT_NOT_NULL(geodesic_chain);
    ASSERT_EQ(strcmp(geodesic_chain->chain_id, "ellipsoid_geodesic_cgcs2000_mainline"), 0);
    ASSERT_EQ(geodesic_chain->bridge_dependencies[0], '\0');

    ASSERT_NOT_NULL(seven_parameter_chain);
    ASSERT_EQ(strcmp(seven_parameter_chain->chain_id, "seven_parameter_urban_navigation_alignment"), 0);
    ASSERT_EQ(strcmp(seven_parameter_chain->bridge_dependencies, "bridge_grid_reference_sample"), 0);
    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup_for_capability(seven_parameter_chain->capability_id,
                                                                     &readiness),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(readiness.bridge_dependency_ids, "bridge_grid_reference_sample"));

    ASSERT_NOT_NULL(grid_chain);
    ASSERT_EQ(strcmp(grid_chain->chain_id, "grid_correction_internal_validation_probe"), 0);
    ASSERT_NOT_NULL(strstr(grid_chain->bridge_dependencies, "bridge_filegdb_boundary_probe"));
    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup_for_capability(grid_chain->capability_id,
                                                                     &readiness),
              HALA_OK);
    ASSERT_NOT_NULL(strstr(readiness.blocking_reasons, "archive_ready"));
    ASSERT_NOT_NULL(strstr(readiness.bridge_dependency_ids, "bridge_grid_reference_sample"));
    ASSERT_NOT_NULL(strstr(readiness.bridge_dependency_ids, "bridge_filegdb_boundary_probe"));

    ASSERT_TRUE(missing_chain == NULL);
    ASSERT_TRUE(hala_gis_crs_execution_chain_lookup_for_route("", "EPSG:4490", "workflow") == NULL);
    PASS();
}

TEST(promotion_readiness_reports_stage_and_bridge_blockers) {
    hala_gis_crs_promotion_readiness_t geodesic;
    hala_gis_crs_promotion_readiness_t seven_parameter;
    hala_gis_crs_promotion_readiness_t hardware;
    char buf[2048];

    ASSERT_EQ(hala_gis_crs_promotion_readiness_count(), hala_gis_crs_promotion_plan_count());
    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup("promote_ellipsoid_geodesic_mainline",
                                                      &geodesic),
              HALA_OK);
    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup_for_capability("ellipsoid_geodesic_mainline",
                                                                     &geodesic),
              HALA_OK);
    ASSERT_FALSE(geodesic.ready_for_promotion);
    ASSERT_FALSE(geodesic.stage_requirement_satisfied);
    ASSERT_EQ(geodesic.missing_gate_ids[0], '\0');
    ASSERT_EQ(geodesic.bridge_dependency_ids[0], '\0');
    ASSERT_NOT_NULL(strstr(geodesic.blocking_reasons, "stage_gate"));
    ASSERT_NOT_NULL(strstr(geodesic.next_action, "first_usable"));

    ASSERT_EQ(hala_gis_crs_promotion_readiness_get(1, &seven_parameter), HALA_OK);
    ASSERT_FALSE(seven_parameter.ready_for_promotion);
    ASSERT_FALSE(seven_parameter.stage_requirement_satisfied);
    ASSERT_NOT_NULL(strstr(seven_parameter.bridge_dependency_ids, "bridge_grid_reference_sample"));
    ASSERT_NOT_NULL(strstr(seven_parameter.blocking_reasons, "external_bridges"));
    ASSERT_EQ(hala_gis_crs_promotion_readiness_format(&seven_parameter, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "ready_for_promotion=0"));
    ASSERT_NOT_NULL(strstr(buf, "bridge_dependency_ids=bridge_grid_reference_sample"));

    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup("promote_hardware_paths", &hardware), HALA_OK);
    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup_for_capability("hardware_promotion_evaluation",
                                                                     &hardware),
              HALA_OK);
    ASSERT_FALSE(hardware.ready_for_promotion);
    ASSERT_FALSE(hardware.stage_requirement_satisfied);
    ASSERT_EQ(hardware.bridge_dependency_ids[0], '\0');
    ASSERT_NOT_NULL(strstr(hardware.passed_gate_ids, "large_imagery_throughput"));
    ASSERT_NOT_NULL(strstr(hardware.passed_gate_ids, "large_imagery_peak_memory"));
    ASSERT_NOT_NULL(strstr(hardware.chain_ids, "hardware_promotion_imagery_performance_closure"));
    ASSERT_NOT_NULL(strstr(hardware.blocking_reasons, "stage_gate"));
    ASSERT_TRUE(strstr(hardware.blocking_reasons, "execution_chain_contracts") == NULL);
    ASSERT_EQ(hala_gis_crs_promotion_readiness_format(&hardware, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "chain_ids=hardware_promotion_imagery_performance_closure"));
    ASSERT_NOT_NULL(strstr(buf, "passed_gate_ids=large_imagery_throughput;large_imagery_peak_memory"));
    ASSERT_EQ(hala_gis_crs_promotion_readiness_lookup_for_capability("projection_pipeline_evaluation",
                                                                     &hardware),
              HALA_ERR_INVALID_ARG);
    PASS();
}

TEST(geodesic_inverse_and_forward_close_on_cgcs2000) {
    hala_gis_crs_ellipsoid_t ellipsoid;
    hala_gis_crs_geodesic_inverse_result_t inverse_result;
    hala_gis_crs_geodesic_forward_result_t forward_result;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_ellipsoid_lookup_by_crs("EPSG:4490", &ellipsoid), HALA_OK);
    ASSERT_EQ(strcmp(ellipsoid.datum_id, "CGCS2000"), 0);
    ASSERT_EQ(hala_gis_crs_geodesic_inverse("EPSG:4490",
                                            39.9042,
                                            116.4074,
                                            31.2304,
                                            121.4737,
                                            &inverse_result),
              HALA_OK);
    ASSERT_TRUE(inverse_result.converged);
    ASSERT_TRUE(inverse_result.iteration_count > 0);
    ASSERT_TRUE(inverse_result.distance_m > 1000000.0);
    ASSERT_TRUE(inverse_result.distance_m < 1200000.0);
    ASSERT_EQ(hala_gis_crs_geodesic_forward("EPSG:4490",
                                            39.9042,
                                            116.4074,
                                            inverse_result.forward_azimuth_deg,
                                            inverse_result.distance_m,
                                            &forward_result),
              HALA_OK);
    ASSERT_TRUE(forward_result.converged);
    ASSERT_NEAR(forward_result.end_latitude_deg, 31.2304, 1.0e-8);
    ASSERT_NEAR(forward_result.end_longitude_deg, 121.4737, 1.0e-8);
    ASSERT_NEAR(forward_result.end_azimuth_deg, inverse_result.reverse_azimuth_deg, 1.0e-8);
    ASSERT_EQ(hala_gis_crs_geodesic_inverse_format(&inverse_result, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.geodesic.inverse"));
    PASS();
}

TEST(geodesic_rejects_projected_crs) {
    hala_gis_crs_geodesic_inverse_result_t inverse_result;
    const hala_error_t* err;

    ASSERT_EQ(hala_gis_crs_geodesic_inverse("HALA:CGCS2000_GK_CM114E",
                                            39.0,
                                            116.0,
                                            31.0,
                                            121.0,
                                            &inverse_result),
              HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

TEST(seven_parameter_transform_emits_stable_coordinates) {
    const hala_gis_crs_seven_parameter_t transform = {
        "cgcs2000_alignment_probe",
        1.2,
        -2.4,
        3.5,
        0.5,
        -0.25,
        1.0,
        2.0,
        "crs.transform.seven_parameter"
    };
    const hala_gis_crs_cartesian_point_t input_point = {
        1000.0,
        2000.0,
        50.0
    };
    hala_gis_crs_seven_parameter_result_t result;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_seven_parameter_apply(&transform, &input_point, &result), HALA_OK);
    ASSERT_NEAR(result.scale_factor, 1.000002, 1.0e-12);
    ASSERT_NEAR(result.output_point.x_m, 1001.192243124668, 1.0e-9);
    ASSERT_NEAR(result.output_point.y_m, 1997.608726933391, 1.0e-9);
    ASSERT_NEAR(result.output_point.z_m, 53.506160171014, 1.0e-9);
    ASSERT_EQ(hala_gis_crs_seven_parameter_result_format(&result, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.transform.seven_parameter"));
    PASS();
}

TEST(grid_correction_catalog_exposes_internal_validation_probe) {
    const hala_gis_crs_grid_correction_grid_t* grid =
        hala_gis_crs_grid_correction_lookup("grid_correction_internal_validation_probe");

    ASSERT_EQ(hala_gis_crs_grid_correction_count(), 1);
    ASSERT_NOT_NULL(grid);
    ASSERT_EQ(strcmp(grid->source_crs_id, "EPSG:4326"), 0);
    ASSERT_EQ(strcmp(grid->target_crs_id, "HALA:CGCS2000_GK_CM114E"), 0);
    ASSERT_EQ(strcmp(grid->interpolation_method, "bilinear"), 0);
    ASSERT_EQ(strcmp(grid->evidence_asset, "acceptance_samples/grid_correction_comparison_pack"), 0);
    ASSERT_EQ(grid->column_count, 3);
    ASSERT_EQ(grid->row_count, 3);
    ASSERT_EQ(grid->offset_count, 9);
    PASS();
}

TEST(grid_correction_apply_interpolates_probe_surface) {
    const hala_gis_crs_grid_correction_grid_t* grid =
        hala_gis_crs_grid_correction_lookup("grid_correction_internal_validation_probe");
    const hala_gis_crs_cartesian_point_t input_point = {
        500250.0,
        4200750.0,
        120.0
    };
    hala_gis_crs_grid_correction_result_t result;
    char buf[1024];

    ASSERT_NOT_NULL(grid);
    ASSERT_EQ(hala_gis_crs_grid_correction_apply(grid, &input_point, &result), HALA_OK);
    ASSERT_NEAR(result.offset_x_m, 0.1625, 1.0e-12);
    ASSERT_NEAR(result.offset_y_m, 0.0, 1.0e-12);
    ASSERT_NEAR(result.offset_z_m, 0.3625, 1.0e-12);
    ASSERT_NEAR(result.output_point.x_m, 500250.1625, 1.0e-12);
    ASSERT_NEAR(result.output_point.y_m, 4200750.0, 1.0e-12);
    ASSERT_NEAR(result.output_point.z_m, 120.3625, 1.0e-12);
    ASSERT_NEAR(result.normalized_column, 0.25, 1.0e-12);
    ASSERT_NEAR(result.normalized_row, 0.75, 1.0e-12);
    ASSERT_EQ(result.cell_column, 0);
    ASSERT_EQ(result.cell_row, 0);
    ASSERT_EQ(hala_gis_crs_grid_correction_result_format(&result, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "interpolation_method=bilinear"));
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.pipeline.grid_correction"));
    PASS();
}

TEST(grid_correction_rejects_out_of_bounds_input) {
    const hala_gis_crs_grid_correction_grid_t* grid =
        hala_gis_crs_grid_correction_lookup("grid_correction_internal_validation_probe");
    const hala_gis_crs_cartesian_point_t input_point = {
        499000.0,
        4200250.0,
        120.0
    };
    hala_gis_crs_grid_correction_result_t result;
    const hala_error_t* err;

    ASSERT_NOT_NULL(grid);
    ASSERT_EQ(hala_gis_crs_grid_correction_apply(grid, &input_point, &result),
              HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

TEST(projection_trace_surfaces_grid_correction_probe) {
    hala_gis_crs_projection_trace_t trace;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_projection_trace_build(
                  "EPSG:4326",
                  "HALA:CGCS2000_GK_CM114E",
                  "vector_raster_import_and_quality_validation",
                  &trace),
              HALA_OK);
    ASSERT_TRUE(trace.uses_geodesic);
    ASSERT_TRUE(trace.uses_seven_parameter);
    ASSERT_TRUE(trace.uses_grid_correction);
    ASSERT_TRUE(trace.uses_projection);
    ASSERT_EQ(trace.step_count, 4);
    ASSERT_FALSE(trace.public_mainline_ready);
    ASSERT_EQ(strcmp(trace.evidence_asset, "acceptance_samples/grid_correction_comparison_pack"), 0);
    ASSERT_EQ(hala_gis_crs_projection_trace_format(&trace, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.pipeline.grid_correction"));
    ASSERT_NOT_NULL(strstr(buf, "uses_grid_correction=1"));
    PASS();
}

TEST(projection_trace_for_mainline_projection_pair) {
    hala_gis_crs_projection_trace_t trace;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_projection_trace_build(
                  "EPSG:4490",
                  "HALA:CGCS2000_GK_CM114E",
                  "coordinate_system_repository_and_survey_area_preparation",
                  &trace),
              HALA_OK);
    ASSERT_TRUE(trace.uses_geodesic);
    ASSERT_FALSE(trace.uses_seven_parameter);
    ASSERT_FALSE(trace.uses_grid_correction);
    ASSERT_TRUE(trace.uses_projection);
    ASSERT_TRUE(trace.public_mainline_ready);
    ASSERT_TRUE(trace.step_count >= 2);
    ASSERT_EQ(hala_gis_crs_projection_trace_format(&trace, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.pipeline.geodesic_projection"));
    ASSERT_NOT_NULL(strstr(buf, "public_mainline_ready=1"));
    PASS();
}

TEST(task_sheet_projection_trace_marks_internal_seven_parameter_chain) {
    hala_gis_crs_projection_trace_t trace;
    char buf[1024];

    ASSERT_EQ(hala_gis_crs_projection_trace_build_for_task_sheet(
                  "rs_urban_road_network_update",
                  &trace),
              HALA_OK);
    ASSERT_EQ(strcmp(trace.task_sheet_id, "rs_urban_road_network_update"), 0);
    ASSERT_TRUE(trace.uses_geodesic);
    ASSERT_TRUE(trace.uses_seven_parameter);
    ASSERT_FALSE(trace.uses_grid_correction);
    ASSERT_FALSE(trace.uses_projection);
    ASSERT_FALSE(trace.public_mainline_ready);
    ASSERT_NOT_NULL(trace.evidence_asset);
    ASSERT_EQ(hala_gis_crs_projection_trace_format(&trace, buf, sizeof(buf)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buf, "diagnostic_tag=crs.pipeline.seven_parameter"));
    ASSERT_NOT_NULL(strstr(buf, "evidence_asset=remote_sensing_assets/task_sheets/rs_urban_road_network_update"));
    PASS();
}

TEST(invalid_task_sheet_is_rejected) {
    hala_gis_crs_remote_task_sheet_t invalid =
        *hala_gis_crs_remote_task_sheet_lookup("rs_urban_road_network_update");
    const hala_error_t* err;

    invalid.metadata_fields = invalid.metadata_fields + 1;
    invalid.metadata_field_count -= 1;
    ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(&invalid), HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

TEST(duplicate_task_sheet_metadata_key_is_rejected) {
    const hala_gis_crs_remote_task_sheet_t* source =
        hala_gis_crs_remote_task_sheet_lookup("rs_urban_road_network_update");
    hala_gis_crs_remote_task_sheet_t invalid;
    hala_gis_crs_metadata_field_t metadata[16];
    int32_t i;
    const hala_error_t* err;

    ASSERT_NOT_NULL(source);
    invalid = *source;
    for (i = 0; i < source->metadata_field_count; ++i) {
        metadata[i] = source->metadata_fields[i];
    }
    metadata[source->metadata_field_count] = source->metadata_fields[0];
    invalid.metadata_fields = metadata;
    invalid.metadata_field_count = source->metadata_field_count + 1;

    ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(&invalid), HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

TEST(non_monotonic_task_sheet_version_trace_is_rejected) {
    const hala_gis_crs_remote_task_sheet_t* source =
        hala_gis_crs_remote_task_sheet_lookup("rs_orthorectify_national_survey_block");
    hala_gis_crs_remote_task_sheet_t invalid;
    hala_gis_crs_version_trace_t traces[8];
    int32_t i;
    const hala_error_t* err;

    ASSERT_NOT_NULL(source);
    invalid = *source;
    for (i = 0; i < source->version_trace_count; ++i) {
        traces[i] = source->version_traces[i];
    }
    traces[1].recorded_at = "2026-03-17";
    invalid.version_traces = traces;

    ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(&invalid), HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

TEST(invalid_diagnostic_severity_is_rejected) {
    const hala_gis_crs_remote_task_sheet_t* source =
        hala_gis_crs_remote_task_sheet_lookup("rs_urban_road_network_update");
    hala_gis_crs_remote_task_sheet_t invalid;
    hala_gis_crs_diagnostic_record_t diagnostics[8];
    int32_t i;
    const hala_error_t* err;

    ASSERT_NOT_NULL(source);
    invalid = *source;
    for (i = 0; i < source->diagnostic_count; ++i) {
        diagnostics[i] = source->diagnostics[i];
    }
    diagnostics[0].severity = "debug";
    invalid.diagnostics = diagnostics;

    ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(&invalid), HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

TEST(temporal_contract_mismatch_is_rejected) {
    const hala_gis_crs_remote_task_sheet_t* source =
        hala_gis_crs_remote_task_sheet_lookup("rs_urban_road_network_update");
    hala_gis_crs_remote_task_sheet_t invalid;
    hala_gis_crs_metadata_field_t metadata[20];
    int32_t i;
    const hala_error_t* err;

    ASSERT_NOT_NULL(source);
    invalid = *source;
    for (i = 0; i < source->metadata_field_count; ++i) {
        metadata[i] = source->metadata_fields[i];
    }
    for (i = 0; i < source->metadata_field_count; ++i) {
        if (strcmp(metadata[i].key, "target_temporal_frame_id") == 0) {
            metadata[i].value = "WGS84_ensemble_dynamic";
            break;
        }
    }
    invalid.metadata_fields = metadata;

    ASSERT_EQ(hala_gis_crs_remote_task_sheet_validate(&invalid), HALA_ERR_INVALID_ARG);
    err = hala_context_get_error();
    ASSERT_NOT_NULL(err);
    ASSERT_EQ(err->domain, HALA_DOMAIN_GIS);
    PASS();
}

int main(void) {
    hala_runtime_init();

    TEST_SUITE_BEGIN("hala_gis_crs");
    RUN_TEST(foundation_packet_counts_align);
    RUN_TEST(foundation_packet_exposes_all_frozen_counts);
    RUN_TEST(registry_lookup_and_compare_work);
    RUN_TEST(all_frozen_assets_validate);
    RUN_TEST(task_sheet_has_metadata_diagnostics_and_versions);
    RUN_TEST(task_sheet_trace_links_are_frozen_for_cross_module_replay);
    RUN_TEST(snapshot_pool_clones_assets);
    RUN_TEST(snapshot_pool_updates_topic03_global_stats);
    RUN_TEST(template_boundary_and_archive_records_are_frozen);
    RUN_TEST(template_temporal_contracts_are_frozen);
    RUN_TEST(temporal_reference_contract_table_supports_lookup_owner_workflow_and_format);
    RUN_TEST(workspace_assets_support_view_and_workflow_reuse);
    RUN_TEST(workflow_asset_bundles_track_public_mainline_reuse_contract);
    RUN_TEST(workflow_freeze_records_expose_stage_frozen_asset_graph);
    RUN_TEST(acceptance_gates_evaluate_quantitative_baselines);
    RUN_TEST(failing_acceptance_gate_is_reported);
    RUN_TEST(freeze_summary_tracks_foundation_readiness);
    RUN_TEST(workspace_coverage_tracks_full_workspace_contract);
    RUN_TEST(workspace_entry_freezes_workspace_view_contract);
    RUN_TEST(format_routes_freeze_import_export_boundaries);
    RUN_TEST(task_trace_reports_expose_cross_module_details);
    RUN_TEST(freeze_readiness_report_exposes_detail_surface);
    RUN_TEST(frozen_contract_tables_support_lookup_and_format);
    RUN_TEST(execution_chain_catalog_freezes_algorithm_promotion_paths);
    RUN_TEST(capability_boundaries_freeze_public_internal_and_asset_only_surfaces);
    RUN_TEST(execution_chain_workflow_views_preserve_freeze_order);
    RUN_TEST(promotion_readiness_reports_stage_and_bridge_blockers);
    RUN_TEST(geodesic_inverse_and_forward_close_on_cgcs2000);
    RUN_TEST(geodesic_rejects_projected_crs);
    RUN_TEST(seven_parameter_transform_emits_stable_coordinates);
    RUN_TEST(grid_correction_catalog_exposes_internal_validation_probe);
    RUN_TEST(grid_correction_apply_interpolates_probe_surface);
    RUN_TEST(grid_correction_rejects_out_of_bounds_input);
    RUN_TEST(projection_trace_surfaces_grid_correction_probe);
    RUN_TEST(projection_trace_for_mainline_projection_pair);
    RUN_TEST(task_sheet_projection_trace_marks_internal_seven_parameter_chain);
    RUN_TEST(invalid_task_sheet_is_rejected);
    RUN_TEST(duplicate_task_sheet_metadata_key_is_rejected);
    RUN_TEST(non_monotonic_task_sheet_version_trace_is_rejected);
    RUN_TEST(invalid_diagnostic_severity_is_rejected);
    RUN_TEST(temporal_contract_mismatch_is_rejected);
    TEST_SUITE_END();

    hala_runtime_shutdown();
    return g_tests_failed ? 1 : 0;
}
