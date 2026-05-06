#pragma once

#include "hala_platform.h"
#include "hala_memory.h"
#include "hala_error_macros.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_CIRCUIT_SCHEMATIC_ABI_V1 0x00010000u
#define HALA_CIRCUIT_SCHEMATIC_TEXT_MAX 96u
#define HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX 256u
#define HALA_CIRCUIT_SCHEMATIC_PATH_MAX 512u
#define HALA_CIRCUIT_SCHEMATIC_TERMINAL_MAX 8u
#define HALA_CIRCUIT_SCHEMATIC_PARAMETER_MAX 16u
#define HALA_CIRCUIT_EXPLANATION_NOTE_MAX 8u
#define HALA_CIRCUIT_EXPLANATION_PROMISE_MAX 8u
#define HALA_CIRCUIT_WORKSPACE_ROUTE_MAX 4u
#define HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX 4u
#define HALA_CIRCUIT_WORKSPACE_TAG_MAX 8u
#define HALA_CIRCUIT_WORKSPACE_SAMPLE_MAX 4u
#define HALA_CIRCUIT_WORKSPACE_TEMPLATE_MAX 8u
#define HALA_CIRCUIT_WORKSPACE_TARGET_MAX 4u
#define HALA_CIRCUIT_FOUNDATION_OBJECT_MAX 4u
#define HALA_CIRCUIT_FOUNDATION_PARAMETER_MAX 8u
#define HALA_CIRCUIT_FOUNDATION_RULE_MAX 4u
#define HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX 20u
#define HALA_CIRCUIT_FOUNDATION_FIELD_MAX 12u
#define HALA_CIRCUIT_REFERENCE_PROFILE_MAX 4u
#define HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX 8u
#define HALA_CIRCUIT_SHARED_REUSE_POINT_MAX 8u
#define HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX 4u
#define HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX 4u
#define HALA_CIRCUIT_REFERENCE_ASSET_MAX 8u
#define HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX 12u
#define HALA_CIRCUIT_FREEZE_GATE_MAX 12u

typedef enum {
    HALA_CIRCUIT_PORT_INPUT = 0,
    HALA_CIRCUIT_PORT_OUTPUT = 1,
    HALA_CIRCUIT_PORT_BIDIRECTIONAL = 2,
    HALA_CIRCUIT_PORT_POWER = 3,
    HALA_CIRCUIT_PORT_GROUND = 4
} hala_circuit_port_direction_t;

typedef struct {
    char key[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char unit[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    double value;
} hala_circuit_parameter_t;

typedef struct {
    char refdes[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char kind[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char model_card[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t terminal_count;
    uint32_t parameter_count;
    uint32_t flags;
    char net_names[HALA_CIRCUIT_SCHEMATIC_TERMINAL_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_parameter_t parameters[HALA_CIRCUIT_SCHEMATIC_PARAMETER_MAX];
} hala_circuit_component_record_t;

typedef struct {
    char name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char kind[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char boundary_role[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_net_record_t;

typedef struct {
    char name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char net_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char role[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_port_direction_t direction;
} hala_circuit_boundary_port_t;

typedef struct {
    uint32_t abi_version;
    hala_pool_t* pool;
    char object_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char display_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char schema_version[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char source_format[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workspace_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char project_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char solver_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t revision;
    uint32_t component_count;
    uint32_t component_capacity;
    uint32_t net_count;
    uint32_t net_capacity;
    uint32_t boundary_port_count;
    uint32_t boundary_port_capacity;
    hala_circuit_component_record_t* components;
    hala_circuit_net_record_t* nets;
    hala_circuit_boundary_port_t* boundary_ports;
} hala_circuit_schematic_object_t;

typedef struct {
    char branch_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char component_ref[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t source_node_index;
    uint32_t target_node_index;
    double nominal_weight;
} hala_circuit_topology_branch_t;

typedef struct {
    uint32_t abi_version;
    hala_pool_t* pool;
    char schema_version[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t node_count;
    uint32_t branch_count;
    uint32_t connected_group_count;
    char (*node_names)[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_topology_branch_t* branches;
    uint32_t* adjacency_offsets;
    uint32_t* adjacency_indices;
    uint32_t* adjacency_branch_indices;
} hala_circuit_topology_table_t;

typedef struct {
    char refdes[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char symbol_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char sheet_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    double x_mm;
    double y_mm;
    double rotation_deg;
    uint32_t mirrored;
} hala_circuit_layout_placement_t;

typedef struct {
    char net_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char sheet_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    double x0_mm;
    double y0_mm;
    double x1_mm;
    double y1_mm;
} hala_circuit_layout_wire_t;

typedef struct {
    char label[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char sheet_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    double x_mm;
    double y_mm;
} hala_circuit_layout_annotation_t;

typedef struct {
    uint32_t abi_version;
    hala_pool_t* pool;
    char layout_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char schema_version[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char sheet_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    double sheet_width_mm;
    double sheet_height_mm;
    double grid_x_mm;
    double grid_y_mm;
    uint32_t placement_count;
    uint32_t placement_capacity;
    uint32_t wire_count;
    uint32_t wire_capacity;
    uint32_t annotation_count;
    uint32_t annotation_capacity;
    hala_circuit_layout_placement_t* placements;
    hala_circuit_layout_wire_t* wires;
    hala_circuit_layout_annotation_t* annotations;
} hala_circuit_layout_record_t;

typedef struct {
    uint32_t abi_version;
    char card_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char schema_version[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char title[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char summary[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char migration_reference[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char benchmark_reference_a[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char benchmark_reference_b[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char external_bridge_provider[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char replacement_phase[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char exit_condition[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t public_promise_count;
    uint32_t internal_only_count;
    uint32_t note_count;
    char public_promises[HALA_CIRCUIT_EXPLANATION_PROMISE_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char internal_only[HALA_CIRCUIT_EXPLANATION_PROMISE_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char notes[HALA_CIRCUIT_EXPLANATION_NOTE_MAX][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_explanation_card_t;

typedef struct {
    double functional_threshold;
    double numerical_threshold;
    double performance_threshold;
    double functional_score;
    double numerical_score;
    double performance_score;
    uint32_t accepted;
} hala_circuit_acceptance_gate_t;

typedef struct {
    uint32_t accepted;
    uint32_t failure_count;
    double functional_score;
    double numerical_score;
    double performance_score;
    char messages[8][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_acceptance_report_t;

typedef struct {
    hala_circuit_schematic_object_t schematic;
    hala_circuit_topology_table_t topology;
    hala_circuit_layout_record_t layout;
    hala_circuit_explanation_card_t explanation;
    hala_circuit_acceptance_gate_t acceptance;
    char result_object_package[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char netlist_cache_package[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char regression_sample_package[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workspace_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scheduler_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char project_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_bundle_t;

typedef struct {
    char route_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char target[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char entry_target[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char package_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char required_objects[HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_object_count;
    char diagnostic_tags[HALA_CIRCUIT_WORKSPACE_TAG_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t diagnostic_tag_count;
} hala_circuit_workspace_route_t;

typedef struct {
    char sample_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char display_name[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char workflow_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char bundle_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char required_objects[HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_object_count;
    char integration_targets[HALA_CIRCUIT_WORKSPACE_TARGET_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t integration_target_count;
} hala_circuit_public_sample_package_t;

typedef struct {
    char template_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scenario[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char workflow_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char commitment[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char reference_profile[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_template_asset_t;

typedef struct {
    char workspace_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char project_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scheduler_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char solver_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_template_required_entries_t;

typedef struct {
    uint32_t abi_version;
    char template_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workflow_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scenario[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char required_objects[HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_object_count;
    hala_circuit_template_required_entries_t required_entries;
    char boundary_rules[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t boundary_rule_count;
    char acceptance_evidence[HALA_CIRCUIT_REFERENCE_ASSET_MAX]
                            [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t acceptance_evidence_count;
    char reference_profile[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_schematic_boundary_confirmation_contract_t;

typedef struct {
    uint32_t external_bridge_allowed;
    char required_fields[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_field_count;
    char default_exit_stage[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_template_bridge_policy_t;

typedef struct {
    uint32_t abi_version;
    char template_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workflow_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scenario[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char required_objects[HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_object_count;
    char required_assets[HALA_CIRCUIT_REFERENCE_ASSET_MAX]
                        [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t required_asset_count;
    hala_circuit_template_bridge_policy_t bridge_policy;
    char acceptance_evidence[HALA_CIRCUIT_REFERENCE_ASSET_MAX]
                            [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t acceptance_evidence_count;
    char reference_profile[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_device_library_loading_contract_t;

typedef struct {
    char default_path[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char promotion_candidates[HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX]
                             [HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t promotion_candidate_count;
    char promotion_rule[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_template_hardware_policy_t;

typedef struct {
    uint32_t abi_version;
    char template_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workflow_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scenario[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char required_objects[HALA_CIRCUIT_WORKSPACE_REQUIRED_OBJECT_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_object_count;
    char required_outputs[HALA_CIRCUIT_REFERENCE_ASSET_MAX]
                         [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t required_output_count;
    char required_diagnostics[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_diagnostic_count;
    hala_circuit_template_hardware_policy_t hardware_policy;
    char reference_profile[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_solver_condition_setup_contract_t;

typedef struct {
    uint32_t abi_version;
    char entry_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char foundation_packet_asset[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char workspace_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scheduler_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char project_entry[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_workspace_route_t routes[HALA_CIRCUIT_WORKSPACE_ROUTE_MAX];
    uint32_t route_count;
    hala_circuit_public_sample_package_t
        public_sample_packages[HALA_CIRCUIT_WORKSPACE_SAMPLE_MAX];
    uint32_t public_sample_package_count;
    hala_circuit_template_asset_t
        template_assets[HALA_CIRCUIT_WORKSPACE_TEMPLATE_MAX];
    uint32_t template_asset_count;
    char integration_targets[HALA_CIRCUIT_WORKSPACE_TARGET_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t integration_target_count;
    char diagnostic_tags[HALA_CIRCUIT_WORKSPACE_TAG_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t diagnostic_tag_count;
} hala_circuit_workspace_entry_t;

/*
 * The frozen public contract uses `project_entry`. Keep the legacy token as a
 * source-compatibility alias while downstream callers migrate.
 */
#ifndef HALA_CIRCUIT_DISABLE_PROJECT_SPACE_ENTRY_ALIAS
#define project_space_entry project_entry
#endif

typedef struct {
    char object_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char schema_version[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char version_tag[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char payload_fields[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t payload_field_count;
    char workflow_roles[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t workflow_role_count;
    char integration_targets[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t integration_target_count;
    char runtime_alignment[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t runtime_alignment_count;
} hala_circuit_formal_object_semantic_t;

typedef struct {
    char family_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char component_kinds[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t component_kind_count;
    char parameter_keys[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t parameter_key_count;
    char unit_policy[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char default_policy[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char result_interpretation[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char required_workflows[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_workflow_count;
} hala_circuit_parameter_semantic_t;

typedef struct {
    char rule_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char object_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char audiences[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t audience_count;
    char required_evidence[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t required_evidence_count;
    char diagnostic_tags[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t diagnostic_tag_count;
    char summary[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_result_interpretation_rule_t;

typedef struct {
    char capability_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char summary[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char commitment[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char current_stage[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char promotion_stage[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char related_workflows[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t related_workflow_count;
    char acceptance_evidence[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t acceptance_evidence_count;
    char integration_targets[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t integration_target_count;
    char promotion_condition[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_capability_commitment_t;

typedef struct {
    char key[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char value[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
} hala_circuit_alignment_entry_t;

typedef struct {
    char reuse_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char foundation_owner[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char alignment_key[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char summary[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char written_back_to[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char reusable_artifacts[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t reusable_artifact_count;
    char consuming_workflows[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t consuming_workflow_count;
    char diagnostic_tags[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t diagnostic_tag_count;
} hala_circuit_shared_foundation_reuse_point_t;

typedef struct {
    char bridge_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char upstream[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scope[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char commitment[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char replacement_plan[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char exit_condition[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_foundation_external_bridge_t;

typedef struct {
    char bridge_scope[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char replacement_phase[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char exit_evidence_asset[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_external_bridge_policy_t;

typedef struct {
    uint32_t abi_version;
    char packet_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char version_tag[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workspace_entry_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char workspace_entry_asset[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char public_capabilities[HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t public_capability_count;
    char internal_validation_capabilities[HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t internal_validation_capability_count;
    char runtime_alignment[HALA_CIRCUIT_FOUNDATION_FIELD_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t runtime_alignment_count;
    char integration_targets[HALA_CIRCUIT_WORKSPACE_TARGET_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t integration_target_count;
    char reference_profiles[HALA_CIRCUIT_REFERENCE_PROFILE_MAX][HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t reference_profile_count;
    hala_circuit_alignment_entry_t
        shared_foundation_alignment[HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX];
    uint32_t shared_foundation_alignment_count;
    hala_circuit_shared_foundation_reuse_point_t
        shared_foundation_reuse_points[HALA_CIRCUIT_SHARED_REUSE_POINT_MAX];
    uint32_t shared_foundation_reuse_point_count;
    hala_circuit_alignment_entry_t
        reference_alignment[HALA_CIRCUIT_ALIGNMENT_ENTRY_MAX];
    uint32_t reference_alignment_count;
    hala_circuit_foundation_external_bridge_t
        external_bridges[HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX];
    uint32_t external_bridge_count;
    hala_circuit_external_bridge_policy_t external_bridge_policy;
    char hardware_evaluation_lanes[HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX]
                                  [HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t hardware_evaluation_lane_count;
    char asset_paths[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX]
                    [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t asset_path_count;
    hala_circuit_capability_commitment_t
        capability_commitments[HALA_CIRCUIT_FOUNDATION_CAPABILITY_MAX];
    uint32_t capability_commitment_count;
    hala_circuit_formal_object_semantic_t
        object_semantics[HALA_CIRCUIT_FOUNDATION_OBJECT_MAX];
    uint32_t object_semantic_count;
    hala_circuit_parameter_semantic_t
        parameter_semantics[HALA_CIRCUIT_FOUNDATION_PARAMETER_MAX];
    uint32_t parameter_semantic_count;
    hala_circuit_result_interpretation_rule_t
        result_rules[HALA_CIRCUIT_FOUNDATION_RULE_MAX];
    uint32_t result_rule_count;
} hala_circuit_foundation_manifest_t;

typedef struct {
    char bridge_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char upstream[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scope[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char replacement_plan[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char exit_condition[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_external_reference_bridge_t;

typedef struct {
    uint32_t abi_version;
    char plan_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char topic[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_external_reference_bridge_t bridges[HALA_CIRCUIT_EXTERNAL_BRIDGE_MAX];
    uint32_t bridge_count;
} hala_circuit_external_reference_exit_plan_t;

typedef struct {
    char path[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    double accepted_min_performance_score;
} hala_circuit_hardware_promotion_baseline_t;

typedef struct {
    char lane_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char scope[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char promotion_rule[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_hardware_promotion_lane_t;

typedef struct {
    uint32_t abi_version;
    char profile_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char topic[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    hala_circuit_hardware_promotion_baseline_t baseline;
    hala_circuit_hardware_promotion_lane_t
        promotion_lanes[HALA_CIRCUIT_HARDWARE_PROMOTION_LANE_MAX];
    uint32_t promotion_lane_count;
    char evidence_assets[HALA_CIRCUIT_REFERENCE_ASSET_MAX]
                        [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t evidence_asset_count;
} hala_circuit_hardware_promotion_evaluation_t;

typedef struct {
    char asset_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char asset_kind[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t public_asset;
} hala_circuit_asset_entry_t;

typedef struct {
    char asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char archived_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
} hala_circuit_archived_asset_t;

typedef struct {
    char code[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char severity[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char message[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
} hala_circuit_foundation_asset_sync_diagnostic_t;

typedef struct {
    char asset_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char resolved_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    char asset_kind[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t exists;
    uint32_t in_sync;
    size_t size_bytes;
    char sha256[65];
    char drift_fields[HALA_CIRCUIT_FOUNDATION_FIELD_MAX]
                     [HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t drift_field_count;
} hala_circuit_foundation_asset_status_t;

typedef struct {
    uint32_t abi_version;
    char root_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    uint32_t checked_asset_count;
    uint32_t in_sync;
    char missing_assets[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX]
                       [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t missing_asset_count;
    char drifted_assets[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX]
                       [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t drifted_asset_count;
    hala_circuit_foundation_asset_status_t
        asset_statuses[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX];
    uint32_t asset_status_count;
    hala_circuit_foundation_asset_sync_diagnostic_t
        diagnostics[HALA_CIRCUIT_REFERENCE_ASSET_MAX];
    uint32_t diagnostic_count;
} hala_circuit_foundation_asset_sync_report_t;

typedef struct {
    char asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    char resolved_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    uint32_t exists;
    uint32_t in_sync;
    size_t size_bytes;
    char sha256[65];
    char drift_fields[HALA_CIRCUIT_FOUNDATION_FIELD_MAX]
                     [HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t drift_field_count;
} hala_circuit_formal_asset_document_status_t;

typedef struct {
    uint32_t abi_version;
    char root_path[HALA_CIRCUIT_SCHEMATIC_PATH_MAX];
    char regression_sample_asset_path[HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t checked_asset_count;
    uint32_t in_sync;
    char missing_assets[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX]
                       [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t missing_asset_count;
    char drifted_assets[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX]
                       [HALA_CIRCUIT_SCHEMATIC_LONG_TEXT_MAX];
    uint32_t drifted_asset_count;
    hala_circuit_formal_asset_document_status_t
        asset_statuses[HALA_CIRCUIT_FOUNDATION_ASSET_PATH_MAX];
    uint32_t asset_status_count;
    hala_circuit_foundation_asset_sync_diagnostic_t
        diagnostics[HALA_CIRCUIT_REFERENCE_ASSET_MAX];
    uint32_t diagnostic_count;
} hala_circuit_formal_asset_sync_report_t;

typedef struct {
    uint32_t abi_version;
    char gate_id[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char topic[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char stage_name[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    char version_tag[HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t ready;
    uint32_t failure_count;
    uint32_t formal_object_count;
    uint32_t object_semantic_count;
    uint32_t object_semantic_ready_count;
    uint32_t public_workflow_count;
    uint32_t public_sample_workflow_count;
    uint32_t public_template_workflow_count;
    uint32_t acceptance_case_count;
    uint32_t accepted_acceptance_case_count;
    uint32_t integration_target_count;
    uint32_t route_contract_count;
    uint32_t shared_reuse_point_count;
    uint32_t shared_reuse_ready_count;
    uint32_t public_capability_count;
    uint32_t internal_validation_capability_count;
    uint32_t external_bridge_count;
    uint32_t hardware_evaluation_lane_count;
    uint32_t asset_path_count;
    double object_semantic_coverage_ratio;
    double workflow_service_coverage_ratio;
    double workflow_acceptance_coverage_ratio;
    double shared_foundation_reuse_ratio;
    double integration_target_coverage_ratio;
    double min_builtin_numerical_score;
    double min_builtin_performance_score;
    char failing_gate_ids[HALA_CIRCUIT_FREEZE_GATE_MAX]
                         [HALA_CIRCUIT_SCHEMATIC_TEXT_MAX];
    uint32_t failing_gate_count;
    hala_circuit_foundation_asset_sync_diagnostic_t
        diagnostics[HALA_CIRCUIT_REFERENCE_ASSET_MAX];
    uint32_t diagnostic_count;
} hala_circuit_foundation_freeze_gate_report_t;

HALA_EXPORT int32_t hala_circuit_asset_index_count(void);

HALA_EXPORT const hala_circuit_asset_entry_t* hala_circuit_asset_index_at(
    int32_t index);

HALA_EXPORT int32_t hala_circuit_frozen_asset_count(void);

HALA_EXPORT const char* hala_circuit_frozen_asset_path_at(int32_t index);

HALA_EXPORT int32_t hala_circuit_frozen_asset_name_count(void);

HALA_EXPORT const char* hala_circuit_frozen_asset_name_at(int32_t index);

HALA_EXPORT const char* hala_circuit_frozen_asset_path_by_name(
    const char* asset_name);

HALA_EXPORT hala_status_t hala_circuit_load_frozen_asset_text(
    const char* asset_name,
    char* buffer,
    size_t buffer_size,
    size_t* out_text_size);

HALA_EXPORT hala_status_t hala_circuit_export_frozen_asset_json(
    const char* asset_name,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_export_frozen_asset_write_json_file(
    const char* asset_name,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_archive_assets(
    const char* root_path,
    hala_circuit_archived_asset_t* archived_assets,
    int32_t archived_capacity,
    int32_t* archived_count);

HALA_EXPORT void hala_circuit_foundation_asset_sync_report_init(
    hala_circuit_foundation_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_verify_foundation_assets(
    const char* root_path,
    hala_circuit_foundation_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_validate(
    const hala_circuit_foundation_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_format_text(
    const hala_circuit_foundation_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_write_text_file(
    const hala_circuit_foundation_asset_sync_report_t* report,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_format_json(
    const hala_circuit_foundation_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_foundation_asset_sync_report_write_json_file(
    const hala_circuit_foundation_asset_sync_report_t* report,
    const char* path);

HALA_EXPORT void hala_circuit_formal_asset_sync_report_init(
    hala_circuit_formal_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_verify_formal_asset_documents(
    const hala_circuit_bundle_t* bundle,
    const char* root_path,
    hala_circuit_formal_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_validate(
    const hala_circuit_formal_asset_sync_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_format_text(
    const hala_circuit_formal_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_write_text_file(
    const hala_circuit_formal_asset_sync_report_t* report,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_format_json(
    const hala_circuit_formal_asset_sync_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_sync_report_write_json_file(
    const hala_circuit_formal_asset_sync_report_t* report,
    const char* path);

HALA_EXPORT void hala_circuit_foundation_freeze_gate_report_init(
    hala_circuit_foundation_freeze_gate_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_evaluate_foundation_freeze_gate(
    hala_circuit_foundation_freeze_gate_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_foundation_freeze_gate_report_validate(
    const hala_circuit_foundation_freeze_gate_report_t* report);

HALA_EXPORT hala_status_t hala_circuit_foundation_freeze_gate_report_format_json(
    const hala_circuit_foundation_freeze_gate_report_t* report,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_foundation_freeze_gate_report_write_json_file(
    const hala_circuit_foundation_freeze_gate_report_t* report,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_init(
    hala_circuit_schematic_object_t* object,
    hala_pool_t* pool,
    const char* object_id,
    const char* display_name,
    uint32_t component_capacity,
    uint32_t net_capacity,
    uint32_t boundary_port_capacity);

HALA_EXPORT void hala_circuit_schematic_object_destroy(
    hala_circuit_schematic_object_t* object);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_net(
    hala_circuit_schematic_object_t* object,
    const char* name,
    const char* kind,
    const char* boundary_role);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_component(
    hala_circuit_schematic_object_t* object,
    const char* refdes,
    const char* kind,
    const char* model_card,
    const char* const* net_names,
    uint32_t terminal_count,
    uint32_t flags,
    uint32_t* out_component_index);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_parameter(
    hala_circuit_schematic_object_t* object,
    uint32_t component_index,
    const char* key,
    double value,
    const char* unit);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_add_boundary_port(
    hala_circuit_schematic_object_t* object,
    const char* name,
    const char* net_name,
    const char* role,
    hala_circuit_port_direction_t direction);

HALA_EXPORT hala_status_t hala_circuit_schematic_object_validate(
    const hala_circuit_schematic_object_t* object);

HALA_EXPORT hala_status_t hala_circuit_topology_table_build(
    const hala_circuit_schematic_object_t* object,
    hala_pool_t* pool,
    hala_circuit_topology_table_t* topology);

HALA_EXPORT void hala_circuit_topology_table_destroy(
    hala_circuit_topology_table_t* topology);

HALA_EXPORT hala_status_t hala_circuit_layout_record_init(
    hala_circuit_layout_record_t* layout,
    hala_pool_t* pool,
    const char* layout_id,
    const char* sheet_name,
    double sheet_width_mm,
    double sheet_height_mm,
    double grid_x_mm,
    double grid_y_mm,
    uint32_t placement_capacity,
    uint32_t wire_capacity,
    uint32_t annotation_capacity);

HALA_EXPORT void hala_circuit_layout_record_destroy(
    hala_circuit_layout_record_t* layout);

HALA_EXPORT hala_status_t hala_circuit_layout_record_add_placement(
    hala_circuit_layout_record_t* layout,
    const char* refdes,
    const char* symbol_name,
    double x_mm,
    double y_mm,
    double rotation_deg,
    uint32_t mirrored);

HALA_EXPORT hala_status_t hala_circuit_layout_record_add_wire(
    hala_circuit_layout_record_t* layout,
    const char* net_name,
    double x0_mm,
    double y0_mm,
    double x1_mm,
    double y1_mm);

HALA_EXPORT hala_status_t hala_circuit_layout_record_add_annotation(
    hala_circuit_layout_record_t* layout,
    const char* label,
    double x_mm,
    double y_mm);

HALA_EXPORT hala_status_t hala_circuit_layout_record_validate(
    const hala_circuit_schematic_object_t* object,
    const hala_circuit_layout_record_t* layout);

HALA_EXPORT void hala_circuit_explanation_card_init(
    hala_circuit_explanation_card_t* card,
    const char* card_id,
    const char* title,
    const char* summary);

HALA_EXPORT hala_status_t hala_circuit_explanation_card_add_public_promise(
    hala_circuit_explanation_card_t* card,
    const char* text);

HALA_EXPORT hala_status_t hala_circuit_explanation_card_add_internal_only(
    hala_circuit_explanation_card_t* card,
    const char* text);

HALA_EXPORT hala_status_t hala_circuit_explanation_card_add_note(
    hala_circuit_explanation_card_t* card,
    const char* text);

HALA_EXPORT hala_status_t hala_circuit_explanation_card_validate(
    const hala_circuit_explanation_card_t* card);

HALA_EXPORT void hala_circuit_bundle_init(
    hala_circuit_bundle_t* bundle);

HALA_EXPORT void hala_circuit_bundle_destroy(
    hala_circuit_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_circuit_build_public_sample(
    const char* sample_id,
    hala_circuit_bundle_t* bundle);

HALA_EXPORT void hala_circuit_workspace_entry_init(
    hala_circuit_workspace_entry_t* entry);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_route(
    hala_circuit_workspace_entry_t* entry,
    const char* route_id,
    const char* target,
    const char* entry_target,
    const char* package_id,
    const char* const* required_objects,
    uint32_t required_object_count);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_diagnostic_tag(
    hala_circuit_workspace_entry_t* entry,
    const char* diagnostic_tag);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_public_sample_package(
    hala_circuit_workspace_entry_t* entry,
    const char* sample_id,
    const char* display_name,
    const char* asset_path,
    const char* workflow_id,
    const char* bundle_name,
    const char* const* required_objects,
    uint32_t required_object_count,
    const char* const* integration_targets,
    uint32_t integration_target_count);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_add_template_asset(
    hala_circuit_workspace_entry_t* entry,
    const char* template_id,
    const char* scenario,
    const char* workflow_id,
    const char* asset_path,
    const char* commitment,
    const char* reference_profile);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_build(
    hala_circuit_workspace_entry_t* entry,
    const hala_circuit_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_validate(
    const hala_circuit_workspace_entry_t* entry,
    const hala_circuit_bundle_t* bundle);

HALA_EXPORT const hala_circuit_public_sample_package_t*
hala_circuit_workspace_entry_public_sample_package(
    const hala_circuit_workspace_entry_t* entry,
    const char* sample_id);

HALA_EXPORT const char* hala_circuit_workspace_entry_integration_target(
    const hala_circuit_workspace_entry_t* entry,
    const char* target);

HALA_EXPORT const hala_circuit_workspace_route_t*
hala_circuit_workspace_entry_route_contract(
    const hala_circuit_workspace_entry_t* entry,
    const char* route_id);

HALA_EXPORT const hala_circuit_template_asset_t*
hala_circuit_workspace_entry_template_asset(
    const hala_circuit_workspace_entry_t* entry,
    const char* template_id);

HALA_EXPORT void hala_circuit_foundation_manifest_init(
    hala_circuit_foundation_manifest_t* manifest);

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_build(
    hala_circuit_foundation_manifest_t* manifest);

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_validate(
    const hala_circuit_foundation_manifest_t* manifest,
    const hala_circuit_bundle_t* bundle,
    const hala_circuit_workspace_entry_t* entry);

HALA_EXPORT const hala_circuit_capability_commitment_t*
hala_circuit_foundation_manifest_capability_commitment(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* capability_id);

HALA_EXPORT const hala_circuit_foundation_external_bridge_t*
hala_circuit_foundation_manifest_external_bridge(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* bridge_id);

HALA_EXPORT const hala_circuit_shared_foundation_reuse_point_t*
hala_circuit_foundation_manifest_shared_reuse_point(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* reuse_id);

HALA_EXPORT const hala_circuit_formal_object_semantic_t*
hala_circuit_foundation_manifest_object_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* object_id);

HALA_EXPORT const hala_circuit_parameter_semantic_t*
hala_circuit_foundation_manifest_parameter_semantic(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* family_id);

HALA_EXPORT const hala_circuit_result_interpretation_rule_t*
hala_circuit_foundation_manifest_result_rule(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* rule_id);

HALA_EXPORT void hala_circuit_schematic_boundary_confirmation_contract_init(
    hala_circuit_schematic_boundary_confirmation_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_build(
    hala_circuit_schematic_boundary_confirmation_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_validate(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_format_json(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_schematic_boundary_confirmation_contract_write_json_file(
    const hala_circuit_schematic_boundary_confirmation_contract_t* contract,
    const char* path);

HALA_EXPORT void hala_circuit_device_library_loading_contract_init(
    hala_circuit_device_library_loading_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_build(
    hala_circuit_device_library_loading_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_validate(
    const hala_circuit_device_library_loading_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_format_json(
    const hala_circuit_device_library_loading_contract_t* contract,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_device_library_loading_contract_write_json_file(
    const hala_circuit_device_library_loading_contract_t* contract,
    const char* path);

HALA_EXPORT void hala_circuit_solver_condition_setup_contract_init(
    hala_circuit_solver_condition_setup_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_build(
    hala_circuit_solver_condition_setup_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_validate(
    const hala_circuit_solver_condition_setup_contract_t* contract);

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_format_json(
    const hala_circuit_solver_condition_setup_contract_t* contract,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_solver_condition_setup_contract_write_json_file(
    const hala_circuit_solver_condition_setup_contract_t* contract,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_export_template_json(
    const char* template_id,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT void hala_circuit_external_reference_exit_plan_init(
    hala_circuit_external_reference_exit_plan_t* plan);

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_add_bridge(
    hala_circuit_external_reference_exit_plan_t* plan,
    const char* bridge_id,
    const char* upstream,
    const char* scope,
    const char* replacement_plan,
    const char* exit_condition);

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_build(
    hala_circuit_external_reference_exit_plan_t* plan);

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_validate(
    const hala_circuit_external_reference_exit_plan_t* plan);

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_format_json(
    const hala_circuit_external_reference_exit_plan_t* plan,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_external_reference_exit_plan_write_json_file(
    const hala_circuit_external_reference_exit_plan_t* plan,
    const char* path);

HALA_EXPORT void hala_circuit_hardware_promotion_evaluation_init(
    hala_circuit_hardware_promotion_evaluation_t* evaluation);

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_add_lane(
    hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* lane_id,
    const char* scope,
    const char* promotion_rule);

HALA_EXPORT hala_status_t
hala_circuit_hardware_promotion_evaluation_add_evidence_asset(
    hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* asset_path);

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_build(
    hala_circuit_hardware_promotion_evaluation_t* evaluation);

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_validate(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation);

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_format_json(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_hardware_promotion_evaluation_write_json_file(
    const hala_circuit_hardware_promotion_evaluation_t* evaluation,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_export_sample_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_solver_condition_snapshot_format_json(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_solver_condition_snapshot_write_json_file(
    const hala_circuit_bundle_t* bundle,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_documents_write_directory(
    const hala_circuit_bundle_t* bundle,
    const char* root_path);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_documents_format_json(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_formal_asset_documents_write_json_file(
    const hala_circuit_bundle_t* bundle,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_load_formal_asset_bundle(
    const char* root_path,
    const char* sample_id,
    hala_circuit_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_circuit_load_formal_asset_bundle_json(
    const char* formal_asset_documents_json,
    const char* sample_id,
    hala_circuit_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_circuit_load_formal_asset_bundle_json_file(
    const char* path,
    const char* sample_id,
    hala_circuit_bundle_t* bundle);

HALA_EXPORT hala_status_t
hala_circuit_export_sample_formal_asset_documents_write_directory(
    const char* sample_id,
    const char* root_path);

HALA_EXPORT hala_status_t hala_circuit_export_sample_formal_asset_documents_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t
hala_circuit_export_sample_formal_asset_documents_write_json_file(
    const char* sample_id,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_bundle_format_json(
    const hala_circuit_bundle_t* bundle,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_bundle_write_json_file(
    const hala_circuit_bundle_t* bundle,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_format_json(
    const hala_circuit_workspace_entry_t* entry,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_workspace_entry_write_json_file(
    const hala_circuit_workspace_entry_t* entry,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_format_json(
    const hala_circuit_foundation_manifest_t* manifest,
    char* buffer,
    size_t buffer_size,
    size_t* out_size);

HALA_EXPORT hala_status_t hala_circuit_foundation_manifest_write_json_file(
    const hala_circuit_foundation_manifest_t* manifest,
    const char* path);

HALA_EXPORT hala_status_t hala_circuit_bundle_validate(
    const hala_circuit_bundle_t* bundle,
    hala_circuit_acceptance_report_t* report);

HALA_EXPORT int hala_circuit_bundle_run_self_check(void);

#ifdef __cplusplus
}
#endif
