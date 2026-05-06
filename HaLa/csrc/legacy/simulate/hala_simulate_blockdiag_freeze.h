#pragma once

#include "../../include/hala_container.h"
#include "../../include/hala_error_macros.h"
#include "../../include/hala_memory.h"
#include "../../include/hala_runtime.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_SIMULATE_BLOCKDIAG_ABI_V1 0x00010000u
#define HALA_SIMULATE_BLOCKDIAG_TEXT_MAX 64u
#define HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX 256u
#define HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX 16u
#define HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_NOTE_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_OPERATION_MAX 24u
#define HALA_SIMULATE_BLOCKDIAG_TARGET_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX 16u
#define HALA_SIMULATE_BLOCKDIAG_REFERENCE_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_PROMOTION_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_PROFILE_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_METRIC_MAX 24u
#define HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX 16u
#define HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX 16u
#define HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_ALIGNMENT_MAX 8u
#define HALA_SIMULATE_BLOCKDIAG_BRIDGE_PLAN_MAX 4u
#define HALA_SIMULATE_BLOCKDIAG_NATIVE_SOURCE_MARKER_MAX 20u

typedef enum {
    HALA_SIMULATE_BLOCKDIAG_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_SIMULATE_BLOCKDIAG_COMMITMENT_INTERNAL_VALIDATION = 1
} hala_simulate_blockdiag_commitment_t;

typedef enum {
    HALA_SIMULATE_BLOCKDIAG_DIMENSION_FUNCTIONAL_COMPLETENESS = 0,
    HALA_SIMULATE_BLOCKDIAG_DIMENSION_NUMERICAL_STABILITY = 1,
    HALA_SIMULATE_BLOCKDIAG_DIMENSION_PERFORMANCE_CEILING = 2
} hala_simulate_blockdiag_gate_dimension_t;

typedef enum {
    HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INTERNAL = 0,
    HALA_SIMULATE_BLOCKDIAG_BOUNDARY_INPUT = 1,
    HALA_SIMULATE_BLOCKDIAG_BOUNDARY_OUTPUT = 2
} hala_simulate_blockdiag_boundary_role_t;

typedef struct {
    char block_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char display_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char kind[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t input_count;
    uint32_t output_count;
    uint32_t direct_feedthrough;
    hala_simulate_blockdiag_boundary_role_t boundary_role;
    uint32_t parameter_count;
    char parameter_schema_version[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char parameter_keys[HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char parameter_units[HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    double parameter_values[HALA_SIMULATE_BLOCKDIAG_PARAMETER_MAX];
    hala_dense_desc_t parameter_view;
} hala_simulate_blockdiag_block_record_t;

typedef struct {
    uint32_t abi_version;
    hala_pool_t* pool;
    char object_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char display_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char schema_version[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char stage_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char scheduler_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char project_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char result_package[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char cache_package[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char regression_package[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t revision;
    uint32_t block_count;
    uint32_t block_capacity;
    hala_simulate_blockdiag_block_record_t* blocks;
    hala_warning_set_t* warnings;
    hala_diagnostic_snapshot_t diagnostic_snapshot;
    uint32_t freeze_contract_failure_count;
    char freeze_contract_failures[HALA_SIMULATE_BLOCKDIAG_NOTE_MAX][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
} hala_simulate_blockdiag_object_t;

typedef struct {
    char connection_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t source_block_index;
    uint32_t source_port_index;
    uint32_t target_block_index;
    uint32_t target_port_index;
    double gain;
    double delay_s;
} hala_simulate_blockdiag_connection_record_t;

typedef struct {
    uint32_t abi_version;
    hala_pool_t* pool;
    char topology_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t block_count;
    uint32_t connection_count;
    uint32_t connection_capacity;
    uint32_t delayed_edge_count;
    hala_simulate_blockdiag_connection_record_t* connections;
    uint32_t* indegree;
    uint32_t* outdegree;
    int64_t* row_ptrs;
    int64_t* col_indices;
    double* weights;
    hala_sparse_desc_t adjacency_desc;
    hala_diagnostic_snapshot_t diagnostic_snapshot;
} hala_simulate_blockdiag_topology_table_t;

typedef struct {
    char block_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    double x;
    double y;
    double width;
    double height;
    uint32_t layer;
} hala_simulate_blockdiag_layout_node_t;

typedef struct {
    char source_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char target_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    double x0;
    double y0;
    double x1;
    double y1;
} hala_simulate_blockdiag_layout_wire_t;

typedef struct {
    uint32_t abi_version;
    hala_pool_t* pool;
    char layout_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char canvas_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    double viewport_width;
    double viewport_height;
    double viewport_zoom;
    double center_x;
    double center_y;
    uint32_t node_count;
    uint32_t node_capacity;
    uint32_t wire_count;
    uint32_t wire_capacity;
    hala_simulate_blockdiag_layout_node_t* nodes;
    hala_simulate_blockdiag_layout_wire_t* wires;
} hala_simulate_blockdiag_layout_record_t;

typedef struct {
    uint32_t abi_version;
    char card_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char title[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char summary[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char external_bridge_scope[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char replacement_plan[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char exit_condition[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    uint32_t public_promise_count;
    uint32_t internal_only_count;
    uint32_t note_count;
    uint32_t workflow_count;
    uint32_t integration_target_count;
    uint32_t asset_path_count;
    uint32_t reference_count;
    uint32_t promotion_step_count;
    uint32_t solver_profile_count;
    uint32_t boundary_input_count;
    uint32_t boundary_output_count;
    char public_promises[HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char internal_only[HALA_SIMULATE_BLOCKDIAG_PROMISE_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char notes[HALA_SIMULATE_BLOCKDIAG_NOTE_MAX][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char workflows[HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char integration_targets[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char asset_paths[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char reference_profiles[HALA_SIMULATE_BLOCKDIAG_REFERENCE_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char promotion_steps[HALA_SIMULATE_BLOCKDIAG_PROMOTION_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char solver_profiles[HALA_SIMULATE_BLOCKDIAG_PROFILE_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char boundary_inputs[HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char boundary_outputs[HALA_SIMULATE_BLOCKDIAG_BOUNDARY_PORT_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_semantic_card_t;

typedef struct {
    double functional_threshold;
    double numerical_threshold;
    double performance_threshold;
    double min_samples_per_second;
    double max_compile_seconds;
    double max_simulation_seconds;
    uint32_t max_nonfinite_signals;
    double functional_score;
    double numerical_score;
    double performance_score;
    uint32_t accepted;
} hala_simulate_blockdiag_acceptance_gate_t;

typedef struct {
    uint32_t accepted;
    uint32_t failure_count;
    double functional_score;
    double numerical_score;
    double performance_score;
    double compile_seconds;
    double simulation_seconds;
    double samples_per_second;
    uint32_t nonfinite_signal_count;
    char messages[HALA_SIMULATE_BLOCKDIAG_NOTE_MAX][HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
} hala_simulate_blockdiag_acceptance_report_t;

typedef struct {
    hala_simulate_blockdiag_object_t object;
    hala_simulate_blockdiag_topology_table_t topology;
    hala_simulate_blockdiag_layout_record_t layout;
    hala_simulate_blockdiag_semantic_card_t semantic_card;
    hala_simulate_blockdiag_acceptance_gate_t acceptance;
    char workspace_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char scheduler_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char project_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_bundle_t;

typedef enum {
    HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_NONE = 0,
    HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_BLOCK_DIAGRAM_OBJECT = 1,
    HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_CONNECTION_TOPOLOGY_TABLE = 2,
    HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_LAYOUT_RECORD = 3,
    HALA_SIMULATE_BLOCKDIAG_FORMAL_OBJECT_KIND_SEMANTIC_CARD = 4
} hala_simulate_blockdiag_formal_object_kind_t;

typedef union {
    hala_simulate_blockdiag_object_t block_diagram_object;
    hala_simulate_blockdiag_topology_table_t connection_topology_table;
    hala_simulate_blockdiag_layout_record_t layout_record;
    hala_simulate_blockdiag_semantic_card_t semantic_card;
} hala_simulate_blockdiag_formal_object_value_t;

typedef struct {
    hala_simulate_blockdiag_formal_object_kind_t kind;
    hala_simulate_blockdiag_formal_object_value_t value;
} hala_simulate_blockdiag_formal_object_payload_t;

typedef struct {
    char route_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char target[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t required_object_count;
    char required_objects[HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t workflow_id_count;
    char workflow_ids[HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t package_kind_count;
    char package_kinds[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char scheduler_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char project_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t public_entry;
} hala_simulate_blockdiag_workspace_route_contract_t;

typedef struct {
    char sample_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char template_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char scenario[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char package_asset[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    hala_simulate_blockdiag_commitment_t commitment;
    char result_package[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char cache_package[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char regression_package[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t entry_target_count;
    char entry_targets[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t workflow_id_count;
    char workflow_ids[HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t diagnostic_count;
} hala_simulate_blockdiag_public_sample_package_t;

typedef struct {
    char bridge_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char scope[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char allowed_stage[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char replacement_plan[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char exit_condition[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char validation_reference[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_bridge_plan_t;

typedef struct {
    char simulink[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char openmodelica[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char modelica_result_interpretation[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char fmi_import[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_external_bridge_policy_t;

typedef struct {
    char object_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char display_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char asset_path[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    hala_simulate_blockdiag_commitment_t commitment;
    uint32_t required_workflow_count;
    char required_workflows[HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t integration_target_count;
    char integration_targets[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_foundation_formal_object_t;

typedef struct {
    char required_stage[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t foundation_freeze_blocking;
    uint32_t source_contract_asset_count;
    char source_contract_assets[HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t required_source_marker_count;
    char required_source_markers[HALA_SIMULATE_BLOCKDIAG_NATIVE_SOURCE_MARKER_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_native_bridge_policy_t;

typedef struct {
    uint32_t abi_version;
    char packet_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char version_semantics[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char stage_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t frozen_object_count;
    char frozen_objects[HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t public_capability_count;
    char public_capabilities[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t internal_validation_capability_count;
    char internal_validation_capabilities[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t formal_object_count;
    hala_simulate_blockdiag_foundation_formal_object_t
        formal_objects[HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX];
    uint32_t bridge_plan_count;
    hala_simulate_blockdiag_bridge_plan_t
        bridge_plans[HALA_SIMULATE_BLOCKDIAG_BRIDGE_PLAN_MAX];
    uint32_t route_contract_count;
    hala_simulate_blockdiag_workspace_route_contract_t
        route_contracts[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    uint32_t required_integration_target_count;
    char required_integration_targets[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t asset_path_count;
    char asset_paths[HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX]
        [HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    hala_simulate_blockdiag_external_bridge_policy_t external_bridge_policy;
    hala_simulate_blockdiag_native_bridge_policy_t native_bridge_policy;
} hala_simulate_blockdiag_foundation_freeze_t;

typedef struct {
    uint32_t abi_version;
    hala_simulate_blockdiag_commitment_t commitment;
    uint32_t capability_count;
    char capabilities[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t formal_object_count;
    char formal_objects[HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t workflow_count;
    char workflows[HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t template_asset_count;
    uint32_t acceptance_case_count;
    uint32_t sample_package_count;
    hala_simulate_blockdiag_public_sample_package_t
        sample_packages[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    uint32_t stage_deliverable_count;
    uint32_t route_contract_count;
    hala_simulate_blockdiag_workspace_route_contract_t
        route_contracts[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    uint32_t promotion_rule_count;
    char promotion_rule_capabilities[HALA_SIMULATE_BLOCKDIAG_PROMOTION_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_foundation_lane_boundary_t;

typedef struct {
    uint32_t abi_version;
    char stage_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t frozen_object_count;
    char frozen_objects[HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_foundation_lane_boundary_t public_mainline;
    hala_simulate_blockdiag_foundation_lane_boundary_t internal_validation;
    uint32_t bridge_plan_count;
    hala_simulate_blockdiag_bridge_plan_t
        bridge_plans[HALA_SIMULATE_BLOCKDIAG_BRIDGE_PLAN_MAX];
    uint32_t hardware_evaluation_lane_count;
    char hardware_evaluation_lanes[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_external_bridge_policy_t external_bridge_policy;
    uint32_t integration_target_count;
    char integration_targets[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t asset_path_count;
    char asset_paths[HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX]
        [HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
} hala_simulate_blockdiag_foundation_boundary_t;

typedef struct {
    uint32_t abi_version;
    char surface[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char selected_backend[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char fallback_backend[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t native_library_loaded;
    uint32_t c_ctypes_available;
    uint32_t c_pybind_available;
    uint32_t rust_available;
    uint32_t zig_available;
    uint32_t operation_count;
    char operations[HALA_SIMULATE_BLOCKDIAG_OPERATION_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t diagnostic_count;
} hala_simulate_blockdiag_surface_packet_t;

typedef struct {
    uint32_t abi_version;
    char packet_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char version_semantics[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char stage_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_surface_packet_t surface_packet;
    uint32_t frozen_object_count;
    uint32_t public_capability_count;
    uint32_t internal_validation_capability_count;
    uint32_t workflow_count;
    uint32_t bridge_plan_count;
    uint32_t reference_profile_count;
    uint32_t runtime_alignment_count;
    uint32_t acceptance_gate_count;
    uint32_t template_asset_count;
    uint32_t stage_deliverable_count;
    uint32_t acceptance_case_count;
    uint32_t public_sample_package_count;
    uint32_t route_contract_count;
    uint32_t integration_target_count;
    uint32_t asset_path_count;
    uint32_t hardware_evaluation_lane_count;
    uint32_t acceptance_passed;
    char frozen_objects[HALA_SIMULATE_BLOCKDIAG_FROZEN_OBJECT_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char public_capabilities[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char internal_validation_capabilities[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workflows[HALA_SIMULATE_BLOCKDIAG_WORKFLOW_MAX][HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_workspace_route_contract_t
        route_contracts[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    hala_simulate_blockdiag_public_sample_package_t
        public_sample_packages[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    char integration_targets[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX]
        [HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char asset_paths[HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX]
        [HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char reference_profiles[HALA_SIMULATE_BLOCKDIAG_REFERENCE_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char runtime_alignment[HALA_SIMULATE_BLOCKDIAG_ALIGNMENT_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char hardware_evaluation_lanes[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char bridge_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char bridge_scope[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char bridge_allowed_stage[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char bridge_replacement_plan[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char bridge_exit_condition[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
    char bridge_validation_reference[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char external_bridge_fmi_import[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
} hala_simulate_blockdiag_foundation_packet_t;

typedef struct {
    uint32_t abi_version;
    char entry_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char scheduler_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char project_entry[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_foundation_packet_t foundation_packet;
    uint32_t route_contract_count;
    uint32_t public_sample_package_count;
    uint32_t acceptance_passed;
    hala_simulate_blockdiag_workspace_route_contract_t
        route_contracts[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    hala_simulate_blockdiag_public_sample_package_t
        public_sample_packages[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
} hala_simulate_blockdiag_foundation_workspace_entry_t;

typedef struct {
    uint32_t abi_version;
    char packet_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char version_semantics[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char workspace_entry_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_surface_packet_t surface_packet;
    uint32_t route_contract_count;
    uint32_t public_sample_package_count;
    uint32_t internal_validation_package_count;
    uint32_t asset_path_count;
    uint32_t acceptance_passed;
    hala_simulate_blockdiag_workspace_route_contract_t
        route_contracts[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    hala_simulate_blockdiag_public_sample_package_t
        public_sample_packages[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    hala_simulate_blockdiag_public_sample_package_t
        internal_validation_packages[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    char asset_paths[HALA_SIMULATE_BLOCKDIAG_ASSET_PATH_MAX]
        [HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
} hala_simulate_blockdiag_foundation_manifest_t;

typedef struct {
    char metric_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    double value;
} hala_simulate_blockdiag_acceptance_metric_t;

typedef struct {
    uint32_t abi_version;
    char version[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char diagram_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_acceptance_gate_t thresholds;
    hala_simulate_blockdiag_acceptance_report_t report;
    uint32_t diagnostic_count;
} hala_simulate_blockdiag_acceptance_case_report_t;

typedef struct {
    uint32_t abi_version;
    uint32_t metric_count;
    hala_simulate_blockdiag_acceptance_metric_t metrics[HALA_SIMULATE_BLOCKDIAG_METRIC_MAX];
    uint32_t case_report_count;
    hala_simulate_blockdiag_acceptance_case_report_t
        case_reports[HALA_SIMULATE_BLOCKDIAG_TARGET_MAX];
    uint32_t failing_gate_count;
    char failing_gate_ids[HALA_SIMULATE_BLOCKDIAG_CAPABILITY_MAX]
        [HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    uint32_t diagnostic_count;
    uint32_t passed;
} hala_simulate_blockdiag_acceptance_evaluation_t;

typedef struct {
    char asset_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char template_id[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    hala_simulate_blockdiag_commitment_t commitment;
    char file_name[HALA_SIMULATE_BLOCKDIAG_TEXT_MAX];
    char file_asset[HALA_SIMULATE_BLOCKDIAG_LONG_TEXT_MAX];
} hala_simulate_blockdiag_frozen_asset_descriptor_t;

HALA_EXPORT hala_status_t hala_simulate_blockdiag_object_init(
    hala_simulate_blockdiag_object_t* object,
    hala_pool_t* pool,
    const char* object_id,
    const char* display_name,
    uint32_t block_capacity);

HALA_EXPORT void hala_simulate_blockdiag_object_destroy(
    hala_simulate_blockdiag_object_t* object);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_object_add_block(
    hala_simulate_blockdiag_object_t* object,
    const char* block_id,
    const char* display_name,
    const char* kind,
    uint32_t input_count,
    uint32_t output_count,
    uint32_t direct_feedthrough,
    hala_simulate_blockdiag_boundary_role_t boundary_role,
    uint32_t* out_block_index);

HALA_EXPORT int32_t hala_simulate_blockdiag_object_find_block(
    const hala_simulate_blockdiag_object_t* object,
    const char* block_id);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_block_set_parameter(
    hala_simulate_blockdiag_object_t* object,
    uint32_t block_index,
    const char* key,
    double value,
    const char* unit);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_object_validate(
    const hala_simulate_blockdiag_object_t* object);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_init(
    hala_simulate_blockdiag_topology_table_t* topology,
    hala_pool_t* pool,
    const char* topology_id,
    uint32_t block_count,
    uint32_t connection_capacity);

HALA_EXPORT void hala_simulate_blockdiag_topology_destroy(
    hala_simulate_blockdiag_topology_table_t* topology);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_add_connection(
    hala_simulate_blockdiag_topology_table_t* topology,
    const char* connection_id,
    uint32_t source_block_index,
    uint32_t source_port_index,
    uint32_t target_block_index,
    uint32_t target_port_index,
    double gain,
    double delay_s);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_finalize(
    const hala_simulate_blockdiag_object_t* object,
    hala_simulate_blockdiag_topology_table_t* topology);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_topology_validate(
    const hala_simulate_blockdiag_object_t* object,
    const hala_simulate_blockdiag_topology_table_t* topology);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_init(
    hala_simulate_blockdiag_layout_record_t* layout,
    hala_pool_t* pool,
    const char* layout_id,
    const char* canvas_name,
    double viewport_width,
    double viewport_height,
    uint32_t node_capacity,
    uint32_t wire_capacity);

HALA_EXPORT void hala_simulate_blockdiag_layout_destroy(
    hala_simulate_blockdiag_layout_record_t* layout);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_add_node(
    hala_simulate_blockdiag_layout_record_t* layout,
    const char* block_id,
    double x,
    double y,
    double width,
    double height,
    uint32_t layer);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_add_wire(
    hala_simulate_blockdiag_layout_record_t* layout,
    const char* source_id,
    const char* target_id,
    double x0,
    double y0,
    double x1,
    double y1);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_layout_validate(
    const hala_simulate_blockdiag_object_t* object,
    const hala_simulate_blockdiag_layout_record_t* layout);

HALA_EXPORT void hala_simulate_blockdiag_semantic_card_init(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* card_id,
    const char* title,
    const char* summary);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_public_promise(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_internal_only(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_note(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* text);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_workflow(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* workflow);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_integration_target(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* target);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_asset_path(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* asset_path);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_reference_profile(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* reference_profile);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_promotion_step(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* promotion_step);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_solver_profile(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* solver_profile);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_boundary_input(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* boundary_input);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_add_boundary_output(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* boundary_output);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_set_external_bridge_policy(
    hala_simulate_blockdiag_semantic_card_t* card,
    const char* scope,
    const char* replacement_plan,
    const char* exit_condition);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_semantic_card_validate(
    const hala_simulate_blockdiag_semantic_card_t* card);

HALA_EXPORT void hala_simulate_blockdiag_acceptance_configure(
    hala_simulate_blockdiag_acceptance_gate_t* acceptance,
    double functional_threshold,
    double numerical_threshold,
    double performance_threshold,
    double min_samples_per_second,
    double max_compile_seconds,
    double max_simulation_seconds,
    uint32_t max_nonfinite_signals);

HALA_EXPORT void hala_simulate_blockdiag_bundle_init(
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT void hala_simulate_blockdiag_bundle_destroy(
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_bundle_validate(
    const hala_simulate_blockdiag_bundle_t* bundle,
    hala_simulate_blockdiag_acceptance_report_t* report);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_teaching_sample(
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_research_sample(
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_hardware_promotion_evaluation(
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_sample_bundle(
    const char* sample_id,
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT void hala_simulate_blockdiag_foundation_freeze_init(
    hala_simulate_blockdiag_foundation_freeze_t* foundation_freeze);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_freeze_validate(
    const hala_simulate_blockdiag_foundation_freeze_t* foundation_freeze);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_freeze(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_freeze_t* out_foundation_freeze);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_frozen_asset_bundle(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_package(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* out_bundle);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_block_diagram(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_bundle_t* out_bundle);

HALA_EXPORT void hala_simulate_blockdiag_formal_object_payload_init(
    hala_simulate_blockdiag_formal_object_payload_t* formal_object);

HALA_EXPORT void hala_simulate_blockdiag_formal_object_payload_destroy(
    hala_simulate_blockdiag_formal_object_payload_t* formal_object);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_formal_object(
    const char* object_id,
    const char* asset_id_or_path,
    hala_simulate_blockdiag_formal_object_payload_t* out_formal_object);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_block_diagram_object(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_object_t* out_object);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_connection_topology_table(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_topology_table_t* out_topology);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_layout_record(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_layout_record_t* out_layout);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_semantic_card(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_semantic_card_t* out_card);

HALA_EXPORT int32_t hala_simulate_blockdiag_frozen_asset_count(void);

HALA_EXPORT const char* hala_simulate_blockdiag_frozen_asset_name(int32_t index);

HALA_EXPORT const char* hala_simulate_blockdiag_frozen_asset_path_at(int32_t index);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_frozen_asset_descriptor_get(
    int32_t index,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_frozen_asset_descriptor_find(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_frozen_asset_descriptor_from_text(
    const char* asset_text,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_sample_descriptor_from_text(
    const char* asset_text,
    hala_simulate_blockdiag_frozen_asset_descriptor_t* out_descriptor);

HALA_EXPORT void hala_simulate_blockdiag_foundation_workspace_entry_init(
    hala_simulate_blockdiag_foundation_workspace_entry_t* entry);

HALA_EXPORT void hala_simulate_blockdiag_foundation_packet_init(
    hala_simulate_blockdiag_foundation_packet_t* packet);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_packet_validate(
    const hala_simulate_blockdiag_foundation_packet_t* packet);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_packet(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_packet_t* out_packet);

HALA_EXPORT void hala_simulate_blockdiag_foundation_boundary_init(
    hala_simulate_blockdiag_foundation_boundary_t* boundary);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_boundary_validate(
    const hala_simulate_blockdiag_foundation_boundary_t* boundary);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_boundary(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_boundary_t* out_boundary);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_workspace_entry_validate(
    const hala_simulate_blockdiag_foundation_workspace_entry_t* entry);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_workspace_entry(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_workspace_entry_t* out_entry);

HALA_EXPORT void hala_simulate_blockdiag_foundation_manifest_init(
    hala_simulate_blockdiag_foundation_manifest_t* manifest);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_foundation_manifest_validate(
    const hala_simulate_blockdiag_foundation_manifest_t* manifest);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_foundation_manifest(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_foundation_manifest_t* out_manifest);

HALA_EXPORT void hala_simulate_blockdiag_acceptance_evaluation_init(
    hala_simulate_blockdiag_acceptance_evaluation_t* evaluation);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_acceptance_evaluation_validate(
    const hala_simulate_blockdiag_acceptance_evaluation_t* evaluation);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_load_acceptance_evaluation(
    const char* asset_id_or_path,
    hala_simulate_blockdiag_acceptance_evaluation_t* out_evaluation);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_export_asset_json(
    const char* asset_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_export_sample_json(
    const char* sample_id,
    char* buffer,
    size_t buffer_size,
    size_t* required_size);

HALA_EXPORT hala_status_t hala_simulate_blockdiag_write_freeze_stage_assets(
    const char* root_path,
    uint32_t* out_written_count);

HALA_EXPORT int hala_simulate_blockdiag_run_self_check(void);

#ifdef __cplusplus
}
#endif
