#pragma once

#include <stddef.h>
#include <stdint.h>

#include "hala_array.h"
#include "hala_numcore.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_CONTROL_CLASSIC_TEXT_MAX 128
#define HALA_CONTROL_CLASSIC_NOTE_MAX 256
#define HALA_CONTROL_CLASSIC_TAG_MAX  16
#define HALA_CONTROL_CLASSIC_ENTRY_MAX 8
#define HALA_CONTROL_CLASSIC_ROUTE_MAX 3
#define HALA_CONTROL_CLASSIC_REFERENCE_MAX 8
#define HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_CASE_MAX 4
#define HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_GATE_MAX 4
#define HALA_CONTROL_CLASSIC_FOUNDATION_FORMAL_OBJECT_MAX 4
#define HALA_CONTROL_CLASSIC_FOUNDATION_FORMAL_ASSET_PACK_MAX 3
#define HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX 16
#define HALA_CONTROL_CLASSIC_FOUNDATION_PUBLIC_CAPABILITY_MAX 24
#define HALA_CONTROL_CLASSIC_FOUNDATION_INTERNAL_CAPABILITY_MAX 8
#define HALA_CONTROL_CLASSIC_FOUNDATION_REFERENCE_PROFILE_MAX 8
#define HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGET_MAX 8
#define HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID \
    "P15-CLASSIC-CONTROL-FOUNDATION-001"
#define HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS \
    "classic_control.foundation.v1"
#define HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID "workspace_entry.classic_control_foundation"
#define HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH \
    "rsrc/hala-control/workspace-entry/classic_control_workspace_entry.json"

typedef enum {
    HALA_CONTROL_CLASSIC_REPR_TRANSFER_FUNCTION = 0,
    HALA_CONTROL_CLASSIC_REPR_STATE_SPACE = 1,
} hala_control_classic_repr_t;

typedef enum {
    HALA_CONTROL_CLASSIC_WORKFLOW_MODEL_BOUNDARY = 0,
    HALA_CONTROL_CLASSIC_WORKFLOW_IDENTIFICATION_PREP = 1,
    HALA_CONTROL_CLASSIC_WORKFLOW_TUNING_CONFIG = 2,
} hala_control_classic_workflow_t;

typedef enum {
    HALA_CONTROL_CLASSIC_PACKAGE_RESULT_OBJECT = 0,
    HALA_CONTROL_CLASSIC_PACKAGE_TUNING_CACHE = 1,
    HALA_CONTROL_CLASSIC_PACKAGE_REGRESSION_SAMPLE = 2,
} hala_control_classic_package_kind_t;

typedef enum {
    HALA_CONTROL_CLASSIC_ENTRY_TARGET_DESKTOP_WORKSPACE = 0,
    HALA_CONTROL_CLASSIC_ENTRY_TARGET_TASK_SCHEDULER = 1,
    HALA_CONTROL_CLASSIC_ENTRY_TARGET_PROJECT_SPACE = 2,
} hala_control_classic_entry_target_t;

typedef struct {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
} hala_control_classic_version_t;

typedef struct {
    char schema[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char kind[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char object_name[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char object_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char producer[HALA_CONTROL_CLASSIC_TEXT_MAX];
    int64_t created_at_us;
    hala_control_classic_version_t version;
    hala_control_classic_workflow_t workflow;
} hala_control_classic_identity_t;

typedef struct {
    hala_control_classic_identity_t identity;
    hala_control_classic_repr_t representation;
    int32_t state_count;
    int32_t input_count;
    int32_t output_count;
    int32_t sample_time_known;
    double sample_time_s;
    double dc_gain;
    int32_t open_loop_stable;
    char boundary_note[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char workflow_services[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t workflow_service_count;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
    hala_array_t* numerator;
    hala_array_t* denominator;
    hala_array_t* a;
    hala_array_t* b;
    hala_array_t* c;
    hala_array_t* d;
    hala_warning_set_t* warnings;
    hala_diagnostic_snapshot_t diagnostic_snapshot;
} hala_control_classic_object_t;

typedef struct {
    hala_control_classic_identity_t identity;
    char control_object_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t point_count;
    double evaluation_time_ms;
    double peak_gain_db;
    double peak_gain_rad_s;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
    hala_array_t* omega_rad_s;
    hala_array_t* magnitude_db;
    hala_array_t* phase_deg;
    hala_array_t* magnitude_abs;
} hala_control_classic_frequency_record_t;

typedef struct {
    hala_control_classic_identity_t identity;
    char control_object_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    double gain_margin_linear;
    double gain_margin_db;
    double phase_margin_deg;
    double gain_crossover_rad_s;
    double phase_crossover_rad_s;
    int32_t gain_crossings;
    int32_t phase_crossings;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
} hala_control_classic_margin_archive_t;

typedef struct {
    hala_control_classic_identity_t identity;
    char control_object_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char technical_summary[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char operator_summary[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char workflow_summary[3][HALA_CONTROL_CLASSIC_NOTE_MAX];
    char interpretation_notes[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t interpretation_note_count;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
} hala_control_classic_report_t;

typedef struct {
    char profile_name[HALA_CONTROL_CLASSIC_TEXT_MAX];
    double functional_completeness;
    double numeric_stability;
    double build_time_ms;
    double performance_budget_ms;
    int32_t functionality_passed;
    int32_t numeric_passed;
    int32_t performance_passed;
    int32_t overall_passed;
    char notes[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t note_count;
} hala_control_classic_acceptance_gate_t;

typedef struct {
    hala_control_classic_identity_t identity;
    hala_control_classic_package_kind_t kind;
    const hala_control_classic_object_t* control_object;
    const hala_control_classic_frequency_record_t* frequency_record;
    const hala_control_classic_margin_archive_t* margin_archive;
    const hala_control_classic_report_t* report;
    hala_control_classic_acceptance_gate_t acceptance_gate;
    char entry_targets[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t entry_target_count;
    char reference_alignment[HALA_CONTROL_CLASSIC_REFERENCE_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t reference_alignment_count;
    char external_bridge_scope[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char replacement_plan[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char exit_condition[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char controller_kind[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char controller_configuration_state[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char controller_profile[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char closed_loop_snapshot_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_role[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_state[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_scope[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_focus[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t package_focus_count;
} hala_control_classic_package_t;

typedef struct {
    hala_control_classic_entry_target_t target;
    char route_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char entry_target[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_kind[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char project_family[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char scheduler_lane[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char required_objects[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_object_count;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
} hala_control_classic_entry_route_t;

typedef struct {
    char asset_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char file_asset[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_frozen_asset_descriptor_t;

typedef struct {
    char asset_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char resolved_path[HALA_CONTROL_CLASSIC_NOTE_MAX * 2];
    int32_t exists;
    int32_t in_sync;
    char drift_fields[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t drift_field_count;
} hala_control_classic_asset_status_t;

typedef struct {
    char code[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char severity[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char message[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_asset_sync_diagnostic_t;

typedef struct {
    char root_path[HALA_CONTROL_CLASSIC_NOTE_MAX * 2];
    int32_t checked_asset_count;
    int32_t in_sync;
    char missing_assets[HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX]
                       [HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t missing_asset_count;
    char drifted_assets[HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX]
                       [HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t drifted_asset_count;
    hala_control_classic_asset_status_t
        asset_statuses[HALA_CONTROL_CLASSIC_FOUNDATION_ASSET_MAX];
    int32_t asset_status_count;
    hala_control_classic_asset_sync_diagnostic_t
        diagnostics[HALA_CONTROL_CLASSIC_REFERENCE_MAX];
    int32_t diagnostic_count;
} hala_control_classic_asset_sync_report_t;

typedef struct {
    char route_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char display_name[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char target[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_kinds[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t package_kind_count;
    char required_objects[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_object_count;
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char project_family[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char scheduler_lane[HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t public_route;
} hala_control_classic_workspace_route_contract_t;

typedef struct {
    hala_control_classic_identity_t identity;
    const hala_control_classic_package_t* package;
    char workspace_entry_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char project_family[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char scheduler_lane[HALA_CONTROL_CLASSIC_TEXT_MAX];
    hala_control_classic_entry_route_t routes[HALA_CONTROL_CLASSIC_ROUTE_MAX];
    int32_t route_count;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
} hala_control_classic_workspace_entry_t;

typedef struct {
    char route_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target[HALA_CONTROL_CLASSIC_TEXT_MAX];
} hala_control_classic_diagnostic_route_t;

typedef struct {
    char reuse_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char foundation_owner[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char foundation_asset[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char reuse_kind[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char purpose[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char required_objects[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_object_count;
    char workflow_lanes[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t workflow_lane_count;
    char diagnostic_tags[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t diagnostic_tag_count;
    char writeback_target[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
} hala_control_classic_shared_foundation_reuse_point_t;

typedef struct {
    char template_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char scenario[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char workflow_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char reference_profile[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char builder[HALA_CONTROL_CLASSIC_TEXT_MAX];
} hala_control_classic_template_asset_t;

typedef struct {
    char sample_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char title[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char description[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char workflow_role[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_kind[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char template_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char scenario[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char required_objects[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_object_count;
    char integration_targets[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t integration_target_count;
} hala_control_classic_public_sample_package_t;

typedef struct {
    char case_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    double build_time_ms;
    double functional_completeness;
    double numeric_stability;
    int32_t frequency_points;
} hala_control_classic_performance_baseline_case_t;

typedef struct {
    char workflow_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char display_name[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char required_objects[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_object_count;
    char outputs[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t output_count;
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
} hala_control_classic_workflow_contract_t;

typedef struct {
    char gate_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char dimension[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char metric_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char comparator[8];
    double threshold;
    char unit[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char evidence_assets[HALA_CONTROL_CLASSIC_REFERENCE_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t evidence_asset_count;
    int32_t public_gate;
} hala_control_classic_acceptance_gate_spec_t;

typedef struct {
    char case_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char package_kind[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char scenario[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char title[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char description[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char workflow_role[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char template_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char builder[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char workflow_lanes[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t workflow_lane_count;
    char gate_ids[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t gate_id_count;
    int32_t public_case;
} hala_control_classic_acceptance_case_t;

typedef struct {
    hala_control_classic_acceptance_case_t case_record;
    hala_control_classic_performance_baseline_case_t baseline_case;
    int32_t template_asset_ready;
    int32_t frozen_asset_ready;
    int32_t public_sample_alignment;
    double workflow_coverage_ratio;
    double package_kind_match_ratio;
    char failing_gate_ids
        [HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_GATE_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t failing_gate_count;
    int32_t passed;
} hala_control_classic_acceptance_case_report_t;

typedef struct {
    int32_t public_only;
    hala_control_classic_acceptance_case_report_t
        case_reports[HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_CASE_MAX];
    int32_t case_report_count;
    double minimum_functional_completeness;
    double minimum_numeric_stability;
    double maximum_build_time_ms;
    double workflow_coverage_ratio;
    double package_kind_coverage_ratio;
    double frozen_asset_ready_ratio;
    double public_case_pass_ratio;
    char failing_gate_ids
        [HALA_CONTROL_CLASSIC_FOUNDATION_ACCEPTANCE_GATE_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t failing_gate_count;
    int32_t passed;
} hala_control_classic_acceptance_evaluation_t;

typedef struct {
    char deliverable_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char category[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char audience[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t audience_count;
} hala_control_classic_stage_deliverable_t;

typedef struct {
    char capability_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char display_name[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char covered_capabilities[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t covered_capability_count;
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char current_stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char mainline_decision_stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char disposition[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char served_workflows[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t served_workflow_count;
    char evidence_assets[HALA_CONTROL_CLASSIC_REFERENCE_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t evidence_asset_count;
    char integration_targets[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t integration_target_count;
    char summary[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_capability_commitment_t;

typedef struct {
    char relationship_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char counterpart_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char relationship_type[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char summary[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char evidence_assets[HALA_CONTROL_CLASSIC_REFERENCE_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t evidence_asset_count;
} hala_control_classic_relationship_contract_t;

typedef struct {
    char delivery_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char category[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char asset_paths[HALA_CONTROL_CLASSIC_REFERENCE_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t asset_path_count;
    char acceptance_gates[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t acceptance_gate_count;
    int32_t ready;
    char summary[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_delivery_checklist_item_t;

typedef struct {
    char role_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char display_name[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char working_mode[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char served_workflows[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t served_workflow_count;
    char required_capabilities[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_capability_count;
    char evidence_assets[HALA_CONTROL_CLASSIC_REFERENCE_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t evidence_asset_count;
    char summary[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_user_role_profile_t;

typedef struct {
    char temporary_bridge_scope[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char replacement_plan[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char exit_condition[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_external_bridge_policy_t;

typedef struct {
    char bridge_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char upstream[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char scope[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char replacement_plan[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char exit_condition[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_external_bridge_t;

typedef struct {
    char capability_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char current_commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target_commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target_stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char condition[HALA_CONTROL_CLASSIC_NOTE_MAX];
} hala_control_classic_promotion_rule_t;

typedef struct {
    char capability_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char current_commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target_commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target_stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char condition[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char status[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char blocking_reasons[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t blocking_reason_count;
    char blocking_bridge_ids
        [HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t blocking_bridge_count;
} hala_control_classic_capability_promotion_status_t;

typedef struct {
    char object_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char display_name[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char required_by_workflows[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_workflow_count;
    char integration_targets[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t integration_target_count;
} hala_control_classic_formal_object_t;

typedef struct {
    char pack_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char display_name[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char asset_path[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char commitment[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char required_by_workflows[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t required_workflow_count;
    char integration_targets[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t integration_target_count;
} hala_control_classic_formal_asset_pack_t;

typedef struct {
    char packet_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char stage_name[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char version_semantics[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char workspace_entry_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char workspace_entry_asset[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char frozen_objects[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t frozen_object_count;
    char public_capabilities
        [HALA_CONTROL_CLASSIC_FOUNDATION_PUBLIC_CAPABILITY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t public_capability_count;
    char internal_validation_capabilities
        [HALA_CONTROL_CLASSIC_FOUNDATION_INTERNAL_CAPABILITY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t internal_validation_capability_count;
    hala_control_classic_formal_object_t
        formal_objects[HALA_CONTROL_CLASSIC_FOUNDATION_FORMAL_OBJECT_MAX];
    int32_t formal_object_count;
    hala_control_classic_formal_asset_pack_t
        formal_asset_packs[HALA_CONTROL_CLASSIC_FOUNDATION_FORMAL_ASSET_PACK_MAX];
    int32_t formal_asset_pack_count;
    hala_control_classic_workspace_route_contract_t routes[HALA_CONTROL_CLASSIC_ROUTE_MAX];
    int32_t route_count;
    char reference_profiles
        [HALA_CONTROL_CLASSIC_FOUNDATION_REFERENCE_PROFILE_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t reference_profile_count;
    char foundation_backflow_targets
        [HALA_CONTROL_CLASSIC_FOUNDATION_BACKFLOW_TARGET_MAX][HALA_CONTROL_CLASSIC_NOTE_MAX];
    int32_t foundation_backflow_target_count;
    int32_t workflow_contract_count;
    int32_t acceptance_gate_count;
    int32_t public_acceptance_gate_count;
    int32_t acceptance_case_count;
    int32_t public_acceptance_case_count;
    int32_t shared_foundation_reuse_point_count;
    int32_t template_asset_count;
    int32_t public_sample_package_count;
    int32_t performance_baseline_case_count;
    int32_t stage_deliverable_count;
    int32_t capability_commitment_count;
    int32_t relationship_contract_count;
    int32_t delivery_checklist_item_count;
    int32_t user_role_profile_count;
    int32_t frozen_asset_count;
    int32_t foundation_ready;
} hala_control_classic_foundation_manifest_t;

typedef struct {
    char packet_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char current_stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target_stage[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char target_stage_focus[HALA_CONTROL_CLASSIC_NOTE_MAX];
    char status[HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t foundation_ready;
    int32_t acceptance_all_passed;
    double workflow_coverage_ratio;
    double package_kind_coverage_ratio;
    double frozen_asset_ready_ratio;
    double public_case_pass_ratio;
    int32_t public_capability_count;
    int32_t internal_validation_capability_count;
    int32_t deliverable_count;
    int32_t external_bridge_count;
    int32_t integration_target_count;
    int32_t reference_profile_count;
    char pending_promotion_capability_ids
        [HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t pending_promotion_capability_count;
    char blocking_bridge_ids
        [HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t blocking_bridge_count;
    char missing_delivery_categories
        [HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t missing_delivery_category_count;
    char blocking_reasons[HALA_CONTROL_CLASSIC_TAG_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t blocking_reason_count;
} hala_control_classic_first_usable_readiness_report_t;

typedef struct {
    char check_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t passed;
} hala_control_classic_foundation_freeze_gate_check_t;

typedef struct {
    char packet_id[HALA_CONTROL_CLASSIC_TEXT_MAX];
    char stage_name[HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t ready;
    char status[HALA_CONTROL_CLASSIC_TEXT_MAX];
    hala_control_classic_foundation_freeze_gate_check_t
        checks[HALA_CONTROL_CLASSIC_ENTRY_MAX];
    int32_t check_count;
    char failed_check_ids[HALA_CONTROL_CLASSIC_ENTRY_MAX][HALA_CONTROL_CLASSIC_TEXT_MAX];
    int32_t failed_check_count;
    double workflow_coverage_ratio;
    double package_kind_coverage_ratio;
    double frozen_asset_ready_ratio;
    double diagnostic_contract_ratio;
    double public_case_pass_ratio;
    double route_contract_ready_ratio;
    int32_t checked_asset_count;
    int32_t route_contract_count;
    int32_t diagnostic_count;
} hala_control_classic_foundation_freeze_gate_report_t;

HALA_EXPORT hala_status_t hala_control_classic_identity_init(
    hala_control_classic_identity_t* out,
    const char* schema,
    const char* kind,
    const char* object_name,
    const char* producer,
    hala_control_classic_workflow_t workflow);

HALA_EXPORT void hala_control_classic_object_reset(
    hala_control_classic_object_t* out);

HALA_EXPORT void hala_control_classic_frequency_record_reset(
    hala_control_classic_frequency_record_t* out);

HALA_EXPORT void hala_control_classic_margin_archive_reset(
    hala_control_classic_margin_archive_t* out);

HALA_EXPORT void hala_control_classic_report_reset(
    hala_control_classic_report_t* out);

HALA_EXPORT void hala_control_classic_acceptance_gate_reset(
    hala_control_classic_acceptance_gate_t* out);

HALA_EXPORT void hala_control_classic_package_reset(
    hala_control_classic_package_t* out);

HALA_EXPORT void hala_control_classic_entry_route_reset(
    hala_control_classic_entry_route_t* out);

HALA_EXPORT void hala_control_classic_workspace_entry_reset(
    hala_control_classic_workspace_entry_t* out);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_default(
    hala_control_classic_acceptance_gate_t* out,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    double build_time_ms);

HALA_EXPORT hala_status_t hala_control_classic_object_init_tf(
    hala_control_classic_object_t* out,
    const char* object_name,
    const char* producer,
    hala_control_classic_workflow_t workflow,
    const hala_array_t* numerator,
    const hala_array_t* denominator,
    double sample_time_s,
    int32_t sample_time_known,
    int32_t input_count,
    int32_t output_count,
    int32_t open_loop_stable,
    const char* boundary_note);

HALA_EXPORT hala_status_t hala_control_classic_object_init_ss(
    hala_control_classic_object_t* out,
    const char* object_name,
    const char* producer,
    hala_control_classic_workflow_t workflow,
    const hala_array_t* a,
    const hala_array_t* b,
    const hala_array_t* c,
    const hala_array_t* d,
    double sample_time_s,
    int32_t sample_time_known,
    int32_t open_loop_stable,
    const char* boundary_note);

HALA_EXPORT hala_status_t hala_control_classic_frequency_record_init(
    hala_control_classic_frequency_record_t* out,
    const hala_control_classic_object_t* control_object,
    const hala_array_t* omega_rad_s,
    const hala_array_t* magnitude_db,
    const hala_array_t* phase_deg,
    const hala_array_t* magnitude_abs,
    double evaluation_time_ms);

HALA_EXPORT hala_status_t hala_control_classic_margin_archive_init(
    hala_control_classic_margin_archive_t* out,
    const hala_control_classic_object_t* control_object,
    double gain_margin_linear,
    double gain_margin_db,
    double phase_margin_deg,
    double gain_crossover_rad_s,
    double phase_crossover_rad_s,
    int32_t gain_crossings,
    int32_t phase_crossings);

HALA_EXPORT hala_status_t hala_control_classic_report_init(
    hala_control_classic_report_t* out,
    const hala_control_classic_object_t* control_object,
    const char* technical_summary,
    const char* operator_summary,
    const char* workflow_model_boundary,
    const char* workflow_identification_prep,
    const char* workflow_tuning_config,
    const char* const* interpretation_notes,
    int32_t interpretation_note_count);

HALA_EXPORT hala_status_t hala_control_classic_report_apply_acceptance_gate(
    hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_eval(
    hala_control_classic_acceptance_gate_t* out,
    const char* profile_name,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    double build_time_ms,
    double performance_budget_ms,
    double minimum_functional_completeness,
    double minimum_numeric_stability,
    int32_t minimum_frequency_points,
    double target_phase_margin_deg,
    double target_gain_margin_db);

HALA_EXPORT hala_status_t hala_control_classic_result_package_init(
    hala_control_classic_package_t* out,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition);

HALA_EXPORT hala_status_t hala_control_classic_tuning_package_init(
    hala_control_classic_package_t* out,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* controller_kind,
    const char* controller_configuration_state,
    const char* controller_profile,
    const char* closed_loop_snapshot_id,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition);

HALA_EXPORT hala_status_t hala_control_classic_regression_package_init(
    hala_control_classic_package_t* out,
    const char* package_name,
    const char* producer,
    const hala_control_classic_object_t* control_object,
    const hala_control_classic_frequency_record_t* frequency_record,
    const hala_control_classic_margin_archive_t* margin_archive,
    const hala_control_classic_report_t* report,
    const hala_control_classic_acceptance_gate_t* acceptance_gate,
    const char* external_bridge_scope,
    const char* replacement_plan,
    const char* exit_condition);

HALA_EXPORT hala_status_t hala_control_classic_package_validate(
    const hala_control_classic_package_t* package);

HALA_EXPORT hala_status_t hala_control_classic_entry_route_init(
    hala_control_classic_entry_route_t* out,
    const hala_control_classic_package_t* package,
    hala_control_classic_entry_target_t target,
    const char* route_id,
    const char* project_family,
    const char* scheduler_lane);

HALA_EXPORT hala_status_t hala_control_classic_workspace_entry_init(
    hala_control_classic_workspace_entry_t* out,
    const char* entry_name,
    const char* producer,
    const hala_control_classic_package_t* package,
    const char* project_family,
    const char* scheduler_lane);

HALA_EXPORT hala_status_t hala_control_classic_workspace_entry_validate(
    const hala_control_classic_workspace_entry_t* entry);

HALA_EXPORT const char* hala_control_classic_diagnostic_contract_id(void);

HALA_EXPORT const char* hala_control_classic_diagnostic_contract_version(void);

HALA_EXPORT int32_t hala_control_classic_diagnostic_shared_tag_count(void);

HALA_EXPORT const char* hala_control_classic_diagnostic_shared_tag(int32_t index);

HALA_EXPORT int32_t hala_control_classic_diagnostic_formal_object_tag_count(
    const char* owner);

HALA_EXPORT const char* hala_control_classic_diagnostic_formal_object_tag(
    const char* owner,
    int32_t index);

HALA_EXPORT int32_t hala_control_classic_diagnostic_acceptance_note_count(void);

HALA_EXPORT const char* hala_control_classic_diagnostic_acceptance_note(int32_t index);

HALA_EXPORT int32_t hala_control_classic_workspace_entry_tag_count(void);

HALA_EXPORT const char* hala_control_classic_workspace_entry_tag(int32_t index);

HALA_EXPORT int32_t hala_control_classic_workspace_route_tag_count(void);

HALA_EXPORT const char* hala_control_classic_workspace_route_tag(int32_t index);

HALA_EXPORT int32_t hala_control_classic_whole_machine_entry_target_count(void);

HALA_EXPORT const char* hala_control_classic_whole_machine_entry_target(int32_t index);

HALA_EXPORT int32_t hala_control_classic_diagnostic_route_count(void);

HALA_EXPORT hala_status_t hala_control_classic_diagnostic_route_get(
    int32_t index,
    hala_control_classic_diagnostic_route_t* out);

HALA_EXPORT int32_t hala_control_classic_workspace_route_contract_count(void);

HALA_EXPORT hala_status_t hala_control_classic_workspace_route_contract_get(
    int32_t index,
    hala_control_classic_workspace_route_contract_t* out);

HALA_EXPORT hala_status_t hala_control_classic_workspace_route_contract_find(
    const char* route_id,
    hala_control_classic_workspace_route_contract_t* out);

HALA_EXPORT hala_status_t hala_control_classic_validate_diagnostic_contract(
    const hala_control_classic_package_t* package);

HALA_EXPORT int32_t hala_control_classic_workflow_contract_count(void);

HALA_EXPORT hala_status_t hala_control_classic_workflow_contract_get(
    int32_t index,
    hala_control_classic_workflow_contract_t* out);

HALA_EXPORT hala_status_t hala_control_classic_workflow_contract_find(
    const char* workflow_id,
    hala_control_classic_workflow_contract_t* out);

HALA_EXPORT int32_t hala_control_classic_acceptance_gate_spec_count(
    int32_t public_only);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_spec_get(
    int32_t index,
    int32_t public_only,
    hala_control_classic_acceptance_gate_spec_t* out);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_gate_spec_find(
    const char* gate_id,
    hala_control_classic_acceptance_gate_spec_t* out);

HALA_EXPORT int32_t hala_control_classic_acceptance_case_count(
    int32_t public_only);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_get(
    int32_t index,
    int32_t public_only,
    hala_control_classic_acceptance_case_t* out);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_find(
    const char* case_id,
    hala_control_classic_acceptance_case_t* out);

HALA_EXPORT void hala_control_classic_acceptance_case_report_reset(
    hala_control_classic_acceptance_case_report_t* out);

HALA_EXPORT void hala_control_classic_acceptance_evaluation_reset(
    hala_control_classic_acceptance_evaluation_t* out);

HALA_EXPORT int32_t hala_control_classic_acceptance_case_report_count(
    int32_t public_only);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_report_get(
    int32_t index,
    int32_t public_only,
    hala_control_classic_acceptance_case_report_t* out);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_report_find(
    const char* case_id,
    hala_control_classic_acceptance_case_report_t* out);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_evaluation_build(
    int32_t public_only,
    hala_control_classic_acceptance_evaluation_t* out);

HALA_EXPORT int32_t hala_control_classic_shared_foundation_reuse_point_count(void);

HALA_EXPORT hala_status_t hala_control_classic_shared_foundation_reuse_point_get(
    int32_t index,
    hala_control_classic_shared_foundation_reuse_point_t* out);

HALA_EXPORT hala_status_t hala_control_classic_shared_foundation_reuse_point_find(
    const char* reuse_id,
    hala_control_classic_shared_foundation_reuse_point_t* out);

HALA_EXPORT int32_t hala_control_classic_template_asset_count(void);

HALA_EXPORT hala_status_t hala_control_classic_template_asset_get(
    int32_t index,
    hala_control_classic_template_asset_t* out);

HALA_EXPORT hala_status_t hala_control_classic_template_asset_find(
    const char* template_id,
    hala_control_classic_template_asset_t* out);

HALA_EXPORT int32_t hala_control_classic_public_sample_package_count(void);

HALA_EXPORT hala_status_t hala_control_classic_public_sample_package_get(
    int32_t index,
    hala_control_classic_public_sample_package_t* out);

HALA_EXPORT hala_status_t hala_control_classic_public_sample_package_find(
    const char* sample_id,
    hala_control_classic_public_sample_package_t* out);

HALA_EXPORT int32_t hala_control_classic_formal_object_count(void);

HALA_EXPORT hala_status_t hala_control_classic_formal_object_get(
    int32_t index,
    hala_control_classic_formal_object_t* out);

HALA_EXPORT hala_status_t hala_control_classic_formal_object_find(
    const char* object_id,
    hala_control_classic_formal_object_t* out);

HALA_EXPORT int32_t hala_control_classic_formal_asset_pack_count(void);

HALA_EXPORT hala_status_t hala_control_classic_formal_asset_pack_get(
    int32_t index,
    hala_control_classic_formal_asset_pack_t* out);

HALA_EXPORT hala_status_t hala_control_classic_formal_asset_pack_find(
    const char* pack_id,
    hala_control_classic_formal_asset_pack_t* out);

HALA_EXPORT const char* hala_control_classic_performance_profile_id(void);

HALA_EXPORT const char* hala_control_classic_performance_measurement_policy(void);

HALA_EXPORT int32_t hala_control_classic_performance_baseline_case_count(void);

HALA_EXPORT hala_status_t hala_control_classic_performance_baseline_case_get(
    int32_t index,
    hala_control_classic_performance_baseline_case_t* out);

HALA_EXPORT hala_status_t hala_control_classic_performance_baseline_case_find(
    const char* case_id,
    hala_control_classic_performance_baseline_case_t* out);

HALA_EXPORT int32_t hala_control_classic_stage_deliverable_count(void);

HALA_EXPORT hala_status_t hala_control_classic_stage_deliverable_get(
    int32_t index,
    hala_control_classic_stage_deliverable_t* out);

HALA_EXPORT hala_status_t hala_control_classic_stage_deliverable_find(
    const char* deliverable_id,
    hala_control_classic_stage_deliverable_t* out);

HALA_EXPORT int32_t hala_control_classic_capability_commitment_count(void);

HALA_EXPORT hala_status_t hala_control_classic_capability_commitment_get(
    int32_t index,
    hala_control_classic_capability_commitment_t* out);

HALA_EXPORT hala_status_t hala_control_classic_capability_commitment_find(
    const char* capability_id,
    hala_control_classic_capability_commitment_t* out);

HALA_EXPORT int32_t hala_control_classic_relationship_contract_count(void);

HALA_EXPORT hala_status_t hala_control_classic_relationship_contract_get(
    int32_t index,
    hala_control_classic_relationship_contract_t* out);

HALA_EXPORT hala_status_t hala_control_classic_relationship_contract_find(
    const char* relationship_id,
    hala_control_classic_relationship_contract_t* out);

HALA_EXPORT int32_t hala_control_classic_delivery_checklist_item_count(void);

HALA_EXPORT hala_status_t hala_control_classic_delivery_checklist_item_get(
    int32_t index,
    hala_control_classic_delivery_checklist_item_t* out);

HALA_EXPORT hala_status_t hala_control_classic_delivery_checklist_item_find(
    const char* delivery_id,
    hala_control_classic_delivery_checklist_item_t* out);

HALA_EXPORT int32_t hala_control_classic_user_role_profile_count(void);

HALA_EXPORT hala_status_t hala_control_classic_user_role_profile_get(
    int32_t index,
    hala_control_classic_user_role_profile_t* out);

HALA_EXPORT hala_status_t hala_control_classic_user_role_profile_find(
    const char* role_id,
    hala_control_classic_user_role_profile_t* out);

HALA_EXPORT hala_status_t hala_control_classic_external_bridge_policy_get(
    hala_control_classic_external_bridge_policy_t* out);

HALA_EXPORT int32_t hala_control_classic_external_bridge_count(void);

HALA_EXPORT hala_status_t hala_control_classic_external_bridge_get(
    int32_t index,
    hala_control_classic_external_bridge_t* out);

HALA_EXPORT hala_status_t hala_control_classic_external_bridge_find(
    const char* bridge_id,
    hala_control_classic_external_bridge_t* out);

HALA_EXPORT int32_t hala_control_classic_promotion_rule_count(void);

HALA_EXPORT hala_status_t hala_control_classic_promotion_rule_get(
    int32_t index,
    hala_control_classic_promotion_rule_t* out);

HALA_EXPORT hala_status_t hala_control_classic_promotion_rule_find(
    const char* capability_id,
    hala_control_classic_promotion_rule_t* out);

HALA_EXPORT void hala_control_classic_capability_promotion_status_reset(
    hala_control_classic_capability_promotion_status_t* out);

HALA_EXPORT int32_t hala_control_classic_capability_promotion_status_count(
    const char* target_stage);

HALA_EXPORT hala_status_t hala_control_classic_capability_promotion_status_get(
    int32_t index,
    const char* target_stage,
    hala_control_classic_capability_promotion_status_t* out);

HALA_EXPORT hala_status_t hala_control_classic_capability_promotion_status_find(
    const char* capability_id,
    hala_control_classic_capability_promotion_status_t* out);

HALA_EXPORT hala_status_t hala_control_classic_capability_promotion_status_format(
    const hala_control_classic_capability_promotion_status_t* status,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT int32_t hala_control_classic_reference_profile_count(void);

HALA_EXPORT const char* hala_control_classic_reference_profile(int32_t index);

HALA_EXPORT int32_t hala_control_classic_frozen_object_count(void);

HALA_EXPORT const char* hala_control_classic_frozen_object(int32_t index);

HALA_EXPORT int32_t hala_control_classic_foundation_backflow_target_count(void);

HALA_EXPORT const char* hala_control_classic_foundation_backflow_target(int32_t index);

HALA_EXPORT hala_status_t hala_control_classic_foundation_writeback_document_read(
    const char* target_reference,
    char* buffer,
    size_t buffer_size,
    size_t* out_len);

HALA_EXPORT int32_t hala_control_classic_frozen_asset_count(void);

HALA_EXPORT const char* hala_control_classic_frozen_asset_path_at(int32_t index);

HALA_EXPORT const char* hala_control_classic_foundation_asset_name(int32_t index);

HALA_EXPORT hala_status_t hala_control_classic_frozen_asset_descriptor_get(
    int32_t index,
    hala_control_classic_frozen_asset_descriptor_t* out);

HALA_EXPORT hala_status_t hala_control_classic_frozen_asset_descriptor_find(
    const char* name,
    hala_control_classic_frozen_asset_descriptor_t* out);

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_document_read(
    const char* asset_reference,
    const char* root_directory,
    char* buffer,
    size_t buffer_size,
    size_t* out_len);

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_status(
    const char* asset_reference,
    const char* root_directory,
    hala_control_classic_asset_status_t* out);

HALA_EXPORT void hala_control_classic_foundation_asset_sync_report_init(
    hala_control_classic_asset_sync_report_t* out);

HALA_EXPORT hala_status_t hala_control_classic_verify_foundation_assets(
    const char* root_directory,
    hala_control_classic_asset_sync_report_t* out);

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_sync_report_validate(
    const hala_control_classic_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_control_classic_foundation_asset_sync_report_format(
    const hala_control_classic_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_asset_sync_report_document(
    const hala_control_classic_asset_sync_report_t* report,
    const char* output_path);

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_asset_document(
    const char* asset_reference,
    const char* root_directory,
    char* out_written_path,
    size_t out_written_path_size);

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_assets(
    const char* root_directory,
    int32_t* out_written_count);

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_writeback_document(
    const char* target_reference,
    const char* root_directory,
    char* out_written_path,
    size_t out_written_path_size);

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_writeback_documents(
    const char* root_directory,
    int32_t* out_written_count);

HALA_EXPORT hala_status_t hala_control_classic_foundation_freeze_validate(
    const hala_control_classic_workspace_entry_t* entry);

HALA_EXPORT void hala_control_classic_foundation_freeze_gate_report_reset(
    hala_control_classic_foundation_freeze_gate_report_t* out);

HALA_EXPORT hala_status_t hala_control_classic_foundation_freeze_gate_report_build(
    const hala_control_classic_workspace_entry_t* entry,
    hala_control_classic_foundation_freeze_gate_report_t* out);

HALA_EXPORT int32_t hala_control_classic_foundation_freeze_ready(
    const hala_control_classic_workspace_entry_t* entry);

HALA_EXPORT int32_t hala_control_classic_public_capability_count(void);

HALA_EXPORT const char* hala_control_classic_public_capability(int32_t index);

HALA_EXPORT int32_t hala_control_classic_internal_validation_capability_count(void);

HALA_EXPORT const char* hala_control_classic_internal_validation_capability(int32_t index);

HALA_EXPORT const char* hala_control_classic_foundation_packet_id(void);

HALA_EXPORT const char* hala_control_classic_foundation_version_semantics(void);

HALA_EXPORT void hala_control_classic_foundation_manifest_reset(
    hala_control_classic_foundation_manifest_t* out);

HALA_EXPORT hala_status_t hala_control_classic_foundation_manifest_build(
    hala_control_classic_foundation_manifest_t* out);

HALA_EXPORT hala_status_t hala_control_classic_foundation_manifest_validate(
    const hala_control_classic_foundation_manifest_t* manifest);

HALA_EXPORT void hala_control_classic_first_usable_readiness_report_reset(
    hala_control_classic_first_usable_readiness_report_t* out);

HALA_EXPORT hala_status_t hala_control_classic_first_usable_readiness_report_get(
    hala_control_classic_first_usable_readiness_report_t* out);

HALA_EXPORT const char* hala_control_classic_workspace_entry_id(void);

HALA_EXPORT const char* hala_control_classic_workspace_entry_asset_path(void);

HALA_EXPORT hala_status_t hala_control_classic_report_format(
    const hala_control_classic_report_t* report,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_workspace_entry_format(
    const hala_control_classic_workspace_entry_t* entry,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_foundation_manifest_format(
    const hala_control_classic_foundation_manifest_t* manifest,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_case_report_format(
    const hala_control_classic_acceptance_case_report_t* report,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_write_acceptance_case_report_document(
    const hala_control_classic_acceptance_case_report_t* report,
    const char* output_path);

HALA_EXPORT hala_status_t hala_control_classic_acceptance_evaluation_format(
    const hala_control_classic_acceptance_evaluation_t* evaluation,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_write_acceptance_evaluation_document(
    const hala_control_classic_acceptance_evaluation_t* evaluation,
    const char* output_path);

HALA_EXPORT hala_status_t hala_control_classic_first_usable_readiness_report_format(
    const hala_control_classic_first_usable_readiness_report_t* report,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_foundation_freeze_gate_report_format(
    const hala_control_classic_foundation_freeze_gate_report_t* report,
    char* buffer,
    size_t buffer_size);

HALA_EXPORT hala_status_t hala_control_classic_write_workspace_entry_document(
    const hala_control_classic_workspace_entry_t* entry,
    const char* output_path);

HALA_EXPORT hala_status_t hala_control_classic_write_foundation_manifest_document(
    const hala_control_classic_foundation_manifest_t* manifest,
    const char* output_path);

HALA_EXPORT hala_status_t
hala_control_classic_write_first_usable_readiness_report_document(
    const hala_control_classic_first_usable_readiness_report_t* report,
    const char* output_path);

HALA_EXPORT hala_status_t
hala_control_classic_write_foundation_freeze_gate_report_document(
    const hala_control_classic_foundation_freeze_gate_report_t* report,
    const char* output_path);

#ifdef __cplusplus
}
#endif
