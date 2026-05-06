#pragma once

#include "../../include/hala_runtime.h"
#include "../../include/hala_error_macros.h"
#include "../../include/hala_container.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_mempool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_VISUALIZATION_2D_SCHEMA_VERSION 1u
#define HALA_VISUALIZATION_2D_VERSION_TAG "hala.visualization.2d.foundation.v1"
#define HALA_VISUALIZATION_2D_FOUNDATION_PACKET "P1-VIS2D-FOUNDATION-001"
#define HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID "workspace_entry.visualization_2d_foundation"

#define HALA_VISUALIZATION_2D_MAX_SERIES 16u
#define HALA_VISUALIZATION_2D_MAX_STYLE_ENTRIES 16u
#define HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS 4u
#define HALA_VISUALIZATION_2D_MAX_FORMAL_ASSET_PACKS 3u
#define HALA_VISUALIZATION_2D_MAX_WORKFLOWS 3u
#define HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES 3u
#define HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES 3u
#define HALA_VISUALIZATION_2D_MAX_TEMPLATE_ASSETS 3u
#define HALA_VISUALIZATION_2D_MAX_STAGE_DELIVERABLES 8u
#define HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES 3u
#define HALA_VISUALIZATION_2D_MAX_PUBLIC_CAPABILITIES 8u
#define HALA_VISUALIZATION_2D_MAX_INTERNAL_CAPABILITIES 8u
#define HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT 5u
#define HALA_VISUALIZATION_2D_MAX_SHARED_FOUNDATION_ALIGNMENT 5u
#define HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS 3u
#define HALA_VISUALIZATION_2D_MAX_REFERENCE_PROFILES 3u
#define HALA_VISUALIZATION_2D_MAX_BACKFLOW_TARGETS 8u
#define HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_TAGS 8u
#define HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS 16u
#define HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_CONTEXT 4u
#define HALA_VISUALIZATION_2D_MAX_ASSET_PATHS 4u
#define HALA_VISUALIZATION_2D_MAX_GATE_EVIDENCE_ASSETS 2u
#define HALA_VISUALIZATION_2D_MAX_DELIVERABLE_AUDIENCES 2u
#define HALA_VISUALIZATION_2D_MAX_WHOLE_MACHINE_ROUTES 3u
#define HALA_VISUALIZATION_2D_MAX_ROUTE_RECORD_KINDS 3u
#define HALA_VISUALIZATION_2D_MAX_ROUTE_REQUIRED_ASSETS 5u
#define HALA_VISUALIZATION_2D_MAX_ROUTE_REQUIRED_CONTRACT_ASSETS 5u
#define HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS 8u
#define HALA_VISUALIZATION_2D_MAX_PREVIEW_EXIT_CONDITIONS 3u
#define HALA_VISUALIZATION_2D_MAX_READINESS_GATES 16u
#define HALA_VISUALIZATION_2D_MAX_PHASE_PROGRESSION_STEPS 4u
#define HALA_VISUALIZATION_2D_MAX_FIRST_USABLE_ITEMS 8u
#define HALA_VISUALIZATION_2D_MAX_PROMOTION_POLICIES 3u
#define HALA_VISUALIZATION_2D_MAX_WORKSPACE_SURFACE_RECORDS 6u
#define HALA_VISUALIZATION_2D_MAX_WORKSPACE_FOUNDATION_ASSETS 6u
#define HALA_VISUALIZATION_2D_MAX_WORKSPACE_PACKAGE_TEMPLATES 4u
#define HALA_VISUALIZATION_2D_MAX_TEMPLATE_REQUIRED_FIELDS 10u
#define HALA_VISUALIZATION_2D_MAX_TEMPLATE_ENTRY_FIELDS 9u
#define HALA_VISUALIZATION_2D_MAX_TEMPLATE_EXPLANATION_REFERENCE_PROFILES 2u
#define HALA_VISUALIZATION_2D_MAX_WORKSPACE_ARCHIVE_WORKSPACE_ASSETS 2u
#define HALA_VISUALIZATION_2D_MAX_WORKSPACE_ARCHIVE_METADATA_ASSETS 11u
#define HALA_VISUALIZATION_2D_MAX_WORKSPACE_ARCHIVE_SURFACE_ASSETS 10u
#define HALA_VISUALIZATION_2D_MAX_FROZEN_ASSET_TOP_LEVEL_FIELDS 24u
#define HALA_VISUALIZATION_2D_ID_CAPACITY 64u
#define HALA_VISUALIZATION_2D_NAME_CAPACITY 96u
#define HALA_VISUALIZATION_2D_TEXT_CAPACITY 192u
#define HALA_VISUALIZATION_2D_PATH_CAPACITY 128u
#define HALA_VISUALIZATION_2D_FILE_PATH_CAPACITY 1024u
#define HALA_VISUALIZATION_2D_DIGEST_CAPACITY 65u
#define HALA_VISUALIZATION_2D_DIAGNOSTIC_SEVERITY_CAPACITY 16u
#define HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES 10u

typedef enum {
    HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN = 0,
    HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY = 1,
    HALA_VISUALIZATION_2D_STAGE_CROSS_MODULE_COORDINATION = 2,
    HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE = 3
} hala_visualization_2d_stage_t;

typedef enum {
    HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_visualization_2d_commitment_t;

typedef enum {
    HALA_VISUALIZATION_2D_GATE_FUNCTIONAL_COMPLETENESS = 0,
    HALA_VISUALIZATION_2D_GATE_NUMERICAL_STABILITY = 1,
    HALA_VISUALIZATION_2D_GATE_PERFORMANCE_CEILING = 2
} hala_visualization_2d_gate_dimension_t;

typedef enum {
    HALA_VISUALIZATION_2D_PLOT_LINE = 0,
    HALA_VISUALIZATION_2D_PLOT_SCATTER = 1,
    HALA_VISUALIZATION_2D_PLOT_BAR = 2,
    HALA_VISUALIZATION_2D_PLOT_HISTOGRAM = 3,
    HALA_VISUALIZATION_2D_PLOT_CONTOUR = 4,
    HALA_VISUALIZATION_2D_PLOT_HEATMAP = 5
} hala_visualization_2d_plot_kind_t;

typedef enum {
    HALA_VISUALIZATION_2D_AXIS_LINEAR = 0,
    HALA_VISUALIZATION_2D_AXIS_LOG10 = 1,
    HALA_VISUALIZATION_2D_AXIS_SYMLOG = 2,
    HALA_VISUALIZATION_2D_AXIS_CATEGORY = 3
} hala_visualization_2d_axis_scale_t;

typedef enum {
    HALA_VISUALIZATION_2D_LINE_SOLID = 0,
    HALA_VISUALIZATION_2D_LINE_DASH = 1,
    HALA_VISUALIZATION_2D_LINE_DOT = 2,
    HALA_VISUALIZATION_2D_LINE_DASH_DOT = 3,
    HALA_VISUALIZATION_2D_LINE_STEM = 4
} hala_visualization_2d_line_style_t;

typedef struct {
    char key[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char value[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
} hala_visualization_2d_diagnostic_context_entry_t;

typedef struct {
    char code[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char severity[HALA_VISUALIZATION_2D_DIAGNOSTIC_SEVERITY_CAPACITY];
    char message[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    hala_visualization_2d_diagnostic_context_entry_t
        context[HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_CONTEXT];
    uint32_t context_count;
} hala_visualization_2d_diagnostic_record_t;

typedef struct {
    char               series_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char               label[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_dense_desc_t  x_values;
    hala_dense_desc_t  y_values;
    uint32_t           point_count;
    uint32_t           observation_count;
    uint32_t           finite_observation_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t           diagnostic_count;
    hala_status_t      validation_status;
} hala_visualization_2d_series_binding_t;

typedef struct {
    char                                 chart_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                 display_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_plot_kind_t    plot_kind;
    char                                 x_axis_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                 y_axis_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                 asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                                 integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                             integration_target_count;
    char                                 shared_runtime_alignment[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                             shared_runtime_alignment_count;
    char                                 diagnostic_tags[HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_TAGS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                             diagnostic_tag_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                             diagnostic_count;
    hala_visualization_2d_series_binding_t series[HALA_VISUALIZATION_2D_MAX_SERIES];
    uint32_t                             series_count;
    uint32_t                             schema_version;
} hala_visualization_2d_chart_object_t;

typedef struct {
    char                              axis_table_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                              x_label[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                              y_label[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_axis_scale_t x_scale;
    hala_visualization_2d_axis_scale_t y_scale;
    double                            x_limits[2];
    double                            y_limits[2];
    bool                              has_x_limits;
    bool                              has_y_limits;
    bool                              grid_enabled;
    bool                              legend_enabled;
    uint32_t                          tick_count;
    char                              aspect_mode[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                          diagnostic_count;
    char                              asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                          schema_version;
} hala_visualization_2d_axis_config_table_t;

typedef struct {
    char                                series_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                label[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                color_hex[16];
    hala_visualization_2d_line_style_t  line_style;
    char                                marker[16];
    double                              line_width;
    double                              marker_size;
    double                              alpha;
    int32_t                             z_index;
} hala_visualization_2d_series_style_entry_t;

typedef struct {
    char                                   archive_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                   palette_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_series_style_entry_t entries[HALA_VISUALIZATION_2D_MAX_STYLE_ENTRIES];
    uint32_t                               entry_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                               diagnostic_count;
    char                                   asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                               schema_version;
} hala_visualization_2d_series_style_archive_t;

typedef struct {
    char      result_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char      title[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char      summary[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    char      interpretation[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    char      scenario[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char      evidence_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t  evidence_asset_count;
    char      runtime_alignment[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t  runtime_alignment_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t  diagnostic_count;
    char      asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t  schema_version;
} hala_visualization_2d_result_description_card_t;

typedef struct {
    char                                      package_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_chart_object_t      chart_object;
    hala_visualization_2d_axis_config_table_t axis_config_table;
    hala_visualization_2d_series_style_archive_t style_archive;
    hala_visualization_2d_result_description_card_t description_card;
    char                                      workspace_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                  workspace_target_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                                  diagnostic_count;
    char                                      asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    hala_status_t                             status;
    uint32_t                                  schema_version;
} hala_visualization_2d_result_object_package_t;

typedef struct {
    char               cache_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char               chart_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char               render_strategy_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char               allocator_group[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char               object_pool_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint64_t           workspace_budget_bytes;
    char               integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t           integration_target_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t           diagnostic_count;
    hala_pool_t*       shared_pool;
    hala_obj_pool_t*   shared_object_pool;
    char               asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t           schema_version;
} hala_visualization_2d_scene_cache_package_t;

typedef struct {
    char                               object_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               display_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                               asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    hala_visualization_2d_commitment_t commitment;
    char                               required_by_workflows[HALA_VISUALIZATION_2D_MAX_WORKFLOWS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           required_workflow_count;
    char                               integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           integration_target_count;
} hala_visualization_2d_formal_object_t;

typedef struct {
    char                               pack_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                               contained_assets[4][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                           contained_asset_count;
    char                               reuse_workflows[HALA_VISUALIZATION_2D_MAX_WORKFLOWS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           reuse_workflow_count;
    hala_visualization_2d_commitment_t commitment;
} hala_visualization_2d_formal_asset_pack_t;

typedef struct {
    char                               workflow_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               display_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                               required_objects[4][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           required_object_count;
    char                               outputs[4][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           output_count;
    hala_visualization_2d_commitment_t commitment;
    char                               reference_profile[HALA_VISUALIZATION_2D_NAME_CAPACITY];
} hala_visualization_2d_workflow_contract_t;

typedef struct {
    char                                 gate_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_gate_dimension_t dimension;
    char                                 metric_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                 comparator[4];
    double                               threshold;
    char                                 unit[16];
    char                                 evidence_assets[HALA_VISUALIZATION_2D_MAX_GATE_EVIDENCE_ASSETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                             evidence_asset_count;
} hala_visualization_2d_acceptance_gate_t;

typedef struct {
    char                               template_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               scenario[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                               workflow_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    hala_visualization_2d_commitment_t commitment;
    char                               reference_profile[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    bool                               public_example;
} hala_visualization_2d_template_asset_t;

typedef struct {
    char                               deliverable_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               category[32];
    char                               asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    hala_visualization_2d_stage_t      stage;
    hala_visualization_2d_commitment_t commitment;
    char                               audience[HALA_VISUALIZATION_2D_MAX_DELIVERABLE_AUDIENCES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                           audience_count;
} hala_visualization_2d_stage_deliverable_t;

typedef struct {
    char                               sample_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_stage_t      stage;
    char                               scenario[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                               workflow_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               sample_builder_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                               render_strategy_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    double                             peak_render_time_ms;
    double                             regression_pass_rate;
    char                               expected_diagnostic_tags[HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_TAGS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           expected_diagnostic_tag_count;
    hala_visualization_2d_commitment_t commitment;
    bool                               public_example;
} hala_visualization_2d_acceptance_sample_t;

typedef struct {
    char                               bridge_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               upstream[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                               scope[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    hala_visualization_2d_commitment_t commitment;
    char                               replacement_plan[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    char                               exit_condition[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
} hala_visualization_2d_external_bridge_t;

typedef struct {
    char                               bridge_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                               active_bridge[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                               scope[3][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                           scope_count;
    hala_visualization_2d_stage_t      replacement_stage;
    char                               exit_conditions[3][HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    uint32_t                           exit_condition_count;
    hala_visualization_2d_commitment_t commitment;
} hala_visualization_2d_external_bridge_plan_t;

typedef struct {
    char      profile_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char      sample_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char      scenario[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char      render_strategy_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    double    peak_render_time_ms;
    double    regression_pass_rate;
    char      performance_gate[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char      evidence_assets[HALA_VISUALIZATION_2D_MAX_GATE_EVIDENCE_ASSETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t  evidence_asset_count;
} hala_visualization_2d_performance_baseline_profile_t;

typedef struct {
    char                               lane_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_commitment_t current_commitment;
    hala_visualization_2d_stage_t      promotion_stage;
    char                               benchmark_focus[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    char                               promotion_rule[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
} hala_visualization_2d_hardware_evaluation_lane_t;

typedef struct {
    char                                                object_type[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                                version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_stage_t                       stage;
    hala_visualization_2d_performance_baseline_profile_t baseline_profiles[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
    uint32_t                                            baseline_profile_count;
    hala_visualization_2d_hardware_evaluation_lane_t    hardware_evaluation_lanes[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES];
    uint32_t                                            hardware_evaluation_lane_count;
    char                                                mainline_promotion_policy[HALA_VISUALIZATION_2D_MAX_PROMOTION_POLICIES][HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    uint32_t                                            mainline_promotion_policy_count;
} hala_visualization_2d_performance_baseline_t;

typedef struct {
    double functional_completeness_ratio;
    double finite_value_ratio;
    double peak_render_time_ms;
    double regression_pass_rate;
} hala_visualization_2d_acceptance_metrics_t;

typedef struct {
    hala_visualization_2d_acceptance_gate_t gate;
    double                                  measured_value;
    bool                                    passed;
} hala_visualization_2d_gate_evaluation_t;

typedef struct {
    char                                package_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_gate_evaluation_t evaluations[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES];
    uint32_t                            evaluation_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                            diagnostic_count;
    bool                                passed;
} hala_visualization_2d_acceptance_report_t;

typedef struct {
    char                                      workflow_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                      display_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                      sample_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                      scenario[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                      reference_profile[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_result_object_package_t result_object_package;
    hala_visualization_2d_scene_cache_package_t   scene_cache_package;
    hala_visualization_2d_acceptance_report_t     acceptance_report;
    char                                      integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                  integration_target_count;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                                  diagnostic_count;
    hala_status_t                             status;
    uint32_t                                  schema_version;
    char                                      asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
} hala_visualization_2d_workflow_bundle_t;

typedef struct {
    char                                      pack_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                      sample_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                      scenario[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                      workflow_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                      reference_profile[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    bool                                      public_example;
    hala_visualization_2d_workflow_bundle_t   workflow_bundles[HALA_VISUALIZATION_2D_MAX_WORKFLOWS];
    uint32_t                                  workflow_bundle_count;
    hala_visualization_2d_result_object_package_t result_object_package;
    hala_visualization_2d_scene_cache_package_t   scene_cache_package;
    hala_visualization_2d_acceptance_report_t     acceptance_report;
    hala_visualization_2d_diagnostic_record_t diagnostics[HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS];
    uint32_t                                  diagnostic_count;
    hala_status_t                             status;
    uint32_t                                  schema_version;
    char                                      asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
} hala_visualization_2d_regression_sample_pack_t;

typedef struct {
    char key[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char value[HALA_VISUALIZATION_2D_NAME_CAPACITY];
} hala_visualization_2d_alignment_entry_t;

typedef struct {
    char key[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char value[HALA_VISUALIZATION_2D_PATH_CAPACITY];
} hala_visualization_2d_asset_binding_t;

typedef struct {
    char asset_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char version[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char asset_path[HALA_VISUALIZATION_2D_FILE_PATH_CAPACITY];
    char digest[HALA_VISUALIZATION_2D_DIGEST_CAPACITY];
} hala_visualization_2d_asset_manifest_entry_t;

typedef struct {
    char                               entry_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_commitment_t current_commitment;
    hala_visualization_2d_stage_t      delivery_stage;
    char                               integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                           integration_target_count;
    char                               evidence_assets[HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                           evidence_asset_count;
    uint32_t                           schema_version;
} hala_visualization_2d_whole_machine_commitment_t;

typedef struct {
    char      surface_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char      asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char      bridge_exit_conditions[HALA_VISUALIZATION_2D_MAX_PREVIEW_EXIT_CONDITIONS][HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    uint32_t  bridge_exit_condition_count;
    char      required_contract_assets[HALA_VISUALIZATION_2D_MAX_ROUTE_REQUIRED_CONTRACT_ASSETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t  required_contract_asset_count;
    uint32_t  schema_version;
} hala_visualization_2d_preview_surface_contract_t;

typedef struct {
    char      entry_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char      accepted_record_kinds[HALA_VISUALIZATION_2D_MAX_ROUTE_RECORD_KINDS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t  accepted_record_kind_count;
    char      required_assets[HALA_VISUALIZATION_2D_MAX_ROUTE_REQUIRED_ASSETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t  required_asset_count;
    char      required_contract_assets[HALA_VISUALIZATION_2D_MAX_ROUTE_REQUIRED_CONTRACT_ASSETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t  required_contract_asset_count;
    char      default_preview_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char      required_diagnostic_tags[HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_TAGS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t  required_diagnostic_tag_count;
    uint32_t  schema_version;
} hala_visualization_2d_whole_machine_route_t;

typedef struct {
    char                                         entry_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                         version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_commitment_t           current_commitment;
    hala_visualization_2d_stage_t                delivery_stage;
    char                                         integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                     integration_target_count;
    char                                         workflow_bundle_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                                     workflow_bundle_asset_count;
    char                                         sample_pack_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                                     sample_pack_asset_count;
    char                                         public_sample_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                     public_sample_id_count;
    hala_visualization_2d_asset_binding_t        governance_assets[HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS];
    uint32_t                                     governance_asset_count;
    char                                         asset_manifest_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                                         workspace_record_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                                         foundation_packet_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                                         foundation_manifest_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char                                         workspace_template_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    hala_visualization_2d_preview_surface_contract_t preview_surface;
    hala_visualization_2d_whole_machine_commitment_t whole_machine_commitment;
    hala_visualization_2d_whole_machine_route_t  whole_machine_routes[HALA_VISUALIZATION_2D_MAX_WHOLE_MACHINE_ROUTES];
    uint32_t                                     whole_machine_route_count;
    hala_status_t                                status;
    uint32_t                                     schema_version;
} hala_visualization_2d_workspace_entry_t;

typedef struct {
    char record_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char kind[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char sample_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char surface_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
} hala_visualization_2d_workspace_surface_record_t;

typedef struct {
    char                                  object_type[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                  packet[32];
    hala_visualization_2d_stage_t         stage;
    char                                  version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                  asset_files[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                              asset_file_count;
    hala_visualization_2d_asset_binding_t formal_governance_assets[HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS];
    uint32_t                              formal_governance_asset_count;
    char                                  public_capabilities[HALA_VISUALIZATION_2D_MAX_PUBLIC_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                              public_capability_count;
    char                                  internal_validation_only_capabilities[HALA_VISUALIZATION_2D_MAX_INTERNAL_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                              internal_validation_only_capability_count;
    hala_visualization_2d_formal_object_t formal_objects[HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS];
    uint32_t                              formal_object_count;
    hala_visualization_2d_formal_asset_pack_t formal_asset_packs[HALA_VISUALIZATION_2D_MAX_FORMAL_ASSET_PACKS];
    uint32_t                              formal_asset_pack_count;
    hala_visualization_2d_workflow_contract_t workflows_served[HALA_VISUALIZATION_2D_MAX_WORKFLOWS];
    uint32_t                              workflow_served_count;
    hala_visualization_2d_template_asset_t template_assets[HALA_VISUALIZATION_2D_MAX_TEMPLATE_ASSETS];
    uint32_t                              template_asset_count;
    hala_visualization_2d_stage_deliverable_t stage_deliverables[HALA_VISUALIZATION_2D_MAX_STAGE_DELIVERABLES];
    uint32_t                              stage_deliverable_count;
    hala_visualization_2d_external_bridge_t external_bridges[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES];
    uint32_t                              external_bridge_count;
    char                                  asset_paths[HALA_VISUALIZATION_2D_MAX_ASSET_PATHS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                              asset_path_count;
    char                                  integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                              integration_target_count;
    hala_visualization_2d_alignment_entry_t shared_foundation_alignment[HALA_VISUALIZATION_2D_MAX_SHARED_FOUNDATION_ALIGNMENT];
    uint32_t                              shared_foundation_alignment_count;
    char                                  reference_profiles[HALA_VISUALIZATION_2D_MAX_REFERENCE_PROFILES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                              reference_profile_count;
    char                                  workspace_entry_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                  backflow_contract_asset[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                  foundation_backflow_targets[HALA_VISUALIZATION_2D_MAX_BACKFLOW_TARGETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                              foundation_backflow_target_count;
    char                                  public_sample_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                              public_sample_id_count;
    char                                  stage_exit_criteria[HALA_VISUALIZATION_2D_MAX_READINESS_GATES][HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    uint32_t                              stage_exit_criteria_count;
    char                                  hardware_evaluation_lanes[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                              hardware_evaluation_lane_count;
} hala_visualization_2d_foundation_freeze_manifest_t;

typedef struct {
    char     template_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char     object_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char     asset_kind[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t schema_version;
    char     required_fields[HALA_VISUALIZATION_2D_MAX_TEMPLATE_REQUIRED_FIELDS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t required_field_count;
    char     diagnostic_tags[HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_TAGS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t diagnostic_tag_count;
    char     integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t integration_target_count;
    char     runtime_alignment[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t runtime_alignment_count;
    char     entry_fields[HALA_VISUALIZATION_2D_MAX_TEMPLATE_ENTRY_FIELDS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t entry_field_count;
    char     explanation_reference_profiles[HALA_VISUALIZATION_2D_MAX_TEMPLATE_EXPLANATION_REFERENCE_PROFILES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t explanation_reference_profile_count;
} hala_visualization_2d_workspace_formal_object_template_t;

typedef struct {
    char     template_id[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char     asset_kind[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char     required_objects[HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t required_object_count;
    char     required_fields[HALA_VISUALIZATION_2D_MAX_TEMPLATE_REQUIRED_FIELDS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t required_field_count;
    char     workspace_record_kind[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char     runtime_alignment[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t runtime_alignment_count;
} hala_visualization_2d_workspace_package_template_t;

typedef struct {
    char                                       object_type[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                       version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                       workspace_entry_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    hala_visualization_2d_asset_binding_t      foundation_assets[HALA_VISUALIZATION_2D_MAX_WORKSPACE_FOUNDATION_ASSETS];
    uint32_t                                   foundation_asset_count;
    hala_visualization_2d_workspace_formal_object_template_t formal_object_templates[HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS];
    uint32_t                                   formal_object_template_count;
    hala_visualization_2d_workspace_package_template_t package_templates[HALA_VISUALIZATION_2D_MAX_WORKSPACE_PACKAGE_TEMPLATES];
    uint32_t                                   package_template_count;
    hala_visualization_2d_whole_machine_route_t whole_machine_entries[HALA_VISUALIZATION_2D_MAX_WHOLE_MACHINE_ROUTES];
    uint32_t                                   whole_machine_entry_count;
    hala_visualization_2d_preview_surface_contract_t preview_surface;
} hala_visualization_2d_workspace_templates_t;

typedef struct {
    char                                  object_type[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                  packet[32];
    hala_visualization_2d_stage_t         stage;
    uint32_t                              schema_version;
    char                                  version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                  archive_manifest_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    bool                                  public_only;
    char                                  workspace_surface_sample_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                  archived_sample_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                              archived_sample_id_count;
    hala_visualization_2d_asset_binding_t workspace_assets[HALA_VISUALIZATION_2D_MAX_WORKSPACE_ARCHIVE_WORKSPACE_ASSETS];
    uint32_t                              workspace_asset_count;
    hala_visualization_2d_asset_binding_t workflow_bundle_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
    uint32_t                              workflow_bundle_asset_count;
    hala_visualization_2d_asset_binding_t sample_pack_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
    uint32_t                              sample_pack_asset_count;
    hala_visualization_2d_asset_binding_t sample_archive_roots[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
    uint32_t                              sample_archive_root_count;
    hala_visualization_2d_asset_binding_t workspace_surface_assets[HALA_VISUALIZATION_2D_MAX_WORKSPACE_ARCHIVE_SURFACE_ASSETS];
    uint32_t                              workspace_surface_asset_count;
    hala_visualization_2d_asset_binding_t metadata_assets[HALA_VISUALIZATION_2D_MAX_WORKSPACE_ARCHIVE_METADATA_ASSETS];
    uint32_t                              metadata_asset_count;
    hala_visualization_2d_asset_binding_t governance_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES];
    uint32_t                              governance_asset_count;
    uint32_t                              archive_entry_count;
} hala_visualization_2d_workspace_archive_manifest_t;

typedef struct {
    bool manifest_assets_registered;
    bool governance_assets_registered;
    bool supporting_assets_registered;
    bool public_capabilities_frozen;
    bool internal_validation_capabilities_frozen;
    bool acceptance_dimensions_frozen;
    bool public_samples_frozen;
    bool deliverable_categories_complete;
    bool bridge_governance_frozen;
    bool formal_objects_frozen;
    bool whole_machine_routes_frozen;
    bool preview_surface_routed;
} hala_visualization_2d_foundation_asset_validation_checks_t;

typedef struct {
    char     manifest_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t manifest_asset_count;
    char     governance_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t governance_asset_count;
    char     supporting_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t supporting_asset_count;
} hala_visualization_2d_foundation_asset_validation_missing_assets_t;

typedef struct {
    char                                               version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_stage_t                      stage;
    uint32_t                                           asset_count;
    uint32_t                                           manifest_asset_count;
    char                                               public_capability_ids[HALA_VISUALIZATION_2D_MAX_PUBLIC_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                           public_capability_count;
    char                                               internal_validation_capability_ids[HALA_VISUALIZATION_2D_MAX_INTERNAL_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                           internal_validation_capability_count;
    char                                               public_sample_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                           public_sample_count;
    char                                               internal_validation_sample_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                           internal_validation_sample_count;
    char                                               formal_object_ids[HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                           formal_object_count;
    char                                               whole_machine_route_ids[HALA_VISUALIZATION_2D_MAX_WHOLE_MACHINE_ROUTES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                                           whole_machine_route_count;
    hala_visualization_2d_gate_dimension_t             acceptance_gate_dimensions[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES];
    uint32_t                                           acceptance_gate_dimension_count;
    char                                               deliverable_categories[HALA_VISUALIZATION_2D_MAX_STAGE_DELIVERABLES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                           deliverable_category_count;
    char                                               preview_surface_id[HALA_VISUALIZATION_2D_ID_CAPACITY];
    char                                               preview_surface_asset[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    hala_visualization_2d_foundation_asset_validation_missing_assets_t missing_assets;
    hala_visualization_2d_foundation_asset_validation_checks_t         checks;
    bool                                               passed;
} hala_visualization_2d_foundation_asset_validation_summary_t;

typedef struct {
    char     asset_name[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char     expected_digest[HALA_VISUALIZATION_2D_DIGEST_CAPACITY];
    char     actual_digest[HALA_VISUALIZATION_2D_DIGEST_CAPACITY];
    char     missing_top_level_fields[HALA_VISUALIZATION_2D_MAX_FROZEN_ASSET_TOP_LEVEL_FIELDS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t missing_top_level_field_count;
    char     unexpected_top_level_fields[HALA_VISUALIZATION_2D_MAX_FROZEN_ASSET_TOP_LEVEL_FIELDS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t unexpected_top_level_field_count;
} hala_visualization_2d_frozen_asset_drift_entry_t;

typedef struct {
    char                                         version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char                                         checked_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                     checked_asset_count;
    char                                         aligned_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                     aligned_asset_count;
    char                                         missing_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                     missing_asset_count;
    char                                         unexpected_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                                     unexpected_asset_count;
    hala_visualization_2d_frozen_asset_drift_entry_t drifted_assets[HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES];
    uint32_t                                     drifted_asset_count;
    bool                                         passed;
} hala_visualization_2d_frozen_asset_alignment_report_t;

typedef struct {
    char                         packet[32];
    hala_visualization_2d_stage_t current_stage;
    hala_visualization_2d_stage_t promotion_target;
    uint32_t                     public_capability_count;
    uint32_t                     internal_validation_capability_count;
    uint32_t                     formal_object_count;
    uint32_t                     workflow_count;
    uint32_t                     stage_deliverable_count;
    uint32_t                     acceptance_sample_count;
    uint32_t                     public_sample_count;
    uint32_t                     whole_machine_route_count;
    uint32_t                     foundation_backflow_target_count;
    uint32_t                     shared_reuse_point_count;
    double                       public_capability_coverage_ratio;
    double                       internal_validation_coverage_ratio;
    double                       formal_object_coverage_ratio;
    double                       workflow_coverage_ratio;
    double                       stage_deliverable_coverage_ratio;
    double                       acceptance_sample_coverage_ratio;
    double                       public_sample_coverage_ratio;
    double                       whole_machine_route_coverage_ratio;
    double                       foundation_backflow_target_coverage_ratio;
    double                       shared_reuse_point_coverage_ratio;
    double                       bridge_exit_coverage_ratio;
    double                       shared_foundation_alignment_ratio;
    double                       reference_profile_coverage_ratio;
    double                       public_acceptance_pass_ratio;
    double                       acceptance_pass_ratio;
    char                         gate_ids[HALA_VISUALIZATION_2D_MAX_READINESS_GATES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    bool                         gate_passed[HALA_VISUALIZATION_2D_MAX_READINESS_GATES];
    uint32_t                     gate_status_count;
    char                         blocking_items[HALA_VISUALIZATION_2D_MAX_READINESS_GATES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                     blocking_item_count;
    bool                         promotion_ready;
    char                         asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                     schema_version;
} hala_visualization_2d_foundation_readiness_t;

typedef struct {
    hala_visualization_2d_stage_t stage;
    char                          focus[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    uint32_t                      schema_version;
} hala_visualization_2d_phase_progression_step_t;

typedef struct {
    char                          packet[32];
    hala_visualization_2d_stage_t current_stage;
    hala_visualization_2d_stage_t target_stage;
    char                          target_stage_focus[HALA_VISUALIZATION_2D_TEXT_CAPACITY];
    char                          status[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    bool                          foundation_ready;
    bool                          acceptance_all_passed;
    uint32_t                      public_capability_count;
    uint32_t                      internal_validation_capability_count;
    uint32_t                      deliverable_count;
    uint32_t                      external_bridge_count;
    uint32_t                      whole_machine_route_count;
    uint32_t                      integration_target_count;
    uint32_t                      reference_profile_count;
    uint32_t                      hardware_evaluation_lane_count;
    char                          pending_promotion_capability_ids[HALA_VISUALIZATION_2D_MAX_INTERNAL_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                      pending_promotion_capability_count;
    char                          blocking_bridge_ids[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                      blocking_bridge_count;
    char                          missing_delivery_categories[HALA_VISUALIZATION_2D_MAX_FIRST_USABLE_ITEMS][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                      missing_delivery_category_count;
    char                          blocking_reasons[HALA_VISUALIZATION_2D_MAX_FIRST_USABLE_ITEMS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                      blocking_reason_count;
    char                          asset_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                      schema_version;
} hala_visualization_2d_first_usable_readiness_t;

typedef struct {
    char                                   packet[32];
    char                                   version_tag[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    hala_visualization_2d_stage_t          stage;
    char                                   public_capabilities[HALA_VISUALIZATION_2D_MAX_PUBLIC_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                               public_capability_count;
    char                                   internal_validation_capabilities[HALA_VISUALIZATION_2D_MAX_INTERNAL_CAPABILITIES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                               internal_validation_capability_count;
    hala_visualization_2d_formal_object_t  formal_objects[HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS];
    uint32_t                               formal_object_count;
    hala_visualization_2d_formal_asset_pack_t formal_asset_packs[HALA_VISUALIZATION_2D_MAX_FORMAL_ASSET_PACKS];
    uint32_t                               formal_asset_pack_count;
    hala_visualization_2d_workflow_contract_t workflows[HALA_VISUALIZATION_2D_MAX_WORKFLOWS];
    uint32_t                               workflow_count;
    hala_visualization_2d_acceptance_gate_t acceptance_gates[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES];
    uint32_t                               acceptance_gate_count;
    hala_visualization_2d_acceptance_sample_t acceptance_samples[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
    uint32_t                               acceptance_sample_count;
    hala_visualization_2d_template_asset_t template_assets[HALA_VISUALIZATION_2D_MAX_TEMPLATE_ASSETS];
    uint32_t                               template_asset_count;
    hala_visualization_2d_stage_deliverable_t stage_deliverables[HALA_VISUALIZATION_2D_MAX_STAGE_DELIVERABLES];
    uint32_t                               stage_deliverable_count;
    hala_visualization_2d_external_bridge_t external_bridges[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES];
    uint32_t                               external_bridge_count;
    hala_visualization_2d_external_bridge_plan_t bridge_plan;
    char                                   asset_paths[HALA_VISUALIZATION_2D_MAX_ASSET_PATHS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                               asset_path_count;
    char                                   runtime_alignment[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                               runtime_alignment_count;
    hala_visualization_2d_alignment_entry_t shared_foundation_alignment[HALA_VISUALIZATION_2D_MAX_SHARED_FOUNDATION_ALIGNMENT];
    uint32_t                               shared_foundation_alignment_count;
    char                                   integration_targets[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY];
    uint32_t                               integration_target_count;
    char                                   reference_profiles[HALA_VISUALIZATION_2D_MAX_REFERENCE_PROFILES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                               reference_profile_count;
    char                                   hardware_evaluation_lanes[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES][HALA_VISUALIZATION_2D_NAME_CAPACITY];
    uint32_t                               hardware_evaluation_lane_count;
    char                                   foundation_backflow_targets[HALA_VISUALIZATION_2D_MAX_BACKFLOW_TARGETS][HALA_VISUALIZATION_2D_PATH_CAPACITY];
    uint32_t                               foundation_backflow_target_count;
} hala_visualization_2d_foundation_packet_t;

HALA_EXPORT hala_status_t hala_visualization_2d_series_binding_init(
    hala_visualization_2d_series_binding_t* binding,
    const char*                             series_id,
    const char*                             label,
    const hala_dense_desc_t*                x_values,
    const hala_dense_desc_t*                y_values);

HALA_EXPORT hala_status_t hala_visualization_2d_chart_object_init(
    hala_visualization_2d_chart_object_t* chart,
    const char*                           chart_id,
    const char*                           display_name,
    hala_visualization_2d_plot_kind_t     plot_kind,
    const char*                           x_axis_id,
    const char*                           y_axis_id);

HALA_EXPORT hala_status_t hala_visualization_2d_chart_object_add_series(
    hala_visualization_2d_chart_object_t*            chart,
    const hala_visualization_2d_series_binding_t*    binding);

HALA_EXPORT hala_status_t hala_visualization_2d_axis_config_table_init(
    hala_visualization_2d_axis_config_table_t* axis_table,
    const char*                                axis_table_id,
    const char*                                x_label,
    const char*                                y_label,
    hala_visualization_2d_axis_scale_t         x_scale,
    hala_visualization_2d_axis_scale_t         y_scale,
    const double*                              x_limits,
    const double*                              y_limits,
    bool                                       grid_enabled,
    bool                                       legend_enabled,
    uint32_t                                   tick_count,
    const char*                                aspect_mode);

HALA_EXPORT hala_status_t hala_visualization_2d_series_style_archive_init(
    hala_visualization_2d_series_style_archive_t* archive,
    const char*                                   archive_id,
    const char*                                   palette_id);

HALA_EXPORT hala_status_t hala_visualization_2d_series_style_archive_add_entry(
    hala_visualization_2d_series_style_archive_t*    archive,
    const hala_visualization_2d_series_style_entry_t* entry);

HALA_EXPORT hala_status_t hala_visualization_2d_result_description_card_init(
    hala_visualization_2d_result_description_card_t* card,
    const char*                                      result_id,
    const char*                                      title,
    const char*                                      summary,
    const char*                                      interpretation,
    const char*                                      scenario);

HALA_EXPORT hala_status_t hala_visualization_2d_result_description_card_add_evidence(
    hala_visualization_2d_result_description_card_t* card,
    const char*                                      asset_path);

HALA_EXPORT hala_status_t hala_visualization_2d_result_object_package_init(
    hala_visualization_2d_result_object_package_t*         package,
    const char*                                            package_id,
    const hala_visualization_2d_chart_object_t*            chart,
    const hala_visualization_2d_axis_config_table_t*       axis_table,
    const hala_visualization_2d_series_style_archive_t*    style_archive,
    const hala_visualization_2d_result_description_card_t* description_card);

HALA_EXPORT hala_status_t hala_visualization_2d_result_object_package_validate(
    const hala_visualization_2d_result_object_package_t* package);

HALA_EXPORT hala_status_t hala_visualization_2d_scene_cache_package_init(
    hala_visualization_2d_scene_cache_package_t* cache,
    const char*                                  cache_id,
    const hala_visualization_2d_result_object_package_t* package,
    const char*                                  render_strategy_id,
    const char*                                  allocator_group,
    const char*                                  object_pool_name,
    uint64_t                                     workspace_budget_bytes,
    hala_pool_t*                                 shared_pool,
    hala_obj_pool_t*                             shared_object_pool);

HALA_EXPORT hala_status_t hala_visualization_2d_scene_cache_package_init_from_chart_object(
    hala_visualization_2d_scene_cache_package_t* cache,
    const char*                                  cache_id,
    const hala_visualization_2d_chart_object_t*  chart,
    const char*                                  render_strategy_id,
    const char*                                  allocator_group,
    const char*                                  object_pool_name,
    uint64_t                                     workspace_budget_bytes,
    hala_pool_t*                                 shared_pool,
    hala_obj_pool_t*                             shared_object_pool);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_report_build(
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_acceptance_metrics_t*    metrics,
    hala_visualization_2d_acceptance_report_t*           report);

HALA_EXPORT hala_status_t hala_visualization_2d_workflow_bundle_init(
    hala_visualization_2d_workflow_bundle_t*             bundle,
    const hala_visualization_2d_acceptance_sample_t*     sample,
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report);

HALA_EXPORT hala_status_t hala_visualization_2d_regression_sample_pack_init(
    hala_visualization_2d_regression_sample_pack_t*      sample_pack,
    const hala_visualization_2d_acceptance_sample_t*     sample,
    const hala_visualization_2d_workflow_bundle_t*       workflow_bundle,
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report);

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_packet_init(
    hala_visualization_2d_foundation_packet_t* packet);

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_packet_validate(
    const hala_visualization_2d_foundation_packet_t* packet);

HALA_EXPORT hala_status_t hala_visualization_2d_workspace_entry_init(
    hala_visualization_2d_workspace_entry_t* workspace_entry,
    bool                                     public_only);

HALA_EXPORT hala_status_t hala_visualization_2d_workspace_entry_validate(
    const hala_visualization_2d_workspace_entry_t* workspace_entry);

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_readiness_init(
    hala_visualization_2d_foundation_readiness_t* readiness);

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_readiness_validate(
    const hala_visualization_2d_foundation_readiness_t* readiness);

HALA_EXPORT hala_status_t hala_visualization_2d_first_usable_readiness_init(
    hala_visualization_2d_first_usable_readiness_t* readiness);

HALA_EXPORT hala_status_t hala_visualization_2d_first_usable_readiness_validate(
    const hala_visualization_2d_first_usable_readiness_t* readiness);

HALA_EXPORT const hala_visualization_2d_foundation_packet_t* hala_visualization_2d_foundation_packet_view(void);
HALA_EXPORT const hala_visualization_2d_workspace_entry_t* hala_visualization_2d_workspace_entry_view(void);
HALA_EXPORT const hala_visualization_2d_foundation_readiness_t* hala_visualization_2d_foundation_readiness_view(void);
HALA_EXPORT const hala_visualization_2d_first_usable_readiness_t* hala_visualization_2d_first_usable_readiness_view(void);
HALA_EXPORT const hala_visualization_2d_preview_surface_contract_t* hala_visualization_2d_preview_surface_contract_get(void);
HALA_EXPORT const hala_visualization_2d_whole_machine_commitment_t* hala_visualization_2d_whole_machine_commitment_get(void);
HALA_EXPORT uint32_t hala_visualization_2d_workspace_surface_record_count(bool public_only);
HALA_EXPORT const hala_visualization_2d_workspace_surface_record_t* hala_visualization_2d_workspace_surface_record_get(
    uint32_t index,
    bool     public_only);
HALA_EXPORT const hala_visualization_2d_workspace_surface_record_t* hala_visualization_2d_workspace_surface_record_find(
    const char* record_id,
    bool        public_only);
HALA_EXPORT const hala_visualization_2d_workspace_archive_manifest_t* hala_visualization_2d_workspace_archive_manifest_view(
    bool public_only);
HALA_EXPORT uint32_t hala_visualization_2d_workspace_archive_asset_count(
    const char* asset_group,
    bool        public_only);
HALA_EXPORT const hala_visualization_2d_asset_binding_t* hala_visualization_2d_workspace_archive_asset_get(
    const char* asset_group,
    uint32_t    index,
    bool        public_only);
HALA_EXPORT const char* hala_visualization_2d_workspace_archive_asset_find(
    const char* asset_group,
    const char* asset_id,
    bool        public_only);
HALA_EXPORT hala_status_t hala_visualization_2d_foundation_freeze_manifest_init(
    hala_visualization_2d_foundation_freeze_manifest_t* manifest);
HALA_EXPORT const hala_visualization_2d_foundation_freeze_manifest_t* hala_visualization_2d_foundation_freeze_manifest_get(void);
HALA_EXPORT hala_status_t hala_visualization_2d_foundation_freeze_manifest_validate(
    const hala_visualization_2d_foundation_freeze_manifest_t* manifest);
HALA_EXPORT hala_status_t hala_visualization_2d_workspace_templates_init(
    hala_visualization_2d_workspace_templates_t* workspace_templates);
HALA_EXPORT const hala_visualization_2d_workspace_templates_t* hala_visualization_2d_workspace_templates_get(void);
HALA_EXPORT hala_status_t hala_visualization_2d_workspace_templates_validate(
    const hala_visualization_2d_workspace_templates_t* workspace_templates);
HALA_EXPORT const hala_visualization_2d_workspace_formal_object_template_t*
    hala_visualization_2d_workspace_formal_object_template_find(const char* object_id);
HALA_EXPORT const hala_visualization_2d_workspace_package_template_t*
    hala_visualization_2d_workspace_package_template_find(const char* template_id);
HALA_EXPORT const hala_visualization_2d_workspace_package_template_t*
    hala_visualization_2d_workspace_package_template_find_by_record_kind(
        const char* workspace_record_kind);
HALA_EXPORT uint32_t hala_visualization_2d_phase_progression_count(void);
HALA_EXPORT const hala_visualization_2d_phase_progression_step_t* hala_visualization_2d_phase_progression_get(uint32_t index);
HALA_EXPORT uint32_t hala_visualization_2d_whole_machine_route_count(void);
HALA_EXPORT const hala_visualization_2d_whole_machine_route_t* hala_visualization_2d_whole_machine_route_get(uint32_t index);
HALA_EXPORT uint32_t hala_visualization_2d_asset_count(void);
HALA_EXPORT const char* hala_visualization_2d_asset_name_get(uint32_t index);
HALA_EXPORT const char* hala_visualization_2d_asset_path(const char* asset_name);
HALA_EXPORT const char* hala_visualization_2d_asset_version(const char* asset_name);
HALA_EXPORT const char* hala_visualization_2d_asset_digest(const char* asset_name);
HALA_EXPORT const hala_visualization_2d_asset_manifest_entry_t* hala_visualization_2d_asset_manifest_entry_get(uint32_t index);
HALA_EXPORT const hala_visualization_2d_asset_manifest_entry_t* hala_visualization_2d_asset_manifest_entry_find(const char* asset_name);
HALA_EXPORT hala_status_t hala_visualization_2d_foundation_asset_validation_summary_init(
    hala_visualization_2d_foundation_asset_validation_summary_t* summary);
HALA_EXPORT const hala_visualization_2d_foundation_asset_validation_summary_t* hala_visualization_2d_foundation_asset_validation_summary_view(void);
HALA_EXPORT hala_status_t hala_visualization_2d_foundation_asset_validation_summary_validate(
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary);
HALA_EXPORT hala_status_t hala_visualization_2d_frozen_asset_alignment_report_init(
    hala_visualization_2d_frozen_asset_alignment_report_t* report);
HALA_EXPORT const hala_visualization_2d_frozen_asset_alignment_report_t* hala_visualization_2d_frozen_asset_alignment_report_view(void);
HALA_EXPORT hala_status_t hala_visualization_2d_frozen_asset_alignment_report_validate(
    const hala_visualization_2d_frozen_asset_alignment_report_t* report);

HALA_EXPORT uint32_t hala_visualization_2d_public_capability_count(void);
HALA_EXPORT const char* hala_visualization_2d_public_capability_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_visualization_2d_internal_validation_capability_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_runtime_alignment_count(void);
HALA_EXPORT const char* hala_visualization_2d_runtime_alignment_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_reference_profile_count(void);
HALA_EXPORT const char* hala_visualization_2d_reference_profile_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_integration_target_count(void);
HALA_EXPORT const char* hala_visualization_2d_integration_target_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_hardware_evaluation_lane_count(void);
HALA_EXPORT const char* hala_visualization_2d_hardware_evaluation_lane_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_foundation_backflow_target_count(void);
HALA_EXPORT const char* hala_visualization_2d_foundation_backflow_target_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_shared_foundation_alignment_count(void);
HALA_EXPORT const hala_visualization_2d_alignment_entry_t* hala_visualization_2d_shared_foundation_alignment_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_formal_object_count(void);
HALA_EXPORT const hala_visualization_2d_formal_object_t* hala_visualization_2d_formal_object_get(uint32_t index);
HALA_EXPORT const hala_visualization_2d_formal_object_t* hala_visualization_2d_formal_object_find(const char* object_id);

HALA_EXPORT uint32_t hala_visualization_2d_formal_asset_pack_count(void);
HALA_EXPORT const hala_visualization_2d_formal_asset_pack_t* hala_visualization_2d_formal_asset_pack_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_workflow_contract_count(void);
HALA_EXPORT const hala_visualization_2d_workflow_contract_t* hala_visualization_2d_workflow_contract_get(uint32_t index);
HALA_EXPORT const hala_visualization_2d_workflow_contract_t* hala_visualization_2d_workflow_contract_find(const char* workflow_id);

HALA_EXPORT uint32_t hala_visualization_2d_acceptance_gate_count(void);
HALA_EXPORT const hala_visualization_2d_acceptance_gate_t* hala_visualization_2d_acceptance_gate_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_acceptance_sample_count(void);
HALA_EXPORT const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d_acceptance_sample_get(uint32_t index);
HALA_EXPORT const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d_acceptance_sample_find(const char* sample_id);
HALA_EXPORT uint32_t hala_visualization_2d_public_sample_id_count(void);
HALA_EXPORT const char* hala_visualization_2d_public_sample_id_get(uint32_t index);
HALA_EXPORT uint32_t hala_visualization_2d_workflow_bundle_count(bool public_only);
HALA_EXPORT const hala_visualization_2d_workflow_bundle_t* hala_visualization_2d_workflow_bundle_get(
    uint32_t index,
    bool     public_only);
HALA_EXPORT uint32_t hala_visualization_2d_regression_sample_pack_count(bool public_only);
HALA_EXPORT const hala_visualization_2d_regression_sample_pack_t* hala_visualization_2d_regression_sample_pack_get(
    uint32_t index,
    bool     public_only);

HALA_EXPORT uint32_t hala_visualization_2d_template_asset_count(void);
HALA_EXPORT const hala_visualization_2d_template_asset_t* hala_visualization_2d_template_asset_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_stage_deliverable_count(void);
HALA_EXPORT const hala_visualization_2d_stage_deliverable_t* hala_visualization_2d_stage_deliverable_get(uint32_t index);

HALA_EXPORT uint32_t hala_visualization_2d_external_bridge_count(void);
HALA_EXPORT const hala_visualization_2d_external_bridge_t* hala_visualization_2d_external_bridge_get(uint32_t index);

HALA_EXPORT const hala_visualization_2d_external_bridge_plan_t* hala_visualization_2d_external_bridge_plan_get(void);
HALA_EXPORT const hala_visualization_2d_performance_baseline_t* hala_visualization_2d_performance_baseline_get(void);
HALA_EXPORT const char* hala_visualization_2d_workspace_entry_id(void);
HALA_EXPORT uint32_t hala_visualization_2d_stage_exit_criteria_count(void);
HALA_EXPORT const char* hala_visualization_2d_stage_exit_criteria_get(uint32_t index);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_package_init(
    const char*                                  sample_id,
    hala_visualization_2d_result_object_package_t* package);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_scene_cache_package_init(
    const char*                                 sample_id,
    uint64_t                                    workspace_budget_bytes,
    hala_pool_t*                                shared_pool,
    hala_obj_pool_t*                            shared_object_pool,
    hala_visualization_2d_scene_cache_package_t* cache);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_report_init(
    const char*                                sample_id,
    hala_visualization_2d_acceptance_report_t* report);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_workflow_bundle_init(
    const char*                              sample_id,
    uint64_t                                 workspace_budget_bytes,
    hala_pool_t*                             shared_pool,
    hala_obj_pool_t*                         shared_object_pool,
    hala_visualization_2d_workflow_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_regression_sample_pack_init(
    const char*                                      sample_id,
    uint64_t                                         workspace_budget_bytes,
    hala_pool_t*                                     shared_pool,
    hala_obj_pool_t*                                 shared_object_pool,
    hala_visualization_2d_regression_sample_pack_t*  sample_pack);

HALA_EXPORT hala_status_t hala_visualization_2d_archive_result_object_package(
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report,
    const char*                                          root_path);

HALA_EXPORT hala_status_t hala_visualization_2d_preview_svg_write(
    const hala_visualization_2d_result_object_package_t* package,
    const char*                                          output_path,
    uint32_t                                             width,
    uint32_t                                             height);

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_preview_svg_write(
    const char* sample_id,
    const char* output_path,
    uint32_t    width,
    uint32_t    height);

HALA_EXPORT hala_status_t hala_visualization_2d_archive_acceptance_sample(
    const char* sample_id,
    const char* root_path);

HALA_EXPORT hala_status_t hala_visualization_2d_archive_acceptance_samples(
    const char* root_path,
    bool        public_only);

HALA_EXPORT hala_status_t hala_visualization_2d_archive_foundation(
    const char* root_path);

HALA_EXPORT hala_status_t hala_visualization_2d_archive_workspace(
    const char* root_path,
    bool        public_only);

#ifdef __cplusplus
}
#endif
