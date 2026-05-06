#pragma once

#include "hala_platform.h"
#include "hala_runtime.h"
#include "hala_mempool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_GIS_CRS_SCHEMA_VERSION 1
#define HALA_GIS_CRS_VERSION_TAG "hala.gis.crs.foundation.v1"
#define HALA_GIS_CRS_PACKET_ID "P1-GIS-CRS-FOUNDATION-001"
#define HALA_GIS_CRS_ID_CAP 128
#define HALA_GIS_CRS_LIST_CAP 1024
#define HALA_GIS_CRS_STATUS_CAP 32

typedef enum {
    HALA_GIS_CRS_STAGE_FOUNDATION_FROZEN = 0,
    HALA_GIS_CRS_STAGE_FIRST_USABLE = 1,
    HALA_GIS_CRS_STAGE_CROSS_MODULE = 2,
    HALA_GIS_CRS_STAGE_PERFORMANCE_CLOSURE = 3,
    HALA_GIS_CRS_STAGE_INDUSTRY_TEMPLATE = 4,
    HALA_GIS_CRS_STAGE_LONG_TERM_EVOLUTION = 5
} hala_gis_crs_stage_t;

typedef enum {
    HALA_GIS_CRS_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_GIS_CRS_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_gis_crs_commitment_t;

typedef enum {
    HALA_GIS_CRS_OBJECT_CRS_REGISTRY = 0,
    HALA_GIS_CRS_OBJECT_SURVEY_AREA_TEMPLATE = 1,
    HALA_GIS_CRS_OBJECT_REMOTE_SENSING_TASK_SHEET = 2,
    HALA_GIS_CRS_OBJECT_DEM_LAYER_CACHE = 3
} hala_gis_crs_object_type_t;

typedef enum {
    HALA_GIS_CRS_GATE_SURVEYING_PRECISION = 0,
    HALA_GIS_CRS_GATE_SPATIAL_CORRECTNESS = 1,
    HALA_GIS_CRS_GATE_IMAGERY_THROUGHPUT_MEMORY = 2,
    HALA_GIS_CRS_GATE_DIAGNOSTIC_COMPLETENESS = 3
} hala_gis_crs_gate_dimension_t;

typedef struct {
    const char* key;
    const char* value;
} hala_gis_crs_metadata_field_t;

typedef struct {
    const char* code;
    const char* severity;
    const char* message;
    const char* diagnostic_tag;
} hala_gis_crs_diagnostic_record_t;

typedef struct {
    const char* version_tag;
    const char* change_note;
    const char* evidence_asset;
    const char* recorded_at;
} hala_gis_crs_version_trace_t;

typedef struct {
    const char* crs_id;
    const char* display_name;
    const char* authority;
    const char* datum_id;
    const char* coordinate_kind;
    const char* coordinate_system;
    const char* projection_pipeline;
    const char* unit_name;
    const char* area_of_use;
    const char* temporal_frame_id;
    const char* vertical_reference_id;
    const char* asset_path;
    const char* comparison_group;
    int32_t srid;
    int32_t axis_count;
    int32_t schema_version;
    hala_gis_crs_commitment_t commitment;
    double reference_epoch;
    double measurement_accuracy_m;
    int32_t supports_geodesic_mainline;
    int32_t supports_seven_parameter_chain;
    int32_t supports_grid_correction_chain;
    int32_t supports_projection_pipeline_eval;
} hala_gis_crs_registry_entry_t;

typedef struct {
    const char* template_id;
    const char* display_name;
    const char* scenario;
    const char* workflow_id;
    const char* default_horizontal_crs_id;
    const char* default_vertical_reference_id;
    const char* default_temporal_frame_id;
    const char* temporal_reference_policy;
    const char* asset_path;
    const char* integration_targets;
    const char* input_formats;
    const char* output_formats;
    const char* dem_cache_id;
    const char* guidance_note;
    const char* boundary_version_declaration;
    const char* boundary_unit_declaration;
    const char* boundary_encoding_declaration;
    const char* boundary_precision_declaration;
    int32_t schema_version;
    hala_gis_crs_commitment_t commitment;
    double default_reference_epoch;
    double nominal_map_scale;
    double nominal_resolution_m;
    double max_ground_control_error_m;
} hala_gis_crs_survey_area_template_t;

typedef struct {
    int32_t level_index;
    double cell_size_m;
    int32_t tile_size;
    const char* resample_kernel;
    const char* storage_tier;
} hala_gis_crs_dem_layer_level_t;

typedef struct {
    const char* cache_id;
    const char* display_name;
    const char* owning_template_id;
    const char* crs_id;
    const char* asset_path;
    const char* consumers;
    const char* storage_policy;
    const hala_gis_crs_dem_layer_level_t* levels;
    int32_t level_count;
    int32_t schema_version;
    hala_gis_crs_commitment_t commitment;
    double min_elevation_m;
    double max_elevation_m;
} hala_gis_crs_dem_layer_cache_t;

typedef struct {
    const char* task_sheet_id;
    const char* display_name;
    const char* scenario;
    const char* workflow_id;
    const char* source_crs_id;
    const char* target_crs_id;
    const char* source_formats;
    const char* target_products;
    const char* asset_path;
    const char* dem_cache_id;
    const hala_gis_crs_metadata_field_t* metadata_fields;
    int32_t metadata_field_count;
    const hala_gis_crs_diagnostic_record_t* diagnostics;
    int32_t diagnostic_count;
    const hala_gis_crs_version_trace_t* version_traces;
    int32_t version_trace_count;
    int32_t schema_version;
    hala_gis_crs_commitment_t commitment;
    double target_gsd_m;
} hala_gis_crs_remote_task_sheet_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    hala_gis_crs_object_type_t object_type;
    const char* asset_path;
    hala_gis_crs_commitment_t commitment;
    const char* required_by_workflows;
    const char* integration_targets;
} hala_gis_crs_formal_object_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    const char* required_objects;
    const char* outputs;
    hala_gis_crs_commitment_t commitment;
} hala_gis_crs_workflow_contract_t;

typedef struct {
    const char* gate_id;
    hala_gis_crs_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    const char* unit;
    const char* evidence_assets;
} hala_gis_crs_acceptance_gate_t;

typedef struct {
    const char* bridge_id;
    const char* bridge_scope;
    hala_gis_crs_stage_t allowed_stage;
    const char* replacement_plan;
    const char* exit_condition;
    const char* validation_reference;
} hala_gis_crs_bridge_plan_t;

typedef struct {
    const char* sample_id;
    const char* scenario;
    const char* asset_path;
    const char* purpose;
    hala_gis_crs_commitment_t commitment;
} hala_gis_crs_public_sample_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    hala_gis_crs_commitment_t commitment;
    hala_gis_crs_stage_t promotion_stage;
    const char* status_note;
} hala_gis_crs_capability_t;

typedef struct {
    const char* reuse_id;
    const char* display_name;
    const char* shared_components;
    const char* owner_topics;
    const char* recovered_scope;
    const char* forbidden_local_scope;
    const char* consumer_workflows;
    const char* diagnostic_tag;
    hala_gis_crs_stage_t frozen_stage;
} hala_gis_crs_shared_reuse_point_t;

typedef struct {
    const char* delivery_id;
    hala_gis_crs_stage_t stage;
    const char* category;
    const char* asset_id;
    const char* asset_path;
    hala_gis_crs_commitment_t commitment;
    const char* completion_rule;
    const char* consumer_workflows;
    const char* integration_targets;
} hala_gis_crs_stage_delivery_t;

typedef struct {
    const char* promotion_id;
    const char* capability_id;
    hala_gis_crs_commitment_t current_commitment;
    hala_gis_crs_commitment_t target_commitment;
    hala_gis_crs_stage_t promotion_stage;
    const char* required_gates;
    const char* evidence_assets;
    const char* exit_condition;
} hala_gis_crs_promotion_plan_t;

typedef struct {
    const char* relation_id;
    const char* workflow_id;
    const char* subject_id;
    const char* reference_profile;
    const char* relation_kind;
    const char* requirement_note;
} hala_gis_crs_reference_relation_t;

typedef struct {
    const char* left_crs_id;
    const char* right_crs_id;
    int32_t same_datum;
    int32_t same_temporal_frame;
    int32_t same_coordinate_kind;
    int32_t same_unit;
    int32_t same_axis_count;
    double accuracy_gap_m;
    double epoch_gap_years;
    double compatibility_score;
    const char* compare_basis;
} hala_gis_crs_registry_diff_t;

typedef struct {
    const char* packet_id;
    hala_gis_crs_stage_t stage;
    int32_t capability_count;
    int32_t shared_reuse_point_count;
    int32_t stage_delivery_count;
    int32_t promotion_plan_count;
    int32_t reference_relation_count;
    int32_t formal_object_count;
    int32_t workflow_count;
    int32_t acceptance_gate_count;
    int32_t bridge_plan_count;
    int32_t public_sample_count;
    int32_t frozen_metric_count;
    int32_t registry_entry_count;
    int32_t survey_area_template_count;
    int32_t remote_task_sheet_count;
    int32_t dem_layer_cache_count;
} hala_gis_crs_foundation_packet_t;

typedef struct {
    hala_gis_crs_object_type_t object_type;
    const char* object_id;
    const char* display_name;
    const char* workflow_id;
    const char* asset_path;
    const char* version_tag;
    hala_gis_crs_commitment_t commitment;
    const char* integration_targets;
    const char* compare_anchor;
    const char* archive_scope;
    const char* trace_anchor;
} hala_gis_crs_archive_record_t;

typedef struct {
    hala_gis_crs_object_type_t object_type;
    const char* object_id;
    const char* asset_path;
    int32_t schema_version;
    const char* version_tag;
    union {
        hala_gis_crs_registry_entry_t registry_entry;
        hala_gis_crs_survey_area_template_t survey_area_template;
        hala_gis_crs_remote_task_sheet_t remote_task_sheet;
        hala_gis_crs_dem_layer_cache_t dem_layer_cache;
    } payload;
} hala_gis_crs_asset_snapshot_t;

typedef struct {
    hala_gis_crs_object_type_t object_type;
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_gis_crs_commitment_t commitment;
    const char* reuse_workflows;
    const char* integration_targets;
    const char* compare_anchor;
    const char* archive_scope;
    const char* trace_anchor;
} hala_gis_crs_workspace_asset_t;

typedef struct {
    const char* entry_id;
    const char* display_name;
    char focus_workflows[HALA_GIS_CRS_LIST_CAP];
    char view_modes[HALA_GIS_CRS_LIST_CAP];
    char compare_ready_assets[HALA_GIS_CRS_LIST_CAP];
    char archive_ready_assets[HALA_GIS_CRS_LIST_CAP];
    char formal_asset_manifest[HALA_GIS_CRS_LIST_CAP];
    char formal_asset_manifest_keys[HALA_GIS_CRS_LIST_CAP];
    const char* acceptance_report_source;
    int32_t workspace_asset_count;
    int32_t compare_ready_asset_count;
    int32_t archive_ready_asset_count;
    int32_t trace_ready_asset_count;
    int32_t all_workspace_assets_compare_ready;
    int32_t all_workspace_assets_archive_ready;
    int32_t all_task_sheets_trace_ready;
} hala_gis_crs_workspace_entry_t;

typedef struct {
    const char* metric_id;
    double value;
} hala_gis_crs_metric_observation_t;

typedef struct {
    const char* gate_id;
    hala_gis_crs_gate_dimension_t dimension;
    const char* metric_id;
    const char* comparator;
    double threshold;
    double observed_value;
    const char* unit;
    int32_t passed;
    const char* evidence_assets;
    const char* diagnostic_tag;
} hala_gis_crs_gate_evaluation_t;

typedef struct {
    const char* packet_id;
    hala_gis_crs_stage_t stage;
    int32_t gate_count;
    int32_t passed_gate_count;
    int32_t failed_gate_count;
    double pass_ratio;
    int32_t all_passed;
} hala_gis_crs_acceptance_report_t;

typedef struct {
    const char* packet_id;
    hala_gis_crs_stage_t stage;
    int32_t public_capability_count;
    int32_t internal_capability_count;
    int32_t compare_ready_asset_count;
    int32_t archive_ready_asset_count;
    int32_t traceable_task_sheet_count;
    int32_t formal_object_count;
    int32_t workflow_count;
    int32_t stage_delivery_count;
    int32_t public_sample_count;
    int32_t bridge_plan_count;
    int32_t promotion_plan_count;
    int32_t all_acceptance_passed;
    int32_t all_core_formats_covered;
} hala_gis_crs_freeze_summary_t;

typedef struct {
    const char* entry_id;
    int32_t workspace_asset_count;
    int32_t compare_ready_asset_count;
    int32_t archive_ready_asset_count;
    int32_t trace_ready_asset_count;
    int32_t all_workspace_assets_compare_ready;
    int32_t all_workspace_assets_archive_ready;
    int32_t all_task_sheets_trace_ready;
} hala_gis_crs_workspace_coverage_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    char required_objects[HALA_GIS_CRS_LIST_CAP];
    char output_objects[HALA_GIS_CRS_LIST_CAP];
    char asset_ids[HALA_GIS_CRS_LIST_CAP];
    char compare_ready_asset_ids[HALA_GIS_CRS_LIST_CAP];
    char archive_ready_asset_ids[HALA_GIS_CRS_LIST_CAP];
    char trace_ready_asset_ids[HALA_GIS_CRS_LIST_CAP];
    char integration_targets[HALA_GIS_CRS_LIST_CAP];
    char missing_required_objects[HALA_GIS_CRS_LIST_CAP];
    int32_t public_mainline_ready;
} hala_gis_crs_workflow_asset_bundle_t;

typedef struct {
    const char* workflow_id;
    const char* display_name;
    char required_objects[HALA_GIS_CRS_LIST_CAP];
    char output_objects[HALA_GIS_CRS_LIST_CAP];
    char workspace_asset_keys[HALA_GIS_CRS_LIST_CAP];
    char compare_ready_asset_keys[HALA_GIS_CRS_LIST_CAP];
    char archive_ready_asset_keys[HALA_GIS_CRS_LIST_CAP];
    char trace_ready_asset_keys[HALA_GIS_CRS_LIST_CAP];
    char format_route_ids[HALA_GIS_CRS_LIST_CAP];
    char temporal_contract_ids[HALA_GIS_CRS_LIST_CAP];
    char task_trace_report_ids[HALA_GIS_CRS_LIST_CAP];
    char public_sample_ids[HALA_GIS_CRS_LIST_CAP];
    char public_execution_chain_ids[HALA_GIS_CRS_LIST_CAP];
    char internal_validation_chain_ids[HALA_GIS_CRS_LIST_CAP];
    char reference_relation_ids[HALA_GIS_CRS_LIST_CAP];
    char shared_reuse_ids[HALA_GIS_CRS_LIST_CAP];
    char bridge_dependency_ids[HALA_GIS_CRS_LIST_CAP];
    char integration_targets[HALA_GIS_CRS_LIST_CAP];
    int32_t public_mainline_ready;
    int32_t compare_ready;
    int32_t archive_ready;
    int32_t trace_ready;
    int32_t temporal_reference_aligned;
    int32_t task_traceability_ready;
    int32_t freeze_ready;
    char blocking_reasons[HALA_GIS_CRS_LIST_CAP];
} hala_gis_crs_workflow_freeze_record_t;

typedef struct {
    char route_id[HALA_GIS_CRS_ID_CAP];
    const char* route_kind;
    const char* owner_id;
    const char* display_name;
    const char* workflow_id;
    const char* input_formats;
    const char* output_formats;
    const char* boundary_version_declaration;
    const char* boundary_unit_declaration;
    const char* boundary_encoding_declaration;
    const char* boundary_precision_declaration;
    const char* integration_targets;
    const char* compare_anchor;
    const char* baseline_reference;
} hala_gis_crs_format_route_t;

typedef struct {
    const char* task_sheet_id;
    const char* display_name;
    const char* workflow_id;
    const char* scenario;
    const char* source_crs_id;
    const char* target_crs_id;
    const char* source_temporal_frame_id;
    const char* target_temporal_frame_id;
    const char* target_template_id;
    const char* dem_cache_id;
    int32_t metadata_field_count;
    int32_t diagnostic_count;
    int32_t version_trace_count;
    char diagnostic_tags[HALA_GIS_CRS_LIST_CAP];
    char version_tags[HALA_GIS_CRS_LIST_CAP];
    const char* baseline_reference;
    const char* latest_version_tag;
    const char* latest_evidence_asset;
    const char* latest_recorded_at;
    const char* declared_input_format;
    const char* source_reference_epoch;
    const char* target_reference_epoch;
    const char* temporal_reference_policy;
    const char* format_version_declaration;
    const char* unit_declaration;
    const char* encoding_declaration;
    const char* precision_declaration;
    const char* compare_anchor;
    const char* archive_scope;
    const char* trace_anchor;
    const char* integration_targets;
    int32_t temporal_reference_aligned;
    int32_t traceable;
} hala_gis_crs_task_trace_report_t;

typedef struct {
    const char* contract_id;
    const char* contract_kind;
    const char* owner_kind;
    const char* owner_id;
    const char* workflow_id;
    const char* scenario;
    const char* source_crs_id;
    const char* target_crs_id;
    const char* source_temporal_frame_id;
    const char* target_temporal_frame_id;
    double source_reference_epoch;
    double target_reference_epoch;
    int32_t has_source_reference_epoch;
    const char* temporal_reference_policy;
    const char* linked_template_id;
    const char* linked_dem_cache_id;
    const char* evidence_asset;
    const char* compare_anchor;
    const char* archive_scope;
    const char* trace_anchor;
    const char* integration_targets;
    const char* alignment_status;
} hala_gis_crs_temporal_reference_contract_t;

typedef struct {
    const char* packet_id;
    hala_gis_crs_stage_t stage;
    char status[HALA_GIS_CRS_STATUS_CAP];
    int32_t public_capability_count;
    int32_t internal_capability_count;
    int32_t formal_object_count;
    int32_t workflow_count;
    int32_t stage_delivery_count;
    int32_t public_sample_count;
    int32_t bridge_plan_count;
    int32_t promotion_plan_count;
    int32_t compare_ready_asset_count;
    int32_t archive_ready_asset_count;
    int32_t traceable_task_sheet_count;
    int32_t workflow_bundle_count;
    char covered_core_formats[HALA_GIS_CRS_LIST_CAP];
    char missing_core_formats[HALA_GIS_CRS_LIST_CAP];
    char missing_required_objects[HALA_GIS_CRS_LIST_CAP];
    int32_t all_acceptance_passed;
    int32_t all_core_formats_covered;
    int32_t all_view_modes_covered;
    char blocking_reasons[HALA_GIS_CRS_LIST_CAP];
} hala_gis_crs_freeze_readiness_report_t;

typedef struct {
    const char* crs_id;
    const char* datum_id;
    const char* ellipsoid_id;
    double semi_major_axis_m;
    double inverse_flattening;
} hala_gis_crs_ellipsoid_t;

typedef struct {
    const char* crs_id;
    const char* ellipsoid_id;
    double distance_m;
    double forward_azimuth_deg;
    double reverse_azimuth_deg;
    int32_t iteration_count;
    int32_t converged;
    double residual;
    const char* diagnostic_tag;
} hala_gis_crs_geodesic_inverse_result_t;

typedef struct {
    const char* crs_id;
    const char* ellipsoid_id;
    double end_latitude_deg;
    double end_longitude_deg;
    double end_azimuth_deg;
    int32_t iteration_count;
    int32_t converged;
    double residual;
    const char* diagnostic_tag;
} hala_gis_crs_geodesic_forward_result_t;

typedef struct {
    double x_m;
    double y_m;
    double z_m;
} hala_gis_crs_cartesian_point_t;

typedef struct {
    const char* transform_id;
    double translation_x_m;
    double translation_y_m;
    double translation_z_m;
    double rotation_x_arcsec;
    double rotation_y_arcsec;
    double rotation_z_arcsec;
    double scale_ppm;
    const char* diagnostic_tag;
} hala_gis_crs_seven_parameter_t;

typedef struct {
    const char* transform_id;
    hala_gis_crs_cartesian_point_t output_point;
    double scale_factor;
    const char* diagnostic_tag;
} hala_gis_crs_seven_parameter_result_t;

typedef struct {
    double offset_x_m;
    double offset_y_m;
    double offset_z_m;
} hala_gis_crs_grid_correction_offset_t;

typedef struct {
    const char* grid_id;
    const char* source_crs_id;
    const char* target_crs_id;
    const char* interpolation_method;
    const char* evidence_asset;
    const char* diagnostic_tag;
    double origin_x_m;
    double origin_y_m;
    double spacing_x_m;
    double spacing_y_m;
    int32_t column_count;
    int32_t row_count;
    int32_t offset_count;
    const hala_gis_crs_grid_correction_offset_t* offsets;
} hala_gis_crs_grid_correction_grid_t;

typedef struct {
    const char* grid_id;
    hala_gis_crs_cartesian_point_t input_point;
    hala_gis_crs_cartesian_point_t output_point;
    double offset_x_m;
    double offset_y_m;
    double offset_z_m;
    double normalized_column;
    double normalized_row;
    int32_t cell_column;
    int32_t cell_row;
    const char* interpolation_method;
    const char* diagnostic_tag;
} hala_gis_crs_grid_correction_result_t;

typedef struct {
    const char* source_crs_id;
    const char* target_crs_id;
    const char* workflow_id;
    const char* task_sheet_id;
    const char* baseline_group;
    const char* source_pipeline;
    const char* target_pipeline;
    const char* evidence_asset;
    const char* diagnostic_tag;
    int32_t step_count;
    int32_t uses_geodesic;
    int32_t uses_seven_parameter;
    int32_t uses_grid_correction;
    int32_t uses_projection;
    int32_t public_mainline_ready;
} hala_gis_crs_projection_trace_t;

typedef struct {
    const char* chain_id;
    const char* display_name;
    const char* capability_id;
    const char* chain_kind;
    const char* owner_kind;
    const char* owner_id;
    const char* workflow_id;
    const char* source_crs_id;
    const char* target_crs_id;
    const char* compare_anchor;
    const char* trace_anchor;
    const char* baseline_reference;
    const char* evidence_assets;
    const char* diagnostic_tags;
    const char* shared_reuse_ids;
    const char* bridge_dependencies;
    hala_gis_crs_commitment_t current_commitment;
    hala_gis_crs_commitment_t target_commitment;
    hala_gis_crs_stage_t promotion_stage;
    int32_t step_count;
    int32_t compare_ready;
    int32_t archive_ready;
    int32_t trace_ready;
    int32_t public_mainline_ready;
} hala_gis_crs_execution_chain_t;

typedef struct {
    const char* promotion_id;
    const char* capability_id;
    const char* display_name;
    hala_gis_crs_commitment_t current_commitment;
    hala_gis_crs_commitment_t target_commitment;
    hala_gis_crs_stage_t promotion_stage;
    char required_gate_ids[HALA_GIS_CRS_LIST_CAP];
    char passed_gate_ids[HALA_GIS_CRS_LIST_CAP];
    char missing_gate_ids[HALA_GIS_CRS_LIST_CAP];
    char evidence_assets[HALA_GIS_CRS_LIST_CAP];
    char bridge_dependency_ids[HALA_GIS_CRS_LIST_CAP];
    char chain_ids[HALA_GIS_CRS_LIST_CAP];
    int32_t stage_requirement_satisfied;
    int32_t all_chains_compare_ready;
    int32_t all_chains_archive_ready;
    int32_t all_chains_trace_ready;
    int32_t ready_for_promotion;
    char blocking_reasons[HALA_GIS_CRS_LIST_CAP];
    char next_action[HALA_GIS_CRS_LIST_CAP];
} hala_gis_crs_promotion_readiness_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    hala_gis_crs_commitment_t commitment;
    const char* promised_surface;
    hala_gis_crs_stage_t promotion_stage;
    char workflow_ids[HALA_GIS_CRS_LIST_CAP];
    char execution_chain_ids[HALA_GIS_CRS_LIST_CAP];
    char required_gate_ids[HALA_GIS_CRS_LIST_CAP];
    char evidence_assets[HALA_GIS_CRS_LIST_CAP];
    char diagnostic_tags[HALA_GIS_CRS_LIST_CAP];
    char shared_reuse_ids[HALA_GIS_CRS_LIST_CAP];
    char bridge_dependency_ids[HALA_GIS_CRS_LIST_CAP];
    char bridge_exit_conditions[HALA_GIS_CRS_LIST_CAP];
    const char* promotion_exit_condition;
    char integration_targets[HALA_GIS_CRS_LIST_CAP];
    int32_t public_mainline_ready;
    const char* boundary_status;
} hala_gis_crs_capability_boundary_t;

HALA_EXPORT int32_t hala_gis_crs_schema_version(void);
HALA_EXPORT const char* hala_gis_crs_version_tag(void);
HALA_EXPORT const char* hala_gis_crs_packet_id(void);
HALA_EXPORT hala_gis_crs_foundation_packet_t hala_gis_crs_foundation_packet(void);
HALA_EXPORT const char* hala_gis_crs_object_type_name(hala_gis_crs_object_type_t object_type);
HALA_EXPORT const char* hala_gis_crs_stage_name(hala_gis_crs_stage_t stage);
HALA_EXPORT const char* hala_gis_crs_commitment_name(hala_gis_crs_commitment_t commitment);
HALA_EXPORT const char* hala_gis_crs_gate_dimension_name(hala_gis_crs_gate_dimension_t dimension);

HALA_EXPORT int32_t hala_gis_crs_runtime_alignment_count(void);
HALA_EXPORT const char* hala_gis_crs_runtime_alignment_get(int32_t index);
HALA_EXPORT int32_t hala_gis_crs_integration_target_count(void);
HALA_EXPORT const char* hala_gis_crs_integration_target_get(int32_t index);
HALA_EXPORT int32_t hala_gis_crs_reference_profile_count(void);
HALA_EXPORT const char* hala_gis_crs_reference_profile_get(int32_t index);

HALA_EXPORT int32_t hala_gis_crs_capability_count(void);
HALA_EXPORT const hala_gis_crs_capability_t* hala_gis_crs_capability_get(int32_t index);
HALA_EXPORT const hala_gis_crs_capability_t* hala_gis_crs_capability_lookup(const char* capability_id);
HALA_EXPORT int32_t hala_gis_crs_capability_boundary_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_capability_boundary_get(
    int32_t index,
    hala_gis_crs_capability_boundary_t* boundary);
HALA_EXPORT hala_status_t hala_gis_crs_capability_boundary_lookup(
    const char* capability_id,
    hala_gis_crs_capability_boundary_t* boundary);

HALA_EXPORT int32_t hala_gis_crs_shared_reuse_point_count(void);
HALA_EXPORT const hala_gis_crs_shared_reuse_point_t* hala_gis_crs_shared_reuse_point_get(int32_t index);
HALA_EXPORT const hala_gis_crs_shared_reuse_point_t* hala_gis_crs_shared_reuse_point_lookup(const char* reuse_id);

HALA_EXPORT int32_t hala_gis_crs_stage_delivery_count(void);
HALA_EXPORT const hala_gis_crs_stage_delivery_t* hala_gis_crs_stage_delivery_get(int32_t index);
HALA_EXPORT const hala_gis_crs_stage_delivery_t* hala_gis_crs_stage_delivery_lookup(const char* delivery_id);

HALA_EXPORT int32_t hala_gis_crs_promotion_plan_count(void);
HALA_EXPORT const hala_gis_crs_promotion_plan_t* hala_gis_crs_promotion_plan_get(int32_t index);
HALA_EXPORT const hala_gis_crs_promotion_plan_t* hala_gis_crs_promotion_plan_lookup(const char* promotion_id);
HALA_EXPORT const hala_gis_crs_promotion_plan_t* hala_gis_crs_promotion_plan_lookup_for_capability(
    const char* capability_id);
HALA_EXPORT int32_t hala_gis_crs_promotion_readiness_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_get(
    int32_t index,
    hala_gis_crs_promotion_readiness_t* readiness);
HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_lookup(
    const char* promotion_id,
    hala_gis_crs_promotion_readiness_t* readiness);
HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_lookup_for_capability(
    const char* capability_id,
    hala_gis_crs_promotion_readiness_t* readiness);

HALA_EXPORT int32_t hala_gis_crs_reference_relation_count(void);
HALA_EXPORT const hala_gis_crs_reference_relation_t* hala_gis_crs_reference_relation_get(int32_t index);
HALA_EXPORT const hala_gis_crs_reference_relation_t* hala_gis_crs_reference_relation_lookup(const char* relation_id);

HALA_EXPORT int32_t hala_gis_crs_formal_object_count(void);
HALA_EXPORT const hala_gis_crs_formal_object_t* hala_gis_crs_formal_object_get(int32_t index);
HALA_EXPORT const hala_gis_crs_formal_object_t* hala_gis_crs_formal_object_lookup(const char* object_id);

HALA_EXPORT int32_t hala_gis_crs_workflow_count(void);
HALA_EXPORT const hala_gis_crs_workflow_contract_t* hala_gis_crs_workflow_get(int32_t index);
HALA_EXPORT const hala_gis_crs_workflow_contract_t* hala_gis_crs_workflow_lookup(const char* workflow_id);

HALA_EXPORT int32_t hala_gis_crs_acceptance_gate_count(void);
HALA_EXPORT const hala_gis_crs_acceptance_gate_t* hala_gis_crs_acceptance_gate_get(int32_t index);
HALA_EXPORT const hala_gis_crs_acceptance_gate_t* hala_gis_crs_acceptance_gate_lookup(const char* gate_id);

HALA_EXPORT int32_t hala_gis_crs_bridge_plan_count(void);
HALA_EXPORT const hala_gis_crs_bridge_plan_t* hala_gis_crs_bridge_plan_get(int32_t index);
HALA_EXPORT const hala_gis_crs_bridge_plan_t* hala_gis_crs_bridge_plan_lookup(const char* bridge_id);

HALA_EXPORT int32_t hala_gis_crs_public_sample_count(void);
HALA_EXPORT const hala_gis_crs_public_sample_t* hala_gis_crs_public_sample_get(int32_t index);
HALA_EXPORT const hala_gis_crs_public_sample_t* hala_gis_crs_public_sample_lookup(const char* sample_id);

HALA_EXPORT int32_t hala_gis_crs_registry_count(void);
HALA_EXPORT const hala_gis_crs_registry_entry_t* hala_gis_crs_registry_get(int32_t index);
HALA_EXPORT const hala_gis_crs_registry_entry_t* hala_gis_crs_registry_lookup(const char* crs_id);

HALA_EXPORT int32_t hala_gis_crs_survey_area_template_count(void);
HALA_EXPORT const hala_gis_crs_survey_area_template_t* hala_gis_crs_survey_area_template_get(int32_t index);
HALA_EXPORT const hala_gis_crs_survey_area_template_t* hala_gis_crs_survey_area_template_lookup(const char* template_id);

HALA_EXPORT int32_t hala_gis_crs_remote_task_sheet_count(void);
HALA_EXPORT const hala_gis_crs_remote_task_sheet_t* hala_gis_crs_remote_task_sheet_get(int32_t index);
HALA_EXPORT const hala_gis_crs_remote_task_sheet_t* hala_gis_crs_remote_task_sheet_lookup(const char* task_sheet_id);
HALA_EXPORT int32_t hala_gis_crs_temporal_reference_contract_count(void);
HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_get(
    int32_t index);
HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_lookup(
    const char* contract_id);
HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_lookup_for_owner(
    const char* owner_kind,
    const char* owner_id);
HALA_EXPORT int32_t hala_gis_crs_temporal_reference_contract_count_for_workflow(
    const char* workflow_id);
HALA_EXPORT const hala_gis_crs_temporal_reference_contract_t* hala_gis_crs_temporal_reference_contract_get_for_workflow(
    const char* workflow_id,
    int32_t index);

HALA_EXPORT int32_t hala_gis_crs_dem_layer_cache_count(void);
HALA_EXPORT const hala_gis_crs_dem_layer_cache_t* hala_gis_crs_dem_layer_cache_get(int32_t index);
HALA_EXPORT const hala_gis_crs_dem_layer_cache_t* hala_gis_crs_dem_layer_cache_lookup(const char* cache_id);
HALA_EXPORT int32_t hala_gis_crs_execution_chain_count(void);
HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_get(int32_t index);
HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_lookup(const char* chain_id);
HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_lookup_for_route(
    const char* source_crs_id,
    const char* target_crs_id,
    const char* workflow_id);
HALA_EXPORT int32_t hala_gis_crs_execution_chain_count_for_workflow(const char* workflow_id);
HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_get_for_workflow(
    const char* workflow_id,
    int32_t index);
HALA_EXPORT int32_t hala_gis_crs_execution_chain_count_for_capability(const char* capability_id);
HALA_EXPORT const hala_gis_crs_execution_chain_t* hala_gis_crs_execution_chain_get_for_capability(
    const char* capability_id,
    int32_t index);
HALA_EXPORT int32_t hala_gis_crs_grid_correction_count(void);
HALA_EXPORT const hala_gis_crs_grid_correction_grid_t* hala_gis_crs_grid_correction_get(
    int32_t index);
HALA_EXPORT const hala_gis_crs_grid_correction_grid_t* hala_gis_crs_grid_correction_lookup(
    const char* grid_id);

HALA_EXPORT int32_t hala_gis_crs_frozen_metric_count(void);
HALA_EXPORT const hala_gis_crs_metric_observation_t* hala_gis_crs_frozen_metric_get(int32_t index);
HALA_EXPORT const hala_gis_crs_metric_observation_t* hala_gis_crs_frozen_metric_lookup(const char* metric_id);

HALA_EXPORT hala_status_t hala_gis_crs_registry_entry_validate(
    const hala_gis_crs_registry_entry_t* entry);
HALA_EXPORT hala_status_t hala_gis_crs_survey_area_template_validate(
    const hala_gis_crs_survey_area_template_t* template_asset);
HALA_EXPORT hala_status_t hala_gis_crs_remote_task_sheet_validate(
    const hala_gis_crs_remote_task_sheet_t* task_sheet);
HALA_EXPORT hala_status_t hala_gis_crs_dem_layer_cache_validate(
    const hala_gis_crs_dem_layer_cache_t* cache);
HALA_EXPORT hala_status_t hala_gis_crs_foundation_validate(void);

HALA_EXPORT hala_status_t hala_gis_crs_registry_compare(
    const char* left_crs_id,
    const char* right_crs_id,
    hala_gis_crs_registry_diff_t* diff);

HALA_EXPORT hala_status_t hala_gis_crs_registry_entry_format(
    const hala_gis_crs_registry_entry_t* entry,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_capability_format(
    const hala_gis_crs_capability_t* capability,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_capability_boundary_format(
    const hala_gis_crs_capability_boundary_t* boundary,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_formal_object_format(
    const hala_gis_crs_formal_object_t* formal_object,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_contract_format(
    const hala_gis_crs_workflow_contract_t* workflow,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_survey_area_template_format(
    const hala_gis_crs_survey_area_template_t* template_asset,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_remote_task_sheet_format(
    const hala_gis_crs_remote_task_sheet_t* task_sheet,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_temporal_reference_contract_format(
    const hala_gis_crs_temporal_reference_contract_t* contract,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_dem_layer_cache_format(
    const hala_gis_crs_dem_layer_cache_t* cache,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_shared_reuse_point_format(
    const hala_gis_crs_shared_reuse_point_t* reuse_point,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_stage_delivery_format(
    const hala_gis_crs_stage_delivery_t* delivery,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_promotion_plan_format(
    const hala_gis_crs_promotion_plan_t* promotion_plan,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_promotion_readiness_format(
    const hala_gis_crs_promotion_readiness_t* readiness,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_reference_relation_format(
    const hala_gis_crs_reference_relation_t* relation,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_bridge_plan_format(
    const hala_gis_crs_bridge_plan_t* bridge_plan,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_public_sample_format(
    const hala_gis_crs_public_sample_t* public_sample,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_registry_diff_format(
    const hala_gis_crs_registry_diff_t* diff,
    char* buf,
    size_t buf_size);
HALA_EXPORT int32_t hala_gis_crs_archive_record_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_archive_record_get(
    int32_t index,
    hala_gis_crs_archive_record_t* record);
HALA_EXPORT hala_status_t hala_gis_crs_archive_record_lookup(
    hala_gis_crs_object_type_t object_type,
    const char* object_id,
    hala_gis_crs_archive_record_t* record);
HALA_EXPORT hala_status_t hala_gis_crs_archive_record_format(
    const hala_gis_crs_archive_record_t* record,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_asset_snapshot_format(
    const hala_gis_crs_asset_snapshot_t* snapshot,
    char* buf,
    size_t buf_size);

HALA_EXPORT int32_t hala_gis_crs_workspace_asset_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_asset_get(
    int32_t index,
    hala_gis_crs_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_asset_lookup(
    hala_gis_crs_object_type_t object_type,
    const char* object_id,
    hala_gis_crs_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_count(
    const char* workflow_id,
    int32_t* count);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_get(
    const char* workflow_id,
    int32_t index,
    hala_gis_crs_workspace_asset_t* asset);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_entry_get(
    hala_gis_crs_workspace_entry_t* entry);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_entry_lookup(
    const char* entry_id,
    hala_gis_crs_workspace_entry_t* entry);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_entry_format(
    const hala_gis_crs_workspace_entry_t* entry,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_asset_format(
    const hala_gis_crs_workspace_asset_t* asset,
    char* buf,
    size_t buf_size);
HALA_EXPORT int32_t hala_gis_crs_workflow_asset_bundle_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_bundle_get(
    int32_t index,
    hala_gis_crs_workflow_asset_bundle_t* bundle);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_bundle_lookup(
    const char* workflow_id,
    hala_gis_crs_workflow_asset_bundle_t* bundle);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_asset_bundle_format(
    const hala_gis_crs_workflow_asset_bundle_t* bundle,
    char* buf,
    size_t buf_size);
HALA_EXPORT int32_t hala_gis_crs_workflow_freeze_record_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_freeze_record_get(
    int32_t index,
    hala_gis_crs_workflow_freeze_record_t* record);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_freeze_record_lookup(
    const char* workflow_id,
    hala_gis_crs_workflow_freeze_record_t* record);
HALA_EXPORT hala_status_t hala_gis_crs_workflow_freeze_record_format(
    const hala_gis_crs_workflow_freeze_record_t* record,
    char* buf,
    size_t buf_size);

HALA_EXPORT hala_status_t hala_gis_crs_acceptance_gate_evaluate(
    const char* gate_id,
    double observed_value,
    hala_gis_crs_gate_evaluation_t* evaluation);
HALA_EXPORT hala_status_t hala_gis_crs_acceptance_report_gate_get(
    const hala_gis_crs_metric_observation_t* observations,
    int32_t observation_count,
    int32_t index,
    hala_gis_crs_gate_evaluation_t* evaluation);
HALA_EXPORT hala_status_t hala_gis_crs_acceptance_report_evaluate(
    const hala_gis_crs_metric_observation_t* observations,
    int32_t observation_count,
    hala_gis_crs_acceptance_report_t* report);
HALA_EXPORT hala_status_t hala_gis_crs_gate_evaluation_format(
    const hala_gis_crs_gate_evaluation_t* evaluation,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_acceptance_report_format(
    const hala_gis_crs_acceptance_report_t* report,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_freeze_summary_build(
    hala_gis_crs_freeze_summary_t* summary);
HALA_EXPORT hala_status_t hala_gis_crs_freeze_summary_format(
    const hala_gis_crs_freeze_summary_t* summary,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_coverage_build(
    hala_gis_crs_workspace_coverage_t* coverage);
HALA_EXPORT hala_status_t hala_gis_crs_workspace_coverage_format(
    const hala_gis_crs_workspace_coverage_t* coverage,
    char* buf,
    size_t buf_size);
HALA_EXPORT int32_t hala_gis_crs_format_route_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_format_route_get(
    int32_t index,
    hala_gis_crs_format_route_t* route);
HALA_EXPORT hala_status_t hala_gis_crs_format_route_count_for_workflow(
    const char* workflow_id,
    int32_t* count);
HALA_EXPORT hala_status_t hala_gis_crs_format_route_get_for_workflow(
    const char* workflow_id,
    int32_t index,
    hala_gis_crs_format_route_t* route);
HALA_EXPORT hala_status_t hala_gis_crs_format_route_lookup(
    const char* route_id,
    hala_gis_crs_format_route_t* route);
HALA_EXPORT hala_status_t hala_gis_crs_format_route_format(
    const hala_gis_crs_format_route_t* route,
    char* buf,
    size_t buf_size);
HALA_EXPORT int32_t hala_gis_crs_task_trace_report_count(void);
HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_get(
    int32_t index,
    hala_gis_crs_task_trace_report_t* report);
HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_count_for_workflow(
    const char* workflow_id,
    int32_t* count);
HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_get_for_workflow(
    const char* workflow_id,
    int32_t index,
    hala_gis_crs_task_trace_report_t* report);
HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_lookup(
    const char* task_sheet_id,
    hala_gis_crs_task_trace_report_t* report);
HALA_EXPORT hala_status_t hala_gis_crs_task_trace_report_format(
    const hala_gis_crs_task_trace_report_t* report,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_freeze_readiness_report_build(
    hala_gis_crs_freeze_readiness_report_t* report);
HALA_EXPORT hala_status_t hala_gis_crs_freeze_readiness_report_format(
    const hala_gis_crs_freeze_readiness_report_t* report,
    char* buf,
    size_t buf_size);

HALA_EXPORT hala_status_t hala_gis_crs_ellipsoid_lookup_by_crs(
    const char* crs_id,
    hala_gis_crs_ellipsoid_t* ellipsoid);
HALA_EXPORT hala_status_t hala_gis_crs_geodesic_inverse(
    const char* crs_id,
    double start_latitude_deg,
    double start_longitude_deg,
    double end_latitude_deg,
    double end_longitude_deg,
    hala_gis_crs_geodesic_inverse_result_t* result);
HALA_EXPORT hala_status_t hala_gis_crs_geodesic_forward(
    const char* crs_id,
    double start_latitude_deg,
    double start_longitude_deg,
    double forward_azimuth_deg,
    double distance_m,
    hala_gis_crs_geodesic_forward_result_t* result);
HALA_EXPORT hala_status_t hala_gis_crs_seven_parameter_apply(
    const hala_gis_crs_seven_parameter_t* transform,
    const hala_gis_crs_cartesian_point_t* input_point,
    hala_gis_crs_seven_parameter_result_t* result);
HALA_EXPORT hala_status_t hala_gis_crs_grid_correction_apply(
    const hala_gis_crs_grid_correction_grid_t* grid,
    const hala_gis_crs_cartesian_point_t* input_point,
    hala_gis_crs_grid_correction_result_t* result);
HALA_EXPORT hala_status_t hala_gis_crs_projection_trace_build(
    const char* source_crs_id,
    const char* target_crs_id,
    const char* workflow_id,
    hala_gis_crs_projection_trace_t* trace);
HALA_EXPORT hala_status_t hala_gis_crs_projection_trace_build_for_task_sheet(
    const char* task_sheet_id,
    hala_gis_crs_projection_trace_t* trace);
HALA_EXPORT hala_status_t hala_gis_crs_geodesic_inverse_format(
    const hala_gis_crs_geodesic_inverse_result_t* result,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_geodesic_forward_format(
    const hala_gis_crs_geodesic_forward_result_t* result,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_seven_parameter_result_format(
    const hala_gis_crs_seven_parameter_result_t* result,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_grid_correction_result_format(
    const hala_gis_crs_grid_correction_result_t* result,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_projection_trace_format(
    const hala_gis_crs_projection_trace_t* trace,
    char* buf,
    size_t buf_size);
HALA_EXPORT hala_status_t hala_gis_crs_execution_chain_format(
    const hala_gis_crs_execution_chain_t* chain,
    char* buf,
    size_t buf_size);

HALA_EXPORT hala_status_t hala_gis_crs_asset_snapshot_subsystem_init(void);
HALA_EXPORT void hala_gis_crs_asset_snapshot_subsystem_shutdown(void);
HALA_EXPORT hala_gis_crs_asset_snapshot_t* hala_gis_crs_asset_snapshot_clone(
    hala_gis_crs_object_type_t object_type,
    const char* object_id);
HALA_EXPORT void hala_gis_crs_asset_snapshot_free(
    hala_gis_crs_asset_snapshot_t* snapshot);

#ifdef __cplusplus
}
#endif
