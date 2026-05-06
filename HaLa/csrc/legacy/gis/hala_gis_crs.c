#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_gis_crs.h"

#include "hala_error_macros.h"

#include <math.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define HALA_GIS_CRS_ARRAY_COUNT(arr) ((int32_t)(sizeof(arr) / sizeof((arr)[0])))
#define HALA_GIS_CRS_SET_ERRORF(status_code, fmt, ...) \
    hala_context_set_error(HALA_MAKE_ERRORF(HALA_DOMAIN_GIS, (status_code), (fmt), ##__VA_ARGS__))

#define HALA_GIS_CRS_PI 3.14159265358979323846
#define HALA_GIS_CRS_GEODESIC_TOL 1.0e-12
#define HALA_GIS_CRS_GEODESIC_MAX_ITER 200
#define HALA_GIS_CRS_GRID_TOL 1.0e-9
#define HALA_GIS_CRS_EPOCH_TOL 1.0e-9

static const char* s_formal_object_id_from_type(hala_gis_crs_object_type_t object_type);
static const hala_gis_crs_metric_observation_t* s_find_metric_observation(
    const hala_gis_crs_metric_observation_t* observations,
    int32_t observation_count,
    const char* metric_id);
static int s_is_finite_number(double value);
static int s_try_parse_double(const char* text, double* value);
static double s_deg_to_rad(double value);
static double s_rad_to_deg(double value);
static double s_normalize_longitude_deg(double value);
static double s_normalize_azimuth_deg(double value);
static double s_normalize_delta_rad(double value);
static int32_t s_count_pipeline_steps(const char* pipeline);
static const char* s_task_sheet_latest_version_tag(const hala_gis_crs_remote_task_sheet_t* task_sheet);
static hala_status_t s_appendf(char* buf, size_t buf_size, size_t* offset, const char* fmt, ...);
static hala_status_t s_append_token_list_item(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* token);
static hala_status_t s_append_unique_tokens_from_list(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* list);
static hala_status_t s_join_task_diagnostic_tags(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    char* buf,
    size_t buf_size);
static hala_status_t s_join_task_version_tags(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    char* buf,
    size_t buf_size);
static hala_status_t s_init_format_route_from_template(
    const hala_gis_crs_survey_area_template_t* template_asset,
    hala_gis_crs_format_route_t* route);
static hala_status_t s_init_format_route_from_task_sheet(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    hala_gis_crs_format_route_t* route);
static hala_status_t s_init_task_trace_report(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    hala_gis_crs_task_trace_report_t* report);
static hala_status_t s_init_workflow_asset_bundle(
    const hala_gis_crs_workflow_contract_t* workflow,
    hala_gis_crs_workflow_asset_bundle_t* bundle);
static hala_status_t s_build_workspace_entry(
    hala_gis_crs_workspace_entry_t* entry);
static hala_status_t s_append_workspace_asset_key(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const hala_gis_crs_workspace_asset_t* asset);
static hala_status_t s_init_workflow_freeze_record(
    const hala_gis_crs_workflow_contract_t* workflow,
    hala_gis_crs_workflow_freeze_record_t* record);
static hala_status_t s_build_missing_required_objects(
    char* buf,
    size_t buf_size);
static hala_status_t s_build_core_format_lists(
    char* covered_buf,
    size_t covered_buf_size,
    char* missing_buf,
    size_t missing_buf_size,
    int32_t* all_covered);
static const char* s_projection_trace_diagnostic_tag(
    int uses_geodesic,
    int uses_seven_parameter,
    int uses_grid_correction,
    int uses_projection);
static int s_stage_is_at_least(hala_gis_crs_stage_t current, hala_gis_crs_stage_t required);
static const hala_gis_crs_capability_t* s_find_capability(const char* capability_id);
static const hala_gis_crs_promotion_plan_t* s_find_promotion_plan_for_capability(
    const char* capability_id);
static const hala_gis_crs_shared_reuse_point_t* s_find_shared_reuse_point(const char* reuse_id);
static const hala_gis_crs_registry_entry_t* s_find_registry_entry(const char* crs_id);
static const hala_gis_crs_survey_area_template_t* s_find_template(const char* template_id);
static const hala_gis_crs_dem_layer_cache_t* s_find_cache(const char* cache_id);
static const hala_gis_crs_temporal_reference_contract_t* s_find_temporal_reference_contract(
    const char* contract_id);
static const hala_gis_crs_temporal_reference_contract_t* s_find_temporal_reference_contract_for_owner(
    const char* owner_kind,
    const char* owner_id);
static const hala_gis_crs_ellipsoid_t* s_find_ellipsoid_by_datum(const char* datum_id);
static const hala_gis_crs_execution_chain_t* s_find_execution_chain(const char* chain_id);
static const hala_gis_crs_execution_chain_t* s_find_execution_chain_for_route(
    const char* source_crs_id,
    const char* target_crs_id,
    const char* workflow_id);
static const hala_gis_crs_grid_correction_grid_t* s_find_grid_correction(const char* grid_id);
static const char* s_metadata_value(
    const hala_gis_crs_metadata_field_t* fields,
    int32_t count,
    const char* key);
static int s_diagnostics_have_code(
    const hala_gis_crs_diagnostic_record_t* diagnostics,
    int32_t diagnostic_count,
    const char* code);
static hala_status_t s_lookup_geodesic_entry(
    const char* crs_id,
    const hala_gis_crs_registry_entry_t** entry,
    const hala_gis_crs_ellipsoid_t** ellipsoid);
static int s_format_is_covered_in_foundation(const char* format_id);
static int s_task_sheet_temporal_contract_aligned(const hala_gis_crs_remote_task_sheet_t* task_sheet);
static int s_task_sheet_is_traceable(const hala_gis_crs_remote_task_sheet_t* task_sheet);
static int s_has_bridge_plan(const char* bridge_id);
static const hala_gis_crs_temporal_reference_contract_t* s_temporal_reference_contract_at(int32_t index);
static const hala_gis_crs_execution_chain_t* s_execution_chain_at(int32_t index);
static const hala_gis_crs_grid_correction_grid_t* s_grid_correction_at(int32_t index);
static int32_t s_count_temporal_reference_contracts_for_workflow_internal(const char* workflow_id);
static const hala_gis_crs_temporal_reference_contract_t* s_temporal_reference_contract_for_workflow_at(
    const char* workflow_id,
    int32_t index);
static int32_t s_count_task_trace_reports_for_workflow_internal(const char* workflow_id);
static const hala_gis_crs_remote_task_sheet_t* s_task_trace_report_for_workflow_at(
    const char* workflow_id,
    int32_t index);
static int32_t s_count_execution_chains_for_workflow_internal(const char* workflow_id);
static const hala_gis_crs_execution_chain_t* s_execution_chain_for_workflow_at(
    const char* workflow_id,
    int32_t index);
static int32_t s_count_execution_chains_for_capability_internal(const char* capability_id);
static const hala_gis_crs_execution_chain_t* s_execution_chain_for_capability_at(
    const char* capability_id,
    int32_t index);
static hala_status_t s_validate_shared_reuse_point_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name);
static hala_status_t s_validate_bridge_plan_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name);
static hala_status_t s_build_promotion_readiness(
    const hala_gis_crs_promotion_plan_t* plan,
    hala_gis_crs_promotion_readiness_t* readiness);
static hala_status_t s_build_capability_boundary(
    const hala_gis_crs_capability_t* capability,
    hala_gis_crs_capability_boundary_t* boundary);

static const char* const s_runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "optim.autodiff",
    "scheduler.work_stealing",
    "simd.cpu_microkernel",
    "gpu.device_abstraction"
};

static const char* const s_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char* const s_reference_profiles[] = {
    "arcgis_pro_workflow_reference",
    "qgis_object_template_reference",
    "gdal_ogr_format_compatibility_threshold"
};

static const char* const s_required_core_formats[] = {
    "GeoJSON",
    "GeoPackage",
    "GeoTIFF",
    "COG",
    "Shapefile",
    "FileGDB"
};

static const char* const s_workspace_entry_id =
    "workspace_entry.geometry.coordinate_reference_system";
static const char* const s_workspace_entry_display_name =
    "Coordinate Reference System Foundation Workspace";
static const char* const s_workspace_focus_workflows =
    "coordinate_system_repository_and_survey_area_preparation;"
    "vector_raster_import_and_quality_validation;"
    "remote_sensing_preprocessing_and_thematic_interpretation";
static const char* const s_workspace_view_modes =
    "view;reuse;compare;archive";
static const char* const s_workspace_formal_asset_manifest =
    "foundation_packet=src/hala/geometry/assets/crs_foundation_packet.json;"
    "foundation_freeze_manifest=src/hala/geometry/assets/crs_foundation_freeze_manifest.json;"
    "workspace_entry=src/hala/geometry/assets/crs_workspace_entry.json;"
    "registry_catalog=src/hala/geometry/assets/crs_registry_catalog.json;"
    "registry_compare_pairs=src/hala/geometry/assets/crs_registry_compare_pairs.json;"
    "survey_area_templates=src/hala/geometry/assets/crs_survey_area_templates.json;"
    "remote_sensing_task_sheets=src/hala/geometry/assets/crs_remote_sensing_task_sheets.json;"
    "dem_layer_caches=src/hala/geometry/assets/crs_dem_layer_caches.json;"
    "execution_chains=src/hala/geometry/assets/crs_execution_chains.json;"
    "bridge_plans=src/hala/geometry/assets/crs_bridge_plans.json;"
    "promotion_plans=src/hala/geometry/assets/crs_promotion_plans.json;"
    "workspace_assets=src/hala/geometry/assets/crs_workspace_assets.json;"
    "temporal_reference_contracts=src/hala/geometry/assets/crs_temporal_reference_contracts.json";
static const char* const s_workspace_formal_asset_manifest_keys =
    "foundation_packet;foundation_freeze_manifest;workspace_entry;"
    "registry_catalog;registry_compare_pairs;survey_area_templates;"
    "remote_sensing_task_sheets;dem_layer_caches;execution_chains;"
    "bridge_plans;promotion_plans;workspace_assets;"
    "temporal_reference_contracts";
static const char* const s_workspace_acceptance_report_source =
    "src/hala/geometry/assets/crs_foundation_freeze_manifest.json";

static const hala_gis_crs_capability_t s_capabilities[] = {
    {
        "crs_registry_asset",
        "CRS Registry Asset",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "The registry is frozen as a formal workspace asset with compare and archive support."
    },
    {
        "survey_area_template_asset",
        "Survey Area Template Asset",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "Real workflow templates are frozen for survey area preparation instead of demo-only samples."
    },
    {
        "remote_sensing_task_sheet_asset",
        "Remote Sensing Task Sheet Asset",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "Task sheets carry metadata, diagnostics, and version traces for cross-module tracing."
    },
    {
        "dem_layer_cache_asset",
        "DEM Layer Cache Asset",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "DEM layer cache is a named object type for workspace, reporting, and database consumers."
    },
    {
        "projection_pipeline_evaluation",
        "Projection Pipeline Evaluation",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "Projection execution is frozen behind unified benchmark and unified failure semantics."
    },
    {
        "temporal_reference_contracts",
        "Temporal Reference Contracts",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "Temporal frame identifiers, reference epochs, and task-to-template temporal policies are frozen as formal CRS semantics."
    },
    {
        "ellipsoid_geodesic_mainline",
        "Ellipsoid Forward Inverse Geodesic Mainline",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        "Promote after the self-developed geodesic pack passes the surveying precision acceptance suite."
    },
    {
        "seven_parameter_chain",
        "Seven Parameter Correction Chain",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        "Promote after stable diagnostics and baseline comparison assets are frozen."
    },
    {
        "grid_correction_chain",
        "Grid Correction Chain",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_STAGE_CROSS_MODULE,
        "Promote after grid assets integrate with import validation and task scheduling."
    },
    {
        "hardware_promotion_evaluation",
        "Hardware Promotion Evaluation",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_STAGE_PERFORMANCE_CLOSURE,
        "AVX2, AVX-512, and CUDA paths stay internal until stable low-end fallback evidence is frozen."
    }
};

static const hala_gis_crs_shared_reuse_point_t s_shared_reuse_points[] = {
    {
        "reuse_runtime_error_model",
        "Runtime Error Model And Diagnostic Tags",
        "runtime.error_model;runtime.diagnostic_tags",
        "unified_runtime_and_error_model",
        "projection failures, datum mismatch, acceptance diagnostics, and task sheet traces reuse the runtime error model and diagnostic tag namespace.",
        "Do not create a second exception language or ad hoc diagnostic tag family inside GIS CRS.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "crs.reuse.runtime_error_model",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN
    },
    {
        "reuse_memory_pool_and_sparse_containers",
        "Memory Pool And Sparse Container Reuse",
        "memory.object_pool;array.tensor_sparse_container",
        "unified_memory_allocator_and_object_pool;array_tensor_and_sparse_container",
        "Asset snapshots, intermediate coordinate batches, and DEM layer cache staging reuse shared pools and container semantics.",
        "Do not introduce a topic-local object pool, tensor wrapper, or duplicated sparse cache representation.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "crs.reuse.memory_container",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN
    },
    {
        "reuse_numeric_solver_core",
        "Numeric Special Function And Autodiff Reuse",
        "numeric.special_function_core;optim.autodiff",
        "numeric_and_special_function_core;optimization_and_autodiff",
        "Geodesic, seven-parameter, and grid correction solvers must route advanced numeric work back to shared cores.",
        "Do not fork private special-function, statistics, or optimization branches inside GIS CRS.",
        "coordinate_system_repository_and_survey_area_preparation;remote_sensing_preprocessing_and_thematic_interpretation",
        "crs.reuse.numeric_solver_core",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN
    },
    {
        "reuse_scheduler_and_hardware_promotion",
        "Scheduler And Hardware Promotion Reuse",
        "scheduler.work_stealing;simd.cpu_microkernel;gpu.device_abstraction",
        "task_scheduler_and_work_stealing;simd_and_cpu_microkernel;gpu_backend_and_device_abstraction",
        "Batch projection, raster resampling, and imagery block processing follow shared scheduling and hardware promotion rules.",
        "Do not ship a CRS-only scheduler, SIMD dispatch table, or GPU fallback ladder.",
        "vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "crs.reuse.scheduler_hardware",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN
    }
};

static const hala_gis_crs_stage_delivery_t s_stage_deliveries[] = {
    {
        "delivery_foundation_packet",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "documentation",
        HALA_GIS_CRS_PACKET_ID,
        "foundation_packets/P1-GIS-CRS-FOUNDATION-001",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Freeze object semantics, reuse points, acceptance samples, and integration interfaces in one formal packet.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "delivery_crs_registry",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "formal_object",
        "crs_registry",
        "coordinate_reference_assets/crs_registry",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Registry entries must be viewable, reusable, comparable, and archivable inside the unified workspace.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "delivery_survey_area_templates",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "template",
        "survey_area_template",
        "survey_preparation_assets/templates",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Templates must serve real survey and navigation workflows instead of a one-off demo.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation",
        "desktop_shell.workspace;project_space"
    },
    {
        "delivery_remote_sensing_task_sheets",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "diagnostic_task_sheet",
        "remote_sensing_task_sheet",
        "remote_sensing_assets/task_sheets",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Every task sheet must retain complete metadata, diagnostics, and version traces for cross-module tracing.",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "delivery_dem_layer_cache",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "formal_object",
        "dem_layer_cache",
        "terrain_assets/dem_layer_cache",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "DEM layer cache must remain a named object type consumable by visualization, reports, and databases.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "delivery_quantitative_acceptance",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "performance",
        "survey_horizontal_datum_consistency",
        "acceptance_samples/national_survey_control_pack",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Frozen quantitative gates must cover surveying precision, temporal reference traceability, overlay correctness, imagery throughput, memory, and diagnostic completeness.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "task_scheduler;project_space"
    },
    {
        "delivery_public_samples",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "public_sample",
        "national_survey_control_pack",
        "acceptance_samples/national_survey_control_pack",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Public samples must represent national survey, urban navigation, and vector-raster overlay workflows.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;project_space"
    },
    {
        "delivery_trace_diagnostics",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "diagnostic",
        "diagnostic_trace_completeness",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Projection and correction chains must emit unified diagnostic tags and versioned trace anchors.",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "delivery_execution_chains",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "execution_chain",
        "execution_chains",
        "coordinate_reference_assets/execution_chains",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Execution chains must remain comparable, diagnosable, and promotion-ready across geodesic, seven-parameter, grid, projection, and hardware promotion paths.",
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "delivery_temporal_reference_contracts",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "documentation",
        "temporal_reference_contracts",
        "foundation_packets/P1-GIS-CRS-FOUNDATION-001/temporal_reference_contracts",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "Templates and task sheets must freeze temporal frame identifiers, reference epochs, and transformation policy before first usable delivery.",
        "coordinate_system_repository_and_survey_area_preparation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    }
};

static const hala_gis_crs_promotion_plan_t s_promotion_plans[] = {
    {
        "promote_ellipsoid_geodesic_mainline",
        "ellipsoid_geodesic_mainline",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        "survey_horizontal_datum_consistency;survey_vertical_datum_consistency",
        "acceptance_samples/national_survey_control_pack;coordinate_reference_assets/crs_registry/cgcs2000_geographic",
        "Promote when the self-developed geodesic implementation passes surveying precision gates and ships archived baseline comparisons."
    },
    {
        "promote_seven_parameter_chain",
        "seven_parameter_chain",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        "survey_horizontal_datum_consistency;diagnostic_trace_completeness",
        "acceptance_samples/national_survey_control_pack;acceptance_samples/grid_correction_comparison_pack",
        "Promote when seven-parameter execution emits stable diagnostics, baseline comparisons, and passes datum consistency gates."
    },
    {
        "promote_grid_correction_chain",
        "grid_correction_chain",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_CROSS_MODULE,
        "vector_raster_overlay_correctness;diagnostic_trace_completeness",
        "acceptance_samples/grid_correction_comparison_pack;import_boundary_samples/filegdb_precision_boundary",
        "Promote when grid assets integrate with import validation, overlay correctness, and unified diagnostics across workflows."
    },
    {
        "promote_hardware_paths",
        "hardware_promotion_evaluation",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_PERFORMANCE_CLOSURE,
        "large_imagery_throughput;large_imagery_peak_memory",
        "performance_profiles/imagery_frozen_cpu_baseline;terrain_assets/dem_layer_cache/remote_sensing",
        "Promote AVX2, AVX-512, and CUDA paths only after high-end acceleration and low-end fallback share one stable evidence chain."
    }
};

static const hala_gis_crs_reference_relation_t s_reference_relations[] = {
    {
        "relation_arcgis_repository_workflow",
        "coordinate_system_repository_and_survey_area_preparation",
        "crs_registry",
        "arcgis_pro_workflow_reference",
        "workflow_reference",
        "Borrow mature workflow organization for coordinate system repository and survey area preparation, but keep CRS execution self-developed."
    },
    {
        "relation_arcgis_projection_pipeline",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "projection_pipeline_evaluation",
        "arcgis_pro_workflow_reference",
        "workflow_reference",
        "Use ArcGIS Pro as a workflow acceptance reference for projection pipelines, not as a permanent implementation dependency."
    },
    {
        "relation_qgis_template_assets",
        "coordinate_system_repository_and_survey_area_preparation",
        "survey_area_template",
        "qgis_object_template_reference",
        "template_reference",
        "Learn from QGIS asset and prompt organization while keeping HaLa templates as first-class project assets."
    },
    {
        "relation_gdal_vector_interop",
        "vector_raster_import_and_quality_validation",
        "crs_registry",
        "gdal_ogr_format_compatibility_threshold",
        "interop_threshold",
        "GeoJSON, GeoPackage, Shapefile, and FileGDB boundaries must meet GDAL/OGR-level compatibility expectations."
    },
    {
        "relation_gdal_imagery_interop",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "dem_layer_cache",
        "gdal_ogr_format_compatibility_threshold",
        "interop_threshold",
        "GeoTIFF and COG products must remain consumable by unified visualization, reports, and database pipelines."
    }
};

static const hala_gis_crs_formal_object_t s_formal_objects[] = {
    {
        "crs_registry",
        "CRS Registry",
        HALA_GIS_CRS_OBJECT_CRS_REGISTRY,
        "coordinate_reference_assets/crs_registry",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "survey_area_template",
        "Survey Area Template",
        HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE,
        "survey_preparation_assets/templates",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;project_space"
    },
    {
        "remote_sensing_task_sheet",
        "Remote Sensing Task Sheet",
        HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET,
        "remote_sensing_assets/task_sheets",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    },
    {
        "dem_layer_cache",
        "DEM Layer Cache",
        HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE,
        "terrain_assets/dem_layer_cache",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        "coordinate_system_repository_and_survey_area_preparation;vector_raster_import_and_quality_validation;remote_sensing_preprocessing_and_thematic_interpretation",
        "desktop_shell.workspace;task_scheduler;project_space"
    }
};

static const hala_gis_crs_workflow_contract_t s_workflows[] = {
    {
        "coordinate_system_repository_and_survey_area_preparation",
        "Coordinate System Repository And Survey Area Preparation",
        "crs_registry;survey_area_template;dem_layer_cache",
        "crs_registry;survey_area_template;dem_layer_cache",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "vector_raster_import_and_quality_validation",
        "Vector Raster Import And Quality Validation",
        "crs_registry;survey_area_template;dem_layer_cache",
        "crs_registry;dem_layer_cache",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "Remote Sensing Preprocessing And Thematic Interpretation",
        "crs_registry;survey_area_template;remote_sensing_task_sheet;dem_layer_cache",
        "remote_sensing_task_sheet;dem_layer_cache",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const hala_gis_crs_acceptance_gate_t s_acceptance_gates[] = {
    {
        "survey_horizontal_datum_consistency",
        HALA_GIS_CRS_GATE_SURVEYING_PRECISION,
        "max_horizontal_rmse",
        "<=",
        0.02,
        "m",
        "acceptance_samples/national_survey_control_pack;coordinate_reference_assets/crs_registry/cgcs2000_geographic"
    },
    {
        "survey_vertical_datum_consistency",
        HALA_GIS_CRS_GATE_SURVEYING_PRECISION,
        "max_vertical_rmse",
        "<=",
        0.05,
        "m",
        "acceptance_samples/national_survey_control_pack;terrain_assets/dem_layer_cache/national_survey"
    },
    {
        "vector_raster_overlay_correctness",
        HALA_GIS_CRS_GATE_SPATIAL_CORRECTNESS,
        "max_overlay_area_mismatch_ratio",
        "<=",
        1.0e-6,
        "ratio",
        "acceptance_samples/vector_raster_overlay_pack;coordinate_reference_assets/crs_registry/archive_digest_v1"
    },
    {
        "large_imagery_throughput",
        HALA_GIS_CRS_GATE_IMAGERY_THROUGHPUT_MEMORY,
        "normalized_throughput_to_frozen_baseline",
        ">=",
        1.0,
        "baseline_ratio",
        "performance_profiles/imagery_frozen_cpu_baseline;remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block"
    },
    {
        "large_imagery_peak_memory",
        HALA_GIS_CRS_GATE_IMAGERY_THROUGHPUT_MEMORY,
        "peak_memory_bytes_per_input_pixel",
        "<=",
        96.0,
        "bytes_per_pixel",
        "performance_profiles/imagery_frozen_cpu_baseline;terrain_assets/dem_layer_cache/remote_sensing"
    },
    {
        "diagnostic_trace_completeness",
        HALA_GIS_CRS_GATE_DIAGNOSTIC_COMPLETENESS,
        "required_trace_fields_coverage",
        ">=",
        1.0,
        "ratio",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block;remote_sensing_assets/task_sheets/rs_urban_road_network_update"
    },
    {
        "temporal_reference_trace_completeness",
        HALA_GIS_CRS_GATE_DIAGNOSTIC_COMPLETENESS,
        "temporal_reference_contract_coverage",
        ">=",
        1.0,
        "ratio",
        "survey_preparation_assets/templates/national_land_survey_topographic_mapping;remote_sensing_assets/task_sheets/rs_urban_road_network_update"
    }
};

static const hala_gis_crs_bridge_plan_t s_bridge_plans[] = {
    {
        "bridge_epsg_seed_reference",
        "Registry seed verification against external CRS definitions",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "Replace with a self-developed CRS seed compiler and archived compare digest pipeline.",
        "All public registry entries reproduce archived compare digests without external tables.",
        "coordinate_reference_assets/crs_registry/archive_digest_v1"
    },
    {
        "bridge_filegdb_boundary_probe",
        "FileGDB metadata boundary sampling for import diagnostics",
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        "Replace with a self-developed FileGDB boundary reader for version, unit, encoding, and precision declarations.",
        "Formal import boundary assets capture version, unit, encoding, and precision in public samples.",
        "import_boundary_samples/filegdb_precision_boundary"
    },
    {
        "bridge_grid_reference_sample",
        "Grid correction sample generation for internal validation",
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        "Replace with a self-developed grid correction executor and archived correction grids.",
        "Grid correction chain passes acceptance gates and exposes unified diagnostics.",
        "acceptance_samples/grid_correction_comparison_pack"
    }
};

static const hala_gis_crs_public_sample_t s_public_samples[] = {
    {
        "national_survey_control_pack",
        "National land survey and topographic mapping",
        "acceptance_samples/national_survey_control_pack",
        "Datum consistency and surveying precision baseline sample.",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "urban_navigation_change_pack",
        "Urban road network and traffic navigation",
        "acceptance_samples/urban_navigation_change_pack",
        "Road network alignment and coordinate change tracing sample.",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "vector_raster_overlay_pack",
        "Vector raster import and quality validation",
        "acceptance_samples/vector_raster_overlay_pack",
        "Vector raster overlay correctness baseline sample.",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "filegdb_precision_boundary",
        "Vector raster import and quality validation",
        "import_boundary_samples/filegdb_precision_boundary",
        "FileGDB import boundary sample freezing version, unit, encoding, and precision declarations.",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const hala_gis_crs_metric_observation_t s_frozen_acceptance_metrics[] = {
    { "max_horizontal_rmse", 0.018 },
    { "max_vertical_rmse", 0.032 },
    { "max_overlay_area_mismatch_ratio", 5.0e-7 },
    { "normalized_throughput_to_frozen_baseline", 1.06 },
    { "peak_memory_bytes_per_input_pixel", 84.0 },
    { "required_trace_fields_coverage", 1.0 },
    { "temporal_reference_contract_coverage", 1.0 }
};

static const hala_gis_crs_ellipsoid_t s_ellipsoids[] = {
    {
        "EPSG:4490",
        "CGCS2000",
        "GRS80_CGCS2000",
        6378137.0,
        298.257222101
    },
    {
        "EPSG:4326",
        "WGS84",
        "WGS84",
        6378137.0,
        298.257223563
    }
};

static const hala_gis_crs_grid_correction_offset_t s_grid_correction_offsets_114e_probe[] = {
    { 0.10, -0.05, 0.30 },
    { 0.20,  0.00, 0.40 },
    { 0.30,  0.05, 0.50 },
    { 0.15,  0.00, 0.35 },
    { 0.25,  0.05, 0.45 },
    { 0.35,  0.10, 0.55 },
    { 0.20,  0.05, 0.40 },
    { 0.30,  0.10, 0.50 },
    { 0.40,  0.15, 0.60 }
};

static const hala_gis_crs_grid_correction_grid_t s_grid_correction_grids[] = {
    {
        "grid_correction_internal_validation_probe",
        "EPSG:4326",
        "HALA:CGCS2000_GK_CM114E",
        "bilinear",
        "acceptance_samples/grid_correction_comparison_pack",
        "crs.pipeline.grid_correction",
        500000.0,
        4200000.0,
        1000.0,
        1000.0,
        3,
        3,
        HALA_GIS_CRS_ARRAY_COUNT(s_grid_correction_offsets_114e_probe),
        s_grid_correction_offsets_114e_probe
    }
};

static const hala_gis_crs_registry_entry_t s_registry_entries[] = {
    {
        "EPSG:4490",
        "CGCS2000 Geographic 2D",
        "EPSG",
        "CGCS2000",
        "geodetic",
        "ellipsoidal_lat_lon",
        "geodetic_identity;ellipsoid_forward_inverse",
        "degree",
        "China mainland",
        "CGCS2000_epoch_2000.0",
        "CN2000_HEIGHT",
        "coordinate_reference_assets/crs_registry/cgcs2000_geographic",
        "china_surveying",
        4490,
        2,
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        2000.0,
        0.02,
        1,
        1,
        0,
        1
    },
    {
        "HALA:CGCS2000_GK_CM114E",
        "CGCS2000 / Gauss-Kruger 3 Degree CM 114E",
        "HaLa",
        "CGCS2000",
        "projected",
        "east_north",
        "gauss_kruger_3deg_cm114e",
        "metre",
        "National survey 114E block",
        "CGCS2000_epoch_2000.0",
        "CN2000_HEIGHT",
        "coordinate_reference_assets/crs_registry/cgcs2000_gk_cm114e",
        "china_surveying",
        910114,
        2,
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        2000.0,
        0.01,
        1,
        1,
        1,
        1
    },
    {
        "EPSG:4326",
        "WGS 84 Geographic 2D",
        "EPSG",
        "WGS84",
        "geodetic",
        "ellipsoidal_lat_lon",
        "geodetic_identity;ellipsoid_forward_inverse",
        "degree",
        "Global",
        "WGS84_ensemble_dynamic",
        "EGM96",
        "coordinate_reference_assets/crs_registry/wgs84_geographic",
        "global_interop",
        4326,
        2,
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        1984.0,
        2.0,
        1,
        1,
        0,
        1
    },
    {
        "EPSG:3857",
        "WGS 84 / Pseudo-Mercator",
        "EPSG",
        "WGS84",
        "projected",
        "east_north",
        "web_mercator_spherical",
        "metre",
        "Global web mapping",
        "WGS84_ensemble_dynamic",
        "EGM96",
        "coordinate_reference_assets/crs_registry/web_mercator",
        "global_interop",
        3857,
        2,
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        1984.0,
        1.5,
        1,
        0,
        0,
        1
    }
};

static const hala_gis_crs_survey_area_template_t s_survey_area_templates[] = {
    {
        "national_land_survey_topographic_mapping",
        "National Land Survey And Topographic Mapping",
        "National land survey and topographic mapping",
        "coordinate_system_repository_and_survey_area_preparation",
        "HALA:CGCS2000_GK_CM114E",
        "CN2000_HEIGHT",
        "CGCS2000_epoch_2000.0",
        "source_observation_epoch_to_target_reference_epoch",
        "survey_preparation_assets/templates/national_land_survey_topographic_mapping",
        "desktop_shell.workspace;project_space",
        "GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB",
        "GeoPackage;GeoTIFF;COG;workspace_archive",
        "dem_cache_national_survey",
        "Freeze survey zone, datum, epoch, and import declarations before analysis begins.",
        "Shapefile=ESRI_Shape_3.x;FileGDB=10.x_boundary_probe",
        "horizontal=metre;angular=degree",
        "Shapefile=UTF-8 sidecar required;FileGDB=UTF-8 normalized",
        "coordinate_mm=0.001;attribute_decimal=6",
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        2000.0,
        1000.0,
        0.25,
        0.03
    },
    {
        "urban_road_network_navigation",
        "Urban Road Network And Traffic Navigation",
        "Urban road network and traffic navigation",
        "vector_raster_import_and_quality_validation",
        "EPSG:4490",
        "EGM96",
        "CGCS2000_epoch_2000.0",
        "source_observation_epoch_to_target_reference_epoch",
        "survey_preparation_assets/templates/urban_road_network_navigation",
        "desktop_shell.workspace;project_space",
        "GeoJSON;GeoPackage;GeoTIFF;COG;Shapefile;FileGDB",
        "GeoPackage;GeoJSON;COG;routing_workspace_archive",
        "dem_cache_urban_navigation",
        "Keep road geometry, imagery tiles, and route products traceable to the same CRS registry entry.",
        "Shapefile=ESRI_Shape_3.x;FileGDB=10.x_boundary_probe",
        "horizontal=metre;angular=degree",
        "Shapefile=UTF-8 sidecar required;FileGDB=UTF-8 normalized",
        "coordinate_mm=0.001;attribute_decimal=3",
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        2000.0,
        500.0,
        0.10,
        0.10
    },
    {
        "remote_sensing_interpretation_block",
        "Remote Sensing Interpretation Block",
        "Remote sensing preprocessing and thematic interpretation",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "EPSG:4490",
        "CN2000_HEIGHT",
        "CGCS2000_epoch_2000.0",
        "source_observation_epoch_to_target_reference_epoch",
        "survey_preparation_assets/templates/remote_sensing_interpretation_block",
        "desktop_shell.workspace;task_scheduler;project_space",
        "GeoTIFF;COG;GeoPackage",
        "GeoTIFF;COG;GeoPackage;report_archive",
        "dem_cache_remote_sensing",
        "Preserve source scene metadata, diagnostic chain, and version trace for every processing batch.",
        "GeoTIFF=TIFF_6.0;COG=COG_1.0;GeoPackage=OGC_1.3",
        "horizontal=metre;angular=degree",
        "GeoTIFF=UTF-8 metadata;GeoPackage=UTF-8 normalized",
        "elevation_m=0.01;radiometry_uint16=1",
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        2000.0,
        2000.0,
        0.50,
        0.20
    }
};

static const hala_gis_crs_dem_layer_level_t s_dem_levels_national_survey[] = {
    { 0, 0.5, 512, "bilinear", "nvme_hot" },
    { 1, 1.0, 512, "bilinear", "nvme_warm" },
    { 2, 2.0, 512, "cubic", "ssd_archive" },
    { 3, 5.0, 256, "average", "hdd_archive" }
};

static const hala_gis_crs_dem_layer_level_t s_dem_levels_urban_navigation[] = {
    { 0, 1.0, 512, "bilinear", "nvme_hot" },
    { 1, 2.0, 512, "cubic", "ssd_archive" },
    { 2, 4.0, 256, "average", "hdd_archive" }
};

static const hala_gis_crs_dem_layer_level_t s_dem_levels_remote_sensing[] = {
    { 0, 2.0, 512, "bilinear", "nvme_hot" },
    { 1, 4.0, 512, "cubic", "nvme_warm" },
    { 2, 8.0, 256, "average", "ssd_archive" },
    { 3, 16.0, 256, "average", "hdd_archive" }
};

static const hala_gis_crs_dem_layer_cache_t s_dem_layer_caches[] = {
    {
        "dem_cache_national_survey",
        "National Survey DEM Layer Cache",
        "national_land_survey_topographic_mapping",
        "HALA:CGCS2000_GK_CM114E",
        "terrain_assets/dem_layer_cache/national_survey",
        "desktop_shell.workspace;reporting.database;remote_sensing_preprocessing",
        "multilevel_pyramid_with_formal_workspace_archive",
        s_dem_levels_national_survey,
        HALA_GIS_CRS_ARRAY_COUNT(s_dem_levels_national_survey),
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        0.0,
        8848.0
    },
    {
        "dem_cache_urban_navigation",
        "Urban Navigation DEM Layer Cache",
        "urban_road_network_navigation",
        "EPSG:4490",
        "terrain_assets/dem_layer_cache/urban_navigation",
        "desktop_shell.workspace;routing.database;vector_raster_import",
        "multilevel_pyramid_with_hot_route_tiles",
        s_dem_levels_urban_navigation,
        HALA_GIS_CRS_ARRAY_COUNT(s_dem_levels_urban_navigation),
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        -30.0,
        2600.0
    },
    {
        "dem_cache_remote_sensing",
        "Remote Sensing DEM Layer Cache",
        "remote_sensing_interpretation_block",
        "EPSG:4490",
        "terrain_assets/dem_layer_cache/remote_sensing",
        "desktop_shell.workspace;task_scheduler;reporting.database",
        "multilevel_pyramid_with_batch_prefetch",
        s_dem_levels_remote_sensing,
        HALA_GIS_CRS_ARRAY_COUNT(s_dem_levels_remote_sensing),
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        -50.0,
        8848.0
    }
};

static const hala_gis_crs_metadata_field_t s_task_meta_national_survey[] = {
    { "scene_id", "GF7-20260315-114E-001" },
    { "sensor", "GF7_PMS" },
    { "acquisition_time", "2026-03-15T10:12:00Z" },
    { "declared_input_format", "GeoTIFF" },
    { "declared_output_products", "ortho_image;quality_report" },
    { "format_version_declaration", "GeoTIFF=TIFF_6.0;COG=COG_1.0" },
    { "unit_declaration", "metre" },
    { "encoding_declaration", "UTF-8 metadata" },
    { "precision_declaration", "coordinate_mm=0.001;pixel_uint16=1" },
    { "source_temporal_frame_id", "WGS84_ensemble_dynamic" },
    { "source_reference_epoch", "2026.203" },
    { "target_temporal_frame_id", "CGCS2000_epoch_2000.0" },
    { "target_reference_epoch", "2000.0" },
    { "temporal_reference_policy", "source_observation_epoch_to_target_reference_epoch" },
    { "baseline_reference", "acceptance_samples/national_survey_control_pack" }
};

static const hala_gis_crs_diagnostic_record_t s_task_diag_national_survey[] = {
    {
        "CRS_INPUT_DECLARED",
        "info",
        "Input scene CRS, unit, and source format are declared before execution.",
        "crs.input.declared"
    },
    {
        "CRS_GRID_PENDING",
        "warning",
        "Grid correction path is frozen as internal validation only during foundation freeze.",
        "crs.grid.pending"
    },
    {
        "CRS_TEMPORAL_REFERENCE_LOCK",
        "info",
        "Source observation epoch and target survey reference epoch are frozen before projection and resampling.",
        "crs.temporal.reference_lock"
    },
    {
        "CRS_CHAIN_TRACE",
        "info",
        "Execution chain records ellipsoid, seven-parameter comparison, projection, and resample steps.",
        "crs.chain.trace"
    }
};

static const hala_gis_crs_version_trace_t s_task_trace_national_survey[] = {
    {
        "hala.gis.crs.foundation.v1.0",
        "Foundation freeze baseline for ortho rectification task sheet.",
        "coordinate_reference_assets/crs_registry/archive_digest_v1",
        "2026-03-18"
    },
    {
        "hala.gis.crs.foundation.v1.1",
        "Aligned with survey area template and DEM layer cache naming.",
        "survey_preparation_assets/templates/national_land_survey_topographic_mapping",
        "2026-03-19"
    },
    {
        "hala.gis.crs.foundation.v1.2",
        "Diagnostic tags and baseline references frozen for cross-module tracing.",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "2026-03-21"
    },
    {
        "hala.gis.crs.foundation.v1.3",
        "Temporal frame identifiers, reference epochs, and policy lock were frozen for cross-module replay.",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "2026-03-23"
    }
};

static const hala_gis_crs_metadata_field_t s_task_meta_urban_navigation[] = {
    { "scene_id", "ZY3-20260316-CITY-021" },
    { "sensor", "ZY3_NADIR" },
    { "acquisition_time", "2026-03-16T03:08:00Z" },
    { "declared_input_format", "COG" },
    { "declared_output_products", "road_change_set;quality_report" },
    { "format_version_declaration", "COG=COG_1.0;GeoPackage=OGC_1.3" },
    { "unit_declaration", "metre" },
    { "encoding_declaration", "UTF-8 metadata" },
    { "precision_declaration", "coordinate_mm=0.001;route_attribute_decimal=3" },
    { "source_temporal_frame_id", "WGS84_ensemble_dynamic" },
    { "source_reference_epoch", "2026.205" },
    { "target_temporal_frame_id", "CGCS2000_epoch_2000.0" },
    { "target_reference_epoch", "2000.0" },
    { "temporal_reference_policy", "source_observation_epoch_to_target_reference_epoch" },
    { "baseline_reference", "acceptance_samples/urban_navigation_change_pack" }
};

static const hala_gis_crs_diagnostic_record_t s_task_diag_urban_navigation[] = {
    {
        "CRS_ROUTE_ALIGNMENT",
        "info",
        "Road network change extraction is pinned to the registry entry selected by the survey template.",
        "crs.route.alignment"
    },
    {
        "CRS_PROJECTION_CHAIN",
        "info",
        "Projection pipeline benchmark key is attached for batch import replay.",
        "crs.projection.benchmark"
    },
    {
        "CRS_LOW_END_FALLBACK",
        "warning",
        "High-end hardware acceleration remains optional and must preserve the low-end fallback result.",
        "crs.hardware.fallback"
    },
    {
        "CRS_TEMPORAL_REFERENCE_LOCK",
        "info",
        "Road network update products freeze source scene epoch and target reference epoch before delta extraction.",
        "crs.temporal.reference_lock"
    },
    {
        "CRS_CHAIN_TRACE",
        "info",
        "Execution chain records scene metadata, projection replay, and routing delta products for cross-module tracing.",
        "crs.chain.trace"
    }
};

static const hala_gis_crs_version_trace_t s_task_trace_urban_navigation[] = {
    {
        "hala.gis.crs.foundation.v1.0",
        "Foundation freeze baseline for urban road network update task sheet.",
        "acceptance_samples/urban_navigation_change_pack",
        "2026-03-18"
    },
    {
        "hala.gis.crs.foundation.v1.1",
        "Template, cache, and report routing aligned with import validation workflow.",
        "survey_preparation_assets/templates/urban_road_network_navigation",
        "2026-03-20"
    },
    {
        "hala.gis.crs.foundation.v1.2",
        "Task sheet evidence anchor frozen for replay, diagnostics, and archive tracing.",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "2026-03-21"
    },
    {
        "hala.gis.crs.foundation.v1.3",
        "Temporal frame identifiers, reference epochs, and policy lock were frozen for routing replay.",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "2026-03-23"
    }
};

static const hala_gis_crs_remote_task_sheet_t s_remote_task_sheets[] = {
    {
        "rs_orthorectify_national_survey_block",
        "National Survey Ortho Rectification Bundle",
        "Remote sensing preprocessing and thematic interpretation",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "EPSG:4326",
        "HALA:CGCS2000_GK_CM114E",
        "GeoTIFF;COG",
        "GeoTIFF;COG;GeoPackage_report",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "dem_cache_national_survey",
        s_task_meta_national_survey,
        HALA_GIS_CRS_ARRAY_COUNT(s_task_meta_national_survey),
        s_task_diag_national_survey,
        HALA_GIS_CRS_ARRAY_COUNT(s_task_diag_national_survey),
        s_task_trace_national_survey,
        HALA_GIS_CRS_ARRAY_COUNT(s_task_trace_national_survey),
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        0.50
    },
    {
        "rs_urban_road_network_update",
        "Urban Road Network Change Update Bundle",
        "Remote sensing preprocessing and thematic interpretation",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "EPSG:4326",
        "EPSG:4490",
        "COG;GeoTIFF",
        "GeoPackage_change_set;COG;routing_report",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "dem_cache_urban_navigation",
        s_task_meta_urban_navigation,
        HALA_GIS_CRS_ARRAY_COUNT(s_task_meta_urban_navigation),
        s_task_diag_urban_navigation,
        HALA_GIS_CRS_ARRAY_COUNT(s_task_diag_urban_navigation),
        s_task_trace_urban_navigation,
        HALA_GIS_CRS_ARRAY_COUNT(s_task_trace_urban_navigation),
        HALA_GIS_CRS_SCHEMA_VERSION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        0.20
    }
};

static const hala_gis_crs_temporal_reference_contract_t s_temporal_reference_contracts[] = {
    {
        "survey_area_template::national_land_survey_topographic_mapping",
        "survey_area_template_target_reference",
        "survey_area_template",
        "national_land_survey_topographic_mapping",
        "coordinate_system_repository_and_survey_area_preparation",
        "National land survey and topographic mapping",
        "",
        "HALA:CGCS2000_GK_CM114E",
        "",
        "CGCS2000_epoch_2000.0",
        0.0,
        2000.0,
        0,
        "source_observation_epoch_to_target_reference_epoch",
        "national_land_survey_topographic_mapping",
        "dem_cache_national_survey",
        "survey_preparation_assets/templates/national_land_survey_topographic_mapping",
        "HALA:CGCS2000_GK_CM114E",
        "National land survey and topographic mapping",
        "template.target_temporal_frame",
        "desktop_shell.workspace;project_space",
        "aligned_with_registry"
    },
    {
        "survey_area_template::urban_road_network_navigation",
        "survey_area_template_target_reference",
        "survey_area_template",
        "urban_road_network_navigation",
        "vector_raster_import_and_quality_validation",
        "Urban road network and traffic navigation",
        "",
        "EPSG:4490",
        "",
        "CGCS2000_epoch_2000.0",
        0.0,
        2000.0,
        0,
        "source_observation_epoch_to_target_reference_epoch",
        "urban_road_network_navigation",
        "dem_cache_urban_navigation",
        "survey_preparation_assets/templates/urban_road_network_navigation",
        "EPSG:4490",
        "Urban road network and traffic navigation",
        "template.target_temporal_frame",
        "desktop_shell.workspace;project_space",
        "aligned_with_registry"
    },
    {
        "survey_area_template::remote_sensing_interpretation_block",
        "survey_area_template_target_reference",
        "survey_area_template",
        "remote_sensing_interpretation_block",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "Remote sensing preprocessing and thematic interpretation",
        "",
        "EPSG:4490",
        "",
        "CGCS2000_epoch_2000.0",
        0.0,
        2000.0,
        0,
        "source_observation_epoch_to_target_reference_epoch",
        "remote_sensing_interpretation_block",
        "dem_cache_remote_sensing",
        "survey_preparation_assets/templates/remote_sensing_interpretation_block",
        "EPSG:4490",
        "Remote sensing preprocessing and thematic interpretation",
        "template.target_temporal_frame",
        "desktop_shell.workspace;task_scheduler;project_space",
        "aligned_with_registry"
    },
    {
        "remote_sensing_task_sheet::rs_orthorectify_national_survey_block",
        "remote_task_sheet_temporal_trace",
        "remote_sensing_task_sheet",
        "rs_orthorectify_national_survey_block",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "Remote sensing preprocessing and thematic interpretation",
        "EPSG:4326",
        "HALA:CGCS2000_GK_CM114E",
        "WGS84_ensemble_dynamic",
        "CGCS2000_epoch_2000.0",
        2026.203,
        2000.0,
        1,
        "source_observation_epoch_to_target_reference_epoch",
        "national_land_survey_topographic_mapping",
        "dem_cache_national_survey",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "HALA:CGCS2000_GK_CM114E",
        "Remote sensing preprocessing and thematic interpretation",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "desktop_shell.workspace;task_scheduler;project_space",
        "aligned_with_registry_and_template"
    },
    {
        "remote_sensing_task_sheet::rs_urban_road_network_update",
        "remote_task_sheet_temporal_trace",
        "remote_sensing_task_sheet",
        "rs_urban_road_network_update",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "Remote sensing preprocessing and thematic interpretation",
        "EPSG:4326",
        "EPSG:4490",
        "WGS84_ensemble_dynamic",
        "CGCS2000_epoch_2000.0",
        2026.205,
        2000.0,
        1,
        "source_observation_epoch_to_target_reference_epoch",
        "urban_road_network_navigation",
        "dem_cache_urban_navigation",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "EPSG:4490",
        "Remote sensing preprocessing and thematic interpretation",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "desktop_shell.workspace;task_scheduler;project_space",
        "aligned_with_registry_and_template"
    }
};

static const hala_gis_crs_execution_chain_t s_execution_chains[] = {
    {
        "projection_pipeline_national_survey_mainline",
        "National Survey Projection Pipeline Mainline",
        "projection_pipeline_evaluation",
        "projection_pipeline",
        "remote_task_sheet",
        "rs_orthorectify_national_survey_block",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "EPSG:4326",
        "HALA:CGCS2000_GK_CM114E",
        "HALA:CGCS2000_GK_CM114E",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "acceptance_samples/national_survey_control_pack",
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block;"
        "coordinate_reference_assets/crs_registry/archive_digest_v1;"
        "terrain_assets/dem_layer_cache/national_survey",
        "crs.chain.trace;crs.pipeline.geodesic_projection;crs.input.declared",
        "reuse_runtime_error_model;reuse_scheduler_and_hardware_promotion",
        "",
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN,
        3,
        1,
        1,
        1,
        1
    },
    {
        "ellipsoid_geodesic_cgcs2000_mainline",
        "CGCS2000 Ellipsoid Forward Inverse Mainline",
        "ellipsoid_geodesic_mainline",
        "geodesic_mainline",
        "registry_compare_pair",
        "EPSG:4490::HALA:CGCS2000_GK_CM114E",
        "coordinate_system_repository_and_survey_area_preparation",
        "EPSG:4490",
        "HALA:CGCS2000_GK_CM114E",
        "china_surveying",
        "geodetic_identity;ellipsoid_forward_inverse",
        "acceptance_samples/national_survey_control_pack",
        "coordinate_reference_assets/crs_registry/cgcs2000_geographic;"
        "coordinate_reference_assets/crs_registry/archive_digest_v1;"
        "acceptance_samples/national_survey_control_pack",
        "crs.geodesic.inverse;crs.geodesic.forward;crs.pipeline.geodesic_projection",
        "reuse_runtime_error_model;reuse_numeric_solver_core",
        "",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        2,
        1,
        1,
        1,
        0
    },
    {
        "seven_parameter_urban_navigation_alignment",
        "Urban Navigation Seven Parameter Alignment Chain",
        "seven_parameter_chain",
        "seven_parameter",
        "remote_task_sheet",
        "rs_urban_road_network_update",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "EPSG:4326",
        "EPSG:4490",
        "acceptance_samples/urban_navigation_change_pack",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "acceptance_samples/urban_navigation_change_pack",
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update;"
        "survey_preparation_assets/templates/urban_road_network_navigation;"
        "acceptance_samples/grid_correction_comparison_pack",
        "crs.chain.trace;crs.pipeline.seven_parameter;crs.route.alignment",
        "reuse_runtime_error_model;reuse_numeric_solver_core",
        "bridge_grid_reference_sample",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_FIRST_USABLE,
        3,
        1,
        1,
        1,
        0
    },
    {
        "grid_correction_internal_validation_probe",
        "Grid Correction Internal Validation Probe",
        "grid_correction_chain",
        "grid_correction",
        "bridge_plan",
        "bridge_grid_reference_sample",
        "vector_raster_import_and_quality_validation",
        "EPSG:4326",
        "HALA:CGCS2000_GK_CM114E",
        "acceptance_samples/grid_correction_comparison_pack",
        "crs.grid.pending",
        "acceptance_samples/grid_correction_comparison_pack",
        "acceptance_samples/grid_correction_comparison_pack;"
        "import_boundary_samples/filegdb_precision_boundary;"
        "remote_sensing_assets/task_sheets/rs_orthorectify_national_survey_block",
        "crs.grid.pending;crs.pipeline.grid_correction;crs.chain.trace",
        "reuse_runtime_error_model;reuse_numeric_solver_core;reuse_scheduler_and_hardware_promotion",
        "bridge_grid_reference_sample;bridge_filegdb_boundary_probe",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_CROSS_MODULE,
        4,
        1,
        0,
        1,
        0
    },
    {
        "hardware_promotion_imagery_performance_closure",
        "Imagery Hardware Promotion Performance Closure Chain",
        "hardware_promotion_evaluation",
        "hardware_promotion",
        "promotion_plan",
        "promote_hardware_paths",
        "remote_sensing_preprocessing_and_thematic_interpretation",
        "EPSG:4326",
        "HALA:CGCS2000_GK_CM114E",
        "performance_profiles/imagery_frozen_cpu_baseline",
        "crs.hardware.fallback",
        "performance_profiles/imagery_frozen_cpu_baseline",
        "performance_profiles/imagery_frozen_cpu_baseline;"
        "terrain_assets/dem_layer_cache/remote_sensing;"
        "remote_sensing_assets/task_sheets/rs_urban_road_network_update",
        "crs.hardware.fallback;crs.acceptance.imagery_throughput;crs.acceptance.imagery_peak_memory",
        "reuse_runtime_error_model;reuse_scheduler_and_hardware_promotion",
        "",
        HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION,
        HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE,
        HALA_GIS_CRS_STAGE_PERFORMANCE_CLOSURE,
        3,
        1,
        1,
        1,
        0
    }
};

static hala_obj_pool_t* s_snapshot_pool = (hala_obj_pool_t*)0;

static int s_is_non_empty(const char* value) {
    return value != (const char*)0 && value[0] != '\0';
}

static int s_streq(const char* a, const char* b) {
    if (!a || !b) {
        return 0;
    }
    return strcmp(a, b) == 0;
}

static int s_is_ascii_digit(char value) {
    return value >= '0' && value <= '9';
}

static int s_is_iso_date(const char* value) {
    size_t i;

    if (!s_is_non_empty(value) || strlen(value) != 10u) {
        return 0;
    }

    for (i = 0; i < 10u; ++i) {
        if (i == 4u || i == 7u) {
            if (value[i] != '-') {
                return 0;
            }
            continue;
        }
        if (!s_is_ascii_digit(value[i])) {
            return 0;
        }
    }

    return 1;
}

static int s_try_parse_double(const char* text, double* value) {
    char* end = (char*)0;
    double parsed;

    if (!s_is_non_empty(text)) {
        return 0;
    }

    parsed = strtod(text, &end);
    if (end == text || (end && *end != '\0') || !s_is_finite_number(parsed)) {
        return 0;
    }
    if (value) {
        *value = parsed;
    }
    return 1;
}

static int s_is_valid_diagnostic_severity(const char* severity) {
    return s_streq(severity, "info") ||
           s_streq(severity, "warning") ||
           s_streq(severity, "error");
}

static int s_is_power_of_two(int32_t value) {
    return value > 0 && (value & (value - 1)) == 0;
}

static int s_contains_token(const char* list, const char* token) {
    size_t token_len;
    const char* cursor;

    if (!s_is_non_empty(list) || !s_is_non_empty(token)) {
        return 0;
    }

    token_len = strlen(token);
    cursor = list;
    while ((cursor = strstr(cursor, token)) != (const char*)0) {
        const char left_ok = (cursor == list || cursor[-1] == ';');
        const char right_ok = (cursor[token_len] == '\0' || cursor[token_len] == ';');
        if (left_ok && right_ok) {
            return 1;
        }
        cursor += token_len;
    }

    return HALA_OK;
}

static hala_status_t s_append_token_list_item(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* token)
{
    HALA_CHECK_PTR(buf);
    HALA_CHECK_PTR(offset);
    if (!s_is_non_empty(token)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "token must be non-empty");
        return HALA_ERR_INVALID_ARG;
    }

    if (*offset > 0) {
        HALA_CHECK(s_appendf(buf, buf_size, offset, ";"));
    }
    return s_appendf(buf, buf_size, offset, "%s", token);
}

static hala_status_t s_append_unique_tokens_from_list(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* list)
{
    const char* cursor;

    HALA_CHECK_PTR(buf);
    HALA_CHECK_PTR(offset);
    if (!s_is_non_empty(list)) {
        return HALA_OK;
    }

    cursor = list;
    while (*cursor != '\0') {
        const char* end = strchr(cursor, ';');
        char token[HALA_GIS_CRS_ID_CAP];
        size_t len;

        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "token list item is malformed");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';

        if (!s_contains_token(buf, token)) {
            HALA_CHECK(s_append_token_list_item(buf, buf_size, offset, token));
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_require_non_empty(const char* value, const char* field_name) {
    if (s_is_non_empty(value)) {
        return HALA_OK;
    }
    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG, "%s must be non-empty", field_name);
    return HALA_ERR_INVALID_ARG;
}

static const char* s_task_sheet_latest_version_tag(const hala_gis_crs_remote_task_sheet_t* task_sheet) {
    if (!task_sheet ||
        !task_sheet->version_traces ||
        task_sheet->version_trace_count <= 0) {
        return HALA_GIS_CRS_VERSION_TAG;
    }
    if (s_is_non_empty(task_sheet->version_traces[task_sheet->version_trace_count - 1].version_tag)) {
        return task_sheet->version_traces[task_sheet->version_trace_count - 1].version_tag;
    }
    return HALA_GIS_CRS_VERSION_TAG;
}

static const hala_gis_crs_capability_t* s_capability_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_capabilities)) {
        return (const hala_gis_crs_capability_t*)0;
    }
    return &s_capabilities[index];
}

static const hala_gis_crs_shared_reuse_point_t* s_shared_reuse_point_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_shared_reuse_points)) {
        return (const hala_gis_crs_shared_reuse_point_t*)0;
    }
    return &s_shared_reuse_points[index];
}

static const hala_gis_crs_stage_delivery_t* s_stage_delivery_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries)) {
        return (const hala_gis_crs_stage_delivery_t*)0;
    }
    return &s_stage_deliveries[index];
}

static const hala_gis_crs_promotion_plan_t* s_promotion_plan_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans)) {
        return (const hala_gis_crs_promotion_plan_t*)0;
    }
    return &s_promotion_plans[index];
}

static const hala_gis_crs_reference_relation_t* s_reference_relation_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_reference_relations)) {
        return (const hala_gis_crs_reference_relation_t*)0;
    }
    return &s_reference_relations[index];
}

static const hala_gis_crs_formal_object_t* s_formal_object_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects)) {
        return (const hala_gis_crs_formal_object_t*)0;
    }
    return &s_formal_objects[index];
}

static const hala_gis_crs_workflow_contract_t* s_workflow_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_workflows)) {
        return (const hala_gis_crs_workflow_contract_t*)0;
    }
    return &s_workflows[index];
}

static const hala_gis_crs_acceptance_gate_t* s_gate_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates)) {
        return (const hala_gis_crs_acceptance_gate_t*)0;
    }
    return &s_acceptance_gates[index];
}

static const hala_gis_crs_bridge_plan_t* s_bridge_plan_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans)) {
        return (const hala_gis_crs_bridge_plan_t*)0;
    }
    return &s_bridge_plans[index];
}

static const hala_gis_crs_public_sample_t* s_public_sample_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_public_samples)) {
        return (const hala_gis_crs_public_sample_t*)0;
    }
    return &s_public_samples[index];
}

static const hala_gis_crs_registry_entry_t* s_registry_entry_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries)) {
        return (const hala_gis_crs_registry_entry_t*)0;
    }
    return &s_registry_entries[index];
}

static const hala_gis_crs_survey_area_template_t* s_template_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates)) {
        return (const hala_gis_crs_survey_area_template_t*)0;
    }
    return &s_survey_area_templates[index];
}

static const hala_gis_crs_remote_task_sheet_t* s_task_sheet_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets)) {
        return (const hala_gis_crs_remote_task_sheet_t*)0;
    }
    return &s_remote_task_sheets[index];
}

static const hala_gis_crs_temporal_reference_contract_t* s_temporal_reference_contract_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts)) {
        return (const hala_gis_crs_temporal_reference_contract_t*)0;
    }
    return &s_temporal_reference_contracts[index];
}

static const hala_gis_crs_dem_layer_cache_t* s_cache_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches)) {
        return (const hala_gis_crs_dem_layer_cache_t*)0;
    }
    return &s_dem_layer_caches[index];
}

static const hala_gis_crs_execution_chain_t* s_execution_chain_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains)) {
        return (const hala_gis_crs_execution_chain_t*)0;
    }
    return &s_execution_chains[index];
}

static const hala_gis_crs_grid_correction_grid_t* s_grid_correction_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_grid_correction_grids)) {
        return (const hala_gis_crs_grid_correction_grid_t*)0;
    }
    return &s_grid_correction_grids[index];
}

static const hala_gis_crs_metric_observation_t* s_frozen_metric_at(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics)) {
        return (const hala_gis_crs_metric_observation_t*)0;
    }
    return &s_frozen_acceptance_metrics[index];
}

static hala_status_t s_appendf(char* buf, size_t buf_size, size_t* offset, const char* fmt, ...) {
    int written;
    va_list args;

    if (!buf || !offset || !fmt || buf_size == 0 || *offset >= buf_size) {
        return HALA_ERR_INVALID_ARG;
    }

    va_start(args, fmt);
    written = vsnprintf(buf + *offset, buf_size - *offset, fmt, args);
    va_end(args);

    if (written < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if ((size_t)written >= buf_size - *offset) {
        buf[buf_size - 1] = '\0';
        return HALA_ERR_INVALID_ARG;
    }

    *offset += (size_t)written;
    return HALA_OK;
}

static int s_is_finite_number(double value) {
#ifdef HALA_MSVC
    return _finite(value) ? 1 : 0;
#else
    return isfinite(value) ? 1 : 0;
#endif
}

static double s_deg_to_rad(double value) {
    return value * (HALA_GIS_CRS_PI / 180.0);
}

static double s_rad_to_deg(double value) {
    return value * (180.0 / HALA_GIS_CRS_PI);
}

static double s_normalize_longitude_deg(double value) {
    while (value > 180.0) {
        value -= 360.0;
    }
    while (value <= -180.0) {
        value += 360.0;
    }
    return value;
}

static double s_normalize_azimuth_deg(double value) {
    while (value >= 360.0) {
        value -= 360.0;
    }
    while (value < 0.0) {
        value += 360.0;
    }
    return value;
}

static double s_normalize_delta_rad(double value) {
    while (value > HALA_GIS_CRS_PI) {
        value -= 2.0 * HALA_GIS_CRS_PI;
    }
    while (value < -HALA_GIS_CRS_PI) {
        value += 2.0 * HALA_GIS_CRS_PI;
    }
    return value;
}

static int32_t s_count_pipeline_steps(const char* pipeline) {
    int32_t count = 0;
    const char* cursor = pipeline;

    if (!s_is_non_empty(pipeline)) {
        return 0;
    }

    while (*cursor != '\0') {
        const char* next = strchr(cursor, ';');
        size_t len = next ? (size_t)(next - cursor) : strlen(cursor);
        if (len > 0U) {
            ++count;
        }
        if (!next) {
            break;
        }
        cursor = next + 1;
    }

    return count;
}

static const char* s_projection_trace_diagnostic_tag(
    int uses_geodesic,
    int uses_seven_parameter,
    int uses_grid_correction,
    int uses_projection)
{
    if (uses_grid_correction) {
        return "crs.pipeline.grid_correction";
    }
    if (uses_seven_parameter) {
        return "crs.pipeline.seven_parameter";
    }
    if (uses_geodesic && uses_projection) {
        return "crs.pipeline.geodesic_projection";
    }
    if (uses_projection) {
        return "crs.pipeline.projection_only";
    }
    if (uses_geodesic) {
        return "crs.pipeline.geodesic_only";
    }
    return "crs.pipeline.identity";
}

static int s_stage_is_at_least(hala_gis_crs_stage_t current, hala_gis_crs_stage_t required)
{
    return ((int32_t)current) >= ((int32_t)required);
}

static const hala_gis_crs_ellipsoid_t* s_find_ellipsoid_by_datum(const char* datum_id) {
    int32_t i;

    if (!s_is_non_empty(datum_id)) {
        return (const hala_gis_crs_ellipsoid_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_ellipsoids); ++i) {
        if (s_streq(s_ellipsoids[i].datum_id, datum_id)) {
            return &s_ellipsoids[i];
        }
    }

    return (const hala_gis_crs_ellipsoid_t*)0;
}

static hala_status_t s_lookup_geodesic_entry(
    const char* crs_id,
    const hala_gis_crs_registry_entry_t** entry,
    const hala_gis_crs_ellipsoid_t** ellipsoid)
{
    const hala_gis_crs_registry_entry_t* resolved_entry;
    const hala_gis_crs_ellipsoid_t* resolved_ellipsoid;

    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(ellipsoid);
    HALA_CHECK(s_require_non_empty(crs_id, "crs_id"));

    resolved_entry = s_find_registry_entry(crs_id);
    if (!resolved_entry) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG, "unknown CRS %s", crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(resolved_entry->coordinate_kind, "geodetic")) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "CRS %s must be geodetic for ellipsoid mainline evaluation",
                                crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!resolved_entry->supports_geodesic_mainline) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "CRS %s does not expose geodesic mainline support",
                                crs_id);
        return HALA_ERR_INVALID_ARG;
    }

    resolved_ellipsoid = s_find_ellipsoid_by_datum(resolved_entry->datum_id);
    if (!resolved_ellipsoid) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "datum %s does not have a frozen ellipsoid profile",
                                resolved_entry->datum_id);
        return HALA_ERR_INVALID_ARG;
    }

    *entry = resolved_entry;
    *ellipsoid = resolved_ellipsoid;
    return HALA_OK;
}

static const hala_gis_crs_registry_entry_t* s_find_registry_entry(const char* crs_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries); ++i) {
        if (s_streq(crs_id, s_registry_entries[i].crs_id)) {
            return &s_registry_entries[i];
        }
    }
    return (const hala_gis_crs_registry_entry_t*)0;
}

static const hala_gis_crs_survey_area_template_t* s_find_template(const char* template_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates); ++i) {
        if (s_streq(template_id, s_survey_area_templates[i].template_id)) {
            return &s_survey_area_templates[i];
        }
    }
    return (const hala_gis_crs_survey_area_template_t*)0;
}

static const hala_gis_crs_dem_layer_cache_t* s_find_cache(const char* cache_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches); ++i) {
        if (s_streq(cache_id, s_dem_layer_caches[i].cache_id)) {
            return &s_dem_layer_caches[i];
        }
    }
    return (const hala_gis_crs_dem_layer_cache_t*)0;
}

static const hala_gis_crs_remote_task_sheet_t* s_find_task_sheet(const char* task_sheet_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (s_streq(task_sheet_id, s_remote_task_sheets[i].task_sheet_id)) {
            return &s_remote_task_sheets[i];
        }
    }
    return (const hala_gis_crs_remote_task_sheet_t*)0;
}

static const hala_gis_crs_temporal_reference_contract_t* s_find_temporal_reference_contract(
    const char* contract_id)
{
    int32_t i;

    if (!s_is_non_empty(contract_id)) {
        return (const hala_gis_crs_temporal_reference_contract_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts); ++i) {
        if (s_streq(contract_id, s_temporal_reference_contracts[i].contract_id)) {
            return &s_temporal_reference_contracts[i];
        }
    }

    return (const hala_gis_crs_temporal_reference_contract_t*)0;
}

static const hala_gis_crs_temporal_reference_contract_t* s_find_temporal_reference_contract_for_owner(
    const char* owner_kind,
    const char* owner_id)
{
    int32_t i;

    if (!s_is_non_empty(owner_kind) || !s_is_non_empty(owner_id)) {
        return (const hala_gis_crs_temporal_reference_contract_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts); ++i) {
        if (s_streq(owner_kind, s_temporal_reference_contracts[i].owner_kind) &&
            s_streq(owner_id, s_temporal_reference_contracts[i].owner_id)) {
            return &s_temporal_reference_contracts[i];
        }
    }

    return (const hala_gis_crs_temporal_reference_contract_t*)0;
}

static const hala_gis_crs_workflow_contract_t* s_find_workflow(const char* workflow_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_workflows); ++i) {
        if (s_streq(workflow_id, s_workflows[i].workflow_id)) {
            return &s_workflows[i];
        }
    }
    return (const hala_gis_crs_workflow_contract_t*)0;
}

static const hala_gis_crs_capability_t* s_find_capability(const char* capability_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_capabilities); ++i) {
        if (s_streq(capability_id, s_capabilities[i].capability_id)) {
            return &s_capabilities[i];
        }
    }
    return (const hala_gis_crs_capability_t*)0;
}

static const hala_gis_crs_shared_reuse_point_t* s_find_shared_reuse_point(const char* reuse_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_shared_reuse_points); ++i) {
        if (s_streq(reuse_id, s_shared_reuse_points[i].reuse_id)) {
            return &s_shared_reuse_points[i];
        }
    }
    return (const hala_gis_crs_shared_reuse_point_t*)0;
}

static const hala_gis_crs_stage_delivery_t* s_find_stage_delivery(const char* delivery_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries); ++i) {
        if (s_streq(delivery_id, s_stage_deliveries[i].delivery_id)) {
            return &s_stage_deliveries[i];
        }
    }
    return (const hala_gis_crs_stage_delivery_t*)0;
}

static const hala_gis_crs_promotion_plan_t* s_find_promotion_plan(const char* promotion_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans); ++i) {
        if (s_streq(promotion_id, s_promotion_plans[i].promotion_id)) {
            return &s_promotion_plans[i];
        }
    }
    return (const hala_gis_crs_promotion_plan_t*)0;
}

static const hala_gis_crs_promotion_plan_t* s_find_promotion_plan_for_capability(
    const char* capability_id)
{
    int32_t i;

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans); ++i) {
        if (s_streq(capability_id, s_promotion_plans[i].capability_id)) {
            return &s_promotion_plans[i];
        }
    }

    return (const hala_gis_crs_promotion_plan_t*)0;
}

static const hala_gis_crs_reference_relation_t* s_find_reference_relation(const char* relation_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_reference_relations); ++i) {
        if (s_streq(relation_id, s_reference_relations[i].relation_id)) {
            return &s_reference_relations[i];
        }
    }
    return (const hala_gis_crs_reference_relation_t*)0;
}

static const hala_gis_crs_formal_object_t* s_find_formal_object(const char* object_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects); ++i) {
        if (s_streq(object_id, s_formal_objects[i].object_id)) {
            return &s_formal_objects[i];
        }
    }
    return (const hala_gis_crs_formal_object_t*)0;
}

static const hala_gis_crs_public_sample_t* s_find_public_sample_by_asset_path(
    const char* asset_path)
{
    int32_t i;

    if (!s_is_non_empty(asset_path)) {
        return (const hala_gis_crs_public_sample_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_public_samples); ++i) {
        if (s_streq(asset_path, s_public_samples[i].asset_path)) {
            return &s_public_samples[i];
        }
    }

    return (const hala_gis_crs_public_sample_t*)0;
}

static hala_status_t s_append_public_sample_ids_from_assets(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* asset_paths)
{
    const char* cursor;

    HALA_CHECK_PTR(buf);
    HALA_CHECK_PTR(offset);
    if (!s_is_non_empty(asset_paths)) {
        return HALA_OK;
    }

    cursor = asset_paths;
    while (*cursor != '\0') {
        const char* end = strchr(cursor, ';');
        char asset_path[HALA_GIS_CRS_LIST_CAP];
        size_t len;
        const hala_gis_crs_public_sample_t* sample;

        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(asset_path)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "public sample asset path item is malformed");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(asset_path, cursor, len);
        asset_path[len] = '\0';

        sample = s_find_public_sample_by_asset_path(asset_path);
        if (sample && !s_contains_token(buf, sample->sample_id)) {
            HALA_CHECK(s_append_token_list_item(buf,
                                                buf_size,
                                                offset,
                                                sample->sample_id));
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static const hala_gis_crs_execution_chain_t* s_find_execution_chain(const char* chain_id) {
    int32_t i;

    if (!s_is_non_empty(chain_id)) {
        return (const hala_gis_crs_execution_chain_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        if (s_streq(chain_id, s_execution_chains[i].chain_id)) {
            return &s_execution_chains[i];
        }
    }

    return (const hala_gis_crs_execution_chain_t*)0;
}

static const hala_gis_crs_execution_chain_t* s_find_execution_chain_for_route(
    const char* source_crs_id,
    const char* target_crs_id,
    const char* workflow_id)
{
    int32_t i;
    const hala_gis_crs_execution_chain_t* best = (const hala_gis_crs_execution_chain_t*)0;

    if (!s_is_non_empty(source_crs_id) ||
        !s_is_non_empty(target_crs_id) ||
        !s_is_non_empty(workflow_id)) {
        return (const hala_gis_crs_execution_chain_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        if (!s_streq(source_crs_id, s_execution_chains[i].source_crs_id) ||
            !s_streq(target_crs_id, s_execution_chains[i].target_crs_id) ||
            !s_streq(workflow_id, s_execution_chains[i].workflow_id)) {
            continue;
        }
        if (!best || s_execution_chains[i].step_count > best->step_count) {
            best = &s_execution_chains[i];
        }
    }

    return best;
}

static const hala_gis_crs_grid_correction_grid_t* s_find_grid_correction(const char* grid_id) {
    int32_t i;

    if (!s_is_non_empty(grid_id)) {
        return (const hala_gis_crs_grid_correction_grid_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_grid_correction_grids); ++i) {
        if (s_streq(grid_id, s_grid_correction_grids[i].grid_id)) {
            return &s_grid_correction_grids[i];
        }
    }

    return (const hala_gis_crs_grid_correction_grid_t*)0;
}

static const hala_gis_crs_acceptance_gate_t* s_find_acceptance_gate(const char* gate_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates); ++i) {
        if (s_streq(gate_id, s_acceptance_gates[i].gate_id)) {
            return &s_acceptance_gates[i];
        }
    }
    return (const hala_gis_crs_acceptance_gate_t*)0;
}

static const hala_gis_crs_metric_observation_t* s_find_frozen_metric(const char* metric_id) {
    return s_find_metric_observation(s_frozen_acceptance_metrics,
                                     HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics),
                                     metric_id);
}

static const hala_gis_crs_bridge_plan_t* s_find_bridge_plan(const char* bridge_id)
{
    int32_t i;

    if (!s_is_non_empty(bridge_id)) {
        return (const hala_gis_crs_bridge_plan_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans); ++i) {
        if (s_streq(bridge_id, s_bridge_plans[i].bridge_id)) {
            return &s_bridge_plans[i];
        }
    }

    return (const hala_gis_crs_bridge_plan_t*)0;
}

static int s_has_bridge_plan(const char* bridge_id)
{
    return s_find_bridge_plan(bridge_id) != (const hala_gis_crs_bridge_plan_t*)0;
}

static hala_status_t s_append_public_sample_ids_from_required_gates(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* gate_ids)
{
    const char* cursor;

    HALA_CHECK_PTR(buf);
    HALA_CHECK_PTR(offset);
    if (!s_is_non_empty(gate_ids)) {
        return HALA_OK;
    }

    cursor = gate_ids;
    while (*cursor != '\0') {
        const char* end = strchr(cursor, ';');
        char gate_id[HALA_GIS_CRS_ID_CAP];
        size_t len;
        const hala_gis_crs_acceptance_gate_t* gate;

        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(gate_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "required gate token is malformed");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(gate_id, cursor, len);
        gate_id[len] = '\0';

        gate = s_find_acceptance_gate(gate_id);
        if (gate) {
            HALA_CHECK(s_append_public_sample_ids_from_assets(buf,
                                                              buf_size,
                                                              offset,
                                                              gate->evidence_assets));
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_append_public_sample_ids_from_bridge_list(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const char* bridge_ids)
{
    const char* cursor;

    HALA_CHECK_PTR(buf);
    HALA_CHECK_PTR(offset);
    if (!s_is_non_empty(bridge_ids)) {
        return HALA_OK;
    }

    cursor = bridge_ids;
    while (*cursor != '\0') {
        const char* end = strchr(cursor, ';');
        char bridge_id[HALA_GIS_CRS_ID_CAP];
        size_t len;
        const hala_gis_crs_bridge_plan_t* bridge;

        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(bridge_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "bridge dependency token is malformed");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(bridge_id, cursor, len);
        bridge_id[len] = '\0';

        bridge = s_find_bridge_plan(bridge_id);
        if (bridge) {
            HALA_CHECK(s_append_public_sample_ids_from_assets(buf,
                                                              buf_size,
                                                              offset,
                                                              bridge->validation_reference));
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static const hala_gis_crs_metric_observation_t* s_find_metric_observation(
    const hala_gis_crs_metric_observation_t* observations,
    int32_t observation_count,
    const char* metric_id)
{
    int32_t i;

    if (!observations || observation_count <= 0 || !s_is_non_empty(metric_id)) {
        return (const hala_gis_crs_metric_observation_t*)0;
    }

    for (i = 0; i < observation_count; ++i) {
        if (s_streq(observations[i].metric_id, metric_id)) {
            return &observations[i];
        }
    }

    return (const hala_gis_crs_metric_observation_t*)0;
}

static int s_has_reference_profile(const char* profile_id)
{
    int32_t i;

    if (!s_is_non_empty(profile_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_reference_profiles); ++i) {
        if (s_streq(profile_id, s_reference_profiles[i])) {
            return 1;
        }
    }

    return 0;
}

static int s_has_runtime_alignment(const char* alignment_id)
{
    int32_t i;

    if (!s_is_non_empty(alignment_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_runtime_alignment); ++i) {
        if (s_streq(alignment_id, s_runtime_alignment[i])) {
            return 1;
        }
    }

    return 0;
}

static const hala_gis_crs_acceptance_gate_t* s_find_acceptance_gate_by_metric_id(
    const char* metric_id)
{
    int32_t i;

    if (!s_is_non_empty(metric_id)) {
        return (const hala_gis_crs_acceptance_gate_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates); ++i) {
        if (s_streq(metric_id, s_acceptance_gates[i].metric_id)) {
            return &s_acceptance_gates[i];
        }
    }

    return (const hala_gis_crs_acceptance_gate_t*)0;
}

static int32_t s_count_execution_chains_for_capability_internal(const char* capability_id)
{
    int32_t i;
    int32_t count = 0;

    if (!s_is_non_empty(capability_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        if (s_streq(capability_id, s_execution_chains[i].capability_id)) {
            count += 1;
        }
    }

    return count;
}

static int32_t s_count_execution_chains_for_workflow_internal(const char* workflow_id)
{
    int32_t i;
    int32_t count = 0;

    if (!s_is_non_empty(workflow_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        if (s_streq(workflow_id, s_execution_chains[i].workflow_id)) {
            count += 1;
        }
    }

    return count;
}

static int32_t s_count_temporal_reference_contracts_for_workflow_internal(const char* workflow_id)
{
    int32_t i;
    int32_t count = 0;

    if (!s_is_non_empty(workflow_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts); ++i) {
        if (s_streq(workflow_id, s_temporal_reference_contracts[i].workflow_id)) {
            count += 1;
        }
    }

    return count;
}

static const hala_gis_crs_temporal_reference_contract_t* s_temporal_reference_contract_for_workflow_at(
    const char* workflow_id,
    int32_t index)
{
    int32_t i;
    int32_t seen = 0;

    if (!s_is_non_empty(workflow_id) || index < 0) {
        return (const hala_gis_crs_temporal_reference_contract_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts); ++i) {
        if (!s_streq(workflow_id, s_temporal_reference_contracts[i].workflow_id)) {
            continue;
        }
        if (seen == index) {
            return &s_temporal_reference_contracts[i];
        }
        seen += 1;
    }

    return (const hala_gis_crs_temporal_reference_contract_t*)0;
}

static int32_t s_count_task_trace_reports_for_workflow_internal(const char* workflow_id)
{
    int32_t i;
    int32_t count = 0;

    if (!s_is_non_empty(workflow_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (s_streq(workflow_id, s_remote_task_sheets[i].workflow_id)) {
            count += 1;
        }
    }

    return count;
}

static const hala_gis_crs_remote_task_sheet_t* s_task_trace_report_for_workflow_at(
    const char* workflow_id,
    int32_t index)
{
    int32_t i;
    int32_t seen = 0;

    if (!s_is_non_empty(workflow_id) || index < 0) {
        return (const hala_gis_crs_remote_task_sheet_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (!s_streq(workflow_id, s_remote_task_sheets[i].workflow_id)) {
            continue;
        }
        if (seen == index) {
            return &s_remote_task_sheets[i];
        }
        seen += 1;
    }

    return (const hala_gis_crs_remote_task_sheet_t*)0;
}

static const hala_gis_crs_execution_chain_t* s_execution_chain_for_workflow_at(
    const char* workflow_id,
    int32_t index)
{
    int32_t i;
    int32_t seen = 0;

    if (!s_is_non_empty(workflow_id) || index < 0) {
        return (const hala_gis_crs_execution_chain_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        if (!s_streq(workflow_id, s_execution_chains[i].workflow_id)) {
            continue;
        }
        if (seen == index) {
            return &s_execution_chains[i];
        }
        seen += 1;
    }

    return (const hala_gis_crs_execution_chain_t*)0;
}

static const hala_gis_crs_execution_chain_t* s_execution_chain_for_capability_at(
    const char* capability_id,
    int32_t index)
{
    int32_t i;
    int32_t seen = 0;

    if (!s_is_non_empty(capability_id) || index < 0) {
        return (const hala_gis_crs_execution_chain_t*)0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        if (!s_streq(capability_id, s_execution_chains[i].capability_id)) {
            continue;
        }
        if (seen == index) {
            return &s_execution_chains[i];
        }
        seen += 1;
    }

    return (const hala_gis_crs_execution_chain_t*)0;
}

static hala_status_t s_validate_runtime_alignment_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;

    HALA_CHECK(s_require_non_empty(list, field_name));

    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s contains an invalid runtime alignment token for %s",
                                    field_name,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        if (!s_has_runtime_alignment(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s token %s is unknown for %s",
                                    field_name,
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_validate_shared_reuse_point_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;

    HALA_CHECK(s_require_non_empty(list, field_name));

    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s contains an invalid reuse token for %s",
                                    field_name,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        if (!s_find_shared_reuse_point(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s token %s is unknown for %s",
                                    field_name,
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_validate_bridge_plan_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;

    if (!s_is_non_empty(list)) {
        return HALA_OK;
    }

    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s contains an invalid bridge token for %s",
                                    field_name,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        if (!s_has_bridge_plan(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s token %s is unknown for %s",
                                    field_name,
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_validate_acceptance_gate_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;

    HALA_CHECK(s_require_non_empty(list, field_name));

    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s contains an invalid gate token for %s",
                                    field_name,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        if (!s_find_acceptance_gate(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s token %s is unknown for %s",
                                    field_name,
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static const char* s_gate_diagnostic_tag(const char* gate_id) {
    if (s_streq(gate_id, "survey_horizontal_datum_consistency")) {
        return "crs.acceptance.survey_horizontal";
    }
    if (s_streq(gate_id, "survey_vertical_datum_consistency")) {
        return "crs.acceptance.survey_vertical";
    }
    if (s_streq(gate_id, "vector_raster_overlay_correctness")) {
        return "crs.acceptance.overlay_correctness";
    }
    if (s_streq(gate_id, "large_imagery_throughput")) {
        return "crs.acceptance.imagery_throughput";
    }
    if (s_streq(gate_id, "large_imagery_peak_memory")) {
        return "crs.acceptance.imagery_peak_memory";
    }
    if (s_streq(gate_id, "diagnostic_trace_completeness")) {
        return "crs.acceptance.trace_completeness";
    }
    if (s_streq(gate_id, "temporal_reference_trace_completeness")) {
        return "crs.acceptance.temporal_reference";
    }
    return "crs.acceptance.unknown";
}

static hala_status_t s_metric_meets_comparator(
    const char* comparator,
    double observed_value,
    double threshold,
    int32_t* passed)
{
    HALA_CHECK_PTR(comparator);
    HALA_CHECK_PTR(passed);

    if (s_streq(comparator, "<=")) {
        *passed = observed_value <= threshold;
        return HALA_OK;
    }
    if (s_streq(comparator, ">=")) {
        *passed = observed_value >= threshold;
        return HALA_OK;
    }
    if (s_streq(comparator, "<")) {
        *passed = observed_value < threshold;
        return HALA_OK;
    }
    if (s_streq(comparator, ">")) {
        *passed = observed_value > threshold;
        return HALA_OK;
    }
    if (s_streq(comparator, "==")) {
        const double delta = observed_value - threshold;
        *passed = delta <= 1.0e-12 && delta >= -1.0e-12;
        return HALA_OK;
    }

    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                            "unsupported acceptance comparator %s",
                            comparator);
    return HALA_ERR_INVALID_ARG;
}

static hala_status_t s_build_promotion_readiness(
    const hala_gis_crs_promotion_plan_t* plan,
    hala_gis_crs_promotion_readiness_t* readiness)
{
    const hala_gis_crs_capability_t* capability;
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;
    size_t required_offset = 0;
    size_t passed_offset = 0;
    size_t missing_offset = 0;
    size_t bridge_offset = 0;
    size_t chain_offset = 0;
    size_t blocking_offset = 0;
    int32_t i;
    int32_t chain_count = 0;

    HALA_CHECK_PTR(plan);
    HALA_CHECK_PTR(readiness);

    memset(readiness, 0, sizeof(*readiness));
    capability = s_find_capability(plan->capability_id);
    readiness->promotion_id = plan->promotion_id;
    readiness->capability_id = plan->capability_id;
    readiness->display_name = capability ? capability->display_name : plan->capability_id;
    readiness->current_commitment = plan->current_commitment;
    readiness->target_commitment = plan->target_commitment;
    readiness->promotion_stage = plan->promotion_stage;
    readiness->stage_requirement_satisfied =
        s_stage_is_at_least(HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN, plan->promotion_stage);

    {
        const int written = snprintf(readiness->evidence_assets,
                                     sizeof(readiness->evidence_assets),
                                     "%s",
                                     plan->evidence_assets ? plan->evidence_assets : "");
        if (written < 0 || (size_t)written >= sizeof(readiness->evidence_assets)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion evidence assets overflow for %s",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
    }

    cursor = plan->required_gates ? plan->required_gates : "";
    while (*cursor != '\0') {
        const hala_gis_crs_acceptance_gate_t* gate;
        const hala_gis_crs_metric_observation_t* observation;
        int32_t passed = 0;

        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion plan %s contains invalid required gate token",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        HALA_CHECK(s_append_token_list_item(readiness->required_gate_ids,
                                            sizeof(readiness->required_gate_ids),
                                            &required_offset,
                                            token));

        gate = s_find_acceptance_gate(token);
        observation = gate ? s_find_frozen_metric(gate->metric_id) : (const hala_gis_crs_metric_observation_t*)0;
        if (gate && observation) {
            HALA_CHECK(s_metric_meets_comparator(gate->comparator,
                                                 observation->value,
                                                 gate->threshold,
                                                 &passed));
        }

        if (passed) {
            HALA_CHECK(s_append_token_list_item(readiness->passed_gate_ids,
                                                sizeof(readiness->passed_gate_ids),
                                                &passed_offset,
                                                token));
        } else {
            HALA_CHECK(s_append_token_list_item(readiness->missing_gate_ids,
                                                sizeof(readiness->missing_gate_ids),
                                                &missing_offset,
                                                token));
        }

        cursor = *end == '\0' ? end : end + 1;
    }

    readiness->all_chains_compare_ready = 1;
    readiness->all_chains_archive_ready = 1;
    readiness->all_chains_trace_ready = 1;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        const hala_gis_crs_execution_chain_t* chain = &s_execution_chains[i];
        const char* bridge_cursor;
        if (!s_streq(chain->capability_id, plan->capability_id)) {
            continue;
        }

        chain_count += 1;
        HALA_CHECK(s_append_token_list_item(readiness->chain_ids,
                                            sizeof(readiness->chain_ids),
                                            &chain_offset,
                                            chain->chain_id));
        if (!chain->compare_ready) {
            readiness->all_chains_compare_ready = 0;
        }
        if (!chain->archive_ready) {
            readiness->all_chains_archive_ready = 0;
        }
        if (!chain->trace_ready) {
            readiness->all_chains_trace_ready = 0;
        }

        bridge_cursor = chain->bridge_dependencies;
        while (bridge_cursor && *bridge_cursor != '\0') {
            const char* bridge_end = strchr(bridge_cursor, ';');
            if (!bridge_end) {
                bridge_end = bridge_cursor + strlen(bridge_cursor);
            }
            len = (size_t)(bridge_end - bridge_cursor);
            if (len == 0 || len >= sizeof(token)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "execution chain %s contains invalid bridge dependency token",
                                        chain->chain_id);
                return HALA_ERR_INVALID_ARG;
            }
            memcpy(token, bridge_cursor, len);
            token[len] = '\0';
            if (!s_contains_token(readiness->bridge_dependency_ids, token)) {
                HALA_CHECK(s_append_token_list_item(readiness->bridge_dependency_ids,
                                                    sizeof(readiness->bridge_dependency_ids),
                                                    &bridge_offset,
                                                    token));
            }
            bridge_cursor = *bridge_end == '\0' ? bridge_end : bridge_end + 1;
        }
    }

    if (chain_count == 0) {
        readiness->all_chains_compare_ready = 0;
        readiness->all_chains_archive_ready = 0;
        readiness->all_chains_trace_ready = 0;
    }

    readiness->blocking_reasons[0] = '\0';
    if (!readiness->stage_requirement_satisfied) {
        HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                            sizeof(readiness->blocking_reasons),
                                            &blocking_offset,
                                            "stage_gate"));
    }
    if (readiness->missing_gate_ids[0] != '\0') {
        HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                            sizeof(readiness->blocking_reasons),
                                            &blocking_offset,
                                            "acceptance_gates"));
    }
    if (chain_count == 0) {
        HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                            sizeof(readiness->blocking_reasons),
                                            &blocking_offset,
                                            "execution_chain_contracts"));
    } else {
        if (!readiness->all_chains_compare_ready) {
            HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                                sizeof(readiness->blocking_reasons),
                                                &blocking_offset,
                                                "compare_ready"));
        }
        if (!readiness->all_chains_archive_ready) {
            HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                                sizeof(readiness->blocking_reasons),
                                                &blocking_offset,
                                                "archive_ready"));
        }
        if (!readiness->all_chains_trace_ready) {
            HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                                sizeof(readiness->blocking_reasons),
                                                &blocking_offset,
                                                "trace_ready"));
        }
    }
    if (readiness->bridge_dependency_ids[0] != '\0') {
        HALA_CHECK(s_append_token_list_item(readiness->blocking_reasons,
                                            sizeof(readiness->blocking_reasons),
                                            &blocking_offset,
                                            "external_bridges"));
    }

    readiness->ready_for_promotion = blocking_offset == 0 ? 1 : 0;
    if (!readiness->stage_requirement_satisfied) {
        const char* stage_name = hala_gis_crs_stage_name(plan->promotion_stage);
        const int written = snprintf(readiness->next_action,
                                     sizeof(readiness->next_action),
                                     "Advance the topic to %s and keep the archived evidence chain intact.",
                                     stage_name ? stage_name : "target_stage");
        if (written < 0 || (size_t)written >= sizeof(readiness->next_action)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion next_action overflow for %s",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
    } else if (readiness->missing_gate_ids[0] != '\0') {
        const int written = snprintf(readiness->next_action,
                                     sizeof(readiness->next_action),
                                     "Close the remaining acceptance gates: %s",
                                     readiness->missing_gate_ids);
        if (written < 0 || (size_t)written >= sizeof(readiness->next_action)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion next_action overflow for %s",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
    } else if (readiness->bridge_dependency_ids[0] != '\0') {
        const int written = snprintf(readiness->next_action,
                                     sizeof(readiness->next_action),
                                     "Retire the remaining bridge plans: %s",
                                     readiness->bridge_dependency_ids);
        if (written < 0 || (size_t)written >= sizeof(readiness->next_action)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion next_action overflow for %s",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
    } else if (chain_count == 0 ||
               !readiness->all_chains_compare_ready ||
               !readiness->all_chains_archive_ready ||
               !readiness->all_chains_trace_ready) {
        const int written = snprintf(
            readiness->next_action,
            sizeof(readiness->next_action),
            "Freeze compare, archive, and trace surfaces for every execution chain.");
        if (written < 0 || (size_t)written >= sizeof(readiness->next_action)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion next_action overflow for %s",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
    } else {
        const int written = snprintf(readiness->next_action,
                                     sizeof(readiness->next_action),
                                     "Promote this capability to the public mainline.");
        if (written < 0 || (size_t)written >= sizeof(readiness->next_action)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion next_action overflow for %s",
                                    plan->promotion_id);
            return HALA_ERR_INVALID_ARG;
        }
    }

    return HALA_OK;
}

static hala_status_t s_build_capability_boundary(
    const hala_gis_crs_capability_t* capability,
    hala_gis_crs_capability_boundary_t* boundary)
{
    const hala_gis_crs_promotion_plan_t* promotion;
    hala_gis_crs_promotion_readiness_t readiness;
    size_t workflow_offset = 0;
    size_t chain_offset = 0;
    size_t gate_offset = 0;
    size_t evidence_offset = 0;
    size_t diagnostic_offset = 0;
    size_t reuse_offset = 0;
    size_t bridge_offset = 0;
    size_t bridge_exit_offset = 0;
    size_t integration_offset = 0;
    int32_t chain_count;
    int32_t i;
    int readiness_ready = 0;

    HALA_CHECK_PTR(capability);
    HALA_CHECK_PTR(boundary);

    memset(boundary, 0, sizeof(*boundary));
    boundary->capability_id = capability->capability_id;
    boundary->display_name = capability->display_name;
    boundary->commitment = capability->commitment;
    boundary->promised_surface =
        capability->commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE
            ? "public_workspace_contract"
            : "internal_validation_contract";
    boundary->promotion_stage = capability->promotion_stage;
    boundary->promotion_exit_condition = capability->status_note;
    boundary->boundary_status = "asset_contract_only";

    promotion = s_find_promotion_plan_for_capability(capability->capability_id);
    if (promotion) {
        boundary->promotion_stage = promotion->promotion_stage;
        boundary->promotion_exit_condition = promotion->exit_condition;
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->required_gate_ids,
                                                    sizeof(boundary->required_gate_ids),
                                                    &gate_offset,
                                                    promotion->required_gates));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->evidence_assets,
                                                    sizeof(boundary->evidence_assets),
                                                    &evidence_offset,
                                                    promotion->evidence_assets));
        HALA_CHECK(s_build_promotion_readiness(promotion, &readiness));
        readiness_ready = readiness.ready_for_promotion;
    }

    chain_count = s_count_execution_chains_for_capability_internal(capability->capability_id);
    boundary->public_mainline_ready =
        capability->commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE;

    for (i = 0; i < chain_count; ++i) {
        const hala_gis_crs_execution_chain_t* chain =
            s_execution_chain_for_capability_at(capability->capability_id, i);
        const hala_gis_crs_workflow_contract_t* workflow;
        hala_gis_crs_workflow_freeze_record_t workflow_record;
        const char* cursor;

        if (!chain) {
            continue;
        }

        HALA_CHECK(s_append_token_list_item(boundary->execution_chain_ids,
                                            sizeof(boundary->execution_chain_ids),
                                            &chain_offset,
                                            chain->chain_id));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->workflow_ids,
                                                    sizeof(boundary->workflow_ids),
                                                    &workflow_offset,
                                                    chain->workflow_id));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->evidence_assets,
                                                    sizeof(boundary->evidence_assets),
                                                    &evidence_offset,
                                                    chain->evidence_assets));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->diagnostic_tags,
                                                    sizeof(boundary->diagnostic_tags),
                                                    &diagnostic_offset,
                                                    chain->diagnostic_tags));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->shared_reuse_ids,
                                                    sizeof(boundary->shared_reuse_ids),
                                                    &reuse_offset,
                                                    chain->shared_reuse_ids));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->bridge_dependency_ids,
                                                    sizeof(boundary->bridge_dependency_ids),
                                                    &bridge_offset,
                                                    chain->bridge_dependencies));

        workflow = s_find_workflow(chain->workflow_id);
        if (!workflow) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "capability %s references unknown workflow %s",
                                    capability->capability_id,
                                    chain->workflow_id ? chain->workflow_id : "");
            return HALA_ERR_INVALID_ARG;
        }
        HALA_CHECK(s_init_workflow_freeze_record(workflow, &workflow_record));
        HALA_CHECK(s_append_unique_tokens_from_list(boundary->integration_targets,
                                                    sizeof(boundary->integration_targets),
                                                    &integration_offset,
                                                    workflow_record.integration_targets));

        if (!chain->public_mainline_ready) {
            boundary->public_mainline_ready = 0;
        }

        cursor = chain->bridge_dependencies ? chain->bridge_dependencies : "";
        while (*cursor != '\0') {
            const char* end = strchr(cursor, ';');
            char token[HALA_GIS_CRS_ID_CAP];
            char bridge_entry[HALA_GIS_CRS_LIST_CAP];
            size_t len;
            int written;
            const hala_gis_crs_bridge_plan_t* bridge_plan;

            if (!end) {
                end = cursor + strlen(cursor);
            }
            len = (size_t)(end - cursor);
            if (len == 0 || len >= sizeof(token)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "invalid bridge dependency token for capability %s",
                                        capability->capability_id);
                return HALA_ERR_INVALID_ARG;
            }
            memcpy(token, cursor, len);
            token[len] = '\0';

            bridge_plan = s_find_bridge_plan(token);
            if (bridge_plan) {
                written = snprintf(bridge_entry,
                                   sizeof(bridge_entry),
                                   "%s:%s",
                                   bridge_plan->bridge_id,
                                   bridge_plan->exit_condition);
                if (written < 0 || (size_t)written >= sizeof(bridge_entry)) {
                    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                            "bridge exit condition overflow for capability %s",
                                            capability->capability_id);
                    return HALA_ERR_INVALID_ARG;
                }
                if (!s_contains_token(boundary->bridge_exit_conditions, bridge_entry)) {
                    HALA_CHECK(s_append_token_list_item(boundary->bridge_exit_conditions,
                                                        sizeof(boundary->bridge_exit_conditions),
                                                        &bridge_exit_offset,
                                                        bridge_entry));
                }
            }

            cursor = (*end == ';') ? end + 1 : end;
        }
    }

    if (chain_count == 0) {
        boundary->public_mainline_ready =
            capability->commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE;
    } else if (readiness_ready) {
        boundary->public_mainline_ready = 1;
    }

    if (boundary->public_mainline_ready) {
        boundary->boundary_status = "public_mainline_frozen";
    } else if (promotion) {
        boundary->boundary_status = "internal_until_promotion_gates_close";
    }

    return HALA_OK;
}

static hala_status_t s_workspace_asset_init_for_asset(
    hala_gis_crs_object_type_t object_type,
    const char* object_id,
    hala_gis_crs_workspace_asset_t* asset)
{
    const hala_gis_crs_formal_object_t* formal_object;

    HALA_CHECK_PTR(asset);
    HALA_CHECK(s_require_non_empty(object_id, "object_id"));

    formal_object = s_find_formal_object(s_formal_object_id_from_type(object_type));
    if (!formal_object) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "formal object contract missing for workspace asset type %d",
                                (int)object_type);
        return HALA_ERR_INVALID_ARG;
    }

    memset(asset, 0, sizeof(*asset));
    asset->object_type = object_type;
    asset->object_id = object_id;

    switch (object_type) {
        case HALA_GIS_CRS_OBJECT_CRS_REGISTRY: {
            const hala_gis_crs_registry_entry_t* entry = s_find_registry_entry(object_id);
            if (!entry) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown CRS registry object %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            asset->display_name = entry->display_name;
            asset->asset_path = entry->asset_path;
            asset->commitment = entry->commitment;
            asset->reuse_workflows = formal_object->required_by_workflows;
            asset->integration_targets = formal_object->integration_targets;
            asset->compare_anchor = entry->comparison_group;
            asset->archive_scope = entry->comparison_group;
            asset->trace_anchor = entry->projection_pipeline;
            return HALA_OK;
        }
        case HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE: {
            const hala_gis_crs_survey_area_template_t* template_asset = s_find_template(object_id);
            if (!template_asset) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown survey area template %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            asset->display_name = template_asset->display_name;
            asset->asset_path = template_asset->asset_path;
            asset->commitment = template_asset->commitment;
            asset->reuse_workflows = template_asset->workflow_id;
            asset->integration_targets = template_asset->integration_targets;
            asset->compare_anchor = template_asset->default_horizontal_crs_id;
            asset->archive_scope = template_asset->scenario;
            asset->trace_anchor = template_asset->guidance_note;
            return HALA_OK;
        }
        case HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET: {
            const hala_gis_crs_remote_task_sheet_t* task_sheet = s_find_task_sheet(object_id);
            if (!task_sheet) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown remote sensing task sheet %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            asset->display_name = task_sheet->display_name;
            asset->asset_path = task_sheet->asset_path;
            asset->commitment = task_sheet->commitment;
            asset->reuse_workflows = task_sheet->workflow_id;
            asset->integration_targets = formal_object->integration_targets;
            asset->compare_anchor = task_sheet->target_crs_id;
            asset->archive_scope = task_sheet->scenario;
            asset->trace_anchor = (task_sheet->version_traces && task_sheet->version_trace_count > 0)
                                      ? task_sheet->version_traces[task_sheet->version_trace_count - 1].evidence_asset
                                      : task_sheet->asset_path;
            return HALA_OK;
        }
        case HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE: {
            const hala_gis_crs_dem_layer_cache_t* cache = s_find_cache(object_id);
            const hala_gis_crs_survey_area_template_t* template_asset;
            if (!cache) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown DEM layer cache %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            template_asset = s_find_template(cache->owning_template_id);
            asset->display_name = cache->display_name;
            asset->asset_path = cache->asset_path;
            asset->commitment = cache->commitment;
            asset->reuse_workflows = template_asset ? template_asset->workflow_id : formal_object->required_by_workflows;
            asset->integration_targets = formal_object->integration_targets;
            asset->compare_anchor = cache->crs_id;
            asset->archive_scope = cache->storage_policy;
            asset->trace_anchor = cache->consumers;
            return HALA_OK;
        }
        default:
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "unknown workspace asset object type %d",
                                    (int)object_type);
            return HALA_ERR_INVALID_ARG;
    }
}

static hala_status_t s_acceptance_gate_evaluate_from_gate(
    const hala_gis_crs_acceptance_gate_t* gate,
    double observed_value,
    hala_gis_crs_gate_evaluation_t* evaluation)
{
    HALA_CHECK_PTR(gate);
    HALA_CHECK_PTR(evaluation);

    memset(evaluation, 0, sizeof(*evaluation));
    evaluation->gate_id = gate->gate_id;
    evaluation->dimension = gate->dimension;
    evaluation->metric_id = gate->metric_id;
    evaluation->comparator = gate->comparator;
    evaluation->threshold = gate->threshold;
    evaluation->observed_value = observed_value;
    evaluation->unit = gate->unit;
    evaluation->evidence_assets = gate->evidence_assets;
    evaluation->diagnostic_tag = s_gate_diagnostic_tag(gate->gate_id);

    HALA_CHECK(s_metric_meets_comparator(gate->comparator,
                                         observed_value,
                                         gate->threshold,
                                         &evaluation->passed));
    return HALA_OK;
}
static int s_metadata_has_key(
    const hala_gis_crs_metadata_field_t* fields,
    int32_t count,
    const char* key)
{
    int32_t i;

    if (!fields || count <= 0 || !s_is_non_empty(key)) {
        return 0;
    }

    for (i = 0; i < count; ++i) {
        if (s_streq(fields[i].key, key)) {
            return 1;
        }
    }

    return 0;
}

static const char* s_metadata_value(
    const hala_gis_crs_metadata_field_t* fields,
    int32_t count,
    const char* key)
{
    int32_t i;

    if (!fields || count <= 0 || !s_is_non_empty(key)) {
        return (const char*)0;
    }

    for (i = 0; i < count; ++i) {
        if (s_streq(fields[i].key, key)) {
            return fields[i].value;
        }
    }

    return (const char*)0;
}

static int s_diagnostics_have_code(
    const hala_gis_crs_diagnostic_record_t* diagnostics,
    int32_t diagnostic_count,
    const char* code)
{
    int32_t i;

    if (!diagnostics || diagnostic_count <= 0 || !s_is_non_empty(code)) {
        return 0;
    }

    for (i = 0; i < diagnostic_count; ++i) {
        if (s_streq(diagnostics[i].code, code)) {
            return 1;
        }
    }

    return 0;
}

static int s_version_traces_have_evidence_asset(
    const hala_gis_crs_version_trace_t* traces,
    int32_t trace_count,
    const char* evidence_asset)
{
    int32_t i;

    if (!traces || trace_count <= 0 || !s_is_non_empty(evidence_asset)) {
        return 0;
    }

    for (i = 0; i < trace_count; ++i) {
        if (s_streq(traces[i].evidence_asset, evidence_asset)) {
            return 1;
        }
    }

    return 0;
}

static int s_declaration_has_key(const char* declaration_list, const char* key)
{
    size_t key_len;
    const char* cursor;

    if (!s_is_non_empty(declaration_list) || !s_is_non_empty(key)) {
        return 0;
    }

    key_len = strlen(key);
    cursor = declaration_list;
    while ((cursor = strstr(cursor, key)) != (const char*)0) {
        const char left_ok = (cursor == declaration_list || cursor[-1] == ';');
        const char right_ok = cursor[key_len] == '=';
        if (left_ok && right_ok) {
            return 1;
        }
        cursor += key_len;
    }

    return 0;
}

static int s_format_is_covered_in_foundation(const char* format_id)
{
    int32_t i;

    if (!s_is_non_empty(format_id)) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates); ++i) {
        if (s_contains_token(s_survey_area_templates[i].input_formats, format_id) ||
            s_contains_token(s_survey_area_templates[i].output_formats, format_id)) {
            return 1;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (s_contains_token(s_remote_task_sheets[i].source_formats, format_id)) {
            return 1;
        }
    }

    return 0;
}

static int s_task_sheet_temporal_contract_aligned(const hala_gis_crs_remote_task_sheet_t* task_sheet)
{
    const hala_gis_crs_registry_entry_t* source_entry;
    const hala_gis_crs_registry_entry_t* target_entry;
    const hala_gis_crs_dem_layer_cache_t* cache;
    const hala_gis_crs_survey_area_template_t* template_asset;
    const hala_gis_crs_temporal_reference_contract_t* task_contract;
    const hala_gis_crs_temporal_reference_contract_t* template_contract;
    const char* source_temporal_frame_id;
    const char* target_temporal_frame_id;
    const char* source_reference_epoch_text;
    const char* target_reference_epoch_text;
    const char* temporal_reference_policy;
    double source_reference_epoch;
    double target_reference_epoch;

    if (!task_sheet) {
        return 0;
    }

    source_entry = s_find_registry_entry(task_sheet->source_crs_id);
    target_entry = s_find_registry_entry(task_sheet->target_crs_id);
    cache = s_find_cache(task_sheet->dem_cache_id);
    template_asset = cache ? s_find_template(cache->owning_template_id) : (const hala_gis_crs_survey_area_template_t*)0;
    task_contract = s_find_temporal_reference_contract_for_owner("remote_sensing_task_sheet",
                                                                 task_sheet->task_sheet_id);
    template_contract = cache
        ? s_find_temporal_reference_contract_for_owner("survey_area_template", cache->owning_template_id)
        : (const hala_gis_crs_temporal_reference_contract_t*)0;
    if (!source_entry || !target_entry || !cache || !template_asset || !task_contract || !template_contract) {
        return 0;
    }
    if (!task_contract->has_source_reference_epoch) {
        return 0;
    }
    if (!s_streq(task_contract->source_crs_id, task_sheet->source_crs_id) ||
        !s_streq(task_contract->target_crs_id, task_sheet->target_crs_id) ||
        !s_streq(task_contract->linked_template_id, template_asset->template_id) ||
        !s_streq(task_contract->linked_dem_cache_id, cache->cache_id) ||
        !s_streq(task_contract->workflow_id, task_sheet->workflow_id) ||
        !s_streq(task_contract->alignment_status, "aligned_with_registry_and_template")) {
        return 0;
    }
    if (!s_streq(template_contract->owner_id, template_asset->template_id) ||
        !s_streq(template_contract->target_crs_id, template_asset->default_horizontal_crs_id) ||
        !s_streq(template_contract->linked_template_id, template_asset->template_id) ||
        !s_streq(template_contract->linked_dem_cache_id, cache->cache_id) ||
        !s_streq(template_contract->workflow_id, template_asset->workflow_id) ||
        !s_streq(template_contract->alignment_status, "aligned_with_registry") ||
        template_contract->has_source_reference_epoch) {
        return 0;
    }

    source_temporal_frame_id = s_metadata_value(task_sheet->metadata_fields,
                                                task_sheet->metadata_field_count,
                                                "source_temporal_frame_id");
    target_temporal_frame_id = s_metadata_value(task_sheet->metadata_fields,
                                                task_sheet->metadata_field_count,
                                                "target_temporal_frame_id");
    source_reference_epoch_text = s_metadata_value(task_sheet->metadata_fields,
                                                   task_sheet->metadata_field_count,
                                                   "source_reference_epoch");
    target_reference_epoch_text = s_metadata_value(task_sheet->metadata_fields,
                                                   task_sheet->metadata_field_count,
                                                   "target_reference_epoch");
    temporal_reference_policy = s_metadata_value(task_sheet->metadata_fields,
                                                 task_sheet->metadata_field_count,
                                                 "temporal_reference_policy");
    if (!s_is_non_empty(source_temporal_frame_id) ||
        !s_is_non_empty(target_temporal_frame_id) ||
        !s_is_non_empty(source_reference_epoch_text) ||
        !s_is_non_empty(target_reference_epoch_text) ||
        !s_is_non_empty(temporal_reference_policy)) {
        return 0;
    }
    if (!s_try_parse_double(source_reference_epoch_text, &source_reference_epoch) ||
        !s_try_parse_double(target_reference_epoch_text, &target_reference_epoch)) {
        return 0;
    }
    if (source_reference_epoch <= 0.0) {
        return 0;
    }
    if (!s_streq(source_temporal_frame_id, task_contract->source_temporal_frame_id) ||
        !s_streq(target_temporal_frame_id, task_contract->target_temporal_frame_id) ||
        !s_streq(temporal_reference_policy, task_contract->temporal_reference_policy)) {
        return 0;
    }
    if (fabs(source_reference_epoch - task_contract->source_reference_epoch) > HALA_GIS_CRS_EPOCH_TOL ||
        fabs(target_reference_epoch - task_contract->target_reference_epoch) > HALA_GIS_CRS_EPOCH_TOL) {
        return 0;
    }
    if (!s_streq(source_temporal_frame_id, source_entry->temporal_frame_id) ||
        !s_streq(target_temporal_frame_id, target_entry->temporal_frame_id) ||
        !s_streq(target_temporal_frame_id, template_asset->default_temporal_frame_id) ||
        !s_streq(target_temporal_frame_id, template_contract->target_temporal_frame_id) ||
        !s_streq(temporal_reference_policy, template_asset->temporal_reference_policy) ||
        !s_streq(temporal_reference_policy, template_contract->temporal_reference_policy)) {
        return 0;
    }
    if (fabs(target_reference_epoch - template_asset->default_reference_epoch) > HALA_GIS_CRS_EPOCH_TOL ||
        fabs(target_reference_epoch - target_entry->reference_epoch) > HALA_GIS_CRS_EPOCH_TOL ||
        fabs(target_reference_epoch - template_contract->target_reference_epoch) > HALA_GIS_CRS_EPOCH_TOL) {
        return 0;
    }

    return 1;
}

static int s_task_sheet_is_traceable(const hala_gis_crs_remote_task_sheet_t* task_sheet)
{
    hala_gis_crs_workspace_asset_t asset;
    int32_t i;
    static const char* const s_required_trace_metadata_keys[] = {
        "scene_id",
        "sensor",
        "acquisition_time",
        "declared_input_format",
        "declared_output_products",
        "format_version_declaration",
        "unit_declaration",
        "encoding_declaration",
        "precision_declaration",
        "source_temporal_frame_id",
        "source_reference_epoch",
        "target_temporal_frame_id",
        "target_reference_epoch",
        "temporal_reference_policy",
        "baseline_reference"
    };

    if (!task_sheet ||
        task_sheet->metadata_field_count <= 0 ||
        task_sheet->diagnostic_count <= 0 ||
        task_sheet->version_trace_count <= 0) {
        return 0;
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_required_trace_metadata_keys); ++i) {
        const char* value = s_metadata_value(task_sheet->metadata_fields,
                                             task_sheet->metadata_field_count,
                                             s_required_trace_metadata_keys[i]);
        if (!s_is_non_empty(value)) {
            return 0;
        }
    }
    if (!s_diagnostics_have_code(task_sheet->diagnostics,
                                 task_sheet->diagnostic_count,
                                 "CRS_CHAIN_TRACE")) {
        return 0;
    }
    if (!s_diagnostics_have_code(task_sheet->diagnostics,
                                 task_sheet->diagnostic_count,
                                 "CRS_TEMPORAL_REFERENCE_LOCK")) {
        return 0;
    }
    if (!s_is_non_empty(task_sheet->version_traces[task_sheet->version_trace_count - 1].version_tag) ||
        !s_is_non_empty(task_sheet->version_traces[task_sheet->version_trace_count - 1].evidence_asset) ||
        !s_is_non_empty(task_sheet->version_traces[task_sheet->version_trace_count - 1].recorded_at)) {
        return 0;
    }
    if (hala_gis_crs_workspace_asset_lookup(HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET,
                                            task_sheet->task_sheet_id,
                                            &asset) != HALA_OK) {
        return 0;
    }
    if (!s_task_sheet_temporal_contract_aligned(task_sheet)) {
        return 0;
    }
    return s_is_non_empty(asset.compare_anchor) &&
           s_is_non_empty(asset.archive_scope) &&
           s_is_non_empty(asset.trace_anchor);
}

static hala_status_t s_join_task_diagnostic_tags(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    char* buf,
    size_t buf_size)
{
    int32_t i;
    size_t offset = 0;

    HALA_CHECK_PTR(task_sheet);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    for (i = 0; i < task_sheet->diagnostic_count; ++i) {
        HALA_CHECK(s_append_token_list_item(buf,
                                            buf_size,
                                            &offset,
                                            task_sheet->diagnostics[i].diagnostic_tag));
    }

    return HALA_OK;
}

static hala_status_t s_join_task_version_tags(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    char* buf,
    size_t buf_size)
{
    int32_t i;
    size_t offset = 0;

    HALA_CHECK_PTR(task_sheet);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    for (i = 0; i < task_sheet->version_trace_count; ++i) {
        HALA_CHECK(s_append_token_list_item(buf,
                                            buf_size,
                                            &offset,
                                            task_sheet->version_traces[i].version_tag));
    }

    return HALA_OK;
}

static hala_status_t s_init_format_route_from_template(
    const hala_gis_crs_survey_area_template_t* template_asset,
    hala_gis_crs_format_route_t* route)
{
    int written;

    HALA_CHECK_PTR(template_asset);
    HALA_CHECK_PTR(route);

    memset(route, 0, sizeof(*route));
    written = snprintf(route->route_id,
                       sizeof(route->route_id),
                       "survey_area_template:%s",
                       template_asset->template_id);
    if (written < 0 || (size_t)written >= sizeof(route->route_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "format route id overflow for template %s",
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }

    route->route_kind = "survey_area_template";
    route->owner_id = template_asset->template_id;
    route->display_name = template_asset->display_name;
    route->workflow_id = template_asset->workflow_id;
    route->input_formats = template_asset->input_formats;
    route->output_formats = template_asset->output_formats;
    route->boundary_version_declaration = template_asset->boundary_version_declaration;
    route->boundary_unit_declaration = template_asset->boundary_unit_declaration;
    route->boundary_encoding_declaration = template_asset->boundary_encoding_declaration;
    route->boundary_precision_declaration = template_asset->boundary_precision_declaration;
    route->integration_targets = template_asset->integration_targets;
    route->compare_anchor = template_asset->default_horizontal_crs_id;
    route->baseline_reference = "";
    return HALA_OK;
}

static hala_status_t s_init_format_route_from_task_sheet(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    hala_gis_crs_format_route_t* route)
{
    hala_gis_crs_workspace_asset_t asset;
    int written;

    HALA_CHECK_PTR(task_sheet);
    HALA_CHECK_PTR(route);

    memset(route, 0, sizeof(*route));
    written = snprintf(route->route_id,
                       sizeof(route->route_id),
                       "remote_task_sheet:%s",
                       task_sheet->task_sheet_id);
    if (written < 0 || (size_t)written >= sizeof(route->route_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "format route id overflow for task sheet %s",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }

    route->route_kind = "remote_task_sheet";
    route->owner_id = task_sheet->task_sheet_id;
    route->display_name = task_sheet->display_name;
    route->workflow_id = task_sheet->workflow_id;
    route->input_formats = task_sheet->source_formats;
    route->output_formats = task_sheet->target_products;
    route->boundary_version_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                           task_sheet->metadata_field_count,
                                                           "format_version_declaration");
    route->boundary_unit_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                        task_sheet->metadata_field_count,
                                                        "unit_declaration");
    route->boundary_encoding_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                            task_sheet->metadata_field_count,
                                                            "encoding_declaration");
    route->boundary_precision_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                             task_sheet->metadata_field_count,
                                                             "precision_declaration");
    if (hala_gis_crs_workspace_asset_lookup(HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET,
                                            task_sheet->task_sheet_id,
                                            &asset) == HALA_OK) {
        route->integration_targets = asset.integration_targets;
    }
    route->compare_anchor = task_sheet->target_crs_id;
    route->baseline_reference = s_metadata_value(task_sheet->metadata_fields,
                                                 task_sheet->metadata_field_count,
                                                 "baseline_reference");
    return HALA_OK;
}

static hala_status_t s_init_task_trace_report(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    hala_gis_crs_task_trace_report_t* report)
{
    hala_gis_crs_workspace_asset_t asset;
    const hala_gis_crs_dem_layer_cache_t* cache;
    const hala_gis_crs_version_trace_t* latest_trace;

    HALA_CHECK_PTR(task_sheet);
    HALA_CHECK_PTR(report);

    memset(report, 0, sizeof(*report));
    latest_trace = task_sheet->version_trace_count > 0
                       ? &task_sheet->version_traces[task_sheet->version_trace_count - 1]
                       : (const hala_gis_crs_version_trace_t*)0;
    cache = s_find_cache(task_sheet->dem_cache_id);

    report->task_sheet_id = task_sheet->task_sheet_id;
    report->display_name = task_sheet->display_name;
    report->workflow_id = task_sheet->workflow_id;
    report->scenario = task_sheet->scenario;
    report->source_crs_id = task_sheet->source_crs_id;
    report->target_crs_id = task_sheet->target_crs_id;
    report->source_temporal_frame_id = s_metadata_value(task_sheet->metadata_fields,
                                                        task_sheet->metadata_field_count,
                                                        "source_temporal_frame_id");
    report->target_temporal_frame_id = s_metadata_value(task_sheet->metadata_fields,
                                                        task_sheet->metadata_field_count,
                                                        "target_temporal_frame_id");
    report->target_template_id = cache ? cache->owning_template_id : "";
    report->dem_cache_id = task_sheet->dem_cache_id;
    report->metadata_field_count = task_sheet->metadata_field_count;
    report->diagnostic_count = task_sheet->diagnostic_count;
    report->version_trace_count = task_sheet->version_trace_count;
    HALA_CHECK(s_join_task_diagnostic_tags(task_sheet,
                                           report->diagnostic_tags,
                                           sizeof(report->diagnostic_tags)));
    HALA_CHECK(s_join_task_version_tags(task_sheet,
                                        report->version_tags,
                                        sizeof(report->version_tags)));
    report->baseline_reference = s_metadata_value(task_sheet->metadata_fields,
                                                  task_sheet->metadata_field_count,
                                                  "baseline_reference");
    report->latest_version_tag = latest_trace ? latest_trace->version_tag : "";
    report->latest_evidence_asset = latest_trace ? latest_trace->evidence_asset : "";
    report->latest_recorded_at = latest_trace ? latest_trace->recorded_at : "";
    report->declared_input_format = s_metadata_value(task_sheet->metadata_fields,
                                                     task_sheet->metadata_field_count,
                                                     "declared_input_format");
    report->source_reference_epoch = s_metadata_value(task_sheet->metadata_fields,
                                                      task_sheet->metadata_field_count,
                                                      "source_reference_epoch");
    report->target_reference_epoch = s_metadata_value(task_sheet->metadata_fields,
                                                      task_sheet->metadata_field_count,
                                                      "target_reference_epoch");
    report->temporal_reference_policy = s_metadata_value(task_sheet->metadata_fields,
                                                         task_sheet->metadata_field_count,
                                                         "temporal_reference_policy");
    report->format_version_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                          task_sheet->metadata_field_count,
                                                          "format_version_declaration");
    report->unit_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                task_sheet->metadata_field_count,
                                                "unit_declaration");
    report->encoding_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                    task_sheet->metadata_field_count,
                                                    "encoding_declaration");
    report->precision_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                     task_sheet->metadata_field_count,
                                                     "precision_declaration");
    if (hala_gis_crs_workspace_asset_lookup(HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET,
                                            task_sheet->task_sheet_id,
                                            &asset) == HALA_OK) {
        report->compare_anchor = asset.compare_anchor;
        report->archive_scope = asset.archive_scope;
        report->trace_anchor = asset.trace_anchor;
        report->integration_targets = asset.integration_targets;
    }
    report->temporal_reference_aligned = s_task_sheet_temporal_contract_aligned(task_sheet);
    report->traceable = s_task_sheet_is_traceable(task_sheet);
    return HALA_OK;
}

static hala_status_t s_init_workflow_asset_bundle(
    const hala_gis_crs_workflow_contract_t* workflow,
    hala_gis_crs_workflow_asset_bundle_t* bundle)
{
    char present_required_objects[HALA_GIS_CRS_LIST_CAP];
    const char* cursor;
    int32_t asset_count = 0;
    int32_t i;
    int32_t all_assets_public_mainline = 1;
    size_t present_offset = 0;
    size_t required_offset = 0;
    size_t output_offset = 0;
    size_t asset_offset = 0;
    size_t compare_offset = 0;
    size_t archive_offset = 0;
    size_t trace_offset = 0;
    size_t integration_offset = 0;
    size_t missing_offset = 0;

    HALA_CHECK_PTR(workflow);
    HALA_CHECK_PTR(bundle);

    memset(bundle, 0, sizeof(*bundle));
    memset(present_required_objects, 0, sizeof(present_required_objects));

    bundle->workflow_id = workflow->workflow_id;
    bundle->display_name = workflow->display_name;
    HALA_CHECK(s_append_unique_tokens_from_list(bundle->required_objects,
                                                sizeof(bundle->required_objects),
                                                &required_offset,
                                                workflow->required_objects));
    HALA_CHECK(s_append_unique_tokens_from_list(bundle->output_objects,
                                                sizeof(bundle->output_objects),
                                                &output_offset,
                                                workflow->outputs));
    HALA_CHECK(hala_gis_crs_workflow_asset_count(workflow->workflow_id, &asset_count));

    for (i = 0; i < asset_count; ++i) {
        hala_gis_crs_workspace_asset_t asset;
        const char* formal_object_id;

        HALA_CHECK(hala_gis_crs_workflow_asset_get(workflow->workflow_id, i, &asset));
        formal_object_id = s_formal_object_id_from_type(asset.object_type);
        if (!s_is_non_empty(formal_object_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "workflow asset %s has unsupported object type %d",
                                    asset.object_id ? asset.object_id : "<unknown>",
                                    (int)asset.object_type);
            return HALA_ERR_INVALID_ARG;
        }

        HALA_CHECK(s_append_token_list_item(bundle->asset_ids,
                                            sizeof(bundle->asset_ids),
                                            &asset_offset,
                                            asset.object_id));
        HALA_CHECK(s_append_unique_tokens_from_list(present_required_objects,
                                                    sizeof(present_required_objects),
                                                    &present_offset,
                                                    formal_object_id));
        if (s_is_non_empty(asset.compare_anchor)) {
            HALA_CHECK(s_append_token_list_item(bundle->compare_ready_asset_ids,
                                                sizeof(bundle->compare_ready_asset_ids),
                                                &compare_offset,
                                                asset.object_id));
        }
        if (s_is_non_empty(asset.archive_scope) && s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_token_list_item(bundle->archive_ready_asset_ids,
                                                sizeof(bundle->archive_ready_asset_ids),
                                                &archive_offset,
                                                asset.object_id));
        }
        if (s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_token_list_item(bundle->trace_ready_asset_ids,
                                                sizeof(bundle->trace_ready_asset_ids),
                                                &trace_offset,
                                                asset.object_id));
        }
        HALA_CHECK(s_append_unique_tokens_from_list(bundle->integration_targets,
                                                    sizeof(bundle->integration_targets),
                                                    &integration_offset,
                                                    asset.integration_targets));
        if (asset.commitment != HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE) {
            all_assets_public_mainline = 0;
        }
    }

    cursor = workflow->required_objects;
    while (cursor && *cursor != '\0') {
        const char* end = strchr(cursor, ';');
        char token[HALA_GIS_CRS_ID_CAP];
        size_t len;

        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "workflow %s required object list is malformed",
                                    workflow->workflow_id);
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';

        if (!s_contains_token(present_required_objects, token)) {
            HALA_CHECK(s_append_token_list_item(bundle->missing_required_objects,
                                                sizeof(bundle->missing_required_objects),
                                                &missing_offset,
                                                token));
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    bundle->public_mainline_ready =
        bundle->missing_required_objects[0] == '\0' && all_assets_public_mainline;
    return HALA_OK;
}

static hala_status_t s_append_workspace_asset_key(
    char* buf,
    size_t buf_size,
    size_t* offset,
    const hala_gis_crs_workspace_asset_t* asset)
{
    const char* object_type_id;
    char key[256];
    int written;

    HALA_CHECK_PTR(buf);
    HALA_CHECK_PTR(offset);
    HALA_CHECK_PTR(asset);
    HALA_CHECK_ARG(buf_size > 0);

    object_type_id = s_formal_object_id_from_type(asset->object_type);
    if (!s_is_non_empty(object_type_id) || !s_is_non_empty(asset->object_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace asset key requires a frozen object type and id");
        return HALA_ERR_INVALID_ARG;
    }

    written = snprintf(key, sizeof(key), "%s::%s", object_type_id, asset->object_id);
    if (written < 0 || (size_t)written >= sizeof(key)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace asset key overflow for %s",
                                asset->object_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_append_token_list_item(buf, buf_size, offset, key);
}

static hala_status_t s_init_workflow_freeze_record(
    const hala_gis_crs_workflow_contract_t* workflow,
    hala_gis_crs_workflow_freeze_record_t* record)
{
    hala_gis_crs_workflow_asset_bundle_t bundle;
    int32_t asset_count = 0;
    int32_t compare_ready_asset_count = 0;
    int32_t archive_ready_asset_count = 0;
    int32_t trace_ready_asset_count = 0;
    int32_t public_chain_archive_ready = 1;
    int32_t public_chain_trace_ready = 1;
    int32_t contract_count = 0;
    int32_t i;
    size_t workspace_offset = 0;
    size_t compare_offset = 0;
    size_t archive_offset = 0;
    size_t trace_offset = 0;
    size_t route_offset = 0;
    size_t contract_offset = 0;
    size_t report_offset = 0;
    size_t sample_offset = 0;
    size_t public_chain_offset = 0;
    size_t internal_chain_offset = 0;
    size_t relation_offset = 0;
    size_t reuse_offset = 0;
    size_t bridge_offset = 0;
    size_t integration_offset = 0;
    size_t blocking_offset = 0;

    HALA_CHECK_PTR(workflow);
    HALA_CHECK_PTR(record);

    memset(record, 0, sizeof(*record));
    HALA_CHECK(hala_gis_crs_workflow_asset_bundle_lookup(workflow->workflow_id, &bundle));

    record->workflow_id = workflow->workflow_id;
    record->display_name = workflow->display_name;
    memcpy(record->required_objects, bundle.required_objects, sizeof(record->required_objects));
    memcpy(record->output_objects, bundle.output_objects, sizeof(record->output_objects));
    record->public_mainline_ready = bundle.public_mainline_ready;
    record->temporal_reference_aligned = 1;
    record->task_traceability_ready = 1;
    HALA_CHECK(hala_gis_crs_workflow_asset_count(workflow->workflow_id, &asset_count));

    for (i = 0; i < asset_count; ++i) {
        hala_gis_crs_workspace_asset_t asset;

        HALA_CHECK(hala_gis_crs_workflow_asset_get(workflow->workflow_id, i, &asset));
        HALA_CHECK(s_append_workspace_asset_key(record->workspace_asset_keys,
                                                sizeof(record->workspace_asset_keys),
                                                &workspace_offset,
                                                &asset));
        if (s_is_non_empty(asset.compare_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(record->compare_ready_asset_keys,
                                                    sizeof(record->compare_ready_asset_keys),
                                                    &compare_offset,
                                                    &asset));
            compare_ready_asset_count += 1;
        }
        if (s_is_non_empty(asset.archive_scope) && s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(record->archive_ready_asset_keys,
                                                    sizeof(record->archive_ready_asset_keys),
                                                    &archive_offset,
                                                    &asset));
            archive_ready_asset_count += 1;
        }
        if (s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(record->trace_ready_asset_keys,
                                                    sizeof(record->trace_ready_asset_keys),
                                                    &trace_offset,
                                                    &asset));
            trace_ready_asset_count += 1;
        }
        HALA_CHECK(s_append_unique_tokens_from_list(record->integration_targets,
                                                    sizeof(record->integration_targets),
                                                    &integration_offset,
                                                    asset.integration_targets));
    }

    for (i = 0; i < hala_gis_crs_format_route_count(); ++i) {
        hala_gis_crs_format_route_t route;

        HALA_CHECK(hala_gis_crs_format_route_get(i, &route));
        if (!s_streq(route.workflow_id, workflow->workflow_id)) {
            continue;
        }
        HALA_CHECK(s_append_token_list_item(record->format_route_ids,
                                            sizeof(record->format_route_ids),
                                            &route_offset,
                                            route.route_id));
        HALA_CHECK(s_append_public_sample_ids_from_assets(record->public_sample_ids,
                                                          sizeof(record->public_sample_ids),
                                                          &sample_offset,
                                                          route.baseline_reference));
    }

    contract_count = hala_gis_crs_temporal_reference_contract_count_for_workflow(workflow->workflow_id);
    for (i = 0; i < contract_count; ++i) {
        const hala_gis_crs_temporal_reference_contract_t* contract =
            hala_gis_crs_temporal_reference_contract_get_for_workflow(workflow->workflow_id, i);
        const char* alignment_status;

        if (!contract) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "workflow temporal contract index %d missing for %s",
                                    i,
                                    workflow->workflow_id);
            return HALA_ERR_INVALID_ARG;
        }
        HALA_CHECK(s_append_token_list_item(record->temporal_contract_ids,
                                            sizeof(record->temporal_contract_ids),
                                            &contract_offset,
                                            contract->contract_id));
        alignment_status = contract->alignment_status ? contract->alignment_status : "";
        if (strncmp(alignment_status, "aligned", 7) != 0) {
            record->temporal_reference_aligned = 0;
        }
    }

    for (i = 0; i < hala_gis_crs_task_trace_report_count(); ++i) {
        hala_gis_crs_task_trace_report_t report;

        HALA_CHECK(hala_gis_crs_task_trace_report_get(i, &report));
        if (!s_streq(report.workflow_id, workflow->workflow_id)) {
            continue;
        }
        HALA_CHECK(s_append_token_list_item(record->task_trace_report_ids,
                                            sizeof(record->task_trace_report_ids),
                                            &report_offset,
                                            report.task_sheet_id));
        HALA_CHECK(s_append_public_sample_ids_from_assets(record->public_sample_ids,
                                                          sizeof(record->public_sample_ids),
                                                          &sample_offset,
                                                          report.latest_evidence_asset));
        if (!report.traceable) {
            record->task_traceability_ready = 0;
        }
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        const hala_gis_crs_execution_chain_t* chain = &s_execution_chains[i];

        if (!s_streq(chain->workflow_id, workflow->workflow_id)) {
            continue;
        }
        if (chain->current_commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE) {
            HALA_CHECK(s_append_token_list_item(record->public_execution_chain_ids,
                                                sizeof(record->public_execution_chain_ids),
                                                &public_chain_offset,
                                                chain->chain_id));
            public_chain_archive_ready = public_chain_archive_ready && chain->archive_ready;
            public_chain_trace_ready = public_chain_trace_ready && chain->trace_ready;
        } else if (chain->current_commitment == HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION) {
            HALA_CHECK(s_append_token_list_item(record->internal_validation_chain_ids,
                                                sizeof(record->internal_validation_chain_ids),
                                                &internal_chain_offset,
                                                chain->chain_id));
        }
        HALA_CHECK(s_append_unique_tokens_from_list(record->bridge_dependency_ids,
                                                    sizeof(record->bridge_dependency_ids),
                                                    &bridge_offset,
                                                    chain->bridge_dependencies));
        {
            int32_t j;
            for (j = 0; j < HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans); ++j) {
                const hala_gis_crs_promotion_plan_t* plan = &s_promotion_plans[j];

                if (!s_streq(plan->capability_id, chain->capability_id)) {
                    continue;
                }
                HALA_CHECK(s_append_public_sample_ids_from_required_gates(
                    record->public_sample_ids,
                    sizeof(record->public_sample_ids),
                    &sample_offset,
                    plan->required_gates));
            }
        }
        HALA_CHECK(s_append_public_sample_ids_from_assets(record->public_sample_ids,
                                                          sizeof(record->public_sample_ids),
                                                          &sample_offset,
                                                          chain->baseline_reference));
        HALA_CHECK(s_append_public_sample_ids_from_assets(record->public_sample_ids,
                                                          sizeof(record->public_sample_ids),
                                                          &sample_offset,
                                                          chain->evidence_assets));
        HALA_CHECK(s_append_public_sample_ids_from_bridge_list(record->public_sample_ids,
                                                               sizeof(record->public_sample_ids),
                                                               &sample_offset,
                                                               chain->bridge_dependencies));
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_shared_reuse_points); ++i) {
        const hala_gis_crs_shared_reuse_point_t* point = &s_shared_reuse_points[i];

        if (!s_contains_token(point->consumer_workflows, workflow->workflow_id)) {
            continue;
        }
        HALA_CHECK(s_append_token_list_item(record->shared_reuse_ids,
                                            sizeof(record->shared_reuse_ids),
                                            &reuse_offset,
                                            point->reuse_id));
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        const hala_gis_crs_execution_chain_t* chain = &s_execution_chains[i];

        if (!s_streq(chain->workflow_id, workflow->workflow_id)) {
            continue;
        }
        HALA_CHECK(s_append_unique_tokens_from_list(record->shared_reuse_ids,
                                                    sizeof(record->shared_reuse_ids),
                                                    &reuse_offset,
                                                    chain->shared_reuse_ids));
    }

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_reference_relations); ++i) {
        const hala_gis_crs_reference_relation_t* relation = &s_reference_relations[i];

        if (!s_streq(relation->workflow_id, workflow->workflow_id)) {
            continue;
        }
        HALA_CHECK(s_append_token_list_item(record->reference_relation_ids,
                                            sizeof(record->reference_relation_ids),
                                            &relation_offset,
                                            relation->relation_id));
    }

    record->compare_ready = asset_count > 0 && compare_ready_asset_count == asset_count;
    record->archive_ready = asset_count > 0 && archive_ready_asset_count == asset_count;
    record->archive_ready = record->archive_ready && public_chain_archive_ready;
    record->trace_ready = asset_count > 0 && trace_ready_asset_count == asset_count;
    record->trace_ready =
        record->trace_ready && public_chain_trace_ready && record->task_traceability_ready;

    if (!record->public_mainline_ready) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "public_mainline_assets"));
    }
    if (!record->compare_ready) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "compare_ready_assets"));
    }
    if (!record->archive_ready) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "archive_ready_assets"));
    }
    if (trace_ready_asset_count != asset_count) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "trace_ready_assets"));
    }
    if (!public_chain_trace_ready) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "public_execution_trace"));
    }
    if (!record->task_traceability_ready) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "task_sheet_traceability"));
    }
    if (!record->temporal_reference_aligned) {
        HALA_CHECK(s_append_token_list_item(record->blocking_reasons,
                                            sizeof(record->blocking_reasons),
                                            &blocking_offset,
                                            "temporal_reference_contracts"));
    }

    record->freeze_ready = record->blocking_reasons[0] == '\0';
    return HALA_OK;
}

static hala_status_t s_build_missing_required_objects(
    char* buf,
    size_t buf_size)
{
    int32_t i;
    size_t offset = 0;

    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_workflows); ++i) {
        const hala_gis_crs_workflow_contract_t* workflow = &s_workflows[i];
        const char* cursor = workflow->required_objects;
        while (cursor && *cursor != '\0') {
            const char* end = strchr(cursor, ';');
            char token[128];
            size_t len;
            int32_t object_found = 0;
            int32_t asset_index;

            if (!end) {
                end = cursor + strlen(cursor);
            }
            len = (size_t)(end - cursor);
            if (len == 0 || len >= sizeof(token)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "workflow %s required object list is malformed",
                                        workflow->workflow_id);
                return HALA_ERR_INVALID_ARG;
            }
            memcpy(token, cursor, len);
            token[len] = '\0';

            for (asset_index = 0; asset_index < hala_gis_crs_workspace_asset_count(); ++asset_index) {
                hala_gis_crs_workspace_asset_t asset;
                HALA_CHECK(hala_gis_crs_workspace_asset_get(asset_index, &asset));
                if (!s_contains_token(asset.reuse_workflows, workflow->workflow_id)) {
                    continue;
                }
                if (s_streq(token, s_formal_object_id_from_type(asset.object_type))) {
                    object_found = 1;
                    break;
                }
            }

            if (!object_found) {
                char missing_token[256];
                const int written = snprintf(missing_token,
                                             sizeof(missing_token),
                                             "%s:%s",
                                             workflow->workflow_id,
                                             token);
                if (written < 0 || (size_t)written >= sizeof(missing_token)) {
                    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                            "missing required object token overflow for %s",
                                            workflow->workflow_id);
                    return HALA_ERR_INVALID_ARG;
                }
                HALA_CHECK(s_append_token_list_item(buf,
                                                    buf_size,
                                                    &offset,
                                                    missing_token));
            }

            cursor = *end == '\0' ? end : end + 1;
        }
    }

    return HALA_OK;
}

static hala_status_t s_build_core_format_lists(
    char* covered_buf,
    size_t covered_buf_size,
    char* missing_buf,
    size_t missing_buf_size,
    int32_t* all_covered)
{
    int32_t i;
    size_t covered_offset = 0;
    size_t missing_offset = 0;

    HALA_CHECK_PTR(covered_buf);
    HALA_CHECK_PTR(missing_buf);
    HALA_CHECK_PTR(all_covered);
    HALA_CHECK_ARG(covered_buf_size > 0);
    HALA_CHECK_ARG(missing_buf_size > 0);

    covered_buf[0] = '\0';
    missing_buf[0] = '\0';
    *all_covered = 1;

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_required_core_formats); ++i) {
        if (s_format_is_covered_in_foundation(s_required_core_formats[i])) {
            HALA_CHECK(s_append_token_list_item(covered_buf,
                                                covered_buf_size,
                                                &covered_offset,
                                                s_required_core_formats[i]));
        } else {
            HALA_CHECK(s_append_token_list_item(missing_buf,
                                                missing_buf_size,
                                                &missing_offset,
                                                s_required_core_formats[i]));
            *all_covered = 0;
        }
    }

    return HALA_OK;
}

static hala_status_t s_require_metadata_key(
    const hala_gis_crs_metadata_field_t* fields,
    int32_t count,
    const char* owner_id,
    const char* key)
{
    if (s_metadata_has_key(fields, count, key)) {
        return HALA_OK;
    }
    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                            "metadata key %s is required for %s",
                            key ? key : "<unknown>",
                            owner_id ? owner_id : "<unknown>");
    return HALA_ERR_INVALID_ARG;
}

static hala_status_t s_validate_integration_targets(
    const char* list,
    const char* owner_id)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;
    int32_t i;
    int known;

    HALA_CHECK(s_require_non_empty(list, "integration_targets"));
    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "integration targets for %s are malformed",
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        known = 0;
        for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_integration_targets); ++i) {
            if (s_streq(token, s_integration_targets[i])) {
                known = 1;
                break;
            }
        }
        if (!known) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "integration target %s is not frozen for %s",
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_validate_formal_object_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;

    HALA_CHECK(s_require_non_empty(list, field_name));
    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s has malformed object token for %s",
                                    field_name,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        if (!s_find_formal_object(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s references unknown formal object %s for %s",
                                    field_name,
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static hala_status_t s_validate_workflow_token_list(
    const char* list,
    const char* owner_id,
    const char* field_name)
{
    const char* cursor;
    const char* end;
    char token[128];
    size_t len;

    HALA_CHECK(s_require_non_empty(list, field_name));
    cursor = list;
    while (*cursor != '\0') {
        end = strchr(cursor, ';');
        if (!end) {
            end = cursor + strlen(cursor);
        }
        len = (size_t)(end - cursor);
        if (len == 0 || len >= sizeof(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s has malformed workflow token for %s",
                                    field_name,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        memcpy(token, cursor, len);
        token[len] = '\0';
        if (!s_find_workflow(token)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "%s references unknown workflow %s for %s",
                                    field_name,
                                    token,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        cursor = *end == '\0' ? end : end + 1;
    }

    return HALA_OK;
}

static const char* s_formal_object_id_from_type(hala_gis_crs_object_type_t object_type) {
    switch (object_type) {
        case HALA_GIS_CRS_OBJECT_CRS_REGISTRY:
            return "crs_registry";
        case HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE:
            return "survey_area_template";
        case HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET:
            return "remote_sensing_task_sheet";
        case HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE:
            return "dem_layer_cache";
        default:
            return (const char*)0;
    }
}

static hala_status_t s_validate_metadata_block(
    const hala_gis_crs_metadata_field_t* fields,
    int32_t count,
    const char* owner_id)
{
    int32_t i;
    int32_t j;

    if (!fields || count <= 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "metadata fields must be present for %s",
                                owner_id ? owner_id : "<unknown>");
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < count; ++i) {
        if (!s_is_non_empty(fields[i].key) || !s_is_non_empty(fields[i].value)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "metadata field %d is incomplete for %s",
                                    i,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        for (j = i + 1; j < count; ++j) {
            if (s_streq(fields[i].key, fields[j].key)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "metadata key %s is duplicated for %s",
                                        fields[i].key,
                                        owner_id ? owner_id : "<unknown>");
                return HALA_ERR_INVALID_ARG;
            }
        }
    }

    return HALA_OK;
}

static hala_status_t s_validate_diagnostics_block(
    const hala_gis_crs_diagnostic_record_t* diagnostics,
    int32_t count,
    const char* owner_id)
{
    int32_t i;
    int32_t j;

    if (!diagnostics || count <= 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "diagnostic records must be present for %s",
                                owner_id ? owner_id : "<unknown>");
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < count; ++i) {
        if (!s_is_non_empty(diagnostics[i].code) ||
            !s_is_non_empty(diagnostics[i].severity) ||
            !s_is_non_empty(diagnostics[i].message) ||
            !s_is_non_empty(diagnostics[i].diagnostic_tag)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "diagnostic record %d is incomplete for %s",
                                    i,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_is_valid_diagnostic_severity(diagnostics[i].severity)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "diagnostic severity %s is invalid for %s",
                                    diagnostics[i].severity,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        if (strncmp(diagnostics[i].diagnostic_tag, "crs.", 4) != 0) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "diagnostic tag %s must use unified crs.* namespace for %s",
                                    diagnostics[i].diagnostic_tag,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        for (j = i + 1; j < count; ++j) {
            if (s_streq(diagnostics[i].code, diagnostics[j].code)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "diagnostic code %s is duplicated for %s",
                                        diagnostics[i].code,
                                        owner_id ? owner_id : "<unknown>");
                return HALA_ERR_INVALID_ARG;
            }
            if (s_streq(diagnostics[i].diagnostic_tag, diagnostics[j].diagnostic_tag)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "diagnostic tag %s is duplicated for %s",
                                        diagnostics[i].diagnostic_tag,
                                        owner_id ? owner_id : "<unknown>");
                return HALA_ERR_INVALID_ARG;
            }
        }
    }

    return HALA_OK;
}

static hala_status_t s_validate_version_trace_block(
    const hala_gis_crs_version_trace_t* traces,
    int32_t count,
    const char* owner_id)
{
    int32_t i;
    int32_t j;

    if (!traces || count <= 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "version traces must be present for %s",
                                owner_id ? owner_id : "<unknown>");
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < count; ++i) {
        if (!s_is_non_empty(traces[i].version_tag) ||
            !s_is_non_empty(traces[i].change_note) ||
            !s_is_non_empty(traces[i].evidence_asset) ||
            !s_is_non_empty(traces[i].recorded_at)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "version trace %d is incomplete for %s",
                                    i,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        if (strncmp(traces[i].version_tag, HALA_GIS_CRS_VERSION_TAG, strlen(HALA_GIS_CRS_VERSION_TAG)) != 0) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "version trace %s must align with CRS foundation semantics for %s",
                                    traces[i].version_tag,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_is_iso_date(traces[i].recorded_at)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "version trace %s has invalid recorded_at %s for %s",
                                    traces[i].version_tag,
                                    traces[i].recorded_at,
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        if (i > 0 && strcmp(traces[i - 1].recorded_at, traces[i].recorded_at) > 0) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "version trace timeline must be monotonic for %s",
                                    owner_id ? owner_id : "<unknown>");
            return HALA_ERR_INVALID_ARG;
        }
        for (j = i + 1; j < count; ++j) {
            if (s_streq(traces[i].version_tag, traces[j].version_tag)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "version trace %s is duplicated for %s",
                                        traces[i].version_tag,
                                        owner_id ? owner_id : "<unknown>");
                return HALA_ERR_INVALID_ARG;
            }
        }
    }

    return HALA_OK;
}

HALA_EXPORT int32_t hala_gis_crs_schema_version(void) {
    return HALA_GIS_CRS_SCHEMA_VERSION;
}

HALA_EXPORT const char* hala_gis_crs_version_tag(void) {
    return HALA_GIS_CRS_VERSION_TAG;
}

HALA_EXPORT const char* hala_gis_crs_packet_id(void) {
    return HALA_GIS_CRS_PACKET_ID;
}

HALA_EXPORT hala_gis_crs_foundation_packet_t hala_gis_crs_foundation_packet(void) {
    hala_gis_crs_foundation_packet_t packet;

    memset(&packet, 0, sizeof(packet));
    packet.packet_id = HALA_GIS_CRS_PACKET_ID;
    packet.stage = HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN;
    packet.capability_count = HALA_GIS_CRS_ARRAY_COUNT(s_capabilities);
    packet.shared_reuse_point_count = HALA_GIS_CRS_ARRAY_COUNT(s_shared_reuse_points);
    packet.stage_delivery_count = HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries);
    packet.promotion_plan_count = HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans);
    packet.reference_relation_count = HALA_GIS_CRS_ARRAY_COUNT(s_reference_relations);
    packet.formal_object_count = HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects);
    packet.workflow_count = HALA_GIS_CRS_ARRAY_COUNT(s_workflows);
    packet.acceptance_gate_count = HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates);
    packet.bridge_plan_count = HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans);
    packet.public_sample_count = HALA_GIS_CRS_ARRAY_COUNT(s_public_samples);
    packet.frozen_metric_count = HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics);
    packet.registry_entry_count = HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries);
    packet.survey_area_template_count = HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates);
    packet.remote_task_sheet_count = HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets);
    packet.dem_layer_cache_count = HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches);
    return packet;
}

HALA_EXPORT const char* hala_gis_crs_object_type_name(hala_gis_crs_object_type_t object_type) {
    switch (object_type) {
        case HALA_GIS_CRS_OBJECT_CRS_REGISTRY:
            return "crs_registry";
        case HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE:
            return "survey_area_template";
        case HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET:
            return "remote_sensing_task_sheet";
        case HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE:
            return "dem_layer_cache";
        default:
            return (const char*)0;
    }
}

HALA_EXPORT const char* hala_gis_crs_stage_name(hala_gis_crs_stage_t stage) {
    switch (stage) {
        case HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN:
            return "foundation_frozen";
        case HALA_GIS_CRS_STAGE_FIRST_USABLE:
            return "first_usable";
        case HALA_GIS_CRS_STAGE_CROSS_MODULE:
            return "cross_module";
        case HALA_GIS_CRS_STAGE_PERFORMANCE_CLOSURE:
            return "performance_closure";
        case HALA_GIS_CRS_STAGE_INDUSTRY_TEMPLATE:
            return "industry_template";
        case HALA_GIS_CRS_STAGE_LONG_TERM_EVOLUTION:
            return "long_term_evolution";
        default:
            return (const char*)0;
    }
}

HALA_EXPORT const char* hala_gis_crs_commitment_name(hala_gis_crs_commitment_t commitment) {
    switch (commitment) {
        case HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE:
            return "public_mainline";
        case HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION:
            return "internal_validation";
        default:
            return (const char*)0;
    }
}

HALA_EXPORT const char* hala_gis_crs_gate_dimension_name(hala_gis_crs_gate_dimension_t dimension) {
    switch (dimension) {
        case HALA_GIS_CRS_GATE_SURVEYING_PRECISION:
            return "surveying_precision";
        case HALA_GIS_CRS_GATE_SPATIAL_CORRECTNESS:
            return "spatial_correctness";
        case HALA_GIS_CRS_GATE_IMAGERY_THROUGHPUT_MEMORY:
            return "imagery_throughput_memory";
        case HALA_GIS_CRS_GATE_DIAGNOSTIC_COMPLETENESS:
            return "diagnostic_completeness";
        default:
            return (const char*)0;
    }
}

HALA_EXPORT int32_t hala_gis_crs_runtime_alignment_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_runtime_alignment);
}

HALA_EXPORT const char* hala_gis_crs_runtime_alignment_get(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_runtime_alignment)) {
        return (const char*)0;
    }
    return s_runtime_alignment[index];
}

HALA_EXPORT int32_t hala_gis_crs_integration_target_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_integration_targets);
}

HALA_EXPORT const char* hala_gis_crs_integration_target_get(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_integration_targets)) {
        return (const char*)0;
    }
    return s_integration_targets[index];
}

HALA_EXPORT int32_t hala_gis_crs_reference_profile_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_reference_profiles);
}

HALA_EXPORT const char* hala_gis_crs_reference_profile_get(int32_t index) {
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_reference_profiles)) {
        return (const char*)0;
    }
    return s_reference_profiles[index];
}

HALA_EXPORT int32_t hala_gis_crs_capability_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_capabilities);
}

HALA_EXPORT const hala_gis_crs_capability_t* hala_gis_crs_capability_get(int32_t index) {
    return s_capability_at(index);
}

HALA_EXPORT const hala_gis_crs_capability_t* hala_gis_crs_capability_lookup(const char* capability_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_capabilities); ++i) {
        if (s_streq(capability_id, s_capabilities[i].capability_id)) {
            return &s_capabilities[i];
        }
    }
    return (const hala_gis_crs_capability_t*)0;
}

HALA_EXPORT int32_t hala_gis_crs_capability_boundary_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_capabilities);
}

HALA_EXPORT hala_status_t hala_gis_crs_capability_boundary_get(
    int32_t index,
    hala_gis_crs_capability_boundary_t* boundary)
{
    const hala_gis_crs_capability_t* capability;

    HALA_CHECK_PTR(boundary);
    capability = s_capability_at(index);
    if (!capability) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "capability boundary index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    return s_build_capability_boundary(capability, boundary);
}

HALA_EXPORT hala_status_t hala_gis_crs_capability_boundary_lookup(
    const char* capability_id,
    hala_gis_crs_capability_boundary_t* boundary)
{
    const hala_gis_crs_capability_t* capability;

    HALA_CHECK_PTR(boundary);
    HALA_CHECK(s_require_non_empty(capability_id, "capability_id"));

    capability = s_find_capability(capability_id);
    if (!capability) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown capability boundary %s",
                                capability_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_build_capability_boundary(capability, boundary);
}

HALA_EXPORT int32_t hala_gis_crs_shared_reuse_point_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_shared_reuse_points);
}

HALA_EXPORT const hala_gis_crs_shared_reuse_point_t* hala_gis_crs_shared_reuse_point_get(int32_t index) {
    return s_shared_reuse_point_at(index);
}

HALA_EXPORT const hala_gis_crs_shared_reuse_point_t* hala_gis_crs_shared_reuse_point_lookup(const char* reuse_id) {
    return s_find_shared_reuse_point(reuse_id);
}

HALA_EXPORT int32_t hala_gis_crs_stage_delivery_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries);
}

HALA_EXPORT const hala_gis_crs_stage_delivery_t* hala_gis_crs_stage_delivery_get(int32_t index) {
    return s_stage_delivery_at(index);
}

HALA_EXPORT const hala_gis_crs_stage_delivery_t* hala_gis_crs_stage_delivery_lookup(const char* delivery_id) {
    return s_find_stage_delivery(delivery_id);
}

HALA_EXPORT int32_t hala_gis_crs_promotion_plan_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans);
}

HALA_EXPORT const hala_gis_crs_promotion_plan_t* hala_gis_crs_promotion_plan_get(int32_t index) {
    return s_promotion_plan_at(index);
}

HALA_EXPORT const hala_gis_crs_promotion_plan_t* hala_gis_crs_promotion_plan_lookup(const char* promotion_id) {
    return s_find_promotion_plan(promotion_id);
}

HALA_EXPORT const hala_gis_crs_promotion_plan_t* hala_gis_crs_promotion_plan_lookup_for_capability(
    const char* capability_id)
{
    return s_find_promotion_plan_for_capability(capability_id);
}

HALA_EXPORT int32_t hala_gis_crs_promotion_readiness_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans);
}

HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_get(
    int32_t index,
    hala_gis_crs_promotion_readiness_t* readiness)
{
    const hala_gis_crs_promotion_plan_t* plan;

    HALA_CHECK_PTR(readiness);
    plan = s_promotion_plan_at(index);
    if (!plan) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "promotion readiness index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    return s_build_promotion_readiness(plan, readiness);
}

HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_lookup(
    const char* promotion_id,
    hala_gis_crs_promotion_readiness_t* readiness)
{
    const hala_gis_crs_promotion_plan_t* plan;

    HALA_CHECK_PTR(readiness);
    HALA_CHECK(s_require_non_empty(promotion_id, "promotion_id"));

    plan = s_find_promotion_plan(promotion_id);
    if (!plan) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown promotion readiness %s",
                                promotion_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_build_promotion_readiness(plan, readiness);
}

HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_lookup_for_capability(
    const char* capability_id,
    hala_gis_crs_promotion_readiness_t* readiness)
{
    const hala_gis_crs_promotion_plan_t* plan;

    HALA_CHECK_PTR(readiness);
    HALA_CHECK(s_require_non_empty(capability_id, "capability_id"));

    plan = s_find_promotion_plan_for_capability(capability_id);
    if (!plan) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown promotion readiness capability %s",
                                capability_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_build_promotion_readiness(plan, readiness);
}

HALA_EXPORT int32_t hala_gis_crs_reference_relation_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_reference_relations);
}

HALA_EXPORT const hala_gis_crs_reference_relation_t* hala_gis_crs_reference_relation_get(int32_t index) {
    return s_reference_relation_at(index);
}

HALA_EXPORT const hala_gis_crs_reference_relation_t* hala_gis_crs_reference_relation_lookup(const char* relation_id) {
    return s_find_reference_relation(relation_id);
}

HALA_EXPORT int32_t hala_gis_crs_formal_object_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects);
}

HALA_EXPORT const hala_gis_crs_formal_object_t* hala_gis_crs_formal_object_get(int32_t index) {
    return s_formal_object_at(index);
}

HALA_EXPORT const hala_gis_crs_formal_object_t* hala_gis_crs_formal_object_lookup(const char* object_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects); ++i) {
        if (s_streq(object_id, s_formal_objects[i].object_id)) {
            return &s_formal_objects[i];
        }
    }
    return (const hala_gis_crs_formal_object_t*)0;
}

HALA_EXPORT int32_t hala_gis_crs_workflow_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_workflows);
}

HALA_EXPORT const hala_gis_crs_workflow_contract_t* hala_gis_crs_workflow_get(int32_t index) {
    return s_workflow_at(index);
}

HALA_EXPORT const hala_gis_crs_workflow_contract_t* hala_gis_crs_workflow_lookup(const char* workflow_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_workflows); ++i) {
        if (s_streq(workflow_id, s_workflows[i].workflow_id)) {
            return &s_workflows[i];
        }
    }
    return (const hala_gis_crs_workflow_contract_t*)0;
}

HALA_EXPORT int32_t hala_gis_crs_acceptance_gate_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates);
}

HALA_EXPORT const hala_gis_crs_acceptance_gate_t* hala_gis_crs_acceptance_gate_get(int32_t index) {
    return s_gate_at(index);
}

HALA_EXPORT const hala_gis_crs_acceptance_gate_t* hala_gis_crs_acceptance_gate_lookup(const char* gate_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates); ++i) {
        if (s_streq(gate_id, s_acceptance_gates[i].gate_id)) {
            return &s_acceptance_gates[i];
        }
    }
    return (const hala_gis_crs_acceptance_gate_t*)0;
}

HALA_EXPORT int32_t hala_gis_crs_bridge_plan_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans);
}

HALA_EXPORT const hala_gis_crs_bridge_plan_t* hala_gis_crs_bridge_plan_get(int32_t index) {
    return s_bridge_plan_at(index);
}

HALA_EXPORT const hala_gis_crs_bridge_plan_t* hala_gis_crs_bridge_plan_lookup(const char* bridge_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans); ++i) {
        if (s_streq(bridge_id, s_bridge_plans[i].bridge_id)) {
            return &s_bridge_plans[i];
        }
    }
    return (const hala_gis_crs_bridge_plan_t*)0;
}

HALA_EXPORT int32_t hala_gis_crs_public_sample_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_public_samples);
}

HALA_EXPORT const hala_gis_crs_public_sample_t* hala_gis_crs_public_sample_get(int32_t index) {
    return s_public_sample_at(index);
}

HALA_EXPORT const hala_gis_crs_public_sample_t* hala_gis_crs_public_sample_lookup(const char* sample_id) {
    int32_t i;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_public_samples); ++i) {
        if (s_streq(sample_id, s_public_samples[i].sample_id)) {
            return &s_public_samples[i];
        }
    }
    return (const hala_gis_crs_public_sample_t*)0;
}

HALA_EXPORT int32_t hala_gis_crs_registry_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries);
}

HALA_EXPORT const hala_gis_crs_registry_entry_t* hala_gis_crs_registry_get(int32_t index) {
    return s_registry_entry_at(index);
}

HALA_EXPORT const hala_gis_crs_registry_entry_t* hala_gis_crs_registry_lookup(const char* crs_id) {
    return s_find_registry_entry(crs_id);
}

HALA_EXPORT int32_t hala_gis_crs_survey_area_template_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates);
}

HALA_EXPORT const hala_gis_crs_survey_area_template_t* hala_gis_crs_survey_area_template_get(int32_t index) {
    return s_template_at(index);
}

HALA_EXPORT const hala_gis_crs_survey_area_template_t* hala_gis_crs_survey_area_template_lookup(const char* template_id) {
    return s_find_template(template_id);
}

HALA_EXPORT int32_t hala_gis_crs_remote_task_sheet_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets);
}

HALA_EXPORT const hala_gis_crs_remote_task_sheet_t* hala_gis_crs_remote_task_sheet_get(int32_t index) {
    return s_task_sheet_at(index);
}

HALA_EXPORT const hala_gis_crs_remote_task_sheet_t* hala_gis_crs_remote_task_sheet_lookup(const char* task_sheet_id) {
    return s_find_task_sheet(task_sheet_id);
}

HALA_EXPORT int32_t hala_gis_crs_temporal_reference_contract_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts);
}

HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_get(
    int32_t index)
{
    return s_temporal_reference_contract_at(index);
}

HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_lookup(
    const char* contract_id)
{
    return s_find_temporal_reference_contract(contract_id);
}

HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_lookup_for_owner(
    const char* owner_kind,
    const char* owner_id)
{
    return s_find_temporal_reference_contract_for_owner(owner_kind, owner_id);
}

HALA_EXPORT int32_t hala_gis_crs_temporal_reference_contract_count_for_workflow(
    const char* workflow_id)
{
    return s_count_temporal_reference_contracts_for_workflow_internal(workflow_id);
}

HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_get_for_workflow(
    const char* workflow_id,
    int32_t index)
{
    return s_temporal_reference_contract_for_workflow_at(workflow_id, index);
}

HALA_EXPORT int32_t hala_gis_crs_dem_layer_cache_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches);
}

HALA_EXPORT const hala_gis_crs_dem_layer_cache_t* hala_gis_crs_dem_layer_cache_get(int32_t index) {
    return s_cache_at(index);
}

HALA_EXPORT const hala_gis_crs_dem_layer_cache_t* hala_gis_crs_dem_layer_cache_lookup(const char* cache_id) {
    return s_find_cache(cache_id);
}

HALA_EXPORT int32_t hala_gis_crs_execution_chain_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains);
}

HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_get(int32_t index) {
    return s_execution_chain_at(index);
}

HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_lookup(const char* chain_id) {
    return s_find_execution_chain(chain_id);
}

HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_lookup_for_route(
    const char* source_crs_id,
    const char* target_crs_id,
    const char* workflow_id)
{
    return s_find_execution_chain_for_route(source_crs_id, target_crs_id, workflow_id);
}

HALA_EXPORT int32_t hala_gis_crs_execution_chain_count_for_workflow(const char* workflow_id) {
    return s_count_execution_chains_for_workflow_internal(workflow_id);
}

HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_get_for_workflow(
    const char* workflow_id,
    int32_t index)
{
    return s_execution_chain_for_workflow_at(workflow_id, index);
}

HALA_EXPORT int32_t hala_gis_crs_execution_chain_count_for_capability(const char* capability_id) {
    return s_count_execution_chains_for_capability_internal(capability_id);
}

HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_get_for_capability(
    const char* capability_id,
    int32_t index)
{
    return s_execution_chain_for_capability_at(capability_id, index);
}

HALA_EXPORT int32_t hala_gis_crs_grid_correction_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_grid_correction_grids);
}

HALA_EXPORT const hala_gis_crs_grid_correction_grid_t* hala_gis_crs_grid_correction_get(
    int32_t index)
{
    return s_grid_correction_at(index);
}

HALA_EXPORT const hala_gis_crs_grid_correction_grid_t* hala_gis_crs_grid_correction_lookup(
    const char* grid_id)
{
    return s_find_grid_correction(grid_id);
}

HALA_EXPORT int32_t hala_gis_crs_frozen_metric_count(void) {
    return HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics);
}

HALA_EXPORT const hala_gis_crs_metric_observation_t* hala_gis_crs_frozen_metric_get(int32_t index) {
    return s_frozen_metric_at(index);
}

HALA_EXPORT const hala_gis_crs_metric_observation_t* hala_gis_crs_frozen_metric_lookup(const char* metric_id) {
    return s_find_frozen_metric(metric_id);
}

HALA_EXPORT hala_status_t hala_gis_crs_registry_entry_validate(
    const hala_gis_crs_registry_entry_t* entry)
{
    HALA_CHECK_PTR(entry);
    HALA_CHECK(s_require_non_empty(entry->crs_id, "crs_id"));
    HALA_CHECK(s_require_non_empty(entry->display_name, "display_name"));
    HALA_CHECK(s_require_non_empty(entry->authority, "authority"));
    HALA_CHECK(s_require_non_empty(entry->datum_id, "datum_id"));
    HALA_CHECK(s_require_non_empty(entry->coordinate_kind, "coordinate_kind"));
    HALA_CHECK(s_require_non_empty(entry->coordinate_system, "coordinate_system"));
    HALA_CHECK(s_require_non_empty(entry->projection_pipeline, "projection_pipeline"));
    HALA_CHECK(s_require_non_empty(entry->unit_name, "unit_name"));
    HALA_CHECK(s_require_non_empty(entry->area_of_use, "area_of_use"));
    HALA_CHECK(s_require_non_empty(entry->temporal_frame_id, "temporal_frame_id"));
    HALA_CHECK(s_require_non_empty(entry->vertical_reference_id, "vertical_reference_id"));
    HALA_CHECK(s_require_non_empty(entry->asset_path, "asset_path"));
    HALA_CHECK(s_require_non_empty(entry->comparison_group, "comparison_group"));

    if (entry->axis_count < 2 || entry->axis_count > 3) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "axis_count out of range for %s",
                                entry->crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (entry->srid <= 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "srid must be positive for %s",
                                entry->crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (entry->reference_epoch <= 0.0 || entry->measurement_accuracy_m < 0.0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "epoch or accuracy invalid for %s",
                                entry->crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (entry->supports_grid_correction_chain && !entry->supports_seven_parameter_chain) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "grid correction chain for %s requires seven-parameter chain support",
                                entry->crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (entry->schema_version != HALA_GIS_CRS_SCHEMA_VERSION) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "schema version mismatch for %s",
                                entry->crs_id);
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_survey_area_template_validate(
    const hala_gis_crs_survey_area_template_t* template_asset)
{
    const hala_gis_crs_registry_entry_t* entry;
    const hala_gis_crs_dem_layer_cache_t* cache;
    const hala_gis_crs_temporal_reference_contract_t* contract;
    const hala_gis_crs_workflow_contract_t* workflow;

    HALA_CHECK_PTR(template_asset);
    HALA_CHECK(s_require_non_empty(template_asset->template_id, "template_id"));
    HALA_CHECK(s_require_non_empty(template_asset->display_name, "display_name"));
    HALA_CHECK(s_require_non_empty(template_asset->scenario, "scenario"));
    HALA_CHECK(s_require_non_empty(template_asset->workflow_id, "workflow_id"));
    HALA_CHECK(s_require_non_empty(template_asset->default_horizontal_crs_id, "default_horizontal_crs_id"));
    HALA_CHECK(s_require_non_empty(template_asset->default_vertical_reference_id, "default_vertical_reference_id"));
    HALA_CHECK(s_require_non_empty(template_asset->default_temporal_frame_id, "default_temporal_frame_id"));
    HALA_CHECK(s_require_non_empty(template_asset->temporal_reference_policy, "temporal_reference_policy"));
    HALA_CHECK(s_require_non_empty(template_asset->integration_targets, "integration_targets"));
    HALA_CHECK(s_require_non_empty(template_asset->input_formats, "input_formats"));
    HALA_CHECK(s_require_non_empty(template_asset->output_formats, "output_formats"));
    HALA_CHECK(s_require_non_empty(template_asset->dem_cache_id, "dem_cache_id"));
    HALA_CHECK(s_require_non_empty(template_asset->guidance_note, "guidance_note"));
    HALA_CHECK(s_require_non_empty(template_asset->asset_path, "asset_path"));

    entry = s_find_registry_entry(template_asset->default_horizontal_crs_id);
    contract = s_find_temporal_reference_contract_for_owner("survey_area_template",
                                                            template_asset->template_id);
    workflow = s_find_workflow(template_asset->workflow_id);
    if (!entry) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s references unknown CRS %s",
                                template_asset->template_id,
                                template_asset->default_horizontal_crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!contract) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s must publish a frozen temporal reference contract",
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!workflow) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s references unknown workflow %s",
                                template_asset->template_id,
                                template_asset->workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(contract->owner_kind, "survey_area_template") ||
        !s_streq(contract->owner_id, template_asset->template_id) ||
        !s_streq(contract->workflow_id, template_asset->workflow_id) ||
        !s_streq(contract->target_crs_id, template_asset->default_horizontal_crs_id) ||
        !s_streq(contract->target_temporal_frame_id, template_asset->default_temporal_frame_id) ||
        !s_streq(contract->temporal_reference_policy, template_asset->temporal_reference_policy) ||
        !s_streq(contract->linked_template_id, template_asset->template_id) ||
        !s_streq(contract->linked_dem_cache_id, template_asset->dem_cache_id) ||
        !s_streq(contract->alignment_status, "aligned_with_registry") ||
        contract->has_source_reference_epoch ||
        s_is_non_empty(contract->source_crs_id) ||
        s_is_non_empty(contract->source_temporal_frame_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s temporal contract must align with frozen template semantics",
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(entry->temporal_frame_id, template_asset->default_temporal_frame_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s temporal frame must align with registry entry %s",
                                template_asset->template_id,
                                entry->crs_id);
        return HALA_ERR_INVALID_ARG;
    }
    cache = s_find_cache(template_asset->dem_cache_id);
    if (!cache) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s references unknown DEM cache %s",
                                template_asset->template_id,
                                template_asset->dem_cache_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(cache->owning_template_id, template_asset->template_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "DEM cache %s is not owned by template %s",
                                cache->cache_id,
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }
    HALA_CHECK(s_validate_integration_targets(template_asset->integration_targets,
                                              template_asset->template_id));
    if (!s_contains_token(workflow->required_objects, "survey_area_template") ||
        !s_contains_token(workflow->required_objects, "crs_registry")) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workflow %s does not expose survey area template foundation contracts",
                                workflow->workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    if ((s_contains_token(template_asset->input_formats, "Shapefile") ||
         s_contains_token(template_asset->input_formats, "FileGDB")) &&
        (!s_is_non_empty(template_asset->boundary_version_declaration) ||
         !s_is_non_empty(template_asset->boundary_unit_declaration) ||
         !s_is_non_empty(template_asset->boundary_encoding_declaration) ||
         !s_is_non_empty(template_asset->boundary_precision_declaration))) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s must freeze import boundary declarations for Shapefile/FileGDB inputs",
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (template_asset->nominal_map_scale <= 0.0 ||
        template_asset->nominal_resolution_m <= 0.0 ||
        template_asset->max_ground_control_error_m <= 0.0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s has invalid scale or tolerance values",
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_is_finite_number(template_asset->default_reference_epoch) ||
        template_asset->default_reference_epoch <= 0.0 ||
        fabs(template_asset->default_reference_epoch - entry->reference_epoch) > HALA_GIS_CRS_EPOCH_TOL) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s must freeze the registry reference epoch %.3f",
                                template_asset->template_id,
                                entry->reference_epoch);
        return HALA_ERR_INVALID_ARG;
    }
    if (fabs(contract->target_reference_epoch - template_asset->default_reference_epoch) >
        HALA_GIS_CRS_EPOCH_TOL) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s temporal contract must freeze reference epoch %.3f",
                                template_asset->template_id,
                                template_asset->default_reference_epoch);
        return HALA_ERR_INVALID_ARG;
    }
    if (template_asset->schema_version != HALA_GIS_CRS_SCHEMA_VERSION) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "schema version mismatch for template %s",
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_remote_task_sheet_validate(
    const hala_gis_crs_remote_task_sheet_t* task_sheet)
{
    const hala_gis_crs_registry_entry_t* src_entry;
    const hala_gis_crs_registry_entry_t* dst_entry;
    const hala_gis_crs_dem_layer_cache_t* cache;
    const hala_gis_crs_workflow_contract_t* workflow;
    const hala_gis_crs_public_sample_t* baseline_sample;
    const char* declared_input_format;
    const char* format_version_declaration;
    const char* baseline_reference;

    HALA_CHECK_PTR(task_sheet);
    HALA_CHECK(s_require_non_empty(task_sheet->task_sheet_id, "task_sheet_id"));
    HALA_CHECK(s_require_non_empty(task_sheet->display_name, "display_name"));
    HALA_CHECK(s_require_non_empty(task_sheet->scenario, "scenario"));
    HALA_CHECK(s_require_non_empty(task_sheet->workflow_id, "workflow_id"));
    HALA_CHECK(s_require_non_empty(task_sheet->source_crs_id, "source_crs_id"));
    HALA_CHECK(s_require_non_empty(task_sheet->target_crs_id, "target_crs_id"));
    HALA_CHECK(s_require_non_empty(task_sheet->source_formats, "source_formats"));
    HALA_CHECK(s_require_non_empty(task_sheet->target_products, "target_products"));
    HALA_CHECK(s_require_non_empty(task_sheet->asset_path, "asset_path"));
    HALA_CHECK(s_require_non_empty(task_sheet->dem_cache_id, "dem_cache_id"));
    HALA_CHECK(s_validate_metadata_block(task_sheet->metadata_fields,
                                         task_sheet->metadata_field_count,
                                         task_sheet->task_sheet_id));
    HALA_CHECK(s_validate_diagnostics_block(task_sheet->diagnostics,
                                            task_sheet->diagnostic_count,
                                            task_sheet->task_sheet_id));
    HALA_CHECK(s_validate_version_trace_block(task_sheet->version_traces,
                                              task_sheet->version_trace_count,
                                            task_sheet->task_sheet_id));

    src_entry = s_find_registry_entry(task_sheet->source_crs_id);
    dst_entry = s_find_registry_entry(task_sheet->target_crs_id);
    cache = s_find_cache(task_sheet->dem_cache_id);
    workflow = s_find_workflow(task_sheet->workflow_id);
    if (!src_entry || !dst_entry || !cache || !workflow) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s references unknown CRS, cache, or workflow",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "scene_id"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "sensor"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "acquisition_time"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "declared_input_format"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "declared_output_products"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "format_version_declaration"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "unit_declaration"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "encoding_declaration"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "precision_declaration"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "source_temporal_frame_id"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "source_reference_epoch"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "target_temporal_frame_id"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "target_reference_epoch"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "temporal_reference_policy"));
    HALA_CHECK(s_require_metadata_key(task_sheet->metadata_fields,
                                      task_sheet->metadata_field_count,
                                      task_sheet->task_sheet_id,
                                      "baseline_reference"));
    declared_input_format = s_metadata_value(task_sheet->metadata_fields,
                                             task_sheet->metadata_field_count,
                                             "declared_input_format");
    format_version_declaration = s_metadata_value(task_sheet->metadata_fields,
                                                  task_sheet->metadata_field_count,
                                                  "format_version_declaration");
    baseline_reference = s_metadata_value(task_sheet->metadata_fields,
                                          task_sheet->metadata_field_count,
                                          "baseline_reference");
    baseline_sample = s_find_public_sample_by_asset_path(baseline_reference);
    if (!s_contains_token(task_sheet->source_formats, declared_input_format)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s declared input format %s is not present in source_formats",
                                task_sheet->task_sheet_id,
                                declared_input_format ? declared_input_format : "<unknown>");
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_declaration_has_key(format_version_declaration, declared_input_format)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s format version declaration does not cover %s",
                                task_sheet->task_sheet_id,
                                declared_input_format ? declared_input_format : "<unknown>");
        return HALA_ERR_INVALID_ARG;
    }
    if (!baseline_sample) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s baseline reference %s is not a frozen public sample",
                                task_sheet->task_sheet_id,
                                baseline_reference ? baseline_reference : "<unknown>");
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_contains_token(workflow->required_objects, "remote_sensing_task_sheet") ||
        !s_contains_token(workflow->required_objects, "dem_layer_cache")) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workflow %s does not expose remote task sheet foundation contracts",
                                workflow->workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_diagnostics_have_code(task_sheet->diagnostics,
                                 task_sheet->diagnostic_count,
                                 "CRS_CHAIN_TRACE")) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s must freeze a CRS_CHAIN_TRACE diagnostic",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_diagnostics_have_code(task_sheet->diagnostics,
                                 task_sheet->diagnostic_count,
                                 "CRS_TEMPORAL_REFERENCE_LOCK")) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s must freeze a CRS_TEMPORAL_REFERENCE_LOCK diagnostic",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_version_traces_have_evidence_asset(task_sheet->version_traces,
                                              task_sheet->version_trace_count,
                                              task_sheet->asset_path)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s must retain a version trace anchored to its formal asset path",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(cache->crs_id, task_sheet->target_crs_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s target CRS must align with DEM cache %s",
                                task_sheet->task_sheet_id,
                                cache->cache_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_task_sheet_temporal_contract_aligned(task_sheet)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s must freeze temporal frames, reference epochs, and policy against CRS and template contracts",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (task_sheet->target_gsd_m <= 0.0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task sheet %s has invalid target GSD",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (task_sheet->schema_version != HALA_GIS_CRS_SCHEMA_VERSION) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "schema version mismatch for task sheet %s",
                                task_sheet->task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_dem_layer_cache_validate(
    const hala_gis_crs_dem_layer_cache_t* cache)
{
    int32_t i;
    const hala_gis_crs_registry_entry_t* entry;
    const hala_gis_crs_survey_area_template_t* template_asset;

    HALA_CHECK_PTR(cache);
    HALA_CHECK(s_require_non_empty(cache->cache_id, "cache_id"));
    HALA_CHECK(s_require_non_empty(cache->display_name, "display_name"));
    HALA_CHECK(s_require_non_empty(cache->owning_template_id, "owning_template_id"));
    HALA_CHECK(s_require_non_empty(cache->crs_id, "crs_id"));
    HALA_CHECK(s_require_non_empty(cache->asset_path, "asset_path"));
    HALA_CHECK(s_require_non_empty(cache->consumers, "consumers"));
    HALA_CHECK(s_require_non_empty(cache->storage_policy, "storage_policy"));

    entry = s_find_registry_entry(cache->crs_id);
    template_asset = s_find_template(cache->owning_template_id);
    if (!entry || !template_asset) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "cache %s references unknown template or CRS",
                                cache->cache_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(template_asset->dem_cache_id, cache->cache_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "template %s does not route to cache %s",
                                template_asset->template_id,
                                cache->cache_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_streq(template_asset->default_horizontal_crs_id, cache->crs_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "cache %s CRS does not match template %s horizontal CRS",
                                cache->cache_id,
                                template_asset->template_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!cache->levels || cache->level_count <= 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "cache %s must define at least one level",
                                cache->cache_id);
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < cache->level_count; ++i) {
        if (cache->levels[i].level_index != i ||
            cache->levels[i].cell_size_m <= 0.0 ||
            cache->levels[i].tile_size <= 0 ||
            !s_is_non_empty(cache->levels[i].resample_kernel) ||
            !s_is_non_empty(cache->levels[i].storage_tier)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "cache %s level %d is invalid",
                                    cache->cache_id,
                                    i);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_is_power_of_two(cache->levels[i].tile_size)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "cache %s level %d tile_size must be a power of two",
                                    cache->cache_id,
                                    i);
            return HALA_ERR_INVALID_ARG;
        }
        if (i > 0 && cache->levels[i].cell_size_m <= cache->levels[i - 1].cell_size_m) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "cache %s level sizes must be strictly increasing",
                                    cache->cache_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    if (cache->min_elevation_m > cache->max_elevation_m) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "cache %s elevation range is invalid",
                                cache->cache_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (cache->schema_version != HALA_GIS_CRS_SCHEMA_VERSION) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "schema version mismatch for cache %s",
                                cache->cache_id);
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_foundation_validate(void)
{
    int32_t i;

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_runtime_alignment); ++i) {
        HALA_CHECK(s_require_non_empty(s_runtime_alignment[i], "runtime_alignment"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_integration_targets); ++i) {
        HALA_CHECK(s_require_non_empty(s_integration_targets[i], "integration_target"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_reference_profiles); ++i) {
        HALA_CHECK(s_require_non_empty(s_reference_profiles[i], "reference_profile"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_capabilities); ++i) {
        HALA_CHECK(s_require_non_empty(s_capabilities[i].capability_id, "capability_id"));
        HALA_CHECK(s_require_non_empty(s_capabilities[i].display_name, "capability_display_name"));
        HALA_CHECK(s_require_non_empty(s_capabilities[i].status_note, "capability_status_note"));
        if (s_capabilities[i].commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE &&
            s_capabilities[i].promotion_stage != HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "public capability %s must freeze at foundation stage",
                                    s_capabilities[i].capability_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_shared_reuse_points); ++i) {
        HALA_CHECK(s_require_non_empty(s_shared_reuse_points[i].reuse_id, "reuse_id"));
        HALA_CHECK(s_require_non_empty(s_shared_reuse_points[i].display_name, "reuse_display_name"));
        HALA_CHECK(s_require_non_empty(s_shared_reuse_points[i].owner_topics, "reuse_owner_topics"));
        HALA_CHECK(s_require_non_empty(s_shared_reuse_points[i].recovered_scope, "reuse_recovered_scope"));
        HALA_CHECK(s_require_non_empty(s_shared_reuse_points[i].forbidden_local_scope, "reuse_forbidden_local_scope"));
        HALA_CHECK(s_require_non_empty(s_shared_reuse_points[i].diagnostic_tag, "reuse_diagnostic_tag"));
        HALA_CHECK(s_validate_runtime_alignment_token_list(s_shared_reuse_points[i].shared_components,
                                                           s_shared_reuse_points[i].reuse_id,
                                                           "shared_components"));
        HALA_CHECK(s_validate_workflow_token_list(s_shared_reuse_points[i].consumer_workflows,
                                                  s_shared_reuse_points[i].reuse_id,
                                                  "consumer_workflows"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries); ++i) {
        HALA_CHECK(s_require_non_empty(s_stage_deliveries[i].delivery_id, "delivery_id"));
        HALA_CHECK(s_require_non_empty(s_stage_deliveries[i].category, "delivery_category"));
        HALA_CHECK(s_require_non_empty(s_stage_deliveries[i].asset_id, "delivery_asset_id"));
        HALA_CHECK(s_require_non_empty(s_stage_deliveries[i].asset_path, "delivery_asset_path"));
        HALA_CHECK(s_require_non_empty(s_stage_deliveries[i].completion_rule, "delivery_completion_rule"));
        HALA_CHECK(s_validate_workflow_token_list(s_stage_deliveries[i].consumer_workflows,
                                                  s_stage_deliveries[i].delivery_id,
                                                  "consumer_workflows"));
        HALA_CHECK(s_validate_integration_targets(s_stage_deliveries[i].integration_targets,
                                                  s_stage_deliveries[i].delivery_id));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans); ++i) {
        HALA_CHECK(s_require_non_empty(s_promotion_plans[i].promotion_id, "promotion_id"));
        HALA_CHECK(s_require_non_empty(s_promotion_plans[i].capability_id, "promotion_capability_id"));
        HALA_CHECK(s_require_non_empty(s_promotion_plans[i].evidence_assets, "promotion_evidence_assets"));
        HALA_CHECK(s_require_non_empty(s_promotion_plans[i].exit_condition, "promotion_exit_condition"));
        HALA_CHECK(s_validate_acceptance_gate_token_list(s_promotion_plans[i].required_gates,
                                                         s_promotion_plans[i].promotion_id,
                                                         "required_gates"));
        if (!s_find_capability(s_promotion_plans[i].capability_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "promotion plan %s references unknown capability %s",
                                    s_promotion_plans[i].promotion_id,
                                    s_promotion_plans[i].capability_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_execution_chains); ++i) {
        const hala_gis_crs_capability_t* capability;

        HALA_CHECK(s_require_non_empty(s_execution_chains[i].chain_id, "execution_chain_id"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].display_name, "execution_chain_display_name"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].capability_id, "execution_chain_capability_id"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].chain_kind, "execution_chain_kind"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].owner_kind, "execution_chain_owner_kind"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].owner_id, "execution_chain_owner_id"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].workflow_id, "execution_chain_workflow_id"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].source_crs_id, "execution_chain_source_crs_id"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].target_crs_id, "execution_chain_target_crs_id"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].compare_anchor, "execution_chain_compare_anchor"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].trace_anchor, "execution_chain_trace_anchor"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].baseline_reference, "execution_chain_baseline_reference"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].evidence_assets, "execution_chain_evidence_assets"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].diagnostic_tags, "execution_chain_diagnostic_tags"));
        HALA_CHECK(s_require_non_empty(s_execution_chains[i].shared_reuse_ids, "execution_chain_shared_reuse_ids"));
        HALA_CHECK(s_validate_workflow_token_list(s_execution_chains[i].workflow_id,
                                                  s_execution_chains[i].chain_id,
                                                  "execution_chain_workflow_id"));
        HALA_CHECK(s_validate_shared_reuse_point_token_list(s_execution_chains[i].shared_reuse_ids,
                                                            s_execution_chains[i].chain_id,
                                                            "execution_chain_shared_reuse_ids"));
        HALA_CHECK(s_validate_bridge_plan_token_list(s_execution_chains[i].bridge_dependencies,
                                                     s_execution_chains[i].chain_id,
                                                     "execution_chain_bridge_dependencies"));
        if (!s_find_registry_entry(s_execution_chains[i].source_crs_id) ||
            !s_find_registry_entry(s_execution_chains[i].target_crs_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s references unknown source or target CRS",
                                    s_execution_chains[i].chain_id);
            return HALA_ERR_INVALID_ARG;
        }
        capability = s_find_capability(s_execution_chains[i].capability_id);
        if (!capability) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s references unknown capability %s",
                                    s_execution_chains[i].chain_id,
                                    s_execution_chains[i].capability_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (capability->commitment != s_execution_chains[i].current_commitment ||
            capability->promotion_stage != s_execution_chains[i].promotion_stage) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s must align with capability %s commitment and stage",
                                    s_execution_chains[i].chain_id,
                                    s_execution_chains[i].capability_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (s_execution_chains[i].step_count <= 0) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s must expose at least one step",
                                    s_execution_chains[i].chain_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (s_streq(s_execution_chains[i].owner_kind, "remote_task_sheet") &&
            !s_find_task_sheet(s_execution_chains[i].owner_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s references unknown task sheet %s",
                                    s_execution_chains[i].chain_id,
                                    s_execution_chains[i].owner_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (s_streq(s_execution_chains[i].owner_kind, "bridge_plan") &&
            !s_has_bridge_plan(s_execution_chains[i].owner_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s references unknown bridge plan %s",
                                    s_execution_chains[i].chain_id,
                                    s_execution_chains[i].owner_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (s_execution_chains[i].public_mainline_ready &&
            (s_execution_chains[i].current_commitment != HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE ||
             !s_execution_chains[i].compare_ready ||
             !s_execution_chains[i].archive_ready ||
             !s_execution_chains[i].trace_ready ||
             s_is_non_empty(s_execution_chains[i].bridge_dependencies))) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "execution chain %s cannot be public-mainline ready with unresolved blockers",
                                    s_execution_chains[i].chain_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_grid_correction_grids); ++i) {
        const hala_gis_crs_grid_correction_grid_t* grid = &s_grid_correction_grids[i];
        const hala_gis_crs_execution_chain_t* chain;
        int32_t j;

        HALA_CHECK(s_require_non_empty(grid->grid_id, "grid_correction_id"));
        HALA_CHECK(s_require_non_empty(grid->source_crs_id, "grid_correction_source_crs_id"));
        HALA_CHECK(s_require_non_empty(grid->target_crs_id, "grid_correction_target_crs_id"));
        HALA_CHECK(s_require_non_empty(grid->interpolation_method, "grid_correction_interpolation_method"));
        HALA_CHECK(s_require_non_empty(grid->evidence_asset, "grid_correction_evidence_asset"));
        HALA_CHECK(s_require_non_empty(grid->diagnostic_tag, "grid_correction_diagnostic_tag"));
        if (!s_find_registry_entry(grid->source_crs_id) ||
            !s_find_registry_entry(grid->target_crs_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s references unknown source or target CRS",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_streq(grid->interpolation_method, "bilinear")) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s must use bilinear interpolation",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_is_finite_number(grid->origin_x_m) ||
            !s_is_finite_number(grid->origin_y_m) ||
            !s_is_finite_number(grid->spacing_x_m) ||
            !s_is_finite_number(grid->spacing_y_m) ||
            grid->spacing_x_m <= 0.0 ||
            grid->spacing_y_m <= 0.0) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s must expose finite origin and spacing",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (grid->column_count < 2 || grid->row_count < 2) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s must expose at least a 2x2 lattice",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (grid->offset_count != grid->column_count * grid->row_count || !grid->offsets) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s has inconsistent lattice storage",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        chain = s_find_execution_chain(grid->grid_id);
        if (!chain || !s_streq(chain->chain_kind, "grid_correction")) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s must map to a frozen grid_correction execution chain",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_streq(chain->source_crs_id, grid->source_crs_id) ||
            !s_streq(chain->target_crs_id, grid->target_crs_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "grid correction %s CRS route must align with its execution chain",
                                    grid->grid_id);
            return HALA_ERR_INVALID_ARG;
        }
        for (j = 0; j < grid->offset_count; ++j) {
            if (!s_is_finite_number(grid->offsets[j].offset_x_m) ||
                !s_is_finite_number(grid->offsets[j].offset_y_m) ||
                !s_is_finite_number(grid->offsets[j].offset_z_m)) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "grid correction %s contains a non-finite lattice sample",
                                        grid->grid_id);
                return HALA_ERR_INVALID_ARG;
            }
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans); ++i) {
        hala_gis_crs_promotion_readiness_t readiness;
        HALA_CHECK(s_build_promotion_readiness(&s_promotion_plans[i], &readiness));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_capabilities); ++i) {
        hala_gis_crs_capability_boundary_t boundary;
        HALA_CHECK(s_build_capability_boundary(&s_capabilities[i], &boundary));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_reference_relations); ++i) {
        HALA_CHECK(s_require_non_empty(s_reference_relations[i].relation_id, "relation_id"));
        HALA_CHECK(s_require_non_empty(s_reference_relations[i].workflow_id, "relation_workflow_id"));
        HALA_CHECK(s_require_non_empty(s_reference_relations[i].subject_id, "relation_subject_id"));
        HALA_CHECK(s_require_non_empty(s_reference_relations[i].relation_kind, "relation_kind"));
        HALA_CHECK(s_require_non_empty(s_reference_relations[i].requirement_note, "relation_requirement_note"));
        if (!s_find_workflow(s_reference_relations[i].workflow_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "reference relation %s references unknown workflow %s",
                                    s_reference_relations[i].relation_id,
                                    s_reference_relations[i].workflow_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_has_reference_profile(s_reference_relations[i].reference_profile)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "reference relation %s references unknown profile %s",
                                    s_reference_relations[i].relation_id,
                                    s_reference_relations[i].reference_profile);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_find_formal_object(s_reference_relations[i].subject_id) &&
            !s_find_capability(s_reference_relations[i].subject_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "reference relation %s references unknown subject %s",
                                    s_reference_relations[i].relation_id,
                                    s_reference_relations[i].subject_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects); ++i) {
        HALA_CHECK(s_require_non_empty(s_formal_objects[i].object_id, "formal_object_id"));
        HALA_CHECK(s_require_non_empty(s_formal_objects[i].display_name, "formal_object_display_name"));
        HALA_CHECK(s_require_non_empty(s_formal_objects[i].asset_path, "formal_object_asset_path"));
        HALA_CHECK(s_validate_workflow_token_list(s_formal_objects[i].required_by_workflows,
                                                  s_formal_objects[i].object_id,
                                                  "required_by_workflows"));
        HALA_CHECK(s_validate_integration_targets(s_formal_objects[i].integration_targets,
                                                  s_formal_objects[i].object_id));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_workflows); ++i) {
        HALA_CHECK(s_require_non_empty(s_workflows[i].workflow_id, "workflow_id"));
        HALA_CHECK(s_require_non_empty(s_workflows[i].display_name, "workflow_display_name"));
        HALA_CHECK(s_validate_formal_object_token_list(s_workflows[i].required_objects,
                                                       s_workflows[i].workflow_id,
                                                       "required_objects"));
        HALA_CHECK(s_validate_formal_object_token_list(s_workflows[i].outputs,
                                                       s_workflows[i].workflow_id,
                                                       "outputs"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates); ++i) {
        HALA_CHECK(s_require_non_empty(s_acceptance_gates[i].gate_id, "gate_id"));
        HALA_CHECK(s_require_non_empty(s_acceptance_gates[i].metric_id, "metric_id"));
        HALA_CHECK(s_require_non_empty(s_acceptance_gates[i].comparator, "comparator"));
        HALA_CHECK(s_require_non_empty(s_acceptance_gates[i].unit, "gate_unit"));
        HALA_CHECK(s_require_non_empty(s_acceptance_gates[i].evidence_assets, "evidence_assets"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans); ++i) {
        HALA_CHECK(s_require_non_empty(s_bridge_plans[i].bridge_id, "bridge_id"));
        HALA_CHECK(s_require_non_empty(s_bridge_plans[i].bridge_scope, "bridge_scope"));
        HALA_CHECK(s_require_non_empty(s_bridge_plans[i].replacement_plan, "replacement_plan"));
        HALA_CHECK(s_require_non_empty(s_bridge_plans[i].exit_condition, "exit_condition"));
        HALA_CHECK(s_require_non_empty(s_bridge_plans[i].validation_reference, "validation_reference"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_public_samples); ++i) {
        HALA_CHECK(s_require_non_empty(s_public_samples[i].sample_id, "sample_id"));
        HALA_CHECK(s_require_non_empty(s_public_samples[i].scenario, "sample_scenario"));
        HALA_CHECK(s_require_non_empty(s_public_samples[i].asset_path, "sample_asset_path"));
        HALA_CHECK(s_require_non_empty(s_public_samples[i].purpose, "sample_purpose"));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics); ++i) {
        HALA_CHECK(s_require_non_empty(s_frozen_acceptance_metrics[i].metric_id, "frozen_metric_id"));
        if (!s_find_acceptance_gate_by_metric_id(s_frozen_acceptance_metrics[i].metric_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "frozen metric %s is not bound to a declared acceptance gate",
                                    s_frozen_acceptance_metrics[i].metric_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries); ++i) {
        HALA_CHECK(hala_gis_crs_registry_entry_validate(&s_registry_entries[i]));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates); ++i) {
        HALA_CHECK(hala_gis_crs_survey_area_template_validate(&s_survey_area_templates[i]));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches); ++i) {
        HALA_CHECK(hala_gis_crs_dem_layer_cache_validate(&s_dem_layer_caches[i]));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        HALA_CHECK(hala_gis_crs_remote_task_sheet_validate(&s_remote_task_sheets[i]));
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_temporal_reference_contracts); ++i) {
        const hala_gis_crs_temporal_reference_contract_t* contract = &s_temporal_reference_contracts[i];
        const hala_gis_crs_registry_entry_t* target_entry;
        const hala_gis_crs_survey_area_template_t* template_asset;
        const hala_gis_crs_dem_layer_cache_t* cache;

        HALA_CHECK(s_require_non_empty(contract->contract_id, "temporal_contract.contract_id"));
        HALA_CHECK(s_require_non_empty(contract->contract_kind, "temporal_contract.contract_kind"));
        HALA_CHECK(s_require_non_empty(contract->owner_kind, "temporal_contract.owner_kind"));
        HALA_CHECK(s_require_non_empty(contract->owner_id, "temporal_contract.owner_id"));
        HALA_CHECK(s_require_non_empty(contract->workflow_id, "temporal_contract.workflow_id"));
        HALA_CHECK(s_require_non_empty(contract->scenario, "temporal_contract.scenario"));
        HALA_CHECK(s_require_non_empty(contract->target_crs_id, "temporal_contract.target_crs_id"));
        HALA_CHECK(s_require_non_empty(contract->target_temporal_frame_id,
                                       "temporal_contract.target_temporal_frame_id"));
        HALA_CHECK(s_require_non_empty(contract->temporal_reference_policy,
                                       "temporal_contract.temporal_reference_policy"));
        HALA_CHECK(s_require_non_empty(contract->linked_template_id,
                                       "temporal_contract.linked_template_id"));
        HALA_CHECK(s_require_non_empty(contract->linked_dem_cache_id,
                                       "temporal_contract.linked_dem_cache_id"));
        HALA_CHECK(s_require_non_empty(contract->evidence_asset, "temporal_contract.evidence_asset"));
        HALA_CHECK(s_require_non_empty(contract->compare_anchor, "temporal_contract.compare_anchor"));
        HALA_CHECK(s_require_non_empty(contract->archive_scope, "temporal_contract.archive_scope"));
        HALA_CHECK(s_require_non_empty(contract->trace_anchor, "temporal_contract.trace_anchor"));
        HALA_CHECK(s_require_non_empty(contract->alignment_status, "temporal_contract.alignment_status"));
        HALA_CHECK(s_validate_workflow_token_list(contract->workflow_id,
                                                  contract->contract_id,
                                                  "temporal_contract.workflow_id"));
        HALA_CHECK(s_validate_integration_targets(contract->integration_targets,
                                                  contract->contract_id));

        target_entry = s_find_registry_entry(contract->target_crs_id);
        template_asset = s_find_template(contract->linked_template_id);
        cache = s_find_cache(contract->linked_dem_cache_id);
        if (!target_entry || !template_asset || !cache) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "temporal contract %s references unknown target CRS, template, or DEM cache",
                                    contract->contract_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (!s_streq(contract->target_temporal_frame_id, target_entry->temporal_frame_id) ||
            !s_streq(contract->target_temporal_frame_id, template_asset->default_temporal_frame_id) ||
            !s_streq(contract->temporal_reference_policy, template_asset->temporal_reference_policy) ||
            fabs(contract->target_reference_epoch - target_entry->reference_epoch) > HALA_GIS_CRS_EPOCH_TOL ||
            fabs(contract->target_reference_epoch - template_asset->default_reference_epoch) >
                HALA_GIS_CRS_EPOCH_TOL ||
            !s_streq(contract->linked_dem_cache_id, cache->cache_id) ||
            !s_streq(cache->owning_template_id, template_asset->template_id)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "temporal contract %s must align with frozen registry, template, and cache semantics",
                                    contract->contract_id);
            return HALA_ERR_INVALID_ARG;
        }
        if (s_streq(contract->owner_kind, "survey_area_template")) {
            if (!s_streq(contract->contract_kind, "survey_area_template_target_reference") ||
                !s_streq(contract->owner_id, template_asset->template_id) ||
                !s_streq(contract->owner_id, contract->linked_template_id) ||
                !s_streq(contract->workflow_id, template_asset->workflow_id) ||
                !s_streq(contract->target_crs_id, template_asset->default_horizontal_crs_id) ||
                contract->has_source_reference_epoch ||
                s_is_non_empty(contract->source_crs_id) ||
                s_is_non_empty(contract->source_temporal_frame_id) ||
                !s_streq(contract->alignment_status, "aligned_with_registry")) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "survey template temporal contract %s is inconsistent",
                                        contract->contract_id);
                return HALA_ERR_INVALID_ARG;
            }
        } else if (s_streq(contract->owner_kind, "remote_sensing_task_sheet")) {
            const hala_gis_crs_remote_task_sheet_t* task_sheet = s_find_task_sheet(contract->owner_id);
            const hala_gis_crs_registry_entry_t* source_entry;

            if (!task_sheet) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "remote task temporal contract %s references unknown task sheet %s",
                                        contract->contract_id,
                                        contract->owner_id);
                return HALA_ERR_INVALID_ARG;
            }
            source_entry = s_find_registry_entry(contract->source_crs_id);
            if (!source_entry ||
                !s_streq(contract->contract_kind, "remote_task_sheet_temporal_trace") ||
                !contract->has_source_reference_epoch ||
                !s_is_non_empty(contract->source_temporal_frame_id) ||
                contract->source_reference_epoch <= 0.0 ||
                !s_streq(contract->workflow_id, task_sheet->workflow_id) ||
                !s_streq(contract->source_crs_id, task_sheet->source_crs_id) ||
                !s_streq(contract->target_crs_id, task_sheet->target_crs_id) ||
                !s_streq(contract->linked_dem_cache_id, task_sheet->dem_cache_id) ||
                !s_streq(contract->source_temporal_frame_id, source_entry->temporal_frame_id) ||
                !s_streq(contract->alignment_status, "aligned_with_registry_and_template")) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "remote task temporal contract %s is inconsistent",
                                        contract->contract_id);
                return HALA_ERR_INVALID_ARG;
            }
        } else {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "temporal contract %s exposes unsupported owner kind %s",
                                    contract->contract_id,
                                    contract->owner_kind);
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (i = 0; i < hala_gis_crs_archive_record_count(); ++i) {
        hala_gis_crs_archive_record_t record;
        HALA_CHECK(hala_gis_crs_archive_record_get(i, &record));
        HALA_CHECK(s_require_non_empty(record.object_id, "archive_record.object_id"));
        HALA_CHECK(s_require_non_empty(record.display_name, "archive_record.display_name"));
        HALA_CHECK(s_require_non_empty(record.workflow_id, "archive_record.workflow_id"));
        HALA_CHECK(s_require_non_empty(record.asset_path, "archive_record.asset_path"));
        HALA_CHECK(s_require_non_empty(record.integration_targets, "archive_record.integration_targets"));
        HALA_CHECK(s_require_non_empty(record.compare_anchor, "archive_record.compare_anchor"));
        HALA_CHECK(s_require_non_empty(record.archive_scope, "archive_record.archive_scope"));
        HALA_CHECK(s_require_non_empty(record.trace_anchor, "archive_record.trace_anchor"));
    }
    for (i = 0; i < hala_gis_crs_workspace_asset_count(); ++i) {
        hala_gis_crs_workspace_asset_t asset;
        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &asset));
        HALA_CHECK(s_require_non_empty(asset.object_id, "workspace_asset.object_id"));
        HALA_CHECK(s_require_non_empty(asset.display_name, "workspace_asset.display_name"));
        HALA_CHECK(s_require_non_empty(asset.asset_path, "workspace_asset.asset_path"));
        HALA_CHECK(s_require_non_empty(asset.reuse_workflows, "workspace_asset.reuse_workflows"));
        HALA_CHECK(s_require_non_empty(asset.compare_anchor, "workspace_asset.compare_anchor"));
        HALA_CHECK(s_require_non_empty(asset.archive_scope, "workspace_asset.archive_scope"));
        HALA_CHECK(s_require_non_empty(asset.trace_anchor, "workspace_asset.trace_anchor"));
        HALA_CHECK(s_validate_workflow_token_list(asset.reuse_workflows,
                                                  asset.object_id,
                                                  "workspace_asset.reuse_workflows"));
        HALA_CHECK(s_validate_integration_targets(asset.integration_targets,
                                                  asset.object_id));
    }
    for (i = 0; i < hala_gis_crs_workflow_asset_bundle_count(); ++i) {
        hala_gis_crs_workflow_asset_bundle_t bundle;
        HALA_CHECK(hala_gis_crs_workflow_asset_bundle_get(i, &bundle));
        HALA_CHECK(s_require_non_empty(bundle.workflow_id, "workflow_asset_bundle.workflow_id"));
        HALA_CHECK(s_require_non_empty(bundle.display_name, "workflow_asset_bundle.display_name"));
        HALA_CHECK(s_require_non_empty(bundle.required_objects, "workflow_asset_bundle.required_objects"));
        HALA_CHECK(s_require_non_empty(bundle.output_objects, "workflow_asset_bundle.output_objects"));
        HALA_CHECK(s_validate_formal_object_token_list(bundle.required_objects,
                                                       bundle.workflow_id,
                                                       "workflow_asset_bundle.required_objects"));
        HALA_CHECK(s_validate_formal_object_token_list(bundle.output_objects,
                                                       bundle.workflow_id,
                                                       "workflow_asset_bundle.output_objects"));
        HALA_CHECK(s_validate_integration_targets(bundle.integration_targets,
                                                  bundle.workflow_id));
        if (bundle.public_mainline_ready && bundle.missing_required_objects[0] != '\0') {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "workflow asset bundle %s cannot be ready with missing required objects",
                                    bundle.workflow_id);
            return HALA_ERR_INVALID_ARG;
        }
    }
    {
        hala_gis_crs_acceptance_report_t report;
        HALA_CHECK(hala_gis_crs_acceptance_report_evaluate(
            s_frozen_acceptance_metrics,
            HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics),
            &report));
        if (!report.all_passed) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "frozen acceptance baseline must satisfy all GIS CRS gates");
            return HALA_ERR_INVALID_ARG;
        }
    }
    {
        hala_gis_crs_freeze_summary_t summary;
        HALA_CHECK(hala_gis_crs_freeze_summary_build(&summary));
        if (!summary.all_core_formats_covered) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "foundation freeze must cover GeoJSON, GeoPackage, GeoTIFF, COG, Shapefile, and FileGDB routes");
            return HALA_ERR_INVALID_ARG;
        }
        if (summary.traceable_task_sheet_count != HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "foundation freeze task sheets must all remain fully traceable");
            return HALA_ERR_INVALID_ARG;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_registry_compare(
    const char* left_crs_id,
    const char* right_crs_id,
    hala_gis_crs_registry_diff_t* diff)
{
    const hala_gis_crs_registry_entry_t* left_entry;
    const hala_gis_crs_registry_entry_t* right_entry;
    double score = 0.0;

    HALA_CHECK_PTR(left_crs_id);
    HALA_CHECK_PTR(right_crs_id);
    HALA_CHECK_PTR(diff);

    left_entry = s_find_registry_entry(left_crs_id);
    right_entry = s_find_registry_entry(right_crs_id);
    if (!left_entry || !right_entry) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown CRS pair: %s vs %s",
                                left_crs_id,
                                right_crs_id);
        return HALA_ERR_INVALID_ARG;
    }

    memset(diff, 0, sizeof(*diff));
    diff->left_crs_id = left_entry->crs_id;
    diff->right_crs_id = right_entry->crs_id;
    diff->same_datum = s_streq(left_entry->datum_id, right_entry->datum_id);
    diff->same_temporal_frame = s_streq(left_entry->temporal_frame_id, right_entry->temporal_frame_id);
    diff->same_coordinate_kind = s_streq(left_entry->coordinate_kind, right_entry->coordinate_kind);
    diff->same_unit = s_streq(left_entry->unit_name, right_entry->unit_name);
    diff->same_axis_count = (left_entry->axis_count == right_entry->axis_count);
    diff->accuracy_gap_m = left_entry->measurement_accuracy_m - right_entry->measurement_accuracy_m;
    if (diff->accuracy_gap_m < 0.0) {
        diff->accuracy_gap_m = -diff->accuracy_gap_m;
    }
    diff->epoch_gap_years = left_entry->reference_epoch - right_entry->reference_epoch;
    if (diff->epoch_gap_years < 0.0) {
        diff->epoch_gap_years = -diff->epoch_gap_years;
    }

    score += diff->same_datum ? 25.0 : 0.0;
    score += diff->same_temporal_frame ? 20.0 : 0.0;
    score += diff->same_coordinate_kind ? 15.0 : 0.0;
    score += diff->same_unit ? 15.0 : 0.0;
    score += diff->same_axis_count ? 15.0 : 0.0;
    score += s_streq(left_entry->comparison_group, right_entry->comparison_group) ? 10.0 : 0.0;
    score -= diff->accuracy_gap_m * 5.0;
    score -= diff->epoch_gap_years * 0.5;
    if (score < 0.0) {
        score = 0.0;
    }
    if (score > 100.0) {
        score = 100.0;
    }
    diff->compatibility_score = score;
    diff->compare_basis = s_streq(left_entry->comparison_group, right_entry->comparison_group)
                              ? left_entry->comparison_group
                              : "cross_group_baseline";

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_registry_entry_format(
    const hala_gis_crs_registry_entry_t* entry,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* commitment_name;

    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    commitment_name = hala_gis_crs_commitment_name(entry->commitment);
    if (!commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "registry entry contains invalid commitment");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "crs_id=%s\nname=%s\nauthority=%s\n"
                         "datum=%s\nkind=%s\nsystem=%s\npipeline=%s\n"
                         "unit=%s\narea=%s\ntemporal_frame=%s\nvertical_reference=%s\n"
                         "asset_path=%s\ncomparison_group=%s\ncommitment=%s\n"
                         "schema_version=%d\nsrid=%d\naxis_count=%d\nreference_epoch=%.3f\n"
                         "measurement_accuracy_m=%.6f\nsupports_geodesic_mainline=%d\n"
                         "supports_seven_parameter_chain=%d\nsupports_grid_correction_chain=%d\n"
                         "supports_projection_pipeline_eval=%d\n",
                         entry->crs_id,
                         entry->display_name,
                         entry->authority,
                         entry->datum_id,
                         entry->coordinate_kind,
                         entry->coordinate_system,
                         entry->projection_pipeline,
                         entry->unit_name,
                         entry->area_of_use,
                         entry->temporal_frame_id,
                         entry->vertical_reference_id,
                         entry->asset_path,
                         entry->comparison_group,
                         commitment_name,
                         entry->schema_version,
                         entry->srid,
                         entry->axis_count,
                         entry->reference_epoch,
                         entry->measurement_accuracy_m,
                         entry->supports_geodesic_mainline,
                         entry->supports_seven_parameter_chain,
                         entry->supports_grid_correction_chain,
                         entry->supports_projection_pipeline_eval));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_capability_format(
    const hala_gis_crs_capability_t* capability,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* commitment_name;
    const char* stage_name;

    HALA_CHECK_PTR(capability);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    commitment_name = hala_gis_crs_commitment_name(capability->commitment);
    stage_name = hala_gis_crs_stage_name(capability->promotion_stage);
    if (!commitment_name || !stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "capability contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "capability_id=%s\nname=%s\ncommitment=%s\n"
                         "promotion_stage=%s\nstatus_note=%s\n",
                         capability->capability_id,
                         capability->display_name,
                         commitment_name,
                         stage_name,
                         capability->status_note));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_capability_boundary_format(
    const hala_gis_crs_capability_boundary_t* boundary,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* commitment_name;
    const char* stage_name;

    HALA_CHECK_PTR(boundary);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    commitment_name = hala_gis_crs_commitment_name(boundary->commitment);
    stage_name = hala_gis_crs_stage_name(boundary->promotion_stage);
    if (!commitment_name || !stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "capability boundary contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "capability_id=%s\nname=%s\ncommitment=%s\npromised_surface=%s\n"
                         "promotion_stage=%s\nworkflow_ids=%s\nexecution_chain_ids=%s\n"
                         "required_gate_ids=%s\nevidence_assets=%s\ndiagnostic_tags=%s\n"
                         "shared_reuse_ids=%s\nbridge_dependency_ids=%s\n"
                         "bridge_exit_conditions=%s\npromotion_exit_condition=%s\n"
                         "integration_targets=%s\npublic_mainline_ready=%d\n"
                         "boundary_status=%s\n",
                         boundary->capability_id ? boundary->capability_id : "",
                         boundary->display_name ? boundary->display_name : "",
                         commitment_name,
                         boundary->promised_surface ? boundary->promised_surface : "",
                         stage_name,
                         boundary->workflow_ids,
                         boundary->execution_chain_ids,
                         boundary->required_gate_ids,
                         boundary->evidence_assets,
                         boundary->diagnostic_tags,
                         boundary->shared_reuse_ids,
                         boundary->bridge_dependency_ids,
                         boundary->bridge_exit_conditions,
                         boundary->promotion_exit_condition ? boundary->promotion_exit_condition : "",
                         boundary->integration_targets,
                         boundary->public_mainline_ready,
                         boundary->boundary_status ? boundary->boundary_status : ""));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_formal_object_format(
    const hala_gis_crs_formal_object_t* formal_object,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* object_type_name;
    const char* commitment_name;

    HALA_CHECK_PTR(formal_object);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    object_type_name = hala_gis_crs_object_type_name(formal_object->object_type);
    commitment_name = hala_gis_crs_commitment_name(formal_object->commitment);
    if (!object_type_name || !commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "formal object contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "object_id=%s\nname=%s\nobject_type=%s\nasset_path=%s\n"
                         "commitment=%s\nrequired_workflows=%s\nintegration_targets=%s\n",
                         formal_object->object_id,
                         formal_object->display_name,
                         object_type_name,
                         formal_object->asset_path,
                         commitment_name,
                         formal_object->required_by_workflows,
                         formal_object->integration_targets));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_contract_format(
    const hala_gis_crs_workflow_contract_t* workflow,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* commitment_name;

    HALA_CHECK_PTR(workflow);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    commitment_name = hala_gis_crs_commitment_name(workflow->commitment);
    if (!commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workflow contains invalid commitment");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "workflow_id=%s\nname=%s\nrequired_objects=%s\n"
                         "outputs=%s\ncommitment=%s\n",
                         workflow->workflow_id,
                         workflow->display_name,
                         workflow->required_objects,
                         workflow->outputs,
                         commitment_name));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_survey_area_template_format(
    const hala_gis_crs_survey_area_template_t* template_asset,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* commitment_name;

    HALA_CHECK_PTR(template_asset);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    commitment_name = hala_gis_crs_commitment_name(template_asset->commitment);
    if (!commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "survey area template contains invalid commitment");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "template_id=%s\nname=%s\nscenario=%s\nworkflow=%s\n"
                         "horizontal_crs=%s\nvertical_reference=%s\n"
                         "temporal_frame=%s\ndefault_reference_epoch=%.3f\n"
                         "temporal_reference_policy=%s\n"
                         "integration_targets=%s\ninput_formats=%s\noutput_formats=%s\n"
                         "dem_cache=%s\nboundary_version=%s\nboundary_unit=%s\n"
                         "boundary_encoding=%s\nboundary_precision=%s\n"
                         "guidance_note=%s\nasset_path=%s\ncommitment=%s\n"
                         "schema_version=%d\nnominal_map_scale=%.3f\n"
                         "nominal_resolution_m=%.3f\nmax_ground_control_error_m=%.3f\n",
                         template_asset->template_id,
                         template_asset->display_name,
                         template_asset->scenario,
                         template_asset->workflow_id,
                         template_asset->default_horizontal_crs_id,
                         template_asset->default_vertical_reference_id,
                         template_asset->default_temporal_frame_id,
                         template_asset->default_reference_epoch,
                         template_asset->temporal_reference_policy,
                         template_asset->integration_targets,
                         template_asset->input_formats,
                         template_asset->output_formats,
                         template_asset->dem_cache_id,
                         template_asset->boundary_version_declaration,
                         template_asset->boundary_unit_declaration,
                         template_asset->boundary_encoding_declaration,
                         template_asset->boundary_precision_declaration,
                         template_asset->guidance_note,
                         template_asset->asset_path,
                         commitment_name,
                         template_asset->schema_version,
                         template_asset->nominal_map_scale,
                         template_asset->nominal_resolution_m,
                         template_asset->max_ground_control_error_m));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_remote_task_sheet_format(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    int32_t i;
    const char* commitment_name;

    HALA_CHECK_PTR(task_sheet);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    commitment_name = hala_gis_crs_commitment_name(task_sheet->commitment);
    if (!commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "remote task sheet contains invalid commitment");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "task_sheet_id=%s\nname=%s\nscenario=%s\nworkflow=%s\n"
                         "source_crs=%s\ntarget_crs=%s\nsource_formats=%s\n"
                         "target_products=%s\ndem_cache=%s\ntarget_gsd_m=%.3f\n"
                         "asset_path=%s\ncommitment=%s\nschema_version=%d\nmetadata:\n",
                         task_sheet->task_sheet_id,
                         task_sheet->display_name,
                         task_sheet->scenario,
                         task_sheet->workflow_id,
                         task_sheet->source_crs_id,
                         task_sheet->target_crs_id,
                         task_sheet->source_formats,
                         task_sheet->target_products,
                         task_sheet->dem_cache_id,
                         task_sheet->target_gsd_m,
                         task_sheet->asset_path,
                         commitment_name,
                         task_sheet->schema_version));

    for (i = 0; i < task_sheet->metadata_field_count; ++i) {
        HALA_CHECK(s_appendf(buf, buf_size, &offset,
                             "  %s=%s\n",
                             task_sheet->metadata_fields[i].key,
                             task_sheet->metadata_fields[i].value));
    }
    HALA_CHECK(s_appendf(buf, buf_size, &offset, "diagnostics:\n"));
    for (i = 0; i < task_sheet->diagnostic_count; ++i) {
        HALA_CHECK(s_appendf(buf, buf_size, &offset,
                             "  %s|%s|%s\n",
                             task_sheet->diagnostics[i].code,
                             task_sheet->diagnostics[i].severity,
                             task_sheet->diagnostics[i].diagnostic_tag));
    }
    HALA_CHECK(s_appendf(buf, buf_size, &offset, "version_traces:\n"));
    for (i = 0; i < task_sheet->version_trace_count; ++i) {
        HALA_CHECK(s_appendf(buf, buf_size, &offset,
                             "  %s|%s|%s\n",
                             task_sheet->version_traces[i].version_tag,
                             task_sheet->version_traces[i].recorded_at,
                             task_sheet->version_traces[i].evidence_asset));
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_temporal_reference_contract_format(
    const hala_gis_crs_temporal_reference_contract_t* contract,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    char source_epoch_buf[64];

    HALA_CHECK_PTR(contract);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    if (contract->has_source_reference_epoch) {
        snprintf(source_epoch_buf, sizeof(source_epoch_buf), "%.3f", contract->source_reference_epoch);
    } else {
        source_epoch_buf[0] = '\0';
    }

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "contract_id=%s\ncontract_kind=%s\nowner_kind=%s\nowner_id=%s\n"
                         "workflow_id=%s\nscenario=%s\nsource_crs_id=%s\ntarget_crs_id=%s\n"
                         "source_temporal_frame_id=%s\ntarget_temporal_frame_id=%s\n"
                         "source_reference_epoch=%s\ntarget_reference_epoch=%.3f\n"
                         "temporal_reference_policy=%s\nlinked_template_id=%s\n"
                         "linked_dem_cache_id=%s\nevidence_asset=%s\ncompare_anchor=%s\n"
                         "archive_scope=%s\ntrace_anchor=%s\nintegration_targets=%s\n"
                         "alignment_status=%s\n",
                         contract->contract_id,
                         contract->contract_kind,
                         contract->owner_kind,
                         contract->owner_id,
                         contract->workflow_id,
                         contract->scenario,
                         contract->source_crs_id,
                         contract->target_crs_id,
                         contract->source_temporal_frame_id,
                         contract->target_temporal_frame_id,
                         source_epoch_buf,
                         contract->target_reference_epoch,
                         contract->temporal_reference_policy,
                         contract->linked_template_id,
                         contract->linked_dem_cache_id,
                         contract->evidence_asset,
                         contract->compare_anchor,
                         contract->archive_scope,
                         contract->trace_anchor,
                         contract->integration_targets,
                         contract->alignment_status));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_dem_layer_cache_format(
    const hala_gis_crs_dem_layer_cache_t* cache,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    int32_t i;
    const char* commitment_name;

    HALA_CHECK_PTR(cache);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    commitment_name = hala_gis_crs_commitment_name(cache->commitment);
    if (!commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "DEM layer cache contains invalid commitment");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "cache_id=%s\nname=%s\ntemplate_id=%s\ncrs_id=%s\n"
                         "asset_path=%s\nconsumers=%s\nstorage_policy=%s\n"
                         "commitment=%s\nschema_version=%d\nmin_elevation_m=%.3f\n"
                         "max_elevation_m=%.3f\nlevels:\n",
                         cache->cache_id,
                         cache->display_name,
                         cache->owning_template_id,
                         cache->crs_id,
                         cache->asset_path,
                         cache->consumers,
                         cache->storage_policy,
                         commitment_name,
                         cache->schema_version,
                         cache->min_elevation_m,
                         cache->max_elevation_m));
    for (i = 0; i < cache->level_count; ++i) {
        HALA_CHECK(s_appendf(buf, buf_size, &offset,
                             "  %d|%.3f|%d|%s|%s\n",
                             cache->levels[i].level_index,
                             cache->levels[i].cell_size_m,
                             cache->levels[i].tile_size,
                             cache->levels[i].resample_kernel,
                             cache->levels[i].storage_tier));
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_shared_reuse_point_format(
    const hala_gis_crs_shared_reuse_point_t* reuse_point,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;

    HALA_CHECK_PTR(reuse_point);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(reuse_point->frozen_stage);
    if (!stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "shared reuse point contains invalid stage");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "reuse_id=%s\nname=%s\nshared_components=%s\nowner_topics=%s\n"
                         "recovered_scope=%s\nforbidden_local_scope=%s\nconsumer_workflows=%s\n"
                         "diagnostic_tag=%s\nfrozen_stage=%s\n",
                         reuse_point->reuse_id,
                         reuse_point->display_name,
                         reuse_point->shared_components,
                         reuse_point->owner_topics,
                         reuse_point->recovered_scope,
                         reuse_point->forbidden_local_scope,
                         reuse_point->consumer_workflows,
                         reuse_point->diagnostic_tag,
                         stage_name));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_stage_delivery_format(
    const hala_gis_crs_stage_delivery_t* delivery,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;
    const char* commitment_name;

    HALA_CHECK_PTR(delivery);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(delivery->stage);
    commitment_name = hala_gis_crs_commitment_name(delivery->commitment);
    if (!stage_name || !commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "stage delivery contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "delivery_id=%s\nstage=%s\ncategory=%s\nasset_id=%s\nasset_path=%s\n"
                         "commitment=%s\ncompletion_rule=%s\nconsumer_workflows=%s\n"
                         "integration_targets=%s\n",
                         delivery->delivery_id,
                         stage_name,
                         delivery->category,
                         delivery->asset_id,
                         delivery->asset_path,
                         commitment_name,
                         delivery->completion_rule,
                         delivery->consumer_workflows,
                         delivery->integration_targets));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_promotion_plan_format(
    const hala_gis_crs_promotion_plan_t* promotion_plan,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;
    const char* current_commitment_name;
    const char* target_commitment_name;

    HALA_CHECK_PTR(promotion_plan);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(promotion_plan->promotion_stage);
    current_commitment_name = hala_gis_crs_commitment_name(promotion_plan->current_commitment);
    target_commitment_name = hala_gis_crs_commitment_name(promotion_plan->target_commitment);
    if (!stage_name || !current_commitment_name || !target_commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "promotion plan contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "promotion_id=%s\ncapability_id=%s\ncurrent_commitment=%s\n"
                         "target_commitment=%s\npromotion_stage=%s\nrequired_gates=%s\n"
                         "evidence_assets=%s\nexit_condition=%s\n",
                         promotion_plan->promotion_id,
                         promotion_plan->capability_id,
                         current_commitment_name,
                         target_commitment_name,
                         stage_name,
                         promotion_plan->required_gates,
                         promotion_plan->evidence_assets,
                         promotion_plan->exit_condition));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_format(
    const hala_gis_crs_promotion_readiness_t* readiness,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;
    const char* current_commitment_name;
    const char* target_commitment_name;

    HALA_CHECK_PTR(readiness);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(readiness->promotion_stage);
    current_commitment_name = hala_gis_crs_commitment_name(readiness->current_commitment);
    target_commitment_name = hala_gis_crs_commitment_name(readiness->target_commitment);
    if (!stage_name || !current_commitment_name || !target_commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "promotion readiness contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "promotion_id=%s\ncapability_id=%s\ndisplay_name=%s\n"
                         "current_commitment=%s\ntarget_commitment=%s\npromotion_stage=%s\n"
                         "required_gate_ids=%s\npassed_gate_ids=%s\nmissing_gate_ids=%s\n"
                         "evidence_assets=%s\nbridge_dependency_ids=%s\nchain_ids=%s\n"
                         "stage_requirement_satisfied=%d\nall_chains_compare_ready=%d\n"
                         "all_chains_archive_ready=%d\nall_chains_trace_ready=%d\n"
                         "ready_for_promotion=%d\nblocking_reasons=%s\nnext_action=%s\n",
                         readiness->promotion_id ? readiness->promotion_id : "",
                         readiness->capability_id ? readiness->capability_id : "",
                         readiness->display_name ? readiness->display_name : "",
                         current_commitment_name,
                         target_commitment_name,
                         stage_name,
                         readiness->required_gate_ids,
                         readiness->passed_gate_ids,
                         readiness->missing_gate_ids,
                         readiness->evidence_assets,
                         readiness->bridge_dependency_ids,
                         readiness->chain_ids,
                         readiness->stage_requirement_satisfied,
                         readiness->all_chains_compare_ready,
                         readiness->all_chains_archive_ready,
                         readiness->all_chains_trace_ready,
                         readiness->ready_for_promotion,
                         readiness->blocking_reasons,
                         readiness->next_action));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_reference_relation_format(
    const hala_gis_crs_reference_relation_t* relation,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(relation);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "relation_id=%s\nworkflow_id=%s\nsubject_id=%s\nreference_profile=%s\n"
                         "relation_kind=%s\nrequirement_note=%s\n",
                         relation->relation_id,
                         relation->workflow_id,
                         relation->subject_id,
                         relation->reference_profile,
                         relation->relation_kind,
                         relation->requirement_note));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_bridge_plan_format(
    const hala_gis_crs_bridge_plan_t* bridge_plan,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;

    HALA_CHECK_PTR(bridge_plan);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(bridge_plan->allowed_stage);
    if (!stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "bridge plan contains invalid stage");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "bridge_id=%s\nbridge_scope=%s\nallowed_stage=%s\n"
                         "replacement_plan=%s\nexit_condition=%s\nvalidation_reference=%s\n",
                         bridge_plan->bridge_id,
                         bridge_plan->bridge_scope,
                         stage_name,
                         bridge_plan->replacement_plan,
                         bridge_plan->exit_condition,
                         bridge_plan->validation_reference));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_public_sample_format(
    const hala_gis_crs_public_sample_t* public_sample,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* commitment_name;

    HALA_CHECK_PTR(public_sample);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    commitment_name = hala_gis_crs_commitment_name(public_sample->commitment);
    if (!commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "public sample contains invalid commitment");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "sample_id=%s\nscenario=%s\nasset_path=%s\npurpose=%s\ncommitment=%s\n",
                         public_sample->sample_id,
                         public_sample->scenario,
                         public_sample->asset_path,
                         public_sample->purpose,
                         commitment_name));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_registry_diff_format(
    const hala_gis_crs_registry_diff_t* diff,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(diff);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "left_crs=%s\nright_crs=%s\nsame_datum=%d\n"
                         "same_temporal_frame=%d\nsame_coordinate_kind=%d\n"
                         "same_unit=%d\nsame_axis_count=%d\naccuracy_gap_m=%.6f\n"
                         "epoch_gap_years=%.6f\ncompatibility_score=%.3f\n"
                         "compare_basis=%s\n",
                         diff->left_crs_id,
                         diff->right_crs_id,
                         diff->same_datum,
                         diff->same_temporal_frame,
                         diff->same_coordinate_kind,
                         diff->same_unit,
                         diff->same_axis_count,
                         diff->accuracy_gap_m,
                         diff->epoch_gap_years,
                         diff->compatibility_score,
                         diff->compare_basis ? diff->compare_basis : ""));

    return HALA_OK;
}

HALA_EXPORT int32_t hala_gis_crs_workspace_asset_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries) +
           HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates) +
           HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets) +
           HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches);
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_asset_get(
    int32_t index,
    hala_gis_crs_workspace_asset_t* asset)
{
    const char* object_id = (const char*)0;
    hala_gis_crs_object_type_t object_type = HALA_GIS_CRS_OBJECT_CRS_REGISTRY;

    HALA_CHECK_PTR(asset);
    if (index < 0 || index >= hala_gis_crs_workspace_asset_count()) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace asset index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    if (index < HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries)) {
        object_type = HALA_GIS_CRS_OBJECT_CRS_REGISTRY;
        object_id = s_registry_entries[index].crs_id;
    } else {
        index -= HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries);
        if (index < HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates)) {
            object_type = HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE;
            object_id = s_survey_area_templates[index].template_id;
        } else {
            index -= HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates);
            if (index < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets)) {
                object_type = HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET;
                object_id = s_remote_task_sheets[index].task_sheet_id;
            } else {
                index -= HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets);
                object_type = HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE;
                object_id = s_dem_layer_caches[index].cache_id;
            }
        }
    }

    return s_workspace_asset_init_for_asset(object_type, object_id, asset);
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_asset_lookup(
    hala_gis_crs_object_type_t object_type,
    const char* object_id,
    hala_gis_crs_workspace_asset_t* asset)
{
    return s_workspace_asset_init_for_asset(object_type, object_id, asset);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_count(
    const char* workflow_id,
    int32_t* count)
{
    int32_t i;
    int32_t matches = 0;

    HALA_CHECK_PTR(count);
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    if (!s_find_workflow(workflow_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workflow %s",
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < hala_gis_crs_workspace_asset_count(); ++i) {
        hala_gis_crs_workspace_asset_t asset;
        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &asset));
        if (s_contains_token(asset.reuse_workflows, workflow_id)) {
            ++matches;
        }
    }

    *count = matches;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_get(
    const char* workflow_id,
    int32_t index,
    hala_gis_crs_workspace_asset_t* asset)
{
    int32_t i;
    int32_t match_index = 0;

    HALA_CHECK_PTR(asset);
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    if (!s_find_workflow(workflow_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workflow %s",
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (index < 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workflow asset index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < hala_gis_crs_workspace_asset_count(); ++i) {
        hala_gis_crs_workspace_asset_t candidate;
        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &candidate));
        if (!s_contains_token(candidate.reuse_workflows, workflow_id)) {
            continue;
        }
        if (match_index == index) {
            *asset = candidate;
            return HALA_OK;
        }
        ++match_index;
    }

    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                            "workflow asset index %d out of range for %s",
                            index,
                            workflow_id);
    return HALA_ERR_INVALID_ARG;
}

static hala_status_t s_build_workspace_entry(
    hala_gis_crs_workspace_entry_t* entry)
{
    hala_gis_crs_workspace_coverage_t coverage;
    size_t compare_offset = 0;
    size_t archive_offset = 0;
    int32_t i;
    int written;

    HALA_CHECK_PTR(entry);

    memset(entry, 0, sizeof(*entry));
    entry->entry_id = s_workspace_entry_id;
    entry->display_name = s_workspace_entry_display_name;
    entry->acceptance_report_source = s_workspace_acceptance_report_source;

    written = snprintf(entry->focus_workflows,
                       sizeof(entry->focus_workflows),
                       "%s",
                       s_workspace_focus_workflows);
    if (written < 0 || (size_t)written >= sizeof(entry->focus_workflows)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace entry focus workflows overflow");
        return HALA_ERR_INVALID_ARG;
    }
    written = snprintf(entry->view_modes,
                       sizeof(entry->view_modes),
                       "%s",
                       s_workspace_view_modes);
    if (written < 0 || (size_t)written >= sizeof(entry->view_modes)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace entry view modes overflow");
        return HALA_ERR_INVALID_ARG;
    }
    written = snprintf(entry->formal_asset_manifest,
                       sizeof(entry->formal_asset_manifest),
                       "%s",
                       s_workspace_formal_asset_manifest);
    if (written < 0 || (size_t)written >= sizeof(entry->formal_asset_manifest)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace entry formal asset manifest overflow");
        return HALA_ERR_INVALID_ARG;
    }
    written = snprintf(entry->formal_asset_manifest_keys,
                       sizeof(entry->formal_asset_manifest_keys),
                       "%s",
                       s_workspace_formal_asset_manifest_keys);
    if (written < 0 || (size_t)written >= sizeof(entry->formal_asset_manifest_keys)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace entry formal asset manifest keys overflow");
        return HALA_ERR_INVALID_ARG;
    }

    HALA_CHECK(hala_gis_crs_workspace_coverage_build(&coverage));
    entry->workspace_asset_count = coverage.workspace_asset_count;
    entry->compare_ready_asset_count = coverage.compare_ready_asset_count;
    entry->archive_ready_asset_count = coverage.archive_ready_asset_count;
    entry->trace_ready_asset_count = coverage.trace_ready_asset_count;
    entry->all_workspace_assets_compare_ready = coverage.all_workspace_assets_compare_ready;
    entry->all_workspace_assets_archive_ready = coverage.all_workspace_assets_archive_ready;
    entry->all_task_sheets_trace_ready = coverage.all_task_sheets_trace_ready;

    for (i = 0; i < entry->workspace_asset_count; ++i) {
        hala_gis_crs_workspace_asset_t asset;

        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &asset));
        if (s_is_non_empty(asset.compare_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(entry->compare_ready_assets,
                                                    sizeof(entry->compare_ready_assets),
                                                    &compare_offset,
                                                    &asset));
        }
        if (s_is_non_empty(asset.archive_scope) && s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(entry->archive_ready_assets,
                                                    sizeof(entry->archive_ready_assets),
                                                    &archive_offset,
                                                    &asset));
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_entry_get(
    hala_gis_crs_workspace_entry_t* entry)
{
    return s_build_workspace_entry(entry);
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_entry_lookup(
    const char* entry_id,
    hala_gis_crs_workspace_entry_t* entry)
{
    HALA_CHECK_PTR(entry);
    HALA_CHECK(s_require_non_empty(entry_id, "entry_id"));
    if (strcmp(entry_id, s_workspace_entry_id) != 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workspace entry %s",
                                entry_id);
        return HALA_ERR_INVALID_ARG;
    }
    return s_build_workspace_entry(entry);
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_entry_format(
    const hala_gis_crs_workspace_entry_t* entry,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(entry);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "entry_id=%s\ndisplay_name=%s\nfocus_workflows=%s\n"
                         "view_modes=%s\nworkspace_asset_count=%d\n"
                         "compare_ready_asset_count=%d\narchive_ready_asset_count=%d\n"
                         "trace_ready_asset_count=%d\ncompare_ready_assets=%s\n"
                         "archive_ready_assets=%s\nformal_asset_manifest_keys=%s\n"
                         "acceptance_report_source=%s\n"
                         "all_workspace_assets_compare_ready=%d\n"
                         "all_workspace_assets_archive_ready=%d\n"
                         "all_task_sheets_trace_ready=%d\n",
                         entry->entry_id ? entry->entry_id : "",
                         entry->display_name ? entry->display_name : "",
                         entry->focus_workflows,
                         entry->view_modes,
                         entry->workspace_asset_count,
                         entry->compare_ready_asset_count,
                         entry->archive_ready_asset_count,
                         entry->trace_ready_asset_count,
                         entry->compare_ready_assets,
                         entry->archive_ready_assets,
                         entry->formal_asset_manifest_keys,
                         entry->acceptance_report_source ? entry->acceptance_report_source : "",
                         entry->all_workspace_assets_compare_ready,
                         entry->all_workspace_assets_archive_ready,
                         entry->all_task_sheets_trace_ready));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_asset_format(
    const hala_gis_crs_workspace_asset_t* asset,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* object_type_id;
    const char* commitment_name;
    char object_key[256];
    int written;

    HALA_CHECK_PTR(asset);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    object_type_id = s_formal_object_id_from_type(asset->object_type);
    commitment_name = hala_gis_crs_commitment_name(asset->commitment);
    if (!object_type_id || !commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace asset contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }

    written = snprintf(object_key, sizeof(object_key), "%s::%s", object_type_id, asset->object_id);
    if (written < 0 || (size_t)written >= sizeof(object_key)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workspace asset key overflow for %s",
                                asset->object_id ? asset->object_id : "");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "object_key=%s\nobject_type=%s\nobject_id=%s\ndisplay_name=%s\nasset_path=%s\n"
                         "commitment=%s\nreuse_workflows=%s\nintegration_targets=%s\n"
                         "compare_anchor=%s\narchive_scope=%s\ntrace_anchor=%s\n",
                         object_key,
                         object_type_id,
                         asset->object_id,
                         asset->display_name,
                         asset->asset_path,
                         commitment_name,
                         asset->reuse_workflows,
                         asset->integration_targets,
                         asset->compare_anchor,
                         asset->archive_scope,
                         asset->trace_anchor));

    return HALA_OK;
}

HALA_EXPORT int32_t hala_gis_crs_workflow_asset_bundle_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_workflows);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_bundle_get(
    int32_t index,
    hala_gis_crs_workflow_asset_bundle_t* bundle)
{
    HALA_CHECK_PTR(bundle);
    if (index < 0 || index >= hala_gis_crs_workflow_asset_bundle_count()) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workflow asset bundle index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }
    return s_init_workflow_asset_bundle(&s_workflows[index], bundle);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_bundle_lookup(
    const char* workflow_id,
    hala_gis_crs_workflow_asset_bundle_t* bundle)
{
    const hala_gis_crs_workflow_contract_t* workflow;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    workflow = s_find_workflow(workflow_id);
    if (!workflow) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workflow %s",
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    return s_init_workflow_asset_bundle(workflow, bundle);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_bundle_format(
    const hala_gis_crs_workflow_asset_bundle_t* bundle,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "workflow_id=%s\ndisplay_name=%s\nrequired_objects=%s\n"
                         "output_objects=%s\nasset_ids=%s\ncompare_ready_asset_ids=%s\n"
                         "archive_ready_asset_ids=%s\ntrace_ready_asset_ids=%s\n"
                         "integration_targets=%s\nmissing_required_objects=%s\n"
                         "public_mainline_ready=%d\n",
                         bundle->workflow_id ? bundle->workflow_id : "",
                         bundle->display_name ? bundle->display_name : "",
                         bundle->required_objects,
                         bundle->output_objects,
                         bundle->asset_ids,
                         bundle->compare_ready_asset_ids,
                         bundle->archive_ready_asset_ids,
                         bundle->trace_ready_asset_ids,
                         bundle->integration_targets,
                         bundle->missing_required_objects,
                         bundle->public_mainline_ready));

    return HALA_OK;
}

HALA_EXPORT int32_t hala_gis_crs_workflow_freeze_record_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_workflows);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_freeze_record_get(
    int32_t index,
    hala_gis_crs_workflow_freeze_record_t* record)
{
    HALA_CHECK_PTR(record);
    if (index < 0 || index >= hala_gis_crs_workflow_freeze_record_count()) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "workflow freeze record index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }
    return s_init_workflow_freeze_record(&s_workflows[index], record);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_freeze_record_lookup(
    const char* workflow_id,
    hala_gis_crs_workflow_freeze_record_t* record)
{
    const hala_gis_crs_workflow_contract_t* workflow;

    HALA_CHECK_PTR(record);
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    workflow = s_find_workflow(workflow_id);
    if (!workflow) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workflow %s",
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    return s_init_workflow_freeze_record(workflow, record);
}

HALA_EXPORT hala_status_t hala_gis_crs_workflow_freeze_record_format(
    const hala_gis_crs_workflow_freeze_record_t* record,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(record);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "workflow_id=%s\nname=%s\nrequired_objects=%s\n"
                         "output_objects=%s\nworkspace_asset_keys=%s\n"
                         "compare_ready_asset_keys=%s\narchive_ready_asset_keys=%s\n"
                         "trace_ready_asset_keys=%s\nformat_route_ids=%s\n"
                         "temporal_contract_ids=%s\ntask_trace_report_ids=%s\n"
                         "public_sample_ids=%s\n"
                         "public_execution_chain_ids=%s\ninternal_validation_chain_ids=%s\n"
                         "reference_relation_ids=%s\nshared_reuse_ids=%s\n"
                         "bridge_dependency_ids=%s\nintegration_targets=%s\n"
                         "public_mainline_ready=%d\ncompare_ready=%d\narchive_ready=%d\n"
                         "trace_ready=%d\ntemporal_reference_aligned=%d\n"
                         "task_traceability_ready=%d\nfreeze_ready=%d\nblocking_reasons=%s\n",
                         record->workflow_id ? record->workflow_id : "",
                         record->display_name ? record->display_name : "",
                         record->required_objects,
                         record->output_objects,
                         record->workspace_asset_keys,
                         record->compare_ready_asset_keys,
                         record->archive_ready_asset_keys,
                         record->trace_ready_asset_keys,
                         record->format_route_ids,
                         record->temporal_contract_ids,
                         record->task_trace_report_ids,
                         record->public_sample_ids,
                         record->public_execution_chain_ids,
                         record->internal_validation_chain_ids,
                         record->reference_relation_ids,
                         record->shared_reuse_ids,
                         record->bridge_dependency_ids,
                         record->integration_targets,
                         record->public_mainline_ready,
                         record->compare_ready,
                         record->archive_ready,
                         record->trace_ready,
                         record->temporal_reference_aligned,
                         record->task_traceability_ready,
                         record->freeze_ready,
                         record->blocking_reasons));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_coverage_build(
    hala_gis_crs_workspace_coverage_t* coverage)
{
    int32_t i;

    HALA_CHECK_PTR(coverage);

    memset(coverage, 0, sizeof(*coverage));
    coverage->entry_id = s_workspace_entry_id;
    coverage->workspace_asset_count = hala_gis_crs_workspace_asset_count();

    for (i = 0; i < coverage->workspace_asset_count; ++i) {
        hala_gis_crs_workspace_asset_t asset;
        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &asset));
        if (s_is_non_empty(asset.compare_anchor)) {
            coverage->compare_ready_asset_count += 1;
        }
        if (s_is_non_empty(asset.archive_scope) && s_is_non_empty(asset.trace_anchor)) {
            coverage->archive_ready_asset_count += 1;
        }
        if (s_is_non_empty(asset.trace_anchor)) {
            coverage->trace_ready_asset_count += 1;
        }
    }

    coverage->all_workspace_assets_compare_ready =
        coverage->compare_ready_asset_count == coverage->workspace_asset_count;
    coverage->all_workspace_assets_archive_ready =
        coverage->archive_ready_asset_count == coverage->workspace_asset_count;
    coverage->all_task_sheets_trace_ready = 1;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (!s_task_sheet_is_traceable(&s_remote_task_sheets[i])) {
            coverage->all_task_sheets_trace_ready = 0;
            break;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_workspace_coverage_format(
    const hala_gis_crs_workspace_coverage_t* coverage,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    char compare_ready_assets[HALA_GIS_CRS_LIST_CAP];
    char archive_ready_assets[HALA_GIS_CRS_LIST_CAP];
    char trace_ready_assets[HALA_GIS_CRS_LIST_CAP];
    size_t compare_offset = 0;
    size_t archive_offset = 0;
    size_t trace_offset = 0;
    int32_t i;

    HALA_CHECK_PTR(coverage);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    compare_ready_assets[0] = '\0';
    archive_ready_assets[0] = '\0';
    trace_ready_assets[0] = '\0';

    for (i = 0; i < hala_gis_crs_workspace_asset_count(); ++i) {
        hala_gis_crs_workspace_asset_t asset;

        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &asset));
        if (s_is_non_empty(asset.compare_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(compare_ready_assets,
                                                    sizeof(compare_ready_assets),
                                                    &compare_offset,
                                                    &asset));
        }
        if (s_is_non_empty(asset.archive_scope) && s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(archive_ready_assets,
                                                    sizeof(archive_ready_assets),
                                                    &archive_offset,
                                                    &asset));
        }
        if (s_is_non_empty(asset.trace_anchor)) {
            HALA_CHECK(s_append_workspace_asset_key(trace_ready_assets,
                                                    sizeof(trace_ready_assets),
                                                    &trace_offset,
                                                    &asset));
        }
    }

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "entry_id=%s\nworkspace_asset_count=%d\n"
                         "compare_ready_asset_count=%d\narchive_ready_asset_count=%d\n"
                         "trace_ready_asset_count=%d\ncompare_ready_assets=%s\n"
                         "archive_ready_assets=%s\ntrace_ready_assets=%s\n"
                         "all_workspace_assets_compare_ready=%d\n"
                         "all_workspace_assets_archive_ready=%d\n"
                         "all_task_sheets_trace_ready=%d\n",
                         coverage->entry_id,
                         coverage->workspace_asset_count,
                         coverage->compare_ready_asset_count,
                         coverage->archive_ready_asset_count,
                         coverage->trace_ready_asset_count,
                         compare_ready_assets,
                         archive_ready_assets,
                         trace_ready_assets,
                         coverage->all_workspace_assets_compare_ready,
                         coverage->all_workspace_assets_archive_ready,
                         coverage->all_task_sheets_trace_ready));
    return HALA_OK;
}

HALA_EXPORT int32_t hala_gis_crs_format_route_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates) +
           HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets);
}

HALA_EXPORT hala_status_t hala_gis_crs_format_route_get(
    int32_t index,
    hala_gis_crs_format_route_t* route)
{
    HALA_CHECK_PTR(route);

    if (index < 0 || index >= hala_gis_crs_format_route_count()) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "format route index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }
    if (index < HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates)) {
        return s_init_format_route_from_template(&s_survey_area_templates[index], route);
    }
    return s_init_format_route_from_task_sheet(
        &s_remote_task_sheets[index - HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates)],
        route);
}

HALA_EXPORT hala_status_t hala_gis_crs_format_route_count_for_workflow(
    const char* workflow_id,
    int32_t* count)
{
    int32_t i;
    int32_t matches = 0;

    HALA_CHECK_PTR(count);
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    if (!s_find_workflow(workflow_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workflow %s",
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < hala_gis_crs_format_route_count(); ++i) {
        hala_gis_crs_format_route_t route;
        HALA_CHECK(hala_gis_crs_format_route_get(i, &route));
        if (s_streq(route.workflow_id, workflow_id)) {
            ++matches;
        }
    }

    *count = matches;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_format_route_get_for_workflow(
    const char* workflow_id,
    int32_t index,
    hala_gis_crs_format_route_t* route)
{
    int32_t i;
    int32_t match_index = 0;

    HALA_CHECK_PTR(route);
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    if (!s_find_workflow(workflow_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown workflow %s",
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (index < 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "format route index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    for (i = 0; i < hala_gis_crs_format_route_count(); ++i) {
        hala_gis_crs_format_route_t candidate;
        HALA_CHECK(hala_gis_crs_format_route_get(i, &candidate));
        if (!s_streq(candidate.workflow_id, workflow_id)) {
            continue;
        }
        if (match_index == index) {
            *route = candidate;
            return HALA_OK;
        }
        ++match_index;
    }

    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                            "format route index %d out of range for %s",
                            index,
                            workflow_id);
    return HALA_ERR_INVALID_ARG;
}

HALA_EXPORT hala_status_t hala_gis_crs_format_route_lookup(
    const char* route_id,
    hala_gis_crs_format_route_t* route)
{
    int32_t i;

    HALA_CHECK(s_require_non_empty(route_id, "route_id"));
    HALA_CHECK_PTR(route);

    for (i = 0; i < hala_gis_crs_format_route_count(); ++i) {
        hala_gis_crs_format_route_t candidate;
        HALA_CHECK(hala_gis_crs_format_route_get(i, &candidate));
        if (s_streq(route_id, candidate.route_id)) {
            *route = candidate;
            return HALA_OK;
        }
    }

    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                            "unknown format route %s",
                            route_id);
    return HALA_ERR_INVALID_ARG;
}

HALA_EXPORT hala_status_t hala_gis_crs_format_route_format(
    const hala_gis_crs_format_route_t* route,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(route);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "route_id=%s\nroute_kind=%s\nowner_id=%s\nname=%s\n"
                         "workflow_id=%s\ninput_formats=%s\noutput_formats=%s\n"
                         "boundary_version=%s\nboundary_unit=%s\n"
                         "boundary_encoding=%s\nboundary_precision=%s\n"
                         "integration_targets=%s\ncompare_anchor=%s\n"
                         "baseline_reference=%s\n",
                         route->route_id,
                         route->route_kind ? route->route_kind : "",
                         route->owner_id ? route->owner_id : "",
                         route->display_name ? route->display_name : "",
                         route->workflow_id ? route->workflow_id : "",
                         route->input_formats ? route->input_formats : "",
                         route->output_formats ? route->output_formats : "",
                         route->boundary_version_declaration
                             ? route->boundary_version_declaration
                             : "",
                         route->boundary_unit_declaration
                             ? route->boundary_unit_declaration
                             : "",
                         route->boundary_encoding_declaration
                             ? route->boundary_encoding_declaration
                             : "",
                         route->boundary_precision_declaration
                             ? route->boundary_precision_declaration
                             : "",
                         route->integration_targets ? route->integration_targets : "",
                         route->compare_anchor ? route->compare_anchor : "",
                         route->baseline_reference ? route->baseline_reference : ""));
    return HALA_OK;
}

HALA_EXPORT int32_t hala_gis_crs_task_trace_report_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets);
}

HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_get(
    int32_t index,
    hala_gis_crs_task_trace_report_t* report)
{
    HALA_CHECK_PTR(report);

    if (index < 0 || index >= hala_gis_crs_task_trace_report_count()) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task trace report index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    return s_init_task_trace_report(&s_remote_task_sheets[index], report);
}

HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_count_for_workflow(
    const char* workflow_id,
    int32_t* count)
{
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    HALA_CHECK_PTR(count);

    *count = s_count_task_trace_reports_for_workflow_internal(workflow_id);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_get_for_workflow(
    const char* workflow_id,
    int32_t index,
    hala_gis_crs_task_trace_report_t* report)
{
    const hala_gis_crs_remote_task_sheet_t* task_sheet;

    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));
    HALA_CHECK_PTR(report);

    task_sheet = s_task_trace_report_for_workflow_at(workflow_id, index);
    if (!task_sheet) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "task trace report index %d out of range for %s",
                                index,
                                workflow_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_init_task_trace_report(task_sheet, report);
}

HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_lookup(
    const char* task_sheet_id,
    hala_gis_crs_task_trace_report_t* report)
{
    const hala_gis_crs_remote_task_sheet_t* task_sheet;

    HALA_CHECK(s_require_non_empty(task_sheet_id, "task_sheet_id"));
    HALA_CHECK_PTR(report);

    task_sheet = s_find_task_sheet(task_sheet_id);
    if (!task_sheet) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown task trace report %s",
                                task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_init_task_trace_report(task_sheet, report);
}

HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_format(
    const hala_gis_crs_task_trace_report_t* report,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "task_sheet_id=%s\nname=%s\nworkflow_id=%s\nscenario=%s\n"
                         "source_crs_id=%s\ntarget_crs_id=%s\n"
                         "source_temporal_frame_id=%s\ntarget_temporal_frame_id=%s\n"
                         "target_template_id=%s\ndem_cache_id=%s\n"
                         "metadata_field_count=%d\ndiagnostic_count=%d\n"
                         "version_trace_count=%d\ndiagnostic_tags=%s\n"
                         "version_tags=%s\nbaseline_reference=%s\n"
                         "latest_version_tag=%s\nlatest_evidence_asset=%s\n"
                         "latest_recorded_at=%s\ndeclared_input_format=%s\n"
                         "source_reference_epoch=%s\ntarget_reference_epoch=%s\n"
                         "temporal_reference_policy=%s\n"
                         "format_version_declaration=%s\nunit_declaration=%s\n"
                         "encoding_declaration=%s\nprecision_declaration=%s\n"
                         "compare_anchor=%s\narchive_scope=%s\ntrace_anchor=%s\n"
                         "integration_targets=%s\ntemporal_reference_aligned=%d\n"
                         "traceable=%d\n",
                         report->task_sheet_id,
                         report->display_name ? report->display_name : "",
                         report->workflow_id ? report->workflow_id : "",
                         report->scenario ? report->scenario : "",
                         report->source_crs_id ? report->source_crs_id : "",
                         report->target_crs_id ? report->target_crs_id : "",
                         report->source_temporal_frame_id ? report->source_temporal_frame_id : "",
                         report->target_temporal_frame_id ? report->target_temporal_frame_id : "",
                         report->target_template_id ? report->target_template_id : "",
                         report->dem_cache_id ? report->dem_cache_id : "",
                         report->metadata_field_count,
                         report->diagnostic_count,
                         report->version_trace_count,
                         report->diagnostic_tags,
                         report->version_tags,
                         report->baseline_reference ? report->baseline_reference : "",
                         report->latest_version_tag ? report->latest_version_tag : "",
                         report->latest_evidence_asset ? report->latest_evidence_asset : "",
                         report->latest_recorded_at ? report->latest_recorded_at : "",
                         report->declared_input_format ? report->declared_input_format : "",
                         report->source_reference_epoch ? report->source_reference_epoch : "",
                         report->target_reference_epoch ? report->target_reference_epoch : "",
                         report->temporal_reference_policy ? report->temporal_reference_policy : "",
                         report->format_version_declaration
                             ? report->format_version_declaration
                             : "",
                         report->unit_declaration ? report->unit_declaration : "",
                         report->encoding_declaration ? report->encoding_declaration : "",
                         report->precision_declaration ? report->precision_declaration : "",
                         report->compare_anchor ? report->compare_anchor : "",
                         report->archive_scope ? report->archive_scope : "",
                         report->trace_anchor ? report->trace_anchor : "",
                         report->integration_targets ? report->integration_targets : "",
                         report->temporal_reference_aligned,
                         report->traceable));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_freeze_readiness_report_build(
    hala_gis_crs_freeze_readiness_report_t* report)
{
    int32_t i;
    hala_gis_crs_acceptance_report_t acceptance;
    hala_gis_crs_workspace_coverage_t coverage;
    size_t blocking_offset = 0;

    HALA_CHECK_PTR(report);

    memset(report, 0, sizeof(*report));
    report->packet_id = HALA_GIS_CRS_PACKET_ID;
    report->stage = HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN;
    report->formal_object_count = HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects);
    report->workflow_count = HALA_GIS_CRS_ARRAY_COUNT(s_workflows);
    report->stage_delivery_count = HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries);
    report->public_sample_count = HALA_GIS_CRS_ARRAY_COUNT(s_public_samples);
    report->bridge_plan_count = HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans);
    report->promotion_plan_count = HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans);
    report->workflow_bundle_count = HALA_GIS_CRS_ARRAY_COUNT(s_workflows);

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_capabilities); ++i) {
        if (s_capabilities[i].commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE) {
            report->public_capability_count += 1;
        } else {
            report->internal_capability_count += 1;
        }
    }

    HALA_CHECK(hala_gis_crs_workspace_coverage_build(&coverage));
    report->compare_ready_asset_count = coverage.compare_ready_asset_count;
    report->archive_ready_asset_count = coverage.archive_ready_asset_count;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (s_task_sheet_is_traceable(&s_remote_task_sheets[i])) {
            report->traceable_task_sheet_count += 1;
        }
    }

    HALA_CHECK(hala_gis_crs_acceptance_report_evaluate(
        s_frozen_acceptance_metrics,
        HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics),
        &acceptance));
    report->all_acceptance_passed = acceptance.all_passed;
    HALA_CHECK(s_build_core_format_lists(report->covered_core_formats,
                                         sizeof(report->covered_core_formats),
                                         report->missing_core_formats,
                                         sizeof(report->missing_core_formats),
                                         &report->all_core_formats_covered));
    HALA_CHECK(s_build_missing_required_objects(report->missing_required_objects,
                                                sizeof(report->missing_required_objects)));
    report->all_view_modes_covered = 1;

    report->blocking_reasons[0] = '\0';
    if (!report->all_acceptance_passed) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "acceptance_gates"));
    }
    if (!report->all_core_formats_covered) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "core_format_coverage"));
    }
    if (s_is_non_empty(report->missing_required_objects)) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "workflow_required_objects"));
    }
    if (!coverage.all_task_sheets_trace_ready) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "task_sheet_traceability"));
    }
    if (!coverage.all_workspace_assets_compare_ready) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "workspace_compare_readiness"));
    }
    if (!coverage.all_workspace_assets_archive_ready) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "workspace_archive_readiness"));
    }
    if (!report->all_view_modes_covered) {
        HALA_CHECK(s_append_token_list_item(report->blocking_reasons,
                                            sizeof(report->blocking_reasons),
                                            &blocking_offset,
                                            "workspace_view_modes"));
    }

    {
        const int written = snprintf(report->status,
                                     sizeof(report->status),
                                     "%s",
                                     blocking_offset == 0 ? "ready" : "blocked");
        if (written < 0 || (size_t)written >= sizeof(report->status)) {
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "freeze readiness status overflow");
            return HALA_ERR_INVALID_ARG;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_freeze_readiness_report_format(
    const hala_gis_crs_freeze_readiness_report_t* report,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;

    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(report->stage);
    if (!stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "freeze readiness report contains invalid stage");
        return HALA_ERR_INVALID_ARG;
    }

    buf[0] = '\0';
    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "packet_id=%s\nstage=%s\nstatus=%s\n"
                         "public_capability_count=%d\ninternal_capability_count=%d\n"
                         "formal_object_count=%d\nworkflow_count=%d\n"
                         "stage_delivery_count=%d\npublic_sample_count=%d\n"
                         "bridge_plan_count=%d\npromotion_plan_count=%d\n"
                         "compare_ready_asset_count=%d\narchive_ready_asset_count=%d\n"
                         "traceable_task_sheet_count=%d\nworkflow_bundle_count=%d\n"
                         "covered_core_formats=%s\n"
                         "missing_core_formats=%s\nmissing_required_objects=%s\n"
                         "all_acceptance_passed=%d\nall_core_formats_covered=%d\n"
                         "all_view_modes_covered=%d\nblocking_reasons=%s\n",
                         report->packet_id,
                         stage_name,
                         report->status,
                         report->public_capability_count,
                         report->internal_capability_count,
                         report->formal_object_count,
                         report->workflow_count,
                         report->stage_delivery_count,
                         report->public_sample_count,
                         report->bridge_plan_count,
                         report->promotion_plan_count,
                         report->compare_ready_asset_count,
                         report->archive_ready_asset_count,
                         report->traceable_task_sheet_count,
                         report->workflow_bundle_count,
                         report->covered_core_formats,
                         report->missing_core_formats,
                         report->missing_required_objects,
                         report->all_acceptance_passed,
                         report->all_core_formats_covered,
                         report->all_view_modes_covered,
                         report->blocking_reasons));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_acceptance_gate_evaluate(
    const char* gate_id,
    double observed_value,
    hala_gis_crs_gate_evaluation_t* evaluation)
{
    const hala_gis_crs_acceptance_gate_t* gate;

    HALA_CHECK(s_require_non_empty(gate_id, "gate_id"));
    HALA_CHECK_PTR(evaluation);

    gate = s_find_acceptance_gate(gate_id);
    if (!gate) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "unknown acceptance gate %s",
                                gate_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_acceptance_gate_evaluate_from_gate(gate, observed_value, evaluation);
}

HALA_EXPORT hala_status_t hala_gis_crs_acceptance_report_gate_get(
    const hala_gis_crs_metric_observation_t* observations,
    int32_t observation_count,
    int32_t index,
    hala_gis_crs_gate_evaluation_t* evaluation)
{
    const hala_gis_crs_acceptance_gate_t* gate;
    const hala_gis_crs_metric_observation_t* observation;

    HALA_CHECK_PTR(evaluation);
    if (index < 0 || index >= HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "acceptance gate evaluation index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    gate = s_gate_at(index);
    observation = s_find_metric_observation(observations,
                                            observation_count,
                                            gate->metric_id);
    if (!observation) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "missing observation for metric %s",
                                gate->metric_id);
        return HALA_ERR_INVALID_ARG;
    }

    return s_acceptance_gate_evaluate_from_gate(gate,
                                                observation->value,
                                                evaluation);
}

HALA_EXPORT hala_status_t hala_gis_crs_acceptance_report_evaluate(
    const hala_gis_crs_metric_observation_t* observations,
    int32_t observation_count,
    hala_gis_crs_acceptance_report_t* report)
{
    int32_t i;
    int32_t passed = 0;

    HALA_CHECK_PTR(report);
    if (!observations || observation_count <= 0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "acceptance observations must be present");
        return HALA_ERR_INVALID_ARG;
    }

    memset(report, 0, sizeof(*report));
    report->packet_id = HALA_GIS_CRS_PACKET_ID;
    report->stage = HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN;
    report->gate_count = HALA_GIS_CRS_ARRAY_COUNT(s_acceptance_gates);

    for (i = 0; i < report->gate_count; ++i) {
        hala_gis_crs_gate_evaluation_t evaluation;
        HALA_CHECK(hala_gis_crs_acceptance_report_gate_get(observations,
                                                           observation_count,
                                                           i,
                                                           &evaluation));
        if (evaluation.passed) {
            ++passed;
        }
    }

    report->passed_gate_count = passed;
    report->failed_gate_count = report->gate_count - passed;
    report->all_passed = (report->failed_gate_count == 0);
    report->pass_ratio = report->gate_count > 0
                             ? (double)report->passed_gate_count / (double)report->gate_count
                             : 1.0;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_gate_evaluation_format(
    const hala_gis_crs_gate_evaluation_t* evaluation,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* dimension_name;

    HALA_CHECK_PTR(evaluation);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    dimension_name = hala_gis_crs_gate_dimension_name(evaluation->dimension);
    if (!dimension_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "gate evaluation contains invalid dimension");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "gate_id=%s\ndimension=%s\nmetric_id=%s\ncomparator=%s\n"
                         "threshold=%.12g\nobserved_value=%.12g\nunit=%s\npassed=%d\n"
                         "evidence_assets=%s\ndiagnostic_tag=%s\n",
                         evaluation->gate_id,
                         dimension_name,
                         evaluation->metric_id,
                         evaluation->comparator,
                         evaluation->threshold,
                         evaluation->observed_value,
                         evaluation->unit,
                         evaluation->passed,
                         evaluation->evidence_assets,
                         evaluation->diagnostic_tag));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_acceptance_report_format(
    const hala_gis_crs_acceptance_report_t* report,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;

    HALA_CHECK_PTR(report);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(report->stage);
    if (!stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "acceptance report contains invalid stage");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "packet_id=%s\nstage=%s\ngate_count=%d\npassed_gate_count=%d\n"
                         "failed_gate_count=%d\npass_ratio=%.6f\nall_passed=%d\n",
                         report->packet_id,
                         stage_name,
                         report->gate_count,
                         report->passed_gate_count,
                         report->failed_gate_count,
                         report->pass_ratio,
                         report->all_passed));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_freeze_summary_build(
    hala_gis_crs_freeze_summary_t* summary)
{
    int32_t i;
    hala_gis_crs_acceptance_report_t report;
    static const char* const s_required_core_formats[] = {
        "GeoJSON",
        "GeoPackage",
        "GeoTIFF",
        "COG",
        "Shapefile",
        "FileGDB"
    };

    HALA_CHECK_PTR(summary);

    memset(summary, 0, sizeof(*summary));
    summary->packet_id = HALA_GIS_CRS_PACKET_ID;
    summary->stage = HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN;
    summary->formal_object_count = HALA_GIS_CRS_ARRAY_COUNT(s_formal_objects);
    summary->workflow_count = HALA_GIS_CRS_ARRAY_COUNT(s_workflows);
    summary->stage_delivery_count = HALA_GIS_CRS_ARRAY_COUNT(s_stage_deliveries);
    summary->public_sample_count = HALA_GIS_CRS_ARRAY_COUNT(s_public_samples);
    summary->bridge_plan_count = HALA_GIS_CRS_ARRAY_COUNT(s_bridge_plans);
    summary->promotion_plan_count = HALA_GIS_CRS_ARRAY_COUNT(s_promotion_plans);

    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_capabilities); ++i) {
        if (s_capabilities[i].commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE) {
            summary->public_capability_count += 1;
        } else {
            summary->internal_capability_count += 1;
        }
    }
    for (i = 0; i < hala_gis_crs_workspace_asset_count(); ++i) {
        hala_gis_crs_workspace_asset_t asset;
        HALA_CHECK(hala_gis_crs_workspace_asset_get(i, &asset));
        if (s_is_non_empty(asset.compare_anchor)) {
            summary->compare_ready_asset_count += 1;
        }
        if (s_is_non_empty(asset.archive_scope) && s_is_non_empty(asset.trace_anchor)) {
            summary->archive_ready_asset_count += 1;
        }
    }
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets); ++i) {
        if (s_task_sheet_is_traceable(&s_remote_task_sheets[i])) {
            summary->traceable_task_sheet_count += 1;
        }
    }

    HALA_CHECK(hala_gis_crs_acceptance_report_evaluate(
        s_frozen_acceptance_metrics,
        HALA_GIS_CRS_ARRAY_COUNT(s_frozen_acceptance_metrics),
        &report));
    summary->all_acceptance_passed = report.all_passed;
    summary->all_core_formats_covered = 1;
    for (i = 0; i < HALA_GIS_CRS_ARRAY_COUNT(s_required_core_formats); ++i) {
        if (!s_format_is_covered_in_foundation(s_required_core_formats[i])) {
            summary->all_core_formats_covered = 0;
            break;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_freeze_summary_format(
    const hala_gis_crs_freeze_summary_t* summary,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* stage_name;

    HALA_CHECK_PTR(summary);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    stage_name = hala_gis_crs_stage_name(summary->stage);
    if (!stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "freeze summary contains invalid stage");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "packet_id=%s\nstage=%s\npublic_capability_count=%d\n"
                         "internal_capability_count=%d\ncompare_ready_asset_count=%d\n"
                         "archive_ready_asset_count=%d\ntraceable_task_sheet_count=%d\n"
                         "formal_object_count=%d\nworkflow_count=%d\n"
                         "stage_delivery_count=%d\npublic_sample_count=%d\n"
                         "bridge_plan_count=%d\npromotion_plan_count=%d\n"
                         "all_acceptance_passed=%d\nall_core_formats_covered=%d\n",
                         summary->packet_id,
                         stage_name,
                         summary->public_capability_count,
                         summary->internal_capability_count,
                         summary->compare_ready_asset_count,
                         summary->archive_ready_asset_count,
                         summary->traceable_task_sheet_count,
                         summary->formal_object_count,
                         summary->workflow_count,
                         summary->stage_delivery_count,
                         summary->public_sample_count,
                         summary->bridge_plan_count,
                         summary->promotion_plan_count,
                         summary->all_acceptance_passed,
                         summary->all_core_formats_covered));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_ellipsoid_lookup_by_crs(
    const char* crs_id,
    hala_gis_crs_ellipsoid_t* ellipsoid)
{
    const hala_gis_crs_registry_entry_t* entry;
    const hala_gis_crs_ellipsoid_t* resolved_ellipsoid;

    HALA_CHECK_PTR(ellipsoid);
    HALA_CHECK(s_require_non_empty(crs_id, "crs_id"));

    entry = s_find_registry_entry(crs_id);
    if (!entry) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG, "unknown CRS %s", crs_id);
        return HALA_ERR_INVALID_ARG;
    }

    resolved_ellipsoid = s_find_ellipsoid_by_datum(entry->datum_id);
    if (!resolved_ellipsoid) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "datum %s does not have a frozen ellipsoid profile",
                                entry->datum_id);
        return HALA_ERR_INVALID_ARG;
    }

    *ellipsoid = *resolved_ellipsoid;
    ellipsoid->crs_id = entry->crs_id;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_geodesic_inverse(
    const char* crs_id,
    double start_latitude_deg,
    double start_longitude_deg,
    double end_latitude_deg,
    double end_longitude_deg,
    hala_gis_crs_geodesic_inverse_result_t* result)
{
    const hala_gis_crs_registry_entry_t* entry;
    const hala_gis_crs_ellipsoid_t* ellipsoid;
    const double tol = HALA_GIS_CRS_GEODESIC_TOL;
    const int32_t max_iter = HALA_GIS_CRS_GEODESIC_MAX_ITER;
    double a;
    double f;
    double b;
    double phi1;
    double phi2;
    double l;
    double u1;
    double u2;
    double sin_u1;
    double cos_u1;
    double sin_u2;
    double cos_u2;
    double lambda;
    double residual = 0.0;
    int32_t iter;

    HALA_CHECK_PTR(result);
    memset(result, 0, sizeof(*result));
    result->diagnostic_tag = "crs.geodesic.inverse";

    if (!s_is_finite_number(start_latitude_deg) ||
        !s_is_finite_number(start_longitude_deg) ||
        !s_is_finite_number(end_latitude_deg) ||
        !s_is_finite_number(end_longitude_deg) ||
        fabs(start_latitude_deg) > 90.0 ||
        fabs(end_latitude_deg) > 90.0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "geodesic inverse expects finite latitude/longitude degrees");
        return HALA_ERR_INVALID_ARG;
    }

    HALA_CHECK(s_lookup_geodesic_entry(crs_id, &entry, &ellipsoid));

    result->crs_id = entry->crs_id;
    result->ellipsoid_id = ellipsoid->ellipsoid_id;

    if (fabs(start_latitude_deg - end_latitude_deg) <= tol &&
        fabs(s_normalize_longitude_deg(end_longitude_deg - start_longitude_deg)) <= tol) {
        result->converged = 1;
        return HALA_OK;
    }

    a = ellipsoid->semi_major_axis_m;
    f = 1.0 / ellipsoid->inverse_flattening;
    b = a * (1.0 - f);
    phi1 = s_deg_to_rad(start_latitude_deg);
    phi2 = s_deg_to_rad(end_latitude_deg);
    l = s_normalize_delta_rad(s_deg_to_rad(end_longitude_deg - start_longitude_deg));

    u1 = atan((1.0 - f) * tan(phi1));
    u2 = atan((1.0 - f) * tan(phi2));
    sin_u1 = sin(u1);
    cos_u1 = cos(u1);
    sin_u2 = sin(u2);
    cos_u2 = cos(u2);
    lambda = l;

    for (iter = 0; iter < max_iter; ++iter) {
        double sin_lambda = sin(lambda);
        double cos_lambda = cos(lambda);
        double sigma_term_a = cos_u2 * sin_lambda;
        double sigma_term_b = cos_u1 * sin_u2 - sin_u1 * cos_u2 * cos_lambda;
        double sin_sigma = sqrt(sigma_term_a * sigma_term_a + sigma_term_b * sigma_term_b);
        double cos_sigma;
        double sigma;
        double sin_alpha;
        double cos_sq_alpha;
        double cos2_sigma_m;
        double c;
        double lambda_next;

        if (sin_sigma <= tol) {
            result->converged = 1;
            result->iteration_count = iter + 1;
            return HALA_OK;
        }

        cos_sigma = sin_u1 * sin_u2 + cos_u1 * cos_u2 * cos_lambda;
        sigma = atan2(sin_sigma, cos_sigma);
        sin_alpha = (cos_u1 * cos_u2 * sin_lambda) / sin_sigma;
        cos_sq_alpha = 1.0 - sin_alpha * sin_alpha;
        cos2_sigma_m = (fabs(cos_sq_alpha) <= tol)
                           ? 0.0
                           : cos_sigma - (2.0 * sin_u1 * sin_u2) / cos_sq_alpha;
        c = (f / 16.0) * cos_sq_alpha * (4.0 + f * (4.0 - 3.0 * cos_sq_alpha));
        lambda_next = l + (1.0 - c) * f * sin_alpha *
                              (sigma +
                               c * sin_sigma *
                                   (cos2_sigma_m +
                                    c * cos_sigma *
                                        (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m)));
        residual = fabs(lambda_next - lambda);
        lambda = lambda_next;
        if (residual <= tol) {
            double u_sq = cos_sq_alpha * (a * a - b * b) / (b * b);
            double big_a = 1.0 + u_sq / 16384.0 *
                                     (4096.0 + u_sq *
                                                   (-768.0 + u_sq * (320.0 - 175.0 * u_sq)));
            double big_b = u_sq / 1024.0 *
                                     (256.0 + u_sq *
                                                   (-128.0 + u_sq * (74.0 - 47.0 * u_sq)));
            double delta_sigma =
                big_b * sin_sigma *
                (cos2_sigma_m +
                 (big_b / 4.0) *
                     (cos_sigma * (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m) -
                      (big_b / 6.0) * cos2_sigma_m *
                          (-3.0 + 4.0 * sin_sigma * sin_sigma) *
                          (-3.0 + 4.0 * cos2_sigma_m * cos2_sigma_m)));
            double alpha1 = atan2(cos_u2 * sin_lambda,
                                  cos_u1 * sin_u2 - sin_u1 * cos_u2 * cos_lambda);
            double alpha2 = atan2(cos_u1 * sin_lambda,
                                  -sin_u1 * cos_u2 + cos_u1 * sin_u2 * cos_lambda);

            result->distance_m = b * big_a * (sigma - delta_sigma);
            result->forward_azimuth_deg = s_normalize_azimuth_deg(s_rad_to_deg(alpha1));
            result->reverse_azimuth_deg =
                s_normalize_azimuth_deg(s_rad_to_deg(alpha2) + 180.0);
            result->iteration_count = iter + 1;
            result->converged = 1;
            result->residual = residual;
            return HALA_OK;
        }
    }

    result->iteration_count = max_iter;
    result->residual = residual;
    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_CONVERGENCE,
                            "geodesic inverse failed to converge for CRS %s",
                            crs_id);
    return HALA_ERR_CONVERGENCE;
}

HALA_EXPORT hala_status_t hala_gis_crs_geodesic_forward(
    const char* crs_id,
    double start_latitude_deg,
    double start_longitude_deg,
    double forward_azimuth_deg,
    double distance_m,
    hala_gis_crs_geodesic_forward_result_t* result)
{
    const hala_gis_crs_registry_entry_t* entry;
    const hala_gis_crs_ellipsoid_t* ellipsoid;
    const double tol = HALA_GIS_CRS_GEODESIC_TOL;
    const int32_t max_iter = HALA_GIS_CRS_GEODESIC_MAX_ITER;
    double a;
    double f;
    double b;
    double alpha1;
    double phi1;
    double tan_u1;
    double cos_u1;
    double sin_u1;
    double sigma1;
    double sin_alpha;
    double cos_sq_alpha;
    double u_sq;
    double big_a;
    double big_b;
    double sigma;
    double residual = 0.0;
    int32_t iter;

    HALA_CHECK_PTR(result);
    memset(result, 0, sizeof(*result));
    result->diagnostic_tag = "crs.geodesic.forward";

    if (!s_is_finite_number(start_latitude_deg) ||
        !s_is_finite_number(start_longitude_deg) ||
        !s_is_finite_number(forward_azimuth_deg) ||
        !s_is_finite_number(distance_m) ||
        fabs(start_latitude_deg) > 90.0 ||
        distance_m < 0.0) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "geodesic forward expects finite inputs and non-negative distance");
        return HALA_ERR_INVALID_ARG;
    }

    HALA_CHECK(s_lookup_geodesic_entry(crs_id, &entry, &ellipsoid));

    result->crs_id = entry->crs_id;
    result->ellipsoid_id = ellipsoid->ellipsoid_id;
    if (distance_m == 0.0) {
        result->end_latitude_deg = start_latitude_deg;
        result->end_longitude_deg = s_normalize_longitude_deg(start_longitude_deg);
        result->end_azimuth_deg = s_normalize_azimuth_deg(forward_azimuth_deg + 180.0);
        result->converged = 1;
        return HALA_OK;
    }

    a = ellipsoid->semi_major_axis_m;
    f = 1.0 / ellipsoid->inverse_flattening;
    b = a * (1.0 - f);
    alpha1 = s_deg_to_rad(s_normalize_azimuth_deg(forward_azimuth_deg));
    phi1 = s_deg_to_rad(start_latitude_deg);
    tan_u1 = (1.0 - f) * tan(phi1);
    cos_u1 = 1.0 / sqrt(1.0 + tan_u1 * tan_u1);
    sin_u1 = tan_u1 * cos_u1;
    sigma1 = atan2(tan_u1, cos(alpha1));
    sin_alpha = cos_u1 * sin(alpha1);
    cos_sq_alpha = 1.0 - sin_alpha * sin_alpha;
    u_sq = cos_sq_alpha * (a * a - b * b) / (b * b);
    big_a = 1.0 + u_sq / 16384.0 *
                      (4096.0 + u_sq * (-768.0 + u_sq * (320.0 - 175.0 * u_sq)));
    big_b = u_sq / 1024.0 *
                      (256.0 + u_sq * (-128.0 + u_sq * (74.0 - 47.0 * u_sq)));
    sigma = distance_m / (b * big_a);

    for (iter = 0; iter < max_iter; ++iter) {
        double cos2_sigma_m = cos(2.0 * sigma1 + sigma);
        double sin_sigma = sin(sigma);
        double cos_sigma = cos(sigma);
        double delta_sigma =
            big_b * sin_sigma *
            (cos2_sigma_m +
             (big_b / 4.0) *
                 (cos_sigma * (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m) -
                  (big_b / 6.0) * cos2_sigma_m *
                      (-3.0 + 4.0 * sin_sigma * sin_sigma) *
                      (-3.0 + 4.0 * cos2_sigma_m * cos2_sigma_m)));
        double sigma_next = distance_m / (b * big_a) + delta_sigma;

        residual = fabs(sigma_next - sigma);
        sigma = sigma_next;
        if (residual <= tol) {
            double sin_sigma = sin(sigma);
            double cos_sigma = cos(sigma);
            double cos2_sigma_m = cos(2.0 * sigma1 + sigma);
            double tmp = sin_u1 * sin_sigma - cos_u1 * cos_sigma * cos(alpha1);
            double lambda = atan2(sin_sigma * sin(alpha1),
                                  cos_u1 * cos_sigma - sin_u1 * sin_sigma * cos(alpha1));
            double c = (f / 16.0) * cos_sq_alpha * (4.0 + f * (4.0 - 3.0 * cos_sq_alpha));
            double l = lambda - (1.0 - c) * f * sin_alpha *
                                   (sigma +
                                    c * sin_sigma *
                                        (cos2_sigma_m +
                                         c * cos_sigma *
                                             (-1.0 + 2.0 * cos2_sigma_m * cos2_sigma_m)));
            double phi2 = atan2(sin_u1 * cos_sigma + cos_u1 * sin_sigma * cos(alpha1),
                                (1.0 - f) * sqrt(sin_alpha * sin_alpha + tmp * tmp));
            double alpha2 = atan2(sin_alpha, -tmp);

            result->end_latitude_deg = s_rad_to_deg(phi2);
            result->end_longitude_deg =
                s_normalize_longitude_deg(start_longitude_deg + s_rad_to_deg(l));
            result->end_azimuth_deg = s_normalize_azimuth_deg(s_rad_to_deg(alpha2) + 180.0);
            result->iteration_count = iter + 1;
            result->converged = 1;
            result->residual = residual;
            return HALA_OK;
        }
    }

    result->iteration_count = max_iter;
    result->residual = residual;
    HALA_GIS_CRS_SET_ERRORF(HALA_ERR_CONVERGENCE,
                            "geodesic forward failed to converge for CRS %s",
                            crs_id);
    return HALA_ERR_CONVERGENCE;
}

HALA_EXPORT hala_status_t hala_gis_crs_seven_parameter_apply(
    const hala_gis_crs_seven_parameter_t* transform,
    const hala_gis_crs_cartesian_point_t* input_point,
    hala_gis_crs_seven_parameter_result_t* result)
{
    double scale_factor;
    double rx;
    double ry;
    double rz;

    HALA_CHECK_PTR(transform);
    HALA_CHECK_PTR(input_point);
    HALA_CHECK_PTR(result);
    HALA_CHECK(s_require_non_empty(transform->transform_id, "transform_id"));
    HALA_CHECK(s_require_non_empty(transform->diagnostic_tag, "diagnostic_tag"));

    if (!s_is_finite_number(input_point->x_m) ||
        !s_is_finite_number(input_point->y_m) ||
        !s_is_finite_number(input_point->z_m) ||
        !s_is_finite_number(transform->translation_x_m) ||
        !s_is_finite_number(transform->translation_y_m) ||
        !s_is_finite_number(transform->translation_z_m) ||
        !s_is_finite_number(transform->rotation_x_arcsec) ||
        !s_is_finite_number(transform->rotation_y_arcsec) ||
        !s_is_finite_number(transform->rotation_z_arcsec) ||
        !s_is_finite_number(transform->scale_ppm)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "seven parameter transform expects finite numeric inputs");
        return HALA_ERR_INVALID_ARG;
    }

    memset(result, 0, sizeof(*result));
    result->transform_id = transform->transform_id;
    result->diagnostic_tag = transform->diagnostic_tag;

    scale_factor = 1.0 + transform->scale_ppm * 1.0e-6;
    rx = s_deg_to_rad(transform->rotation_x_arcsec / 3600.0);
    ry = s_deg_to_rad(transform->rotation_y_arcsec / 3600.0);
    rz = s_deg_to_rad(transform->rotation_z_arcsec / 3600.0);

    result->output_point.x_m =
        transform->translation_x_m +
        scale_factor * input_point->x_m -
        rz * input_point->y_m +
        ry * input_point->z_m;
    result->output_point.y_m =
        transform->translation_y_m +
        rz * input_point->x_m +
        scale_factor * input_point->y_m -
        rx * input_point->z_m;
    result->output_point.z_m =
        transform->translation_z_m -
        ry * input_point->x_m +
        rx * input_point->y_m +
        scale_factor * input_point->z_m;
    result->scale_factor = scale_factor;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_grid_correction_apply(
    const hala_gis_crs_grid_correction_grid_t* grid,
    const hala_gis_crs_cartesian_point_t* input_point,
    hala_gis_crs_grid_correction_result_t* result)
{
    double normalized_column;
    double normalized_row;
    double max_column;
    double max_row;
    int32_t cell_column;
    int32_t cell_row;
    double tx;
    double ty;
    const hala_gis_crs_grid_correction_offset_t* v00;
    const hala_gis_crs_grid_correction_offset_t* v10;
    const hala_gis_crs_grid_correction_offset_t* v01;
    const hala_gis_crs_grid_correction_offset_t* v11;

    HALA_CHECK_PTR(grid);
    HALA_CHECK_PTR(input_point);
    HALA_CHECK_PTR(result);
    HALA_CHECK(s_require_non_empty(grid->grid_id, "grid_id"));
    HALA_CHECK(s_require_non_empty(grid->interpolation_method, "interpolation_method"));
    HALA_CHECK(s_require_non_empty(grid->diagnostic_tag, "diagnostic_tag"));

    if (!s_streq(grid->interpolation_method, "bilinear")) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "grid correction %s only supports bilinear interpolation",
                                grid->grid_id);
        return HALA_ERR_INVALID_ARG;
    }
    if (!grid->offsets ||
        grid->column_count < 2 ||
        grid->row_count < 2 ||
        grid->offset_count != grid->column_count * grid->row_count ||
        !s_is_finite_number(grid->origin_x_m) ||
        !s_is_finite_number(grid->origin_y_m) ||
        !s_is_finite_number(grid->spacing_x_m) ||
        !s_is_finite_number(grid->spacing_y_m) ||
        grid->spacing_x_m <= 0.0 ||
        grid->spacing_y_m <= 0.0 ||
        !s_is_finite_number(input_point->x_m) ||
        !s_is_finite_number(input_point->y_m) ||
        !s_is_finite_number(input_point->z_m)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "grid correction %s expects finite lattice metadata and input coordinates",
                                grid->grid_id);
        return HALA_ERR_INVALID_ARG;
    }

    memset(result, 0, sizeof(*result));
    result->grid_id = grid->grid_id;
    result->input_point = *input_point;
    result->interpolation_method = grid->interpolation_method;
    result->diagnostic_tag = grid->diagnostic_tag;

    normalized_column = (input_point->x_m - grid->origin_x_m) / grid->spacing_x_m;
    normalized_row = (input_point->y_m - grid->origin_y_m) / grid->spacing_y_m;
    max_column = (double)(grid->column_count - 1);
    max_row = (double)(grid->row_count - 1);

    if (normalized_column < -HALA_GIS_CRS_GRID_TOL ||
        normalized_row < -HALA_GIS_CRS_GRID_TOL ||
        normalized_column > max_column + HALA_GIS_CRS_GRID_TOL ||
        normalized_row > max_row + HALA_GIS_CRS_GRID_TOL) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "grid correction %s input lies outside the frozen lattice",
                                grid->grid_id);
        return HALA_ERR_INVALID_ARG;
    }

    normalized_column = HALA_MAX(0.0, HALA_MIN(max_column, normalized_column));
    normalized_row = HALA_MAX(0.0, HALA_MIN(max_row, normalized_row));
    cell_column = (normalized_column >= max_column)
                      ? grid->column_count - 2
                      : (int32_t)floor(normalized_column);
    cell_row = (normalized_row >= max_row)
                   ? grid->row_count - 2
                   : (int32_t)floor(normalized_row);
    tx = normalized_column - (double)cell_column;
    ty = normalized_row - (double)cell_row;

    v00 = &grid->offsets[cell_row * grid->column_count + cell_column];
    v10 = &grid->offsets[cell_row * grid->column_count + (cell_column + 1)];
    v01 = &grid->offsets[(cell_row + 1) * grid->column_count + cell_column];
    v11 = &grid->offsets[(cell_row + 1) * grid->column_count + (cell_column + 1)];

    result->offset_x_m =
        (1.0 - ty) * ((1.0 - tx) * v00->offset_x_m + tx * v10->offset_x_m) +
        ty * ((1.0 - tx) * v01->offset_x_m + tx * v11->offset_x_m);
    result->offset_y_m =
        (1.0 - ty) * ((1.0 - tx) * v00->offset_y_m + tx * v10->offset_y_m) +
        ty * ((1.0 - tx) * v01->offset_y_m + tx * v11->offset_y_m);
    result->offset_z_m =
        (1.0 - ty) * ((1.0 - tx) * v00->offset_z_m + tx * v10->offset_z_m) +
        ty * ((1.0 - tx) * v01->offset_z_m + tx * v11->offset_z_m);
    result->output_point.x_m = input_point->x_m + result->offset_x_m;
    result->output_point.y_m = input_point->y_m + result->offset_y_m;
    result->output_point.z_m = input_point->z_m + result->offset_z_m;
    result->normalized_column = normalized_column;
    result->normalized_row = normalized_row;
    result->cell_column = cell_column;
    result->cell_row = cell_row;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_projection_trace_build(
    const char* source_crs_id,
    const char* target_crs_id,
    const char* workflow_id,
    hala_gis_crs_projection_trace_t* trace)
{
    const hala_gis_crs_registry_entry_t* source_entry;
    const hala_gis_crs_registry_entry_t* target_entry;
    const hala_gis_crs_workflow_contract_t* workflow;
    const hala_gis_crs_execution_chain_t* route_chain;
    const hala_gis_crs_grid_correction_grid_t* route_grid;
    const hala_gis_crs_capability_t* seven_parameter_capability;
    const hala_gis_crs_capability_t* grid_correction_capability;

    HALA_CHECK_PTR(trace);
    HALA_CHECK(s_require_non_empty(source_crs_id, "source_crs_id"));
    HALA_CHECK(s_require_non_empty(target_crs_id, "target_crs_id"));
    HALA_CHECK(s_require_non_empty(workflow_id, "workflow_id"));

    source_entry = s_find_registry_entry(source_crs_id);
    target_entry = s_find_registry_entry(target_crs_id);
    workflow = s_find_workflow(workflow_id);
    if (!source_entry || !target_entry || !workflow) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "projection trace requires known source CRS, target CRS, and workflow");
        return HALA_ERR_INVALID_ARG;
    }

    memset(trace, 0, sizeof(*trace));
    trace->source_crs_id = source_entry->crs_id;
    trace->target_crs_id = target_entry->crs_id;
    trace->workflow_id = workflow->workflow_id;
    route_chain = s_find_execution_chain_for_route(source_entry->crs_id,
                                                   target_entry->crs_id,
                                                   workflow->workflow_id);
    route_grid = (route_chain && s_streq(route_chain->chain_kind, "grid_correction"))
                     ? s_find_grid_correction(route_chain->chain_id)
                     : (const hala_gis_crs_grid_correction_grid_t*)0;
    trace->baseline_group = s_streq(source_entry->comparison_group, target_entry->comparison_group)
                                ? source_entry->comparison_group
                                : "cross_profile_interop";
    trace->source_pipeline = source_entry->projection_pipeline;
    trace->target_pipeline = target_entry->projection_pipeline;
    trace->uses_geodesic =
        s_contains_token(source_entry->projection_pipeline, "ellipsoid_forward_inverse") ||
        s_contains_token(target_entry->projection_pipeline, "ellipsoid_forward_inverse");
    trace->uses_projection =
        s_streq(source_entry->coordinate_kind, "projected") ||
        s_streq(target_entry->coordinate_kind, "projected");
    trace->uses_seven_parameter =
        ((!s_streq(source_entry->datum_id, target_entry->datum_id) &&
          source_entry->supports_seven_parameter_chain &&
          target_entry->supports_seven_parameter_chain) ||
         (route_chain &&
          (s_streq(route_chain->chain_kind, "seven_parameter") ||
           s_streq(route_chain->chain_kind, "grid_correction"))));
    trace->uses_grid_correction =
        ((route_chain && s_streq(route_chain->chain_kind, "grid_correction")) ||
         (!s_streq(source_entry->datum_id, target_entry->datum_id) &&
          source_entry->supports_grid_correction_chain &&
          target_entry->supports_grid_correction_chain));
    trace->step_count = 0;
    if (route_chain && route_chain->step_count > 0) {
        trace->step_count = route_chain->step_count;
    } else {
        if (!s_streq(source_entry->temporal_frame_id, target_entry->temporal_frame_id)) {
            trace->step_count += 1;
        }
        if (trace->uses_geodesic) {
            trace->step_count += 1;
        }
        if (trace->uses_seven_parameter) {
            trace->step_count += 1;
        }
        if (trace->uses_grid_correction) {
            trace->step_count += 1;
        }
        if (trace->uses_projection) {
            trace->step_count += HALA_MAX(
                1,
                s_streq(target_entry->coordinate_kind, "projected")
                    ? s_count_pipeline_steps(target_entry->projection_pipeline)
                    : s_count_pipeline_steps(source_entry->projection_pipeline));
        }
        if (trace->step_count == 0) {
            trace->step_count = 1;
        }
    }

    seven_parameter_capability = s_find_capability("seven_parameter_chain");
    grid_correction_capability = s_find_capability("grid_correction_chain");
    trace->public_mainline_ready =
        source_entry->supports_projection_pipeline_eval &&
        target_entry->supports_projection_pipeline_eval &&
        workflow->commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE;
    if (trace->uses_seven_parameter) {
        trace->public_mainline_ready =
            trace->public_mainline_ready &&
            seven_parameter_capability &&
            seven_parameter_capability->commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE;
    }
    if (trace->uses_grid_correction) {
        trace->public_mainline_ready =
            trace->public_mainline_ready &&
            grid_correction_capability &&
            grid_correction_capability->commitment == HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE;
    }
    if (route_chain && (trace->uses_seven_parameter || trace->uses_grid_correction)) {
        trace->public_mainline_ready =
            trace->public_mainline_ready && route_chain->public_mainline_ready;
    }
    if (route_grid) {
        trace->evidence_asset = route_grid->evidence_asset;
    }
    trace->diagnostic_tag = s_projection_trace_diagnostic_tag(trace->uses_geodesic,
                                                              trace->uses_seven_parameter,
                                                              trace->uses_grid_correction,
                                                              trace->uses_projection);

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_projection_trace_build_for_task_sheet(
    const char* task_sheet_id,
    hala_gis_crs_projection_trace_t* trace)
{
    const hala_gis_crs_remote_task_sheet_t* task_sheet;

    HALA_CHECK_PTR(trace);
    HALA_CHECK(s_require_non_empty(task_sheet_id, "task_sheet_id"));

    task_sheet = s_find_task_sheet(task_sheet_id);
    if (!task_sheet) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG, "unknown task sheet %s", task_sheet_id);
        return HALA_ERR_INVALID_ARG;
    }

    HALA_CHECK(hala_gis_crs_projection_trace_build(task_sheet->source_crs_id,
                                                   task_sheet->target_crs_id,
                                                   task_sheet->workflow_id,
                                                   trace));
    trace->task_sheet_id = task_sheet->task_sheet_id;
    trace->evidence_asset =
        (task_sheet->version_traces && task_sheet->version_trace_count > 0)
            ? task_sheet->version_traces[task_sheet->version_trace_count - 1].evidence_asset
            : task_sheet->asset_path;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_geodesic_inverse_format(
    const hala_gis_crs_geodesic_inverse_result_t* result,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(result);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "crs_id=%s\nellipsoid_id=%s\ndistance_m=%.6f\n"
                         "forward_azimuth_deg=%.12f\nreverse_azimuth_deg=%.12f\n"
                         "iteration_count=%d\nconverged=%d\nresidual=%.12e\n"
                         "diagnostic_tag=%s\n",
                         result->crs_id ? result->crs_id : "",
                         result->ellipsoid_id ? result->ellipsoid_id : "",
                         result->distance_m,
                         result->forward_azimuth_deg,
                         result->reverse_azimuth_deg,
                         result->iteration_count,
                         result->converged,
                         result->residual,
                         result->diagnostic_tag ? result->diagnostic_tag : ""));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_geodesic_forward_format(
    const hala_gis_crs_geodesic_forward_result_t* result,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(result);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "crs_id=%s\nellipsoid_id=%s\nend_latitude_deg=%.12f\n"
                         "end_longitude_deg=%.12f\nend_azimuth_deg=%.12f\n"
                         "iteration_count=%d\nconverged=%d\nresidual=%.12e\n"
                         "diagnostic_tag=%s\n",
                         result->crs_id ? result->crs_id : "",
                         result->ellipsoid_id ? result->ellipsoid_id : "",
                         result->end_latitude_deg,
                         result->end_longitude_deg,
                         result->end_azimuth_deg,
                         result->iteration_count,
                         result->converged,
                         result->residual,
                         result->diagnostic_tag ? result->diagnostic_tag : ""));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_seven_parameter_result_format(
    const hala_gis_crs_seven_parameter_result_t* result,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(result);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "transform_id=%s\nscale_factor=%.12f\n"
                         "x_m=%.12f\ny_m=%.12f\nz_m=%.12f\n"
                         "diagnostic_tag=%s\n",
                         result->transform_id ? result->transform_id : "",
                         result->scale_factor,
                         result->output_point.x_m,
                         result->output_point.y_m,
                         result->output_point.z_m,
                         result->diagnostic_tag ? result->diagnostic_tag : ""));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_grid_correction_result_format(
    const hala_gis_crs_grid_correction_result_t* result,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(result);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "grid_id=%s\ninput_x_m=%.12f\ninput_y_m=%.12f\ninput_z_m=%.12f\n"
                         "offset_x_m=%.12f\noffset_y_m=%.12f\noffset_z_m=%.12f\n"
                         "output_x_m=%.12f\noutput_y_m=%.12f\noutput_z_m=%.12f\n"
                         "normalized_column=%.12f\nnormalized_row=%.12f\n"
                         "cell_column=%d\ncell_row=%d\ninterpolation_method=%s\n"
                         "diagnostic_tag=%s\n",
                         result->grid_id ? result->grid_id : "",
                         result->input_point.x_m,
                         result->input_point.y_m,
                         result->input_point.z_m,
                         result->offset_x_m,
                         result->offset_y_m,
                         result->offset_z_m,
                         result->output_point.x_m,
                         result->output_point.y_m,
                         result->output_point.z_m,
                         result->normalized_column,
                         result->normalized_row,
                         result->cell_column,
                         result->cell_row,
                         result->interpolation_method ? result->interpolation_method : "",
                         result->diagnostic_tag ? result->diagnostic_tag : ""));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_projection_trace_format(
    const hala_gis_crs_projection_trace_t* trace,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;

    HALA_CHECK_PTR(trace);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "source_crs_id=%s\ntarget_crs_id=%s\nworkflow_id=%s\n"
                         "task_sheet_id=%s\nbaseline_group=%s\nsource_pipeline=%s\n"
                         "target_pipeline=%s\nevidence_asset=%s\ndiagnostic_tag=%s\n"
                         "step_count=%d\nuses_geodesic=%d\nuses_seven_parameter=%d\n"
                         "uses_grid_correction=%d\nuses_projection=%d\n"
                         "public_mainline_ready=%d\n",
                         trace->source_crs_id ? trace->source_crs_id : "",
                         trace->target_crs_id ? trace->target_crs_id : "",
                         trace->workflow_id ? trace->workflow_id : "",
                         trace->task_sheet_id ? trace->task_sheet_id : "",
                         trace->baseline_group ? trace->baseline_group : "",
                         trace->source_pipeline ? trace->source_pipeline : "",
                         trace->target_pipeline ? trace->target_pipeline : "",
                         trace->evidence_asset ? trace->evidence_asset : "",
                         trace->diagnostic_tag ? trace->diagnostic_tag : "",
                         trace->step_count,
                         trace->uses_geodesic,
                         trace->uses_seven_parameter,
                         trace->uses_grid_correction,
                         trace->uses_projection,
                         trace->public_mainline_ready));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_execution_chain_format(
    const hala_gis_crs_execution_chain_t* chain,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* current_commitment_name;
    const char* target_commitment_name;
    const char* stage_name;

    HALA_CHECK_PTR(chain);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    current_commitment_name = hala_gis_crs_commitment_name(chain->current_commitment);
    target_commitment_name = hala_gis_crs_commitment_name(chain->target_commitment);
    stage_name = hala_gis_crs_stage_name(chain->promotion_stage);
    if (!current_commitment_name || !target_commitment_name || !stage_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "execution chain contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "chain_id=%s\ndisplay_name=%s\ncapability_id=%s\nchain_kind=%s\n"
                         "owner_kind=%s\nowner_id=%s\nworkflow_id=%s\nsource_crs_id=%s\n"
                         "target_crs_id=%s\ncompare_anchor=%s\ntrace_anchor=%s\n"
                         "baseline_reference=%s\nevidence_assets=%s\ndiagnostic_tags=%s\n"
                         "shared_reuse_ids=%s\nbridge_dependencies=%s\n"
                         "current_commitment=%s\ntarget_commitment=%s\npromotion_stage=%s\n"
                         "step_count=%d\ncompare_ready=%d\narchive_ready=%d\ntrace_ready=%d\n"
                         "public_mainline_ready=%d\n",
                         chain->chain_id ? chain->chain_id : "",
                         chain->display_name ? chain->display_name : "",
                         chain->capability_id ? chain->capability_id : "",
                         chain->chain_kind ? chain->chain_kind : "",
                         chain->owner_kind ? chain->owner_kind : "",
                         chain->owner_id ? chain->owner_id : "",
                         chain->workflow_id ? chain->workflow_id : "",
                         chain->source_crs_id ? chain->source_crs_id : "",
                         chain->target_crs_id ? chain->target_crs_id : "",
                         chain->compare_anchor ? chain->compare_anchor : "",
                         chain->trace_anchor ? chain->trace_anchor : "",
                         chain->baseline_reference ? chain->baseline_reference : "",
                         chain->evidence_assets ? chain->evidence_assets : "",
                         chain->diagnostic_tags ? chain->diagnostic_tags : "",
                         chain->shared_reuse_ids ? chain->shared_reuse_ids : "",
                         chain->bridge_dependencies ? chain->bridge_dependencies : "",
                         current_commitment_name,
                         target_commitment_name,
                         stage_name,
                         chain->step_count,
                         chain->compare_ready,
                         chain->archive_ready,
                         chain->trace_ready,
                         chain->public_mainline_ready));

    return HALA_OK;
}

static hala_status_t s_archive_record_init_for_asset(
    hala_gis_crs_object_type_t object_type,
    const char* object_id,
    hala_gis_crs_archive_record_t* record)
{
    const hala_gis_crs_formal_object_t* formal_object;

    HALA_CHECK_PTR(record);
    HALA_CHECK(s_require_non_empty(object_id, "object_id"));

    memset(record, 0, sizeof(*record));
    record->object_type = object_type;
    record->object_id = object_id;
    record->version_tag = HALA_GIS_CRS_VERSION_TAG;

    formal_object = s_find_formal_object(s_formal_object_id_from_type(object_type));
    if (!formal_object) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "formal object contract missing for archive record type %d",
                                (int)object_type);
        return HALA_ERR_INVALID_ARG;
    }

    record->integration_targets = formal_object->integration_targets;

    switch (object_type) {
        case HALA_GIS_CRS_OBJECT_CRS_REGISTRY: {
            const hala_gis_crs_registry_entry_t* entry = s_find_registry_entry(object_id);
            if (!entry) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown CRS registry object %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            record->display_name = entry->display_name;
            record->workflow_id = formal_object->required_by_workflows;
            record->asset_path = entry->asset_path;
            record->commitment = entry->commitment;
            record->compare_anchor = entry->comparison_group;
            record->archive_scope = entry->comparison_group;
            record->trace_anchor = entry->projection_pipeline;
            return HALA_OK;
        }
        case HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE: {
            const hala_gis_crs_survey_area_template_t* template_asset = s_find_template(object_id);
            if (!template_asset) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown survey area template %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            record->display_name = template_asset->display_name;
            record->workflow_id = template_asset->workflow_id;
            record->asset_path = template_asset->asset_path;
            record->commitment = template_asset->commitment;
            record->integration_targets = template_asset->integration_targets;
            record->compare_anchor = template_asset->default_horizontal_crs_id;
            record->archive_scope = template_asset->scenario;
            record->trace_anchor = template_asset->guidance_note;
            return HALA_OK;
        }
        case HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET: {
            const hala_gis_crs_remote_task_sheet_t* task_sheet = s_find_task_sheet(object_id);
            const hala_gis_crs_version_trace_t* latest_trace;
            if (!task_sheet) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown remote sensing task sheet %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            latest_trace = (task_sheet->version_traces && task_sheet->version_trace_count > 0)
                               ? &task_sheet->version_traces[task_sheet->version_trace_count - 1]
                               : (const hala_gis_crs_version_trace_t*)0;
            record->display_name = task_sheet->display_name;
            record->workflow_id = task_sheet->workflow_id;
            record->asset_path = task_sheet->asset_path;
            record->commitment = task_sheet->commitment;
            record->version_tag = s_task_sheet_latest_version_tag(task_sheet);
            record->compare_anchor = task_sheet->target_crs_id;
            record->archive_scope = task_sheet->scenario;
            record->trace_anchor = latest_trace ? latest_trace->evidence_asset : task_sheet->asset_path;
            return HALA_OK;
        }
        case HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE: {
            const hala_gis_crs_dem_layer_cache_t* cache = s_find_cache(object_id);
            const hala_gis_crs_survey_area_template_t* template_asset;
            if (!cache) {
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown DEM layer cache %s",
                                        object_id);
                return HALA_ERR_INVALID_ARG;
            }
            template_asset = s_find_template(cache->owning_template_id);
            record->display_name = cache->display_name;
            record->workflow_id = template_asset ? template_asset->workflow_id : formal_object->required_by_workflows;
            record->asset_path = cache->asset_path;
            record->commitment = cache->commitment;
            record->compare_anchor = cache->crs_id;
            record->archive_scope = cache->storage_policy;
            record->trace_anchor = cache->consumers;
            return HALA_OK;
        }
        default:
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "unknown archive record object type %d",
                                    (int)object_type);
            return HALA_ERR_INVALID_ARG;
    }
}

HALA_EXPORT int32_t hala_gis_crs_archive_record_count(void)
{
    return HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries) +
           HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates) +
           HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets) +
           HALA_GIS_CRS_ARRAY_COUNT(s_dem_layer_caches);
}

HALA_EXPORT hala_status_t hala_gis_crs_archive_record_get(
    int32_t index,
    hala_gis_crs_archive_record_t* record)
{
    const char* object_id = (const char*)0;
    hala_gis_crs_object_type_t object_type = HALA_GIS_CRS_OBJECT_CRS_REGISTRY;

    HALA_CHECK_PTR(record);
    if (index < 0 || index >= hala_gis_crs_archive_record_count()) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                "archive record index %d out of range",
                                index);
        return HALA_ERR_INVALID_ARG;
    }

    if (index < HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries)) {
        object_type = HALA_GIS_CRS_OBJECT_CRS_REGISTRY;
        object_id = s_registry_entries[index].crs_id;
    } else {
        index -= HALA_GIS_CRS_ARRAY_COUNT(s_registry_entries);
        if (index < HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates)) {
            object_type = HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE;
            object_id = s_survey_area_templates[index].template_id;
        } else {
            index -= HALA_GIS_CRS_ARRAY_COUNT(s_survey_area_templates);
            if (index < HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets)) {
                object_type = HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET;
                object_id = s_remote_task_sheets[index].task_sheet_id;
            } else {
                index -= HALA_GIS_CRS_ARRAY_COUNT(s_remote_task_sheets);
                object_type = HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE;
                object_id = s_dem_layer_caches[index].cache_id;
            }
        }
    }

    return s_archive_record_init_for_asset(object_type, object_id, record);
}

HALA_EXPORT hala_status_t hala_gis_crs_archive_record_lookup(
    hala_gis_crs_object_type_t object_type,
    const char* object_id,
    hala_gis_crs_archive_record_t* record)
{
    return s_archive_record_init_for_asset(object_type, object_id, record);
}

HALA_EXPORT hala_status_t hala_gis_crs_archive_record_format(
    const hala_gis_crs_archive_record_t* record,
    char* buf,
    size_t buf_size)
{
    size_t offset = 0;
    const char* type_name;
    const char* commitment_name;

    HALA_CHECK_PTR(record);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);
    type_name = hala_gis_crs_object_type_name(record->object_type);
    commitment_name = hala_gis_crs_commitment_name(record->commitment);
    if (!type_name || !commitment_name) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG, "archive record contains invalid enum values");
        return HALA_ERR_INVALID_ARG;
    }
    buf[0] = '\0';

    HALA_CHECK(s_appendf(buf, buf_size, &offset,
                         "object_type=%s\nobject_id=%s\nname=%s\nworkflow=%s\n"
                         "asset_path=%s\nversion_tag=%s\ncommitment=%s\n"
                         "integration_targets=%s\ncompare_anchor=%s\narchive_scope=%s\n"
                         "trace_anchor=%s\n",
                         type_name,
                         record->object_id,
                         record->display_name,
                         record->workflow_id,
                         record->asset_path,
                         record->version_tag,
                         commitment_name,
                         record->integration_targets,
                         record->compare_anchor,
                         record->archive_scope,
                         record->trace_anchor));

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_gis_crs_asset_snapshot_format(
    const hala_gis_crs_asset_snapshot_t* snapshot,
    char* buf,
    size_t buf_size)
{
    HALA_CHECK_PTR(snapshot);
    HALA_CHECK_PTR(buf);
    HALA_CHECK_ARG(buf_size > 0);

    switch (snapshot->object_type) {
        case HALA_GIS_CRS_OBJECT_CRS_REGISTRY:
            return hala_gis_crs_registry_entry_format(&snapshot->payload.registry_entry, buf, buf_size);
        case HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE:
            return hala_gis_crs_survey_area_template_format(&snapshot->payload.survey_area_template,
                                                            buf,
                                                            buf_size);
        case HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET:
            return hala_gis_crs_remote_task_sheet_format(&snapshot->payload.remote_task_sheet, buf, buf_size);
        case HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE:
            return hala_gis_crs_dem_layer_cache_format(&snapshot->payload.dem_layer_cache, buf, buf_size);
        default:
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "unknown snapshot object type %d",
                                    (int)snapshot->object_type);
            return HALA_ERR_INVALID_ARG;
    }
}

HALA_EXPORT hala_status_t hala_gis_crs_asset_snapshot_subsystem_init(void) {
    hala_obj_pool_config_t config;

    if (s_snapshot_pool) {
        return HALA_OK;
    }

    memset(&config, 0, sizeof(config));
    config.object_size = sizeof(hala_gis_crs_asset_snapshot_t);
    config.alignment = HALA_ALIGNMENT;
    config.slab_capacity = 32;
    config.max_slabs = 0;
    config.zero_on_alloc = true;
    config.name = "hala_gis_crs_asset_snapshot_pool";

    s_snapshot_pool = hala_obj_pool_create(&config);
    if (!s_snapshot_pool) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_ALLOC, "failed to create GIS CRS asset snapshot pool");
        return HALA_ERR_ALLOC;
    }

    return HALA_OK;
}

HALA_EXPORT void hala_gis_crs_asset_snapshot_subsystem_shutdown(void) {
    if (s_snapshot_pool) {
        hala_obj_pool_destroy(s_snapshot_pool);
        s_snapshot_pool = (hala_obj_pool_t*)0;
    }
}

HALA_EXPORT hala_gis_crs_asset_snapshot_t* hala_gis_crs_asset_snapshot_clone(
    hala_gis_crs_object_type_t object_type,
    const char* object_id)
{
    hala_gis_crs_asset_snapshot_t* snapshot;

    if (!s_is_non_empty(object_id)) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG, "object_id must be non-empty");
        return (hala_gis_crs_asset_snapshot_t*)0;
    }
    if (hala_gis_crs_asset_snapshot_subsystem_init() != HALA_OK) {
        return (hala_gis_crs_asset_snapshot_t*)0;
    }

    snapshot = (hala_gis_crs_asset_snapshot_t*)hala_obj_pool_alloc(s_snapshot_pool);
    if (!snapshot) {
        HALA_GIS_CRS_SET_ERRORF(HALA_ERR_ALLOC, "failed to allocate GIS CRS asset snapshot");
        return (hala_gis_crs_asset_snapshot_t*)0;
    }

    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->object_type = object_type;
    snapshot->version_tag = HALA_GIS_CRS_VERSION_TAG;
    snapshot->schema_version = HALA_GIS_CRS_SCHEMA_VERSION;

    switch (object_type) {
        case HALA_GIS_CRS_OBJECT_CRS_REGISTRY: {
            const hala_gis_crs_registry_entry_t* entry = s_find_registry_entry(object_id);
            if (!entry) {
                hala_obj_pool_free(s_snapshot_pool, snapshot);
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown CRS registry object %s",
                                        object_id);
                return (hala_gis_crs_asset_snapshot_t*)0;
            }
            snapshot->object_id = entry->crs_id;
            snapshot->asset_path = entry->asset_path;
            snapshot->payload.registry_entry = *entry;
            break;
        }
        case HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE: {
            const hala_gis_crs_survey_area_template_t* template_asset = s_find_template(object_id);
            if (!template_asset) {
                hala_obj_pool_free(s_snapshot_pool, snapshot);
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown survey area template %s",
                                        object_id);
                return (hala_gis_crs_asset_snapshot_t*)0;
            }
            snapshot->object_id = template_asset->template_id;
            snapshot->asset_path = template_asset->asset_path;
            snapshot->payload.survey_area_template = *template_asset;
            break;
        }
        case HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET: {
            const hala_gis_crs_remote_task_sheet_t* task_sheet = s_find_task_sheet(object_id);
            if (!task_sheet) {
                hala_obj_pool_free(s_snapshot_pool, snapshot);
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown remote sensing task sheet %s",
                                        object_id);
                return (hala_gis_crs_asset_snapshot_t*)0;
            }
            snapshot->object_id = task_sheet->task_sheet_id;
            snapshot->asset_path = task_sheet->asset_path;
            snapshot->version_tag = s_task_sheet_latest_version_tag(task_sheet);
            snapshot->payload.remote_task_sheet = *task_sheet;
            break;
        }
        case HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE: {
            const hala_gis_crs_dem_layer_cache_t* cache = s_find_cache(object_id);
            if (!cache) {
                hala_obj_pool_free(s_snapshot_pool, snapshot);
                HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                        "unknown DEM layer cache %s",
                                        object_id);
                return (hala_gis_crs_asset_snapshot_t*)0;
            }
            snapshot->object_id = cache->cache_id;
            snapshot->asset_path = cache->asset_path;
            snapshot->payload.dem_layer_cache = *cache;
            break;
        }
        default:
            hala_obj_pool_free(s_snapshot_pool, snapshot);
            HALA_GIS_CRS_SET_ERRORF(HALA_ERR_INVALID_ARG,
                                    "unknown asset snapshot object type %d",
                                    (int)object_type);
            return (hala_gis_crs_asset_snapshot_t*)0;
    }

    return snapshot;
}

HALA_EXPORT void hala_gis_crs_asset_snapshot_free(
    hala_gis_crs_asset_snapshot_t* snapshot)
{
    if (!snapshot || !s_snapshot_pool) {
        return;
    }
    hala_obj_pool_free(s_snapshot_pool, snapshot);
}
